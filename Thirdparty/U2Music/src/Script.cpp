/*
	U2Music: an AudioVBScript interpreter for the subset Unreal II's music scripts use.
	Copyright (c) 2026 The Unreal II port contributors. MIT license (LICENSE).

	AudioVBScript is DirectMusic's cut-down VBScript. What is understood here, and nothing else (anything else is
	an error with its line number, at load for syntax, at the call for names):
	  - comments (' and Rem), line continuations ( _), ':' between statements;
	  - Dim at the top (script variables) and in routines (locals); Sub ... End Sub without parameters;
	  - Name = expression; a routine called by name; Exit Sub;
	  - If ... Then ... [ElseIf ... Then ...] [Else ...] End If, and the one-line If;
	  - Select Case ... Case a[, b] ... Case Else ... End Select;
	  - Segment.Play [flags], Segment.Stop [flags], Segment.IsPlaying (the segments of the script's container are
	    variables named by their alias);
	  - SetMasterVolume volume[, duration ms], GetMasterVolume, Rand(n) (1..n), Trace text;
	  - integers, strings, True/False/Empty/Nothing, + - * / \ Mod & = <> < > <= >= Not And Or Xor, parentheses;
	  - the play flag constants (AtImmediate, AtGrid, AtBeat, AtMeasure, AtMarker, AtFinish, AtDefault,
	    IsSecondary, IsControl, AlignToBar, AlignToSegment, NoCutOff, PlayFill, PlayIntro, PlayBreak, PlayEnd,
	    PlayEndAndIntro).
	Values are VBScript's: Empty, integers (True is -1), strings, objects. A variable used without Dim is a local
	of its routine, as VBScript without Option Explicit makes it.
*/

#include "U2MusicPrivate.h"

namespace u2music
{

/*-----------------------------------------------------------------------------
	Play flag constants.
-----------------------------------------------------------------------------*/

// The transition embellishments live in bits DMUS_SEGF_* leaves free.
enum
{
	EMB_FILL = 1, EMB_INTRO = 2, EMB_BREAK = 4, EMB_END = 8, EMB_ENDANDINTRO = 16,
	EMB_MASK = 31
};

struct FConstant { const char* Name; int32_t Value; };
static const FConstant Constants[] =
{
	{ "AtImmediate",	0 },
	{ "AtGrid",			SEGF_GRID },
	{ "AtBeat",			SEGF_BEAT },
	{ "AtMeasure",		SEGF_MEASURE },
	{ "AtMarker",		SEGF_MARKER },
	{ "AtFinish",		SEGF_QUEUE },
	{ "AtDefault",		SEGF_DEFAULT },
	{ "IsSecondary",	SEGF_SECONDARY },
	{ "IsControl",		SEGF_CONTROL },
	{ "AlignToBar",		SEGF_ALIGN | SEGF_MEASURE },
	{ "AlignToSegment",	SEGF_ALIGN | SEGF_SEGMENTEND },
	{ "NoCutOff",		SEGF_NOINVALIDATE },
	{ "PlayFill",		EMB_FILL },
	{ "PlayIntro",		EMB_INTRO },
	{ "PlayBreak",		EMB_BREAK },
	{ "PlayEnd",		EMB_END },
	{ "PlayEndAndIntro",EMB_ENDANDINTRO },
	{ "True",			-1 },
	{ "False",			0 },
};

/*-----------------------------------------------------------------------------
	Tokens.
-----------------------------------------------------------------------------*/

enum ETok { T_End, T_Newline, T_Ident, T_Number, T_String, T_Op };

struct FToken
{
	ETok		Kind;
	int			Line;
	const char*	Text;		// identifier or string (arena), operator text
	int32_t		Number;
};

enum EOp
{
	OP_Add=1, OP_Sub, OP_Mul, OP_Div, OP_IntDiv, OP_Mod, OP_Concat,
	OP_Eq, OP_Ne, OP_Lt, OP_Gt, OP_Le, OP_Ge, OP_And, OP_Or, OP_Xor, OP_Not, OP_Neg
};

/*-----------------------------------------------------------------------------
	The tree.
-----------------------------------------------------------------------------*/

enum EExprKind { X_Number, X_String, X_Name, X_Call, X_Member, X_Unary, X_Binary };

struct FExpr
{
	EExprKind	Kind;
	int			Line;
	int			Op;
	int32_t		Number;
	const char*	Text;			// string, name, function or object name
	const char*	Member;			// X_Member: the method
	FExpr*		A;
	FExpr*		B;
	FExpr**		Args;
	int			NumArgs;
};

enum EStmtKind { S_Assign, S_Call, S_Method, S_If, S_Select, S_Exit, S_Dim };

struct FStmt;
struct FBlock { FStmt* First; };

struct FCase
{
	FExpr**	Values;			// NULL: Case Else
	int		NumValues;
	FBlock	Body;
};

struct FStmt
{
	EStmtKind	Kind;
	int			Line;
	const char*	Name;			// variable, routine or object
	const char*	Member;			// S_Method
	FExpr*		Value;			// S_Assign value, S_Select subject
	FExpr**		Args;
	int			NumArgs;
	FExpr**		Conds;			// S_If: NumConds conditions, Blocks[NumConds] (+ Blocks[NumConds] = Else when bElse)
	FBlock*		Blocks;
	int			NumConds;
	bool		bElse;
	FCase*		Cases;			// S_Select
	int			NumCases;
	const char**DimNames;
	int			NumDims;
	FStmt*		Next;
};

struct FRoutine
{
	const char*	Name;
	int			Line;
	FBlock		Body;
};

enum EValue { V_Empty, V_Int, V_Str, V_Obj };

struct FValue
{
	EValue		Type;
	int32_t		Int;
	const char*	Str;			// (arena or a run-time buffer: strings only live during a statement)
	int			Obj;
};

struct FVar
{
	const char*	Name;
	FValue		Value;
};

struct FProgram
{
	FArena*			Arena;
	TPod<FRoutine>	Routines;
	TPod<FVar>		Globals;
	TPod<FVar>		Objects;		// script variables that are segments (bound by ProgramBindObjects)
	TPod<const char*>	UsedNames;	// every name the code uses, to bind objects
	TPod<const char*>	AssignedNames;	// every name the code assigns or declares in a routine (locals)
};

/*-----------------------------------------------------------------------------
	Lexer and parser.
-----------------------------------------------------------------------------*/

static bool IsAlpha( char c ) { return (c>='a'&&c<='z') || (c>='A'&&c<='Z') || c=='_'; }
static bool IsDigit( char c ) { return c>='0' && c<='9'; }

struct FCompiler
{
	FArena&		Arena;
	char*		Error;
	int			ErrorSize;
	bool		bFailed;
	TPod<FToken> Tokens;
	int			Pos;
	FProgram*	Program;

