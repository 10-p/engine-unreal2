//=============================================================================
// StandardFeastNodes.h
//=============================================================================

#include <math.h>

#define EPSILON 0.001f

/*----------------------------------------------------------------------------
	Tokens.
----------------------------------------------------------------------------*/

// A node's id is the argument of its specialization, which Visual C++ lets the body name as T, the primary
// template's parameter. To clang and GCC T is unknown there: it is the number of the line two above, where
// "template<> struct FeastNode<UNIQUE_ID>" stands (UNIQUE_ID is __LINE__).
#if __clang__ || !defined(_MSC_VER)
#define T (__LINE__-2)
#endif

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_Token);
	DEF_PRIORITY	(0);
	DEF_NAME		("Dot");
	DEF_REGEX		(".");
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_Token);
	DEF_PRIORITY	(1);
	DEF_NAME		("Whitespace");
	DEF_REGEX		("[ \\t\\n]*");
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_Token);
	DEF_PRIORITY	(1);
	DEF_NAME		("EolComment");
	DEF_REGEX		("//.*");
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_Token);
	DEF_PRIORITY	(1);
	DEF_NAME		("BlockComment");
	DEF_REGEX		("\\/\\*");
};


/*----------------------------------------------------------------------------
	Terminals (and more Tokens).
----------------------------------------------------------------------------*/

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_Token | NT_Terminal);
	DEF_PRIORITY	(1);
	DEF_NAME		("TermDecInteger");
	DEF_RULE		("integer");
	DEF_PRODUCTION	("DECINTEGER");
	DEF_REGEX		("[0-9]+");

	EVALUATE_T_START
		Term = Term.Left( inNode->NodeGetToken()->mLexemeLen );
		Result = appAtoi( *Term );
		return true;
	EVALUATE_T_END
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_Token | NT_Terminal);
	DEF_PRIORITY	(1);
	DEF_NAME		("TermHexInteger");
	DEF_RULE		("integer");
	DEF_PRODUCTION	("HEXINTEGER");
	DEF_REGEX		("0[xX][0-9a-fA-F]+");

	EVALUATE_T_START
		Term = Term.Left( inNode->NodeGetToken()->mLexemeLen );
		Result = appAtoi( *Term );
		return true;
	EVALUATE_T_END
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_Token | NT_Terminal);
	DEF_PRIORITY	(1);
	DEF_NAME		("TermBinInteger");
	DEF_RULE		("integer");
	DEF_PRODUCTION	("BININTEGER");
	DEF_REGEX		("0[bB][0-1]+");

	EVALUATE_T_START
		Term = Term.Left( inNode->NodeGetToken()->mLexemeLen );
		Result = appAtoi( *Term );
		return true;
	EVALUATE_T_END
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_Token | NT_Terminal);
	DEF_PRIORITY	(1);
	DEF_NAME		("TermOctInteger");
	DEF_RULE		("integer");
	DEF_PRODUCTION	("OCTINTEGER");
	DEF_REGEX		("0[qQ][0-7]+");

	EVALUATE_T_START
		Term = Term.Left( inNode->NodeGetToken()->mLexemeLen );
		Result = appAtoi( *Term );
		return true;
	EVALUATE_T_END
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_Token | NT_Terminal);
	DEF_PRIORITY	(1);
	DEF_NAME		("TermIdentifier");
	DEF_RULE		("primary_expr");
	DEF_PRODUCTION	("IDENTIFIER");
	DEF_REGEX		("[a-zA-Z_]([a-zA-Z0-9_])*");

	EVALUATE_T_START
		Term = Term.Left( inNode->NodeGetToken()->mLexemeLen );
		Result = Term;
		return true;
	EVALUATE_T_END
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_Token | NT_Terminal);
	DEF_PRIORITY	(1);
	DEF_NAME		("TermCharacter");
	DEF_RULE		("primary_expr");
	DEF_PRODUCTION	("CHARACTER");
	DEF_REGEX		("'(\\\\.|[^\\\\'])+'");

	EVALUATE_T_START
		Term = Term.Mid( 1, inNode->NodeGetToken()->mLexemeLen - 2 );
		FName Name = FName( *Term, FNAME_Find );
		NOTE(debugf(TEXT("Searching for name: '%s'  %s"), *Term, (Name!=NAME_None) ? TEXT("Found") : TEXT("Not Found") ));
		Result = Name;
		return (Name != NAME_None) ? true : false;
	EVALUATE_T_END
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_Token | NT_Terminal);
	DEF_PRIORITY	(1);
	DEF_NAME		("TermString");
	DEF_RULE		("primary_expr");
	DEF_PRODUCTION	("STRING");
	DEF_REGEX		("\\\"(\\\\.|[^\\\\\"])*\\\"");

	EVALUATE_T_START
		Term = Term.Mid( 1, inNode->NodeGetToken()->mLexemeLen - 2 );
		Result = Term;
		return true;
	EVALUATE_T_END
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_Token | NT_Terminal);
	DEF_PRIORITY	(1);
	DEF_NAME		("TermFloat");
	DEF_RULE		("primary_expr");
	DEF_PRODUCTION	("FLOAT");
	DEF_REGEX		("([0-9]+[Ee][\\+\\-]?[0-9]+)|([0-9]*\\.[0-9]+([Ee][\\+\\-]?[0-9]+)?)|([0-9]+\\.[0-9]*([Ee][\\+\\-]?[0-9]+)?)");

	EVALUATE_T_START
		Term = Term.Left( inNode->NodeGetToken()->mLexemeLen );
		Result = appAtof( *Term );
		return true;
	EVALUATE_T_END
};