	FCompiler( FArena& InArena, char* InError, int InErrorSize ) : Arena(InArena), Error(InError), ErrorSize(InErrorSize), bFailed(false), Pos(0), Program(0)
	{
		Tokens.Init();
	}
	~FCompiler() { Tokens.Free(); }

	bool Fail( int Line, const char* Fmt, const char* A="" )
	{
		if( !bFailed )
		{
			char Msg[200];
			Format( Msg, sizeof(Msg), Fmt, A );
			Format( Error, ErrorSize, "script line %d: %s", Line, Msg );
		}
		bFailed = true;
		return false;
	}

	bool Lex( const char* S )
	{
		int Line = 1;
		const char* P = S;
		while( *P )
		{
			char c = *P;
			if( c==' ' || c=='\t' || c=='\r' ) { P++; continue; }
			if( c=='\n' )
			{
				FToken& T = Tokens.Add(); T.Kind = T_Newline; T.Line = Line;
				Line++; P++;
				continue;
			}
			if( c=='\'' ) { while( *P && *P!='\n' ) P++; continue; }
			if( c=='_' && (P[1]=='\n' || (P[1]=='\r' && P[2]=='\n')) )
			{
				// A line continuation.
				P += P[1]=='\r' ? 3 : 2;
				Line++;
				continue;
			}
			if( c==':' ) { FToken& T = Tokens.Add(); T.Kind = T_Newline; T.Line = Line; P++; continue; }
			if( IsAlpha(c) )
			{
				const char* Start = P;
				while( IsAlpha(*P) || IsDigit(*P) ) P++;
				const char* Word = Arena.Str( Start, (int)(P-Start) );
				if( StrIEq( Word, "rem" ) ) { while( *P && *P!='\n' ) P++; continue; }
				FToken& T = Tokens.Add(); T.Kind = T_Ident; T.Line = Line; T.Text = Word;
				continue;
			}
			if( IsDigit(c) )
			{
				int64_t V = 0;
				while( IsDigit(*P) ) { V = V*10 + (*P-'0'); if( V>0x7fffffff ) return Fail( Line, "a number out of range" ); P++; }
				if( *P=='.' || IsAlpha(*P) )
					return Fail( Line, "a number AudioVBScript does not have (only integers)" );
				FToken& T = Tokens.Add(); T.Kind = T_Number; T.Line = Line; T.Number = (int32_t)V;
				continue;
			}
			if( c=='&' && (P[1]=='h' || P[1]=='H') )
			{
				P += 2;
				uint32_t V = 0; int n = 0;
				while( IsDigit(*P) || (*P>='a'&&*P<='f') || (*P>='A'&&*P<='F') )
				{
					V = V*16 + (IsDigit(*P) ? *P-'0' : (*P|32)-'a'+10); P++;
					if( ++n>8 ) return Fail( Line, "a hexadecimal number out of range" );
				}
				if( *P=='&' ) P++;
				FToken& T = Tokens.Add(); T.Kind = T_Number; T.Line = Line; T.Number = (int32_t)V;
				continue;
			}
			if( c=='"' )
			{
				P++;
				char Buf[512]; int n = 0;
				for( ;; )
				{
					if( !*P || *P=='\n' ) return Fail( Line, "a string without its closing quote" );
					if( *P=='"' )
					{
						if( P[1]=='"' ) { if( n<511 ) Buf[n++] = '"'; P += 2; continue; }
						P++;
						break;
					}
					if( n<511 ) Buf[n++] = *P;
					P++;
				}
				FToken& T = Tokens.Add(); T.Kind = T_String; T.Line = Line; T.Text = Arena.Str( Buf, n );
				continue;
			}
			static const char* Ops2[] = { "<>", "<=", ">=" };
			bool bTwo = false;
			for( int i=0; i<3; i++ )
				if( P[0]==Ops2[i][0] && P[1]==Ops2[i][1] )
				{
					FToken& T = Tokens.Add(); T.Kind = T_Op; T.Line = Line; T.Text = Ops2[i];
					P += 2; bTwo = true; break;
				}
			if( bTwo )
				continue;
			static const char Ops1[] = "+-*/\\&=<>(),.";
			const char* Found = 0;
			for( const char* o=Ops1; *o; o++ ) if( *o==c ) Found = o;
			if( !Found )
			{
				char Ch[2] = { c, 0 };
				return Fail( Line, "a character AudioVBScript does not have: '%s'", Ch );
			}
			FToken& T = Tokens.Add(); T.Kind = T_Op; T.Line = Line; T.Text = Arena.Str( P, 1 );
			P++;
		}
		FToken& T = Tokens.Add(); T.Kind = T_Newline; T.Line = Line;
		FToken& E = Tokens.Add(); E.Kind = T_End; E.Line = Line;
		return true;
	}

	FToken& Peek( int Ahead=0 ) { int i = Pos+Ahead; return Tokens[i < Tokens.Num ? i : Tokens.Num-1]; }
	FToken& Take() { FToken& T = Peek(); if( Pos<Tokens.Num-1 ) Pos++; return T; }
	bool IsWord( const FToken& T, const char* W ) { return T.Kind==T_Ident && StrIEq( T.Text, W ); }
	bool IsOp( const FToken& T, const char* O ) { return T.Kind==T_Op && !strcmp( T.Text, O ); }
	bool AtLineEnd() { return Peek().Kind==T_Newline || Peek().Kind==T_End || IsWord( Peek(), "else" ); }

	bool ExpectNewline()
	{
		if( Peek().Kind==T_Newline ) { Take(); return true; }
		if( Peek().Kind==T_End ) return true;
		return Fail( Peek().Line, "more on the line than a statement (%s)", Peek().Kind==T_Ident ? Peek().Text : "an operator or value" );
	}
	void SkipNewlines() { while( Peek().Kind==T_Newline ) Take(); }

	static bool IsReserved( const char* W )
	{
		static const char* Words[] = { "dim", "sub", "end", "if", "then", "else", "elseif", "select", "case", "not", "and",
			"or", "xor", "mod", "exit", "call", "function", "for", "next", "do", "loop", "while", "wend", "set", "const",
			"option", "on", "goto", "redim", "with", "class", "private", "public", "each", "to", "step", "until", "is",
			"randomize", "new", "property", "let", "get", "byval", "byref", "erase", "stop", 0 };
		for( int i=0; Words[i]; i++ ) if( StrIEq( W, Words[i] ) ) return true;
		return false;
	}

	static void NoteIn( TPod<const char*>& List, const char* Name )
	{
		for( int i=0; i<List.Num; i++ ) if( StrIEq( List[i], Name ) ) return;
		List.Add() = Name;
	}
	void NoteName( const char* Name ) { NoteIn( Program->UsedNames, Name ); }

	FExpr* NewExpr( EExprKind Kind, int Line ) { FExpr* E = Arena.New<FExpr>(1); E->Kind = Kind; E->Line = Line; return E; }

	// Arguments in parentheses, after the '('.
	bool ParseArgList( FExpr**& Args, int& NumArgs, bool bParens )
	{
		TPod<FExpr*> List; List.Init();
		if( !(bParens && IsOp( Peek(), ")" )) && !(!bParens && AtLineEnd()) )
		{
			for( ;; )
			{
				FExpr* E = ParseExpr();
				if( !E ) { List.Free(); return false; }
				List.Add() = E;
				if( IsOp( Peek(), "," ) ) { Take(); continue; }
				break;
			}
		}
		if( bParens )
		{
			if( !IsOp( Peek(), ")" ) ) { List.Free(); return Fail( Peek().Line, "a ')' missing" ); }
			Take();
		}
		NumArgs = List.Num;
		Args = Arena.New<FExpr*>( List.Num );
		if( List.Num ) memcpy( Args, List.Data, sizeof(FExpr*)*List.Num );
		List.Free();
		return true;
	}

	FExpr* ParsePrimary()
	{
		FToken& T = Take();
		if( T.Kind==T_Number ) { FExpr* E = NewExpr( X_Number, T.Line ); E->Number = T.Number; return E; }
		if( T.Kind==T_String ) { FExpr* E = NewExpr( X_String, T.Line ); E->Text = T.Text; return E; }
		if( IsOp( T, "(" ) )
		{
			FExpr* E = ParseExpr();
			if( !E ) return 0;
			if( !IsOp( Peek(), ")" ) ) { Fail( Peek().Line, "a ')' missing" ); return 0; }
			Take();
			return E;
		}
		if( T.Kind==T_Ident && !IsReserved( T.Text ) )
		{
			NoteName( T.Text );
			if( IsOp( Peek(), "." ) )
			{
				Take();
				FToken& M = Take();
				if( M.Kind!=T_Ident ) { Fail( M.Line, "a method name missing after '.'" ); return 0; }
				FExpr* E = NewExpr( X_Member, T.Line ); E->Text = T.Text; E->Member = M.Text;
				if( IsOp( Peek(), "(" ) ) { Take(); if( !ParseArgList( E->Args, E->NumArgs, true ) ) return 0; }
				return E;
			}
			if( IsOp( Peek(), "(" ) )
			{
				Take();
				FExpr* E = NewExpr( X_Call, T.Line ); E->Text = T.Text;
				if( !ParseArgList( E->Args, E->NumArgs, true ) ) return 0;
				return E;
			}
			FExpr* E = NewExpr( X_Name, T.Line ); E->Text = T.Text;
			return E;
		}
		Fail( T.Line, "a value expected, not %s", T.Kind==T_Ident ? T.Text : (T.Kind==T_Op ? T.Text : "the end of the line") );
		return 0;
	}

	FExpr* ParseUnary()
	{
		if( IsOp( Peek(), "-" ) || IsOp( Peek(), "+" ) )
		{
			FToken& T = Take();
			FExpr* A = ParseUnary();
			if( !A ) return 0;
			if( T.Text[0]=='+' ) return A;
			if( A->Kind==X_Number ) { A->Number = -A->Number; return A; }
			FExpr* E = NewExpr( X_Unary, T.Line ); E->Op = OP_Neg; E->A = A;
			return E;
		}
		return ParsePrimary();
	}

	FExpr* Binary( int Op, FExpr* A, FExpr* B, int Line ) { FExpr* E = NewExpr( X_Binary, Line ); E->Op = Op; E->A = A; E->B = B; return E; }

	FExpr* ParseMul()
	{
		FExpr* A = ParseUnary();
		while( A )
		{
			int Op = IsOp(Peek(),"*") ? OP_Mul : IsOp(Peek(),"/") ? OP_Div : IsOp(Peek(),"\\") ? OP_IntDiv : IsWord(Peek(),"mod") ? OP_Mod : 0;
			if( !Op ) break;
			int Line = Take().Line;
			FExpr* B = ParseUnary();
			if( !B ) return 0;
			A = Binary( Op, A, B, Line );
		}
		return A;
	}
	FExpr* ParseAdd()
	{
		FExpr* A = ParseMul();
		while( A )
		{
			int Op = IsOp(Peek(),"+") ? OP_Add : IsOp(Peek(),"-") ? OP_Sub : 0;
			if( !Op ) break;
			int Line = Take().Line;
			FExpr* B = ParseMul();
			if( !B ) return 0;
			A = Binary( Op, A, B, Line );
		}
		return A;
	}
	FExpr* ParseConcat()
	{
		FExpr* A = ParseAdd();
		while( A && IsOp( Peek(), "&" ) )
		{
			int Line = Take().Line;
			FExpr* B = ParseAdd();
			if( !B ) return 0;
			A = Binary( OP_Concat, A, B, Line );
		}
		return A;
	}
	FExpr* ParseCompare()
	{
		FExpr* A = ParseConcat();
		while( A )
		{
			int Op = IsOp(Peek(),"=") ? OP_Eq : IsOp(Peek(),"<>") ? OP_Ne : IsOp(Peek(),"<") ? OP_Lt : IsOp(Peek(),">") ? OP_Gt
				: IsOp(Peek(),"<=") ? OP_Le : IsOp(Peek(),">=") ? OP_Ge : 0;
			if( !Op ) break;
			int Line = Take().Line;
			FExpr* B = ParseConcat();
			if( !B ) return 0;
			A = Binary( Op, A, B, Line );
		}
		return A;
	}
	FExpr* ParseNot()
	{
		if( IsWord( Peek(), "not" ) )
		{
			int Line = Take().Line;
			FExpr* A = ParseNot();
			if( !A ) return 0;
			FExpr* E = NewExpr( X_Unary, Line ); E->Op = OP_Not; E->A = A;
			return E;
		}
		return ParseCompare();
	}
	FExpr* ParseAnd()
	{
		FExpr* A = ParseNot();
		while( A && IsWord( Peek(), "and" ) )
		{
			int Line = Take().Line;
			FExpr* B = ParseNot();
			if( !B ) return 0;
			A = Binary( OP_And, A, B, Line );
		}
		return A;
	}
	FExpr* ParseExpr()
	{
		FExpr* A = ParseAnd();
		while( A )
		{
			int Op = IsWord(Peek(),"or") ? OP_Or : IsWord(Peek(),"xor") ? OP_Xor : 0;
			if( !Op ) break;
			int Line = Take().Line;
			FExpr* B = ParseAnd();
			if( !B ) return 0;
			A = Binary( Op, A, B, Line );
		}
		return A;
	}