/*----------------------------------------------------------------------------
	Structural nodes.
----------------------------------------------------------------------------*/

STRUCTURE_NODE("start",			"expr"				)
STRUCTURE_NODE("primary_expr",	"integer"			)
STRUCTURE_NODE("primary_expr",	"'(' expr:1 ')'"	)
STRUCTURE_NODE("postfix_expr",	"primary_expr"		)
STRUCTURE_NODE("unary_expr",	"postfix_expr"		)
STRUCTURE_NODE("mul_expr",		"unary_expr"		)
STRUCTURE_NODE("add_expr",		"mul_expr"			)
STRUCTURE_NODE("rel_expr",		"add_expr"			)
STRUCTURE_NODE("equal_expr",	"rel_expr"			)
STRUCTURE_NODE("land_expr",		"equal_expr"		)
STRUCTURE_NODE("lor_expr",		"land_expr"			)
STRUCTURE_NODE("expr",			"lor_expr"			)


/*----------------------------------------------------------------------------
	Non-terminals.
----------------------------------------------------------------------------*/

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_NonTerminal);
	DEF_NAME		("Neg");
	DEF_RULE		("unary_expr");
	DEF_PRODUCTION	("'-' mul_expr:1");

	EVALUATE_NT_START(1)
		bool b;		if( Operands[0].AsBool(b)  ){ Result = !b; return true; }
		INT i;		if( Operands[0].AsInt(i)   ){ Result = -i; return true; }
		FLOAT f;	if( Operands[0].AsFloat(f) ){ Result = -f; return true; }
	EVALUATE_NT_END
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_NonTerminal);
	DEF_NAME		("Add");
	DEF_RULE		("add_expr");
	DEF_PRODUCTION	("add_expr:1 '+' mul_expr:2");

	EVALUATE_NT_START(2)
		FLOAT f0,f1; if( Operands[0].AsFloat(f0) && Operands[1].AsFloat(f1) ){ Result = (f0 + f1); return true; }
	EVALUATE_NT_END
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_NonTerminal);
	DEF_NAME		("Sub");
	DEF_RULE		("add_expr");
	DEF_PRODUCTION	("add_expr:1 '-' mul_expr:2");

	EVALUATE_NT_START(2)
		FLOAT f0,f1; if( Operands[0].AsFloat(f0) && Operands[1].AsFloat(f1) ){ Result = (f0 - f1); return true; }
	EVALUATE_NT_END
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_NonTerminal);
	DEF_NAME		("Mul");
	DEF_RULE		("mul_expr");
	DEF_PRODUCTION	("mul_expr:1 '*' unary_expr:2");

	EVALUATE_NT_START(2)
		FLOAT f0,f1; if( Operands[0].AsFloat(f0) && Operands[1].AsFloat(f1) ){ Result = (f0 * f1); return true; }
	EVALUATE_NT_END
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_NonTerminal);
	DEF_NAME		("Div");
	DEF_RULE		("mul_expr");
	DEF_PRODUCTION	("mul_expr:1 '/' unary_expr:2");

	EVALUATE_NT_START(2)
		INT i0,i1;		if( Operands[0].AsInt(i0)   && Operands[1].AsInt(i1)   && i1 != 0             ){ Result = i0 / i1; return true; }
		FLOAT f0,f1;	if( Operands[0].AsFloat(f0) && Operands[1].AsFloat(f1) && fabsf(f1) > EPSILON ){ Result = f0 / f1; return true; }
	EVALUATE_NT_END
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_NonTerminal);
	DEF_NAME		("Mod");
	DEF_RULE		("mul_expr");
	DEF_PRODUCTION	("mul_expr:1 '%' unary_expr:2");

	EVALUATE_NT_START(2)
		INT i0,i1;		if( Operands[0].AsInt(i0)   && Operands[1].AsInt(i1)   && i1 != 0             ){ Result = (i0 % i1);		return true; }
		FLOAT f0,f1;	if( Operands[0].AsFloat(f0) && Operands[1].AsFloat(f1) && fabsf(f1) > EPSILON ){ Result = fmodf(f0, f1);	return true; }
	EVALUATE_NT_END
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_NonTerminal);
	DEF_NAME		("CmpLT");
	DEF_RULE		("rel_expr");
	DEF_PRODUCTION	("rel_expr:1 '<' add_expr:2");

	EVALUATE_NT_START(2)
		// Fix ARL: Is there a reason we're not comparing INTs as well?
		// INT's are promoted to floats by DataType::AsFloat
		FLOAT f0,f1;	if( Operands[0].AsFloat(f0)  && Operands[1].AsFloat(f1)  ){ Result = (f0 < f1);					return true; }
		FString s0,s1;	if( Operands[0].AsString(s0) && Operands[1].AsString(s1) ){ Result = appStrcmp( *s0, *s1 )<0;	return true; }
	EVALUATE_NT_END
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_NonTerminal);
	DEF_NAME		("CmpGT");
	DEF_RULE		("rel_expr");
	DEF_PRODUCTION	("rel_expr:1 '>' add_expr:2");

	EVALUATE_NT_START(2)
		FLOAT f0,f1;	if( Operands[0].AsFloat(f0)  && Operands[1].AsFloat(f1)  ){ Result = (f0 > f1);					return true; }
		FString s0,s1;	if( Operands[0].AsString(s0) && Operands[1].AsString(s1) ){ Result = appStrcmp( *s0, *s1 )>0;	return true; }
	EVALUATE_NT_END
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_NonTerminal);
	DEF_NAME		("CmpLE");
	DEF_RULE		("rel_expr");
	DEF_PRODUCTION	("rel_expr:1 \"<=\" add_expr:2");

	EVALUATE_NT_START(2)
		FLOAT f0,f1;	if( Operands[0].AsFloat(f0)  && Operands[1].AsFloat(f1)  ){ Result = (f0 <= f1);				return true; }
		FString s0,s1;	if( Operands[0].AsString(s0) && Operands[1].AsString(s1) ){ Result = appStrcmp( *s0, *s1 )<=0;	return true; }
	EVALUATE_NT_END
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_NonTerminal);
	DEF_NAME		("CmpGE");
	DEF_RULE		("rel_expr");
	DEF_PRODUCTION	("rel_expr:1 \">=\" add_expr:2");

	EVALUATE_NT_START(2)
		FLOAT f0,f1;	if( Operands[0].AsFloat(f0)  && Operands[1].AsFloat(f1)  ){ Result = (f0 >= f1);				return true; }
		FString s0,s1;	if( Operands[0].AsString(s0) && Operands[1].AsString(s1) ){ Result = appStrcmp( *s0, *s1 )>=0;	return true; }
	EVALUATE_NT_END
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_NonTerminal);
	DEF_NAME		("CmpEQ");
	DEF_RULE		("equal_expr");
	DEF_PRODUCTION	("equal_expr:1 \"==\" rel_expr:2");

	EVALUATE_NT_START(2)
		bool b0,b1;		if( Operands[0].AsBool(b0)   && Operands[1].AsBool(b1)   ){ Result = (b0 == b1);				return true; }
		INT i0,i1;		if( Operands[0].AsInt(i0)	 && Operands[1].AsInt(i1)	 ){ Result = (i0 == i1);				return true; }
		FLOAT f0,f1;	if( Operands[0].AsFloat(f0)  && Operands[1].AsFloat(f1)  ){ Result = fabsf(f0-f1) < EPSILON;	return true; }
		FString s0,s1;	if( Operands[0].AsString(s0) && Operands[1].AsString(s1) ){ Result = appStrcmp( *s0, *s1 )==0;	return true; }
	EVALUATE_NT_END
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_NonTerminal);
	DEF_NAME		("CmpNE");
	DEF_RULE		("equal_expr");
	DEF_PRODUCTION	("equal_expr:1 \"!=\" rel_expr:2");

	EVALUATE_NT_START(2)
		bool b0,b1;		if( Operands[0].AsBool(b0)   && Operands[1].AsBool(b1)   ){ Result = (b0 != b1);				return true; }
		INT i0,i1;		if( Operands[0].AsInt(i0)	 && Operands[1].AsInt(i1)	 ){ Result = (i0 != i1);				return true; }
		FLOAT f0,f1;	if( Operands[0].AsFloat(f0)  && Operands[1].AsFloat(f1)  ){ Result = fabsf(f0-f1) >= EPSILON;	return true; }
		FString s0,s1;	if( Operands[0].AsString(s0) && Operands[1].AsString(s1) ){ Result = appStrcmp( *s0, *s1 )!=0;	return true; }
	EVALUATE_NT_END
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_NonTerminal);
	DEF_NAME		("LAnd");
	DEF_RULE		("land_expr");
	DEF_PRODUCTION	("land_expr:1 \"&&\" equal_expr:2");

	EVALUATE_NT_START(2)
		bool b0,b1; if( Operands[0].AsBool(b0) && Operands[1].AsBool(b1) ){ Result = (b0 && b1); return true; }
	EVALUATE_NT_END
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_NonTerminal);
	DEF_NAME		("LOr");
	DEF_RULE		("lor_expr");
	DEF_PRODUCTION	("lor_expr:1 \"||\" land_expr:2");

	EVALUATE_NT_START(2)
		bool b0,b1; if( Operands[0].AsBool(b0) && Operands[1].AsBool(b1) ){ Result = (b0 || b1); return true; }
	EVALUATE_NT_END
};

template<> struct FeastNode<UNIQUE_ID>
{
	DEF_ID			(T);
	DEF_TYPE		(NT_NonTerminal);
	DEF_NAME		("LNot");
	DEF_RULE		("unary_expr");
	DEF_PRODUCTION	("'!' mul_expr:1");

	EVALUATE_NT_START(1)
		bool b; if( Operands[0].AsBool(b) ){ Result = !b; return true; }
	EVALUATE_NT_END
};

#if __clang__ || !defined(_MSC_VER)
#undef T
#endif