	FStmt* NewStmt( EStmtKind Kind, int Line ) { FStmt* S = Arena.New<FStmt>(1); S->Kind = Kind; S->Line = Line; return S; }

	// Statements up to one of the words that end a block (not consumed).
	bool ParseBlock( FBlock& Block, const char* const* Enders )
	{
		FStmt** Tail = &Block.First;
		for( ;; )
		{
			SkipNewlines();
			FToken& T = Peek();
			if( T.Kind==T_End )
				return Fail( T.Line, "the script ends inside a block (an End missing)" );
			for( int i=0; Enders[i]; i++ )
				if( IsWord( T, Enders[i] ) )
					return true;
			FStmt* S = ParseStatement( true );
			if( !S ) return false;
			*Tail = S;
			Tail = &S->Next;
		}
	}

	bool ExpectWords( const char* A, const char* B )
	{
		if( !IsWord( Peek(), A ) ) return Fail( Peek().Line, "'%s' expected", A );
		Take();
		if( B )
		{
			if( !IsWord( Peek(), B ) ) return Fail( Peek().Line, "'%s' expected", B );
			Take();
		}
		return true;
	}

	FStmt* ParseIf()
	{
		int Line = Take().Line;		// if
		TPod<FExpr*> Conds; Conds.Init();
		TPod<FBlock> Blocks; Blocks.Init();
		FStmt* S = NewStmt( S_If, Line );
		FExpr* C = ParseExpr();
		if( !C || !IsWord( Peek(), "then" ) ) { Conds.Free(); Blocks.Free(); if( C ) Fail( Peek().Line, "'Then' expected" ); return 0; }
		Take();
		if( Peek().Kind!=T_Newline )
		{
			// The one-line If: one statement, maybe Else and one statement.
			Conds.Add() = C;
			FBlock& B = Blocks.Add();
			B.First = ParseStatement( false );
			if( !B.First ) { Conds.Free(); Blocks.Free(); return 0; }
			if( IsWord( Peek(), "else" ) )
			{
				Take();
				FBlock& E = Blocks.Add();
				E.First = ParseStatement( false );
				if( !E.First ) { Conds.Free(); Blocks.Free(); return 0; }
				S->bElse = true;
			}
		}
		else
		{
			static const char* Enders[] = { "elseif", "else", "end", 0 };
			Conds.Add() = C;
			if( !ParseBlock( Blocks.Add(), Enders ) ) { Conds.Free(); Blocks.Free(); return 0; }
			for( ;; )
			{
				if( IsWord( Peek(), "elseif" ) )
				{
					Take();
					FExpr* C2 = ParseExpr();
					if( !C2 || !IsWord( Peek(), "then" ) ) { Conds.Free(); Blocks.Free(); if( C2 ) Fail( Peek().Line, "'Then' expected" ); return 0; }
					Take();
					Conds.Add() = C2;
					if( !ParseBlock( Blocks.Add(), Enders ) ) { Conds.Free(); Blocks.Free(); return 0; }
					continue;
				}
				if( IsWord( Peek(), "else" ) )
				{
					Take();
					static const char* EndOnly[] = { "end", 0 };
					if( !ParseBlock( Blocks.Add(), EndOnly ) ) { Conds.Free(); Blocks.Free(); return 0; }
					S->bElse = true;
				}
				if( !ExpectWords( "end", "if" ) ) { Conds.Free(); Blocks.Free(); return 0; }
				break;
			}
		}
		S->NumConds = Conds.Num;
		S->Conds = Arena.New<FExpr*>( Conds.Num );
		memcpy( S->Conds, Conds.Data, sizeof(FExpr*)*Conds.Num );
		S->Blocks = Arena.New<FBlock>( Blocks.Num );
		memcpy( S->Blocks, Blocks.Data, sizeof(FBlock)*Blocks.Num );
		Conds.Free(); Blocks.Free();
		return S;
	}

	FStmt* ParseSelect()
	{
		int Line = Take().Line;		// select
		if( !IsWord( Peek(), "case" ) ) { Fail( Peek().Line, "'Case' expected after 'Select'" ); return 0; }
		Take();
		FStmt* S = NewStmt( S_Select, Line );
		S->Value = ParseExpr();
		if( !S->Value || !ExpectNewline() ) return 0;
		TPod<FCase> Cases; Cases.Init();
		SkipNewlines();
		while( IsWord( Peek(), "case" ) )
		{
			Take();
			FCase& Case = Cases.Add();
			if( IsWord( Peek(), "else" ) )
				Take();
			else
			{
				TPod<FExpr*> Values; Values.Init();
				for( ;; )
				{
					FExpr* V = ParseExpr();
					if( !V ) { Values.Free(); Cases.Free(); return 0; }
					Values.Add() = V;
					if( IsOp( Peek(), "," ) ) { Take(); continue; }
					break;
				}
				Case.NumValues = Values.Num;
				Case.Values = Arena.New<FExpr*>( Values.Num );
				memcpy( Case.Values, Values.Data, sizeof(FExpr*)*Values.Num );
				Values.Free();
			}
			static const char* Enders[] = { "case", "end", 0 };
			if( !ParseBlock( Case.Body, Enders ) ) { Cases.Free(); return 0; }
		}
		if( !ExpectWords( "end", "select" ) ) { Cases.Free(); return 0; }
		S->NumCases = Cases.Num;
		S->Cases = Arena.New<FCase>( Cases.Num );
		if( Cases.Num ) memcpy( S->Cases, Cases.Data, sizeof(FCase)*Cases.Num );
		Cases.Free();
		return S;
	}

	FStmt* ParseDim()
	{
		int Line = Take().Line;
		TPod<const char*> Names; Names.Init();
		for( ;; )
		{
			FToken& N = Take();
			if( N.Kind!=T_Ident || IsReserved( N.Text ) ) { Names.Free(); Fail( N.Line, "a variable name expected after 'Dim'" ); return 0; }
			if( IsOp( Peek(), "(" ) ) { Names.Free(); Fail( N.Line, "arrays are not AudioVBScript (%s)", N.Text ); return 0; }
			Names.Add() = N.Text;
			if( IsOp( Peek(), "," ) ) { Take(); continue; }
			break;
		}
		FStmt* S = NewStmt( S_Dim, Line );
		for( int i=0; i<Names.Num; i++ ) NoteIn( Program->AssignedNames, Names[i] );
		S->NumDims = Names.Num;
		S->DimNames = Arena.New<const char*>( Names.Num );
		memcpy( S->DimNames, Names.Data, sizeof(const char*)*Names.Num );
		Names.Free();
		return S;
	}

	// One statement; bLine: it ends its line (else it is the body of a one-line If).
	FStmt* ParseStatement( bool bLine )
	{
		FToken& T = Peek();
		FStmt* S = 0;
		if( T.Kind!=T_Ident )
		{
			Fail( T.Line, "a statement expected, not %s", T.Kind==T_Op ? T.Text : "a value" );
			return 0;
		}
		if( IsWord( T, "if" ) ) { S = ParseIf(); return S && (!bLine || ExpectNewline()) ? S : 0; }
		if( IsWord( T, "select" ) ) { S = ParseSelect(); return S && ExpectNewline() ? S : 0; }
		if( IsWord( T, "dim" ) ) { S = ParseDim(); return S && (!bLine || ExpectNewline()) ? S : 0; }
		if( IsWord( T, "exit" ) )
		{
			Take();
			if( !IsWord( Peek(), "sub" ) ) { Fail( Peek().Line, "only 'Exit Sub' is AudioVBScript" ); return 0; }
			Take();
			S = NewStmt( S_Exit, T.Line );
			return !bLine || ExpectNewline() ? S : 0;
		}
		bool bCall = false;
		if( IsWord( T, "call" ) ) { Take(); bCall = true; }
		FToken& N = Take();
		if( N.Kind!=T_Ident || IsReserved( N.Text ) )
		{
			Fail( N.Line, "a statement AudioVBScript does not have: %s", N.Kind==T_Ident ? N.Text : "?" );
			return 0;
		}
		NoteName( N.Text );
		if( !bCall && IsOp( Peek(), "=" ) )
		{
			Take();
			S = NewStmt( S_Assign, N.Line );
			S->Name = N.Text;
			NoteIn( Program->AssignedNames, N.Text );
			S->Value = ParseExpr();
			if( !S->Value ) return 0;
		}
		else if( IsOp( Peek(), "." ) )
		{
			Take();
			FToken& M = Take();
			if( M.Kind!=T_Ident ) { Fail( M.Line, "a method name missing after '.'" ); return 0; }
			S = NewStmt( S_Method, N.Line );
			S->Name = N.Text;
			S->Member = M.Text;
			if( IsOp( Peek(), "(" ) ) { Take(); if( !ParseArgList( S->Args, S->NumArgs, true ) ) return 0; }
			else if( !ParseArgList( S->Args, S->NumArgs, false ) ) return 0;
		}
		else
		{
			S = NewStmt( S_Call, N.Line );
			S->Name = N.Text;
			if( IsOp( Peek(), "(" ) ) { Take(); if( !ParseArgList( S->Args, S->NumArgs, true ) ) return 0; }
			else if( !ParseArgList( S->Args, S->NumArgs, false ) ) return 0;
		}
		if( bLine && !ExpectNewline() )
			return 0;
		return S;
	}

	bool ParseProgram()
	{
		for( ;; )
		{
			SkipNewlines();
			FToken& T = Peek();
			if( T.Kind==T_End )
				return true;
			if( IsWord( T, "dim" ) )
			{
				FStmt* S = ParseDim();
				if( !S || !ExpectNewline() ) return false;
				for( int i=0; i<S->NumDims; i++ )
				{
					bool bHave = false;
					for( int g=0; g<Program->Globals.Num; g++ ) if( StrIEq( Program->Globals[g].Name, S->DimNames[i] ) ) bHave = true;
					if( bHave ) return Fail( S->Line, "'%s' declared twice", S->DimNames[i] );
					Program->Globals.Add().Name = S->DimNames[i];
				}
				continue;
			}
			if( IsWord( T, "sub" ) )
			{
				Take();
				FToken& N = Take();
				if( N.Kind!=T_Ident || IsReserved( N.Text ) ) return Fail( N.Line, "a routine name expected after 'Sub'" );
				if( IsOp( Peek(), "(" ) )
				{
					Take();
					if( !IsOp( Peek(), ")" ) ) return Fail( N.Line, "routine %s has parameters (AudioVBScript routines have none)", N.Text );
					Take();
				}
				if( !ExpectNewline() ) return false;
				for( int r=0; r<Program->Routines.Num; r++ )
					if( StrIEq( Program->Routines[r].Name, N.Text ) ) return Fail( N.Line, "routine %s defined twice", N.Text );
				FRoutine R; memset( &R, 0, sizeof(R) );
				R.Name = N.Text; R.Line = N.Line;
				static const char* Enders[] = { "end", 0 };
				if( !ParseBlock( R.Body, Enders ) ) return false;
				if( !ExpectWords( "end", "sub" ) || !ExpectNewline() ) return false;
				Program->Routines.Add() = R;
				continue;
			}
			if( IsWord( T, "function" ) )
				return Fail( T.Line, "functions are not AudioVBScript" );
			return Fail( T.Line, "statements outside a routine are not run (%s)", T.Kind==T_Ident ? T.Text : "?" );
		}
	}
};

FProgram* CompileScript( const char* Source, FArena& Arena, char* Error, int ErrorSize )
{
	FProgram* Program = Arena.New<FProgram>( 1 );
	Program->Arena = &Arena;
	Program->Routines.Init(); Program->Globals.Init(); Program->Objects.Init(); Program->UsedNames.Init();
	Program->AssignedNames.Init();
	FCompiler C( Arena, Error, ErrorSize );
	C.Program = Program;
	if( !C.Lex( Source ) || !C.ParseProgram() )
	{
		Program->Routines.Free(); Program->Globals.Free(); Program->Objects.Free(); Program->UsedNames.Free();
		Program->AssignedNames.Free();
		return 0;
	}
	return Program;
}

int ProgramNumRoutines( const FProgram* P ) { return P ? P->Routines.Num : 0; }
const char* ProgramRoutineName( const FProgram* P, int i ) { return P && i>=0 && i<P->Routines.Num ? P->Routines[i].Name : 0; }

bool ProgramGetVariable( const FProgram* P, const char* Name, int32_t* Value )
{
	if( !P ) return false;
	for( int i=0; i<P->Globals.Num; i++ )
		if( StrIEq( P->Globals[i].Name, Name ) )
		{
			*Value = P->Globals[i].Value.Type==V_Int ? P->Globals[i].Value.Int : 0;
			return true;
		}
	return false;
}

static bool IsConstant( const char* Name, int32_t* Value )
{
	for( unsigned i=0; i<sizeof(Constants)/sizeof(Constants[0]); i++ )
		if( StrIEq( Name, Constants[i].Name ) ) { if( Value ) *Value = Constants[i].Value; return true; }
	return false;
}

static bool IsBuiltin( const char* Name )
{
	return StrIEq( Name, "Rand" ) || StrIEq( Name, "SetMasterVolume" ) || StrIEq( Name, "GetMasterVolume" ) || StrIEq( Name, "Trace" );
}

void ProgramFree( FProgram* P )
{
	if( !P ) return;
	P->Routines.Free(); P->Globals.Free(); P->Objects.Free(); P->UsedNames.Free(); P->AssignedNames.Free();
}

// Every name the code uses must be a routine, a script variable, a constant, a built-in function, a variable a
// routine assigns or declares (a local), or a segment of the script's container; the first other one is named
// in Error (a warning: the load goes on, the code fails when it runs).
bool ProgramBindObjects( FProgram* P, FScriptHost* Host, char* Error, int ErrorSize )
{
	for( int i=0; i<P->UsedNames.Num; i++ )
	{
		const char* N = P->UsedNames[i];
		bool bKnown = IsConstant( N, 0 ) || IsBuiltin( N ) || StrIEq( N, "Empty" ) || StrIEq( N, "Nothing" );
		for( int r=0; r<P->Routines.Num && !bKnown; r++ ) bKnown = StrIEq( P->Routines[r].Name, N );
		for( int g=0; g<P->Globals.Num && !bKnown; g++ ) bKnown = StrIEq( P->Globals[g].Name, N );
		int Obj = bKnown ? -1 : Host->FindObject( Host->User, N );
		if( Obj>=0 )
		{
			FVar& V = P->Objects.Add();
			V.Name = N; V.Value.Type = V_Obj; V.Value.Obj = Obj;
			continue;
		}
		for( int a=0; a<P->AssignedNames.Num && !bKnown; a++ ) bKnown = StrIEq( P->AssignedNames[a], N );
		if( !bKnown && !Error[0] )
		{
			// (Not an error until the code runs: Sulferon's dmPlayNext_old calls a dmSulferon06 that does not
			// exist, and DirectMusic loads it. Running it fails.)
			Format( Error, ErrorSize, "script: '%s' is not a routine, variable, constant, built-in or segment of the container", N );
		}
	}
	return true;
}

/*-----------------------------------------------------------------------------
	Running.
-----------------------------------------------------------------------------*/

struct FFrame
{
	TPod<FVar>	Locals;
};

struct FRunner
{
	FProgram*		P;
	FScriptHost*	Host;
	char*			Error;
	int				ErrorSize;
	bool			bFailed;
	bool			bExit;
	int				Depth;
	char			StrBuf[4][256];		// run-time strings (concatenation, number text)
	int				StrNext;

	bool Fail( int Line, const char* Fmt, const char* A="", const char* B="" )
	{
		if( !bFailed )
		{
			char Msg[200];
			Format( Msg, sizeof(Msg), Fmt, A, B );
			Format( Error, ErrorSize, "script line %d: %s", Line, Msg );
		}
		bFailed = true;
		return false;
	}

	const char* NewStr() { StrNext = (StrNext+1) & 3; return StrBuf[StrNext]; }

	FVar* FindVar( FFrame& F, const char* Name )
	{
		for( int i=0; i<F.Locals.Num; i++ ) if( StrIEq( F.Locals[i].Name, Name ) ) return &F.Locals[i];
		for( int i=0; i<P->Globals.Num; i++ ) if( StrIEq( P->Globals[i].Name, Name ) ) return &P->Globals[i];
		return 0;
	}
	FVar* FindObject( const char* Name )
	{
		for( int i=0; i<P->Objects.Num; i++ ) if( StrIEq( P->Objects[i].Name, Name ) ) return &P->Objects[i];
		return 0;
	}
	FRoutine* FindRoutine( const char* Name )
	{
		for( int i=0; i<P->Routines.Num; i++ ) if( StrIEq( P->Routines[i].Name, Name ) ) return &P->Routines[i];
		return 0;
	}

	bool ToInt( const FValue& V, int32_t& Out, int Line )
	{
		if( V.Type==V_Int ) { Out = V.Int; return true; }
		if( V.Type==V_Empty ) { Out = 0; return true; }
		if( V.Type==V_Str )
		{
			const char* S = V.Str; int Sign = 1; int64_t N = 0;
			while( *S==' ' ) S++;
			if( *S=='-' ) { Sign = -1; S++; }
			if( !IsDigit(*S) ) return Fail( Line, "type mismatch: '%s' is not a number", V.Str );
			while( IsDigit(*S) ) N = N*10 + (*S++ - '0');
			Out = (int32_t)(N*Sign);
			return true;
		}
		return Fail( Line, "type mismatch: an object used as a number" );
	}
	const char* ToStr( const FValue& V )
	{
		if( V.Type==V_Str ) return V.Str;
		if( V.Type==V_Empty ) return "";
		char* S = (char*)NewStr();
		if( V.Type==V_Int ) Format( S, 256, "%d", (int)V.Int );
		else Format( S, 256, "[object]" );
		return S;
	}
	static FValue Int( int32_t I ) { FValue V; memset( &V, 0, sizeof(V) ); V.Type = V_Int; V.Int = I; return V; }

	bool Eval( FFrame& F, FExpr* E, FValue& Out )
	{
		memset( &Out, 0, sizeof(Out) );
		switch( E->Kind )
		{
		case X_Number: Out = Int( E->Number ); return true;
		case X_String: Out.Type = V_Str; Out.Str = E->Text; return true;
		case X_Name:
		{
			int32_t C;
			if( FVar* V = FindVar( F, E->Text ) ) { Out = V->Value; return true; }
			if( IsConstant( E->Text, &C ) ) { Out = Int( C ); return true; }
			if( FVar* O = FindObject( E->Text ) ) { Out = O->Value; return true; }
			if( StrIEq( E->Text, "Empty" ) ) return true;
			if( StrIEq( E->Text, "Nothing" ) ) return true;
			if( StrIEq( E->Text, "GetMasterVolume" ) ) { Out = Int( Host->GetVolume( Host->User ) ); return true; }
			// A variable nobody assigned yet: Empty, as VBScript without Option Explicit.
			return true;
		}
		case X_Call:
		{
			if( StrIEq( E->Text, "Rand" ) )
			{
				if( E->NumArgs!=1 ) return Fail( E->Line, "Rand takes one argument" );
				FValue A; int32_t Max;
				if( !Eval( F, E->Args[0], A ) || !ToInt( A, Max, E->Line ) ) return false;
				if( Max<1 ) return Fail( E->Line, "Rand of a number under 1" );
				Out = Int( Host->Rand( Host->User, Max ) );
				return true;
			}
			if( StrIEq( E->Text, "GetMasterVolume" ) && E->NumArgs==0 ) { Out = Int( Host->GetVolume( Host->User ) ); return true; }
			return Fail( E->Line, "function %s is not AudioVBScript (or not supported)", E->Text );
		}
		case X_Member:
		{
			FValue Obj;
			FExpr Name; memset( &Name, 0, sizeof(Name) ); Name.Kind = X_Name; Name.Text = E->Text; Name.Line = E->Line;
			if( !Eval( F, &Name, Obj ) ) return false;
			if( Obj.Type!=V_Obj ) return Fail( E->Line, "%s is not a segment", E->Text );
			if( StrIEq( E->Member, "IsPlaying" ) && E->NumArgs==0 ) { Out = Int( Host->IsPlaying( Host->User, Obj.Obj ) ? -1 : 0 ); return true; }
			return Fail( E->Line, "method %s of a segment is not supported in an expression", E->Member );
		}
		case X_Unary:
		{
			FValue A; int32_t I;
			if( !Eval( F, E->A, A ) || !ToInt( A, I, E->Line ) ) return false;
			Out = Int( E->Op==OP_Neg ? -I : ~I );
			return true;
		}
		case X_Binary:
		{
			FValue A, B;
			if( !Eval( F, E->A, A ) || !Eval( F, E->B, B ) ) return false;
			if( E->Op==OP_Concat || (E->Op==OP_Add && A.Type==V_Str && B.Type==V_Str) )
			{
				char* S = (char*)NewStr();
				Format( S, 256, "%s", ToStr( A ) );
				size_t L = strlen( S );
				Format( S+L, (int)(256-L), "%s", ToStr( B ) );
				Out.Type = V_Str; Out.Str = S;
				return true;
			}
			if( (E->Op==OP_Eq || E->Op==OP_Ne) && A.Type==V_Str && B.Type==V_Str )
			{
				bool bEq = !strcmp( A.Str, B.Str );
				Out = Int( (E->Op==OP_Eq)==bEq ? -1 : 0 );
				return true;
			}
			if( (E->Op==OP_Eq || E->Op==OP_Ne) && A.Type==V_Obj && B.Type==V_Obj )
			{
				Out = Int( (E->Op==OP_Eq)==(A.Obj==B.Obj) ? -1 : 0 );
				return true;
			}
			int32_t a, b;
			if( !ToInt( A, a, E->Line ) || !ToInt( B, b, E->Line ) ) return false;
			int64_t R = 0;
			switch( E->Op )
			{
			case OP_Add: R = (int64_t)a + b; break;
			case OP_Sub: R = (int64_t)a - b; break;
			case OP_Mul: R = (int64_t)a * b; break;
			case OP_Div:
			case OP_IntDiv: if( !b ) return Fail( E->Line, "division by zero" ); R = a / b; break;
			case OP_Mod: if( !b ) return Fail( E->Line, "division by zero" ); R = a % b; break;
			case OP_Eq: R = a==b ? -1 : 0; break;
			case OP_Ne: R = a!=b ? -1 : 0; break;
			case OP_Lt: R = a<b ? -1 : 0; break;
			case OP_Gt: R = a>b ? -1 : 0; break;
			case OP_Le: R = a<=b ? -1 : 0; break;
			case OP_Ge: R = a>=b ? -1 : 0; break;
			case OP_And: R = a & b; break;
			case OP_Or: R = a | b; break;
			case OP_Xor: R = a ^ b; break;
			default: return Fail( E->Line, "an operator not supported" );
			}
			if( R>0x7fffffffLL || R<-0x7fffffffLL-1 ) return Fail( E->Line, "overflow" );
			Out = Int( (int32_t)R );
			return true;
		}
		}
		return Fail( E->Line, "an expression not supported" );
	}

	bool Truth( FFrame& F, FExpr* E, bool& Out )
	{
		FValue V; int32_t I;
		if( !Eval( F, E, V ) || !ToInt( V, I, E->Line ) ) return false;
		Out = I!=0;
		return true;
	}

	bool RunBlock( FFrame& F, FStmt* S )
	{
		for( ; S && !bExit; S=S->Next )
			if( !RunStmt( F, S ) )
				return false;
		return true;
	}

	bool RunStmt( FFrame& F, FStmt* S )
	{
		switch( S->Kind )
		{
		case S_Dim:
			for( int i=0; i<S->NumDims; i++ )
			{
				bool bHave = false;
				for( int l=0; l<F.Locals.Num; l++ ) if( StrIEq( F.Locals[l].Name, S->DimNames[i] ) ) bHave = true;
				if( !bHave ) F.Locals.Add().Name = S->DimNames[i];
			}
			return true;
		case S_Assign:
		{
			FValue V;
			if( !Eval( F, S->Value, V ) ) return false;
			if( V.Type==V_Str ) V.Str = P->Arena->Str( V.Str );		// (kept: the run-time buffers are reused)
			FVar* Var = FindVar( F, S->Name );
			if( !Var )
			{
				int32_t C;
				if( IsConstant( S->Name, &C ) || FindObject( S->Name ) || FindRoutine( S->Name ) || IsBuiltin( S->Name ) )
					return Fail( S->Line, "cannot assign to %s", S->Name );
				// An implicit local, as VBScript without Option Explicit.
				Var = &F.Locals.Add();
				Var->Name = S->Name;
			}
			Var->Value = V;
			return true;
		}
		case S_Call:
		{
			if( FRoutine* R = FindRoutine( S->Name ) )
			{
				if( S->NumArgs ) return Fail( S->Line, "routine %s takes no arguments", S->Name );
				return Call( R );
			}
			if( StrIEq( S->Name, "SetMasterVolume" ) )
			{
				if( S->NumArgs<1 || S->NumArgs>2 ) return Fail( S->Line, "SetMasterVolume takes a volume and maybe a duration" );
				FValue A, B; int32_t Vol, Dur = 0;
				if( !Eval( F, S->Args[0], A ) || !ToInt( A, Vol, S->Line ) ) return false;
				if( S->NumArgs==2 && (!Eval( F, S->Args[1], B ) || !ToInt( B, Dur, S->Line )) ) return false;
				Host->SetVolume( Host->User, Vol, Dur );
				return true;
			}
			if( StrIEq( S->Name, "Trace" ) )
			{
				if( S->NumArgs!=1 ) return Fail( S->Line, "Trace takes one argument" );
				FValue A;
				if( !Eval( F, S->Args[0], A ) ) return false;
				Host->Trace( Host->User, ToStr( A ) );
				return true;
			}
			if( StrIEq( S->Name, "Rand" ) || StrIEq( S->Name, "GetMasterVolume" ) )
				return true;		// (a function called as a statement: its value is dropped)
			if( FindObject( S->Name ) || FindVar( F, S->Name ) )
				return Fail( S->Line, "%s is not a routine", S->Name );
			return Fail( S->Line, "routine %s does not exist", S->Name );
		}
		case S_Method:
		{
			FVar* O = FindObject( S->Name );
			if( !O )
			{
				FVar* V = FindVar( F, S->Name );
				if( !V || V->Value.Type!=V_Obj )
					return Fail( S->Line, "%s is not a segment of the script's container", S->Name );
				O = V;
			}
			bool bPlay = StrIEq( S->Member, "Play" ), bStop = StrIEq( S->Member, "Stop" );
			if( !bPlay && !bStop )
				return Fail( S->Line, "segment method %s is not supported", S->Member );
			int32_t Flags = 0;
			if( S->NumArgs>=1 )
			{
				FValue A;
				if( !Eval( F, S->Args[0], A ) || !ToInt( A, Flags, S->Line ) ) return false;
			}
			for( int i=1; i<S->NumArgs; i++ )
			{
				FValue A;
				if( !Eval( F, S->Args[i], A ) ) return false;
				if( A.Type!=V_Empty )
					return Fail( S->Line, "%s.%s with an audio path or a transition is not supported", S->Name, S->Member );
			}
			char Msg[160];
			if( !(bPlay ? Host->PlaySegment : Host->StopSegment)( Host->User, O->Value.Obj, Flags, Msg, sizeof(Msg) ) )
				return Fail( S->Line, "%s", Msg );
			return true;
		}
		case S_If:
		{
			for( int i=0; i<S->NumConds; i++ )
			{
				bool b;
				if( !Truth( F, S->Conds[i], b ) ) return false;
				if( b ) return RunBlock( F, S->Blocks[i].First );
			}
			if( S->bElse ) return RunBlock( F, S->Blocks[S->NumConds].First );
			return true;
		}
		case S_Select:
		{
			FValue V;
			if( !Eval( F, S->Value, V ) ) return false;
			for( int c=0; c<S->NumCases; c++ )
			{
				FCase& Case = S->Cases[c];
				if( !Case.Values ) return RunBlock( F, Case.Body.First );
				for( int k=0; k<Case.NumValues; k++ )
				{
					FValue W;
					if( !Eval( F, Case.Values[k], W ) ) return false;
					bool bMatch;
					if( V.Type==V_Str && W.Type==V_Str ) bMatch = !strcmp( V.Str, W.Str );
					else if( V.Type==V_Obj || W.Type==V_Obj ) bMatch = V.Type==W.Type && V.Obj==W.Obj;
					else
					{
						int32_t a, b;
						if( !ToInt( V, a, S->Line ) || !ToInt( W, b, S->Line ) ) return false;
						bMatch = a==b;
					}
					if( bMatch ) return RunBlock( F, Case.Body.First );
				}
			}
			return true;
		}
		case S_Exit:
			bExit = true;
			return true;
		}
		return Fail( S->Line, "a statement not supported" );
	}

	bool Call( FRoutine* R )
	{
		if( ++Depth > 64 )
			return Fail( R->Line, "routines call each other too deep (%s)", R->Name );
		FFrame F; F.Locals.Init();
		bool bOk = RunBlock( F, R->Body.First );
		bExit = false;
		F.Locals.Free();
		Depth--;
		return bOk;
	}
};

bool RunRoutine( FProgram* P, FScriptHost* Host, const char* Routine, char* Error, int ErrorSize )
{
	FRunner R; memset( &R, 0, sizeof(R) );
	R.P = P; R.Host = Host; R.Error = Error; R.ErrorSize = ErrorSize;
	FRoutine* Rt = R.FindRoutine( Routine );
	if( !Rt )
	{
		Format( Error, ErrorSize, "routine %s does not exist", Routine );
		return false;
	}
	return R.Call( Rt );
}

}
