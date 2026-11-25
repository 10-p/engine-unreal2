/*=============================================================================
	LexMain.cpp: FEAST's lexer: tokens from regular expressions.
	Written from LexMain.obj of feast_mtdll.lib (see FeastPrivate.h).

	Every registered token's expression becomes a piece of one NFA (Thompson's
	construction; alternatives hang on the root node through Next2). Until
	LexFinalize the lexer walks the NFA itself; LexFinalize makes the DFA of
	it (at most 1024 states over 256 characters) and minimises it.
=============================================================================*/

#include "FeastPrivate.h"

namespace FEAST {

/*-----------------------------------------------------------------------------
	CLexBitSet.
-----------------------------------------------------------------------------*/

unsigned long CLexBitSet::defaultSize = 0;

// LexMain.obj: ??0CLexBitSet@FEAST@@QAE@XZ
CLexBitSet::CLexBitSet()
{
	if( defaultSize )
		Init( (int)defaultSize );
	else
		Init( LEX_MAX_NFA_NODES );
}

// LexMain.obj: ??1CLexBitSet@FEAST@@QAE@XZ
CLexBitSet::~CLexBitSet()
{
	if( mBits )
		LIB_ClientFree( mBits );
}

// LexMain.obj: ?Init@CLexBitSet@FEAST@@QAEXH@Z
void CLexBitSet::Init( int inNumBits )
{
	mNumBits = inNumBits;
	mNumBytes = (inNumBits + 7) >> 3;
	mBits = (unsigned char*)LIB_ClientMalloc( mNumBytes );
	memset( mBits, 0, mNumBytes );
}

// LexMain.obj: ??4CLexBitSet@FEAST@@QAEAAV01@ABV01@@Z
CLexBitSet& CLexBitSet::operator=( const CLexBitSet& inSet )
{
	unsigned long Count = mNumBytes < inSet.mNumBytes ? mNumBytes : inSet.mNumBytes;
	memcpy( mBits, inSet.mBits, Count );
	return *this;
}

// LexMain.obj: ??_5CLexBitSet@FEAST@@QAEAAV01@ABV01@@Z
CLexBitSet& CLexBitSet::operator|=( const CLexBitSet& inSet )
{
	unsigned long Count = mNumBytes < inSet.mNumBytes ? mNumBytes : inSet.mNumBytes;
	for( unsigned long i=0; i<Count; i++ )
		mBits[i] |= inSet.mBits[i];
	return *this;
}

// LexMain.obj: ??YCLexBitSet@FEAST@@QAEAAV01@K@Z
CLexBitSet& CLexBitSet::operator+=( unsigned long inBit )
{
	mBits[inBit>>3] |= (unsigned char)(1 << (inBit & 7));
	return *this;
}

// LexMain.obj: ?Contains@CLexBitSet@FEAST@@QAEHK@Z
int CLexBitSet::Contains( unsigned long inBit )
{
	return (mBits[inBit>>3] & (1 << (inBit & 7))) != 0;
}

/*-----------------------------------------------------------------------------
	The NFA's nodes and expressions.
-----------------------------------------------------------------------------*/

// LexMain.obj: ??0CLexNfaNodeFactory@FEAST@@QAE@K@Z
CLexNfaNodeFactory::CLexNfaNodeFactory( unsigned long inMax )
{
	mCount = 0;
	mMax = inMax;
	mNodes = (CLexNfaNode*)LIB_ClientMalloc( mMax * sizeof(CLexNfaNode) );
}

// LexMain.obj: ??1CLexNfaNodeFactory@FEAST@@QAE@XZ
// (The stock one frees the array and leaves the nodes' character sets, 32 bytes each, allocated. Freed here.)
CLexNfaNodeFactory::~CLexNfaNodeFactory()
{
	if( mNodes )
	{
		for( unsigned long i=0; i<mCount && i<mMax; i++ )
			mNodes[i].mSet.~CLexBitSet();
		LIB_ClientFree( mNodes );
	}
}

// LexMain.obj: ?AllocNode@CLexNfaNodeFactory@FEAST@@QAEPAVCLexNfaNode@2@XZ
CLexNfaNode* CLexNfaNodeFactory::AllocNode()
{
	if( mCount >= mMax )
		LIB_Errorf( (char*)"CLexNfaNodeFactory: AllocNode limit exceeded (%d)", (int)mMax );
	return &mNodes[mCount++];
}

// LexMain.obj: ?NodeForId@CLexNfaNodeFactory@FEAST@@QAEPAVCLexNfaNode@2@K@Z
CLexNfaNode* CLexNfaNodeFactory::NodeForId( unsigned long inId )
{
	return &mNodes[inId];
}

// LexMain.obj: ?IdForNode@CLexNfaNodeFactory@FEAST@@QAEKPAVCLexNfaNode@2@@Z
unsigned long CLexNfaNodeFactory::IdForNode( CLexNfaNode* inNode )
{
	return (unsigned long)(inNode - mNodes);
}

// LexMain.obj: ??0CLexNfaExprFactory@FEAST@@QAE@K@Z
CLexNfaExprFactory::CLexNfaExprFactory( unsigned long inMax )
{
	mCount = 0;
	mMax = inMax;
	mExprs = (CLexNfaExpr*)LIB_ClientMalloc( mMax * sizeof(CLexNfaExpr) );
}

// LexMain.obj: ??1CLexNfaExprFactory@FEAST@@QAE@XZ
CLexNfaExprFactory::~CLexNfaExprFactory()
{
	if( mExprs )
		LIB_ClientFree( mExprs );
}

// LexMain.obj: ?AllocExpr@CLexNfaExprFactory@FEAST@@QAEPAVCLexNfaExpr@2@XZ
CLexNfaExpr* CLexNfaExprFactory::AllocExpr()
{
	if( mCount >= mMax )
		LIB_Errorf( (char*)"CLexNfaExprFactory: AllocExpr limit exceeded (%d)", (int)mMax );
	return &mExprs[mCount++];
}

// LexMain.obj: ?ExprForId@CLexNfaExprFactory@FEAST@@QAEPAVCLexNfaExpr@2@K@Z
CLexNfaExpr* CLexNfaExprFactory::ExprForId( unsigned long inId )
{
	return &mExprs[inId];
}

// LexMain.obj: ?IdForExpr@CLexNfaExprFactory@FEAST@@QAEKPAVCLexNfaExpr@2@@Z
unsigned long CLexNfaExprFactory::IdForExpr( CLexNfaExpr* inExpr )
{
	return (unsigned long)(inExpr - mExprs);
}

// LexMain.obj: ??0CLexNfaNode@FEAST@@QAE@XZ
CLexNfaNode::CLexNfaNode()
:	mSet( LEX_NUM_CHARS )
{
	mPriority = 0;
	mChar = 0;
	mTag = 0;
	mFlags = 0;
	mNext2 = 0;
	mNext1 = 0;
	mIntercept = 0;
}

// LexMain.obj: ??3CLexNfaNode@FEAST@@SAXPAXAAVCLexNfaNodeFactory@1@@Z
void CLexNfaNode::operator delete( void* inPtr, CLexNfaNodeFactory& inFactory )
{
	LIB_Errorf( (char*)"CLexNfaNode: illegal operator delete" );
}

// feastd_mtdll.lib, LexMain.obj: ??3CLexNfaExpr@FEAST@@SAXPAXAAVCLexNfaExprFactory@1@@Z (inline in the release library)
void CLexNfaExpr::operator delete( void* inPtr, CLexNfaExprFactory& inFactory )
{
	LIB_Errorf( (char*)"CLexNfaExpr: illegal operator delete" );
}

// LexMain.obj: ??1CLexDfaTable@FEAST@@QAE@XZ
CLexDfaTable::~CLexDfaTable()
{
	if( mTrans )
		LIB_ClientFree( mTrans );
	if( mPartition )
		LIB_ClientFree( mPartition );
	if( mAccept )
		LIB_ClientFree( mAccept );
}

/*-----------------------------------------------------------------------------
	CLexLexer: creation.
-----------------------------------------------------------------------------*/

// LexMain.obj: ?LexCreate@ILexLexer@FEAST@@SAPAV12@XZ
ILexLexer* ILexLexer::LexCreate()
{
	return new CLexLexer;
}

// feastd_mtdll.lib, LexMain.obj: ??0CLexLexer@FEAST@@QAE@XZ (inline in LexCreate in the release library)
CLexLexer::CLexLexer()
:	mNodeFactory( LEX_MAX_NFA_NODES )
,	mExprFactory( LEX_MAX_NFA_NODES )
,	mAlphabet( LEX_NUM_CHARS )
,	mMoveSet( LEX_MAX_NFA_NODES )
,	mNfaSet( LEX_MAX_NFA_NODES )
{
	mText = 0;
	mRoot = new(mNodeFactory) CLexNfaNode;
	mPriority = 0;
	mColumn = 0;
	mLine = 0;
	mTabSpacing = 8;
	mFinalized = false;
	mCaseSensitive = true;
	mAlphabet.Empty();
	mLastError[0] = 0;
}

// LexMain.obj: ??1CLexLexer@FEAST@@QAE@XZ
CLexLexer::~CLexLexer()
{
}

// LexMain.obj: ??3CLexLexer@FEAST@@SAXPAX@Z
void CLexLexer::operator delete( void* inPtr )
{
	LIB_ClientFree( inPtr );
}

// LexMain.obj: ?LexDestroy@CLexLexer@FEAST@@UAE_NXZ
bool CLexLexer::LexDestroy()
{
	delete this;
	return true;
}

// LexMain.obj: ?LexCaseSensitivity@CLexLexer@FEAST@@UAE_N_N@Z
bool CLexLexer::LexCaseSensitivity( bool inIsCaseSensitive )
{
	mCaseSensitive = inIsCaseSensitive;
	return true;
}

// LexMain.obj: ?LexTokenPriority@CLexLexer@FEAST@@UAEEE@Z
unsigned char CLexLexer::LexTokenPriority( unsigned char inPriority )
{
	unsigned char Previous = mPriority;
	mPriority = inPriority;
	return Previous;
}

// LexMain.obj: ?LexGetLastError@CLexLexer@FEAST@@UAEPADXZ
char* CLexLexer::LexGetLastError()
{
	return mLastError;
}

// LexMain.obj: ?LexGetStockRegex@CLexLexer@FEAST@@UAEPBDW4ELexStockRegex@2@@Z
const char* CLexLexer::LexGetStockRegex( ELexStockRegex inStockRegex )
{
	switch( inStockRegex )
	{
		case LEXREGEX_Whitespace:	return "[ \\t\\n]*";
		case LEXREGEX_EolComment:	return "//.*";
		case LEXREGEX_BlockComment:	return "\\/\\*";
		case LEXREGEX_Identifier:	return "[a-zA-Z_]([a-zA-Z0-9_])*";
		case LEXREGEX_DecInteger:	return "[0-9]+";
		case LEXREGEX_HexInteger:	return "0[xX][0-9a-fA-F]+";
		case LEXREGEX_OctInteger:	return "0[qQ][0-7]+";
		case LEXREGEX_BinInteger:	return "0[bB][0-1]+";
		case LEXREGEX_Float:		return "([0-9]+[Ee][\\+\\-]?[0-9]+)|([0-9]*\\.[0-9]+([Ee][\\+\\-]?[0-9]+)?)|([0-9]+\\.[0-9]*([Ee][\\+\\-]?[0-9]+)?)";
		case LEXREGEX_String:		return "\\\"(\\\\.|[^\\\\\"])*\\\"";
		case LEXREGEX_Character:	return "'(\\\\.|[^\\\\'])+'";
		default:					return 0;
	}
}

/*-----------------------------------------------------------------------------
	CLexLexer: registering tokens.
-----------------------------------------------------------------------------*/

// LexMain.obj: ?LexRegisterToken@CLexLexer@FEAST@@UAE_NKPBD@Z
bool CLexLexer::LexRegisterToken( unsigned long inTag, const char* inRegex )
{
	return RegisterToken( (char*)inRegex, inTag, mLastError );
}

// LexMain.obj: ?RegisterToken@CLexLexer@FEAST@@QAE_NPADK0@Z
bool CLexLexer::RegisterToken( char* inRegex, unsigned long inTag, char* outError )
{
	if( !inRegex )
	{
		if( outError )
			strcpy( outError, "Regex Syntax Error: NULL regex" );
		return false;
	}

	char* Regex = inRegex;
	CLexNfaExpr* Expr = 0;
	try
	{
		Expr = RegexExpr( Regex );
	}
	catch( char* Error )
	{
		if( outError )
			strcpy( outError, Error );
		return false;
	}

	if( !Expr )
	{
		if( outError )
			strcpy( outError, "Regex Syntax Error: Nothing to register" );
		return false;
	}
	if( *Regex )
	{
		if( outError )
			strcpy( outError, "Regex Syntax Error: Regex parse incomplete" );
		return false;
	}
	RegisterExpr( Expr, inTag );
	return true;
}

// feastd_mtdll.lib, LexMain.obj: ?RegisterExpr@CLexLexer@FEAST@@QAEXPAVCLexNfaExpr@2@K@Z (inline in RegisterToken in the release library)
// The expression's end accepts the token; its start becomes one more alternative of the root.
void CLexLexer::RegisterExpr( CLexNfaExpr* inExpr, unsigned long inTag )
{
	inExpr->mEnd->mFlags |= LEXNODE_Accept;
	inExpr->mEnd->mIntercept = 0;
	inExpr->mEnd->mPriority = mPriority;
	inExpr->mEnd->mTag = inTag;

	if( !mRoot->mNext1 )
	{
		mRoot->mChar = 0;
		mRoot->mFlags |= LEXNODE_Epsilon;
		mRoot->mNext1 = inExpr->mStart;
	}
	else
	{
		CLexNfaNode* Node = new(mNodeFactory) CLexNfaNode;
		Node->mChar = 0;
		Node->mFlags |= LEXNODE_Epsilon;
		Node->mNext1 = inExpr->mStart;
		Node->mNext2 = mRoot->mNext2;
		mRoot->mNext2 = Node;
	}
}

// LexMain.obj: ?LexTokenIntercept@CLexLexer@FEAST@@UAE_NKP6AXPAVILexLexer@2@PAUSLexToken@2@@Z@Z
bool CLexLexer::LexTokenIntercept( unsigned long inTag, void (*inIntercept)(ILexLexer*, SLexToken*) )
{
	SetIntercept( inTag, inIntercept );
	return true;
}

// feastd_mtdll.lib, LexMain.obj: ?SetIntercept@CLexLexer@FEAST@@... (inline in LexTokenIntercept in the release library)
void CLexLexer::SetIntercept( unsigned long inTag, void (*inIntercept)(ILexLexer*, SLexToken*) )
{
	if( !inTag )
		return;
	if( !mFinalized )
	{
		for( unsigned long i=0; i<mNodeFactory.mCount; i++ )
			if( mNodeFactory.NodeForId(i)->mTag==inTag )
				mNodeFactory.NodeForId(i)->mIntercept = inIntercept;
	}
	else
	{
		for( unsigned long i=0; i<(unsigned long)mDfa.mNumStates; i++ )
			if( mDfa.mAccept[i].mTag==inTag )
				mDfa.mAccept[i].mIntercept = inIntercept;
	}
}

/*-----------------------------------------------------------------------------
	CLexLexer: the regular expression parser.
-----------------------------------------------------------------------------*/

// feastd_mtdll.lib, LexMain.obj: ?RegexExpr@CLexLexer@FEAST@@QAEPAVCLexNfaExpr@2@AAPAD@Z (inline in the release library)
CLexNfaExpr* CLexLexer::RegexExpr( char*& ioRegex )
{
	CLexNfaExpr* Expr = RegexTerm( ioRegex );
	if( Expr )
	{
		while( *ioRegex=='|' )
		{
			ioRegex++;
			CLexNfaExpr* Other = RegexTerm( ioRegex );
			if( !Other )
				throw (char*)"Regex Syntax Error: '|' without trailing term";
			ExprOr( Expr, Other );
		}
	}
	return Expr;
}

// LexMain.obj: ?RegexTerm@CLexLexer@FEAST@@QAEPAVCLexNfaExpr@2@AAPAD@Z
CLexNfaExpr* CLexLexer::RegexTerm( char*& ioRegex )
{
	CLexNfaExpr* Expr = RegexFactor( ioRegex );
	if( Expr )
	{
		CLexNfaExpr* Other;
		while( (Other = RegexFactor( ioRegex )) != 0 )
			ExprCat( Expr, Other );
	}
	return Expr;
}

// LexMain.obj: ?RegexFactor@CLexLexer@FEAST@@QAEPAVCLexNfaExpr@2@AAPAD@Z
CLexNfaExpr* CLexLexer::RegexFactor( char*& ioRegex )
{
	CLexNfaExpr* Expr = RegexFactorPrime( ioRegex );
	if( *ioRegex=='*' )
	{
		ioRegex++;
		if( !Expr )
			throw (char*)"Regex Syntax Error: Modifier '*' without expression";
		ExprZeroOrMore( Expr );
	}
	else if( *ioRegex=='+' )
	{
		ioRegex++;
		if( !Expr )
			throw (char*)"Regex Syntax Error: Modifier '+' without expression";
		ExprOneOrMore( Expr );
	}
	else if( *ioRegex=='?' )
	{
		ioRegex++;
		if( !Expr )
			throw (char*)"Regex Syntax Error: Modifier '?' without expression";
		ExprZeroOrOne( Expr );
	}
	return Expr;
}

// LexMain.obj: ?RegexFactorPrime@CLexLexer@FEAST@@QAEPAVCLexNfaExpr@2@AAPAD@Z
CLexNfaExpr* CLexLexer::RegexFactorPrime( char*& ioRegex )
{
	CLexNfaExpr* Expr = 0;
	if( *ioRegex=='(' )
	{
		ioRegex++;
		Expr = RegexExpr( ioRegex );
		if( *ioRegex!=')' )
			throw (char*)"Regex Syntax Error: Expecting ')'";
		ioRegex++;
	}
	else if( *ioRegex=='[' )
	{
		ioRegex++;
		Expr = RegexRange( ioRegex );
		if( *ioRegex!=']' )
			throw (char*)"Regex Syntax Error: Expecting ']'";
		ioRegex++;
	}
	else
	{
		bool Literal;
		unsigned char Letter = RegexLetter( ioRegex, Literal );
		if( Letter )
		{
			if( !Literal )
			{
				if( Letter=='.' )
				{
					// Any character but the end of a line. (1 to 0xfe here; 1 to 0xfd inside brackets, below.)
					CLexBitSet Set( LEX_NUM_CHARS );
					for( unsigned char c=1; c!=0xff; c++ )
						Set += c;
					Set -= '\n';
					return ExprCreate( Set );
				}
				if( strchr( "[]()*?+^|", Letter ) )
				{
					// An operator: it is not this function's to read.
					ioRegex--;
					return Expr;
				}
			}
			Expr = ExprCreate( Letter );
		}
	}
	return Expr;
}

// feastd_mtdll.lib, LexMain.obj: ?RegexRange@CLexLexer@FEAST@@QAEPAVCLexNfaExpr@2@AAPAD@Z (inline in the release library)
// What is between brackets: groups, all of them excluded when the first character is '^'.
CLexNfaExpr* CLexLexer::RegexRange( char*& ioRegex )
{
	bool Negate = false;
	CLexBitSet Set( LEX_NUM_CHARS );
	if( *ioRegex=='^' )
	{
		ioRegex++;
		Negate = true;
	}
	while( RegexGroup( ioRegex, Set ) )
		;
	if( Negate )
		Set.Invert();
	return ExprCreate( Set );
}

// LexMain.obj: ?RegexGroup@CLexLexer@FEAST@@QAE_NAAPADAAVCLexBitSet@3@@Z
// One character or one range "a-z" of a bracket expression. False at the closing bracket or the end.
bool CLexLexer::RegexGroup( char*& ioRegex, CLexBitSet& ioSet )
{
	bool Literal;
	unsigned char First = RegexLetter( ioRegex, Literal );
	if( !First )
		return false;
	if( !Literal )
	{
		if( First=='.' )
		{
			for( unsigned char c=1; c<0xfe; c++ )
				ioSet += c;
			ioSet -= '\n';
			return true;
		}
		if( strchr( "[]()*?+^|", First ) )
		{
			ioRegex--;
			if( First!=']' )
				throw (char*)"Regex Syntax Error: Illegal character in group";
			return false;
		}
	}
	if( *ioRegex=='-' )
	{
		ioRegex++;
		unsigned char Last = RegexLetter( ioRegex, Literal );
		if( !Last )
			throw (char*)"Regex Syntax Error: '-' found in group without valid ending character";
		// (The stock code tests the range's first character here, not its last.)
		if( !Literal && strchr( ".[]()*?+^|", First ) )
		{
			ioRegex--;
			throw (char*)"Regex Syntax Error: Non-literal symbol is not a valid group character";
		}
		for( int c=First; c<=(int)Last; c++ )
			ioSet += (unsigned long)c;
	}
	else
		ioSet += First;
	return true;
}

// feastd_mtdll.lib, LexMain.obj: ?RegexLetter@CLexLexer@FEAST@@QAEEAAPADAA_N@Z (inline in the release library)
// The next character of the expression; after a backslash it is a literal (\n and \t are the control characters).
unsigned char CLexLexer::RegexLetter( char*& ioRegex, bool& outLiteral )
{
	unsigned char Letter;
	outLiteral = false;
	if( *ioRegex=='\\' )
	{
		outLiteral = true;
		ioRegex++;
		Letter = (unsigned char)*ioRegex;
		ioRegex++;
		if( !Letter )
			throw (char*)"Regex Syntax Error: Literal '\\' without character";
		if( Letter=='n' )
			Letter = '\n';
		else if( Letter=='t' )
			Letter = '\t';
	}
	else
	{
		Letter = (unsigned char)*ioRegex;
		if( Letter )
			ioRegex++;
	}
	return Letter;
}

/*-----------------------------------------------------------------------------
	CLexLexer: pieces of the NFA.
-----------------------------------------------------------------------------*/

// LexMain.obj: ?ExprCreate@CLexLexer@FEAST@@QAEPAVCLexNfaExpr@2@E@Z
CLexNfaExpr* CLexLexer::ExprCreate( unsigned char inChar )
{
	if( !mCaseSensitive && inChar>='A' && inChar<='Z' )
		inChar += 'a' - 'A';
	mAlphabet += inChar;

	CLexNfaExpr* Expr = new(mExprFactory) CLexNfaExpr;
	CLexNfaNode* Start = new(mNodeFactory) CLexNfaNode;
	CLexNfaNode* End = new(mNodeFactory) CLexNfaNode;
	Start->mChar = inChar;
	Start->mNext1 = End;
	Expr->mStart = Start;
	Expr->mEnd = End;
	return Expr;
}

// LexMain.obj: ?ExprCreate@CLexLexer@FEAST@@QAEPAVCLexNfaExpr@2@AAVCLexBitSet@2@@Z
CLexNfaExpr* CLexLexer::ExprCreate( CLexBitSet& inSet )
{
	mAlphabet |= inSet;

	CLexNfaExpr* Expr = new(mExprFactory) CLexNfaExpr;
	CLexNfaNode* Start = new(mNodeFactory) CLexNfaNode;
	CLexNfaNode* End = new(mNodeFactory) CLexNfaNode;
	Start->mChar = 0;
	Start->mFlags |= LEXNODE_Set;
	Start->mSet = inSet;
	Start->mNext1 = End;
	Expr->mStart = Start;
	Expr->mEnd = End;
	return Expr;
}

// LexMain.obj: ?ExprCat@CLexLexer@FEAST@@QAEXPAVCLexNfaExpr@2@0@Z
void CLexLexer::ExprCat( CLexNfaExpr* ioExpr, CLexNfaExpr* inExpr )
{
	ioExpr->mEnd->mChar = 0;
	ioExpr->mEnd->mFlags |= LEXNODE_Epsilon;
	ioExpr->mEnd->mNext1 = inExpr->mStart;
	ioExpr->mEnd->mNext2 = 0;
	ioExpr->mEnd = inExpr->mEnd;
}

// LexMain.obj: ?ExprOr@CLexLexer@FEAST@@QAEXPAVCLexNfaExpr@2@0@Z
void CLexLexer::ExprOr( CLexNfaExpr* ioExpr, CLexNfaExpr* inExpr )
{
	CLexNfaNode* Start = new(mNodeFactory) CLexNfaNode;
	CLexNfaNode* End = new(mNodeFactory) CLexNfaNode;
	Start->mChar = 0;
	Start->mFlags |= LEXNODE_Epsilon;
	Start->mNext1 = ioExpr->mStart;
	Start->mNext2 = inExpr->mStart;
	ioExpr->mEnd->mChar = 0;
	ioExpr->mEnd->mFlags |= LEXNODE_Epsilon;
	inExpr->mEnd->mChar = 0;
	inExpr->mEnd->mFlags |= LEXNODE_Epsilon;
	ioExpr->mEnd->mNext1 = End;
	inExpr->mEnd->mNext1 = End;
	inExpr->mEnd->mNext2 = 0;
	ioExpr->mEnd->mNext2 = 0;
	ioExpr->mStart = Start;
	ioExpr->mEnd = End;
}

// LexMain.obj: ?ExprOneOrMore@CLexLexer@FEAST@@QAEXPAVCLexNfaExpr@2@@Z
void CLexLexer::ExprOneOrMore( CLexNfaExpr* ioExpr )
{
	CLexNfaNode* Start = new(mNodeFactory) CLexNfaNode;
	CLexNfaNode* End = new(mNodeFactory) CLexNfaNode;
	Start->mChar = 0;
	Start->mFlags |= LEXNODE_Epsilon;
	Start->mNext1 = ioExpr->mStart;
	ioExpr->mEnd->mChar = 0;
	ioExpr->mEnd->mFlags |= LEXNODE_Epsilon;
	ioExpr->mEnd->mNext1 = End;
	ioExpr->mEnd->mNext2 = ioExpr->mStart;
	ioExpr->mStart = Start;
	ioExpr->mEnd = End;
}

// LexMain.obj: ?ExprZeroOrMore@CLexLexer@FEAST@@QAEXPAVCLexNfaExpr@2@@Z
void CLexLexer::ExprZeroOrMore( CLexNfaExpr* ioExpr )
{
	CLexNfaNode* Start = new(mNodeFactory) CLexNfaNode;
	CLexNfaNode* End = new(mNodeFactory) CLexNfaNode;
	Start->mChar = 0;
	Start->mFlags |= LEXNODE_Epsilon;
	Start->mNext1 = ioExpr->mStart;
	Start->mNext2 = End;
	ioExpr->mEnd->mChar = 0;
	ioExpr->mEnd->mFlags |= LEXNODE_Epsilon;
	ioExpr->mEnd->mNext1 = End;
	ioExpr->mEnd->mNext2 = ioExpr->mStart;
	ioExpr->mStart = Start;
	ioExpr->mEnd = End;
}

// LexMain.obj: ?ExprZeroOrOne@CLexLexer@FEAST@@QAEXPAVCLexNfaExpr@2@@Z
void CLexLexer::ExprZeroOrOne( CLexNfaExpr* ioExpr )
{
	CLexNfaNode* Start = new(mNodeFactory) CLexNfaNode;
	CLexNfaNode* End = new(mNodeFactory) CLexNfaNode;
	Start->mChar = 0;
	Start->mFlags |= LEXNODE_Epsilon;
	Start->mNext1 = ioExpr->mStart;
	Start->mNext2 = End;
	ioExpr->mEnd->mChar = 0;
	ioExpr->mEnd->mFlags |= LEXNODE_Epsilon;
	ioExpr->mEnd->mNext1 = End;
	ioExpr->mEnd->mNext2 = 0;
	ioExpr->mStart = Start;
	ioExpr->mEnd = End;
}

/*-----------------------------------------------------------------------------
	CLexLexer: the DFA.
-----------------------------------------------------------------------------*/

// LexMain.obj: ?LexFinalize@CLexLexer@FEAST@@UAE_NXZ
bool CLexLexer::LexFinalize()
{
	FinalizeDFA();
	return true;
}

// feastd_mtdll.lib, LexMain.obj: ?FinalizeDFA@CLexLexer@FEAST@@QAEXXZ (inline in LexFinalize in the release library)
void CLexLexer::FinalizeDFA()
{
	if( !mFinalized )
	{
		ComputeDFA();
		MinimizeDFA();
		mFinalized = true;
	}
}

// feastd_mtdll.lib, LexMain.obj: ?ComputeEpsilonClosure@CLexLexer@FEAST@@QAEXAAVCLexBitSet@2@@Z (inline in the release library)
// Adds to a set of NFA nodes those that can be reached from it without a character.
void CLexLexer::ComputeEpsilonClosure( CLexBitSet& ioSet )
{
	static CLexNfaNode* nodeStack[LEX_MAX_NFA_NODES];
	unsigned long Count = 0;

	for( unsigned long i=0; i<(unsigned long)ioSet.mNumBits; i++ )
		if( ioSet.Contains(i) )
			nodeStack[Count++] = mNodeFactory.NodeForId(i);

	while( Count )
	{
		CLexNfaNode* Node = nodeStack[--Count];
		if( Node->mFlags & LEXNODE_Epsilon )
		{
			if( Node->mNext1 && !ioSet.Contains( mNodeFactory.IdForNode(Node->mNext1) ) )
			{
				ioSet += mNodeFactory.IdForNode(Node->mNext1);
				nodeStack[Count++] = Node->mNext1;
			}
			if( Node->mNext2 && !ioSet.Contains( mNodeFactory.IdForNode(Node->mNext2) ) )
			{
				ioSet += mNodeFactory.IdForNode(Node->mNext2);
				nodeStack[Count++] = Node->mNext2;
			}
		}
	}
}

// feastd_mtdll.lib, LexMain.obj: ?ComputeMove@CLexLexer@FEAST@@QAEXAAVCLexBitSet@2@E@Z (inline in the release library)
// Replaces a set of NFA nodes by the nodes a character leads to from it.
// (A node's character is compared whatever the node's kind, so the character 0 would follow epsilon nodes: the
// stock code is like that, and no text contains the character 0.)
void CLexLexer::ComputeMove( CLexBitSet& ioSet, unsigned char inChar )
{
	if( !mAlphabet.Contains(inChar) )
	{
		ioSet.Empty();
		return;
	}
	mMoveSet.Empty();
	for( unsigned long i=0; i<(unsigned long)ioSet.mNumBits; i++ )
	{
		if( ioSet.Contains(i) )
		{
			CLexNfaNode* Node = mNodeFactory.NodeForId(i);
			if( Node->mNext1
			&&	(Node->mChar==inChar || ((Node->mFlags & LEXNODE_Set) && Node->mSet.Contains(inChar))) )
				mMoveSet += mNodeFactory.IdForNode(Node->mNext1);
		}
	}
	ioSet = mMoveSet;
}

// LexMain.obj: ?ComputeDFA@CLexLexer@FEAST@@QAEXXZ
// The subset construction. A state accepts the token of the highest priority among its accepting nodes; of
// equal priorities the one registered last (GetTokenNFA takes the first).
void CLexLexer::ComputeDFA()
{
	bool Done = false;
	CLexBitSet::defaultSize = mNodeFactory.mCount;
	CLexBitSet Work;
	CLexBitSet* States = (CLexBitSet*)LIB_ClientMalloc( LEX_MAX_DFA_STATES * sizeof(CLexBitSet) );	// (on the stack in the stock code)
	for( int i=0; i<LEX_MAX_DFA_STATES; i++ )
		States[i].Init( (int)CLexBitSet::defaultSize );
	CLexBitSet::defaultSize = 0;
	char Marked[LEX_MAX_DFA_STATES];

	mDfa.mNumChars = LEX_NUM_CHARS;
	mDfa.mNumStates = 0;
	mDfa.mTrans = (unsigned short*)LIB_ClientMalloc( mDfa.mNumChars * LEX_MAX_DFA_STATES * sizeof(unsigned short) );
	mDfa.mAccept = (CLexDfaAcceptItem*)LIB_ClientMalloc( LEX_MAX_DFA_STATES * sizeof(CLexDfaAcceptItem) );
	for( int i=0; i<LEX_MAX_DFA_STATES; i++ )
		Marked[i] = 0;

	States[0].Empty();
	States[0] += mNodeFactory.IdForNode( mRoot );
	ComputeEpsilonClosure( States[0] );

	long Count = 0;
	CLexNfaNode* Accept = 0;
	for( unsigned long Id=0; (int)Id<States[Count].mNumBits; Id++ )
	{
		if( States[Count].Contains(Id)
		&&	(mNodeFactory.NodeForId(Id)->mFlags & LEXNODE_Accept)
		&&	(!Accept || Accept->mPriority<=mNodeFactory.NodeForId(Id)->mPriority) )
			Accept = mNodeFactory.NodeForId(Id);
	}
	mDfa.mAccept[Count].mFlags = 0;
	if( Accept )
	{
		mDfa.mAccept[Count].mPriority = Accept->mPriority;
		mDfa.mAccept[Count].mTag = Accept->mTag;
		mDfa.mAccept[Count].mFlags = LEXNODE_Accept;
		mDfa.mAccept[Count].mIntercept = Accept->mIntercept;
	}
	Count = 1;

	while( !Done )
	{
		Done = true;
		for( long State=0; State<Count; State++ )
		{
			if( Marked[State] )
				continue;
			Done = false;
			Marked[State] = 1;
			for( unsigned long Char=0; (long)Char<mDfa.mNumChars; Char++ )
			{
				unsigned short& Trans = mDfa.mTrans[State*mDfa.mNumChars + Char];
				if( !mAlphabet.Contains(Char) )
				{
					Trans = 0xffff;
					continue;
				}
				Work = States[State];
				ComputeMove( Work, (unsigned char)Char );
				ComputeEpsilonClosure( Work );
				if( Work.IsEmpty() )
				{
					Trans = 0xffff;
					continue;
				}
				long Target = 0;
				while( Target<Count && !(Work==States[Target]) )
					Target++;
				if( Target==Count )
				{
					States[Count] = Work;
					Accept = 0;
					for( unsigned long Id=0; (int)Id<States[Count].mNumBits; Id++ )
					{
						CLexNfaNode* Node = mNodeFactory.NodeForId(Id);
						if( (Node->mFlags & LEXNODE_Accept)
						&&	States[Count].Contains(Id)
						&&	(!Accept || Accept->mPriority<=Node->mPriority) )
							Accept = Node;
					}
					mDfa.mAccept[Count].mFlags = 0;
					if( Accept )
					{
						mDfa.mAccept[Count].mPriority = Accept->mPriority;
						mDfa.mAccept[Count].mTag = Accept->mTag;
						mDfa.mAccept[Count].mFlags = LEXNODE_Accept;
						mDfa.mAccept[Count].mIntercept = Accept->mIntercept;
					}
					Count++;
					if( Count>=LEX_MAX_DFA_STATES )
					{
						LIB_Errorf( (char*)"ComputeDFA: Too many DFA states" );
						Count = LEX_MAX_DFA_STATES-1;	// (if the client's error function returns: the stock code writes past its arrays)
					}
				}
				Trans = (unsigned short)Target;
			}
		}
	}
	mDfa.mNumStates = Count;

	for( int i=0; i<LEX_MAX_DFA_STATES; i++ )
		States[i].~CLexBitSet();
	LIB_ClientFree( States );
}

// LexMain.obj: ?Init@CLexDfaPartition@FEAST@@QAEXXZ
void CLexDfaPartition::Init()
{
	mId = 0;
	mCount = 0;
	mLast = 0;
	mDfa = 0;
	for( int i=0; i<LEX_MAX_DFA_STATES; i++ )
		mStates[i] = -1;
}

// LexMain.obj: ?Owns@CLexDfaPartition@FEAST@@QAE_NJPAJ@Z
bool CLexDfaPartition::Owns( long inState, long* outSlot )
{
	for( long i=0; i<=mLast; i++ )
	{
		if( mStates[i]==inState )
		{
			if( outSlot )
				*outSlot = i;
			return true;
		}
	}
	return false;
}

// LexMain.obj: ?Add@CLexDfaPartition@FEAST@@QAE_NJ@Z
bool CLexDfaPartition::Add( long inState )
{
	if( Owns( inState, 0 ) )
		return false;
	if( mDfa->mPartition[inState]==-1 )
	{
		for( long i=0; i<LEX_MAX_DFA_STATES; i++ )
		{
			if( mStates[i]==-1 )
			{
				mStates[i] = inState;
				if( mLast<i )
					mLast = i;
				mCount++;
				mDfa->mPartition[inState] = mId;
				return true;
			}
		}
		LIB_Errorf( (char*)"CLexDfaPartition::Add: Out of room for states" );
	}
	return false;
}

// LexMain.obj: ?Remove@CLexDfaPartition@FEAST@@QAE_NJ@Z
bool CLexDfaPartition::Remove( long inState )
{
	long Slot;
	if( Owns( inState, &Slot ) )
	{
		mStates[Slot] = -1;
		mCount--;
		mDfa->mPartition[inState] = -1;
		return true;
	}
	return false;
}

// LexMain.obj: ?Init@CLexDfaPartitionSet@FEAST@@QAEXXZ
void CLexDfaPartitionSet::Init()
{
	mCurrent = 0;
	mMarked = false;
	mDfa = 0;
	for( int i=0; i<LEX_MAX_DFA_STATES; i++ )
	{
		mParts[i].Init();
		mParts[i].mId = i;
	}
}

// LexMain.obj: ?MoveTo@CLexDfaPartitionSet@FEAST@@QAEXJJ@Z
void CLexDfaPartitionSet::MoveTo( long inState, long inPart )
{
	if( mDfa->mPartition[inState]!=-1 )
		mParts[ mDfa->mPartition[inState] ].Remove( inState );
	mParts[inPart].Add( inState );
}

// LexMain.obj: ?MinimizeDFA@CLexLexer@FEAST@@QAEXXZ
// States that accept the same token start in one partition each (the rest in partition 0); a partition is
// split while two of its states leave to different partitions on some character; each partition is then one
// state of the new table. (The partitions, four megabytes, are a static object in the stock library; here they
// are allocated for the call.)
void CLexLexer::MinimizeDFA()
{
	CLexDfaPartitionSet* partsPtr = (CLexDfaPartitionSet*)LIB_ClientMalloc( sizeof(CLexDfaPartitionSet) );
	CLexDfaPartitionSet& parts = *partsPtr;

	mDfa.mPartition = (long*)LIB_ClientMalloc( mDfa.mNumStates * sizeof(long) );
	for( long i=0; i<mDfa.mNumStates; i++ )
		mDfa.mPartition[i] = -1;

	parts.Init();
	parts.SetDFA( &mDfa );
	for( long i=0; i<mDfa.mNumStates; i++ )
		parts.MoveToCurrent( i );
	parts.Mark();

	// The accepting states, by what they accept.
	for( long State=0; State<mDfa.mNumStates; State++ )
	{
		if( mDfa.mAccept[State].mFlags & LEXNODE_Accept )
		{
			long Part;
			for( Part=1; Part<parts.Num(); Part++ )
			{
				long First = parts[Part].Next( 0, 0 );
				if( First!=-1 && State!=First && mDfa.mAccept[State]==mDfa.mAccept[First] )
				{
					parts.MoveTo( State, Part );
					break;
				}
			}
			if( Part>=parts.Num() )
			{
				parts.MoveToCurrent( State );
				parts.Mark();
			}
		}
	}

	// Split until nothing changes.
	bool Changed;
	do
	{
		Changed = false;
		for( long Part=0; Part<parts.Num(); Part++ )
		{
			long Slot = 0;
			long First = parts[Part].Next( 0, 0 );
			long State = First;
			while( State!=-1 )
			{
				for( long Char=0; Char<mDfa.mNumChars; Char++ )
				{
					unsigned long A = mDfa.mTrans[First*mDfa.mNumChars + Char];
					unsigned long B = mDfa.mTrans[State*mDfa.mNumChars + Char];
					if( (A!=0xffff || B!=0xffff)
					&&	((A==0xffff && B!=0xffff) || (A!=0xffff && B==0xffff) || mDfa.mPartition[A]!=mDfa.mPartition[B])
					&&	mDfa.mPartition[State]!=parts.PendingCurrent() )
					{
						Changed = true;
						parts.MoveToCurrent( State );
					}
				}
				State = parts[Part].Next( Slot, &Slot );
			}
			parts.Mark();
		}
	} while( Changed );

	// The new table. (A partition left empty gives a state nothing leads to; the stock code leaves its row unset.)
	unsigned short* Trans = (unsigned short*)LIB_ClientMalloc( parts.Num() * mDfa.mNumChars * sizeof(unsigned short) );
	CLexDfaAcceptItem* Accept = (CLexDfaAcceptItem*)LIB_ClientMalloc( parts.Num() * sizeof(CLexDfaAcceptItem) );
	for( long Part=0; Part<parts.Num(); Part++ )
	{
		long First = parts[Part].Next( 0, 0 );
		if( First!=-1 )
		{
			memcpy( &Trans[Part*mDfa.mNumChars], &mDfa.mTrans[First*mDfa.mNumChars], mDfa.mNumChars * sizeof(unsigned short) );
			for( long Char=0; Char<mDfa.mNumChars; Char++ )
				if( Trans[Part*mDfa.mNumChars + Char]!=0xffff )
					Trans[Part*mDfa.mNumChars + Char] = (unsigned short)mDfa.mPartition[ Trans[Part*mDfa.mNumChars + Char] ];
			Accept[Part] = mDfa.mAccept[First];
		}
		else
		{
			for( long Char=0; Char<mDfa.mNumChars; Char++ )
				Trans[Part*mDfa.mNumChars + Char] = 0xffff;
			Accept[Part].mTag = 0; Accept[Part].mFlags = 0; Accept[Part].mIntercept = 0; Accept[Part].mPriority = 0;
		}
	}
	mDfa.mStart = mDfa.mPartition[0];
	mDfa.mNumStates = parts.Num();
	LIB_ClientFree( mDfa.mTrans );
	mDfa.mTrans = Trans;
	LIB_ClientFree( mDfa.mAccept );
	mDfa.mAccept = Accept;
	LIB_ClientFree( mDfa.mPartition );
	mDfa.mPartition = 0;

	LIB_ClientFree( partsPtr );
}

/*-----------------------------------------------------------------------------
	CLexLexer: reading.
-----------------------------------------------------------------------------*/

// LexMain.obj: ?LexSetText@CLexLexer@FEAST@@UAE_NPBDKKK@Z
bool CLexLexer::LexSetText( const char* inText, unsigned long inLine, unsigned long inColumn, unsigned long inTabSpacing )
{
	mText = (char*)inText;
	mLine = inLine;
	mColumn = inColumn;
	mTabSpacing = inTabSpacing;
	if( !mTabSpacing )
		mTabSpacing = 8;
	return true;
}

// LexMain.obj: ?LexGetText@CLexLexer@FEAST@@UAEPADPAK0@Z
char* CLexLexer::LexGetText( unsigned long* outLine, unsigned long* outColumn )
{
	if( outLine )
		*outLine = mLine;
	if( outColumn )
		*outColumn = mColumn;
	return mText;
}

// LexMain.obj: ?LexGetChar@CLexLexer@FEAST@@UAED_N@Z
char CLexLexer::LexGetChar( bool inAdvance )
{
	if( !mText )
		return 0;
	if( !inAdvance )
		return *mText;
	mColumn++;
	if( *mText=='\n' )
	{
		mLine++;
		mColumn = 0;
	}
	return *mText++;
}

// LexMain.obj: ?LexGetToken@CLexLexer@FEAST@@UAEKPAUSLexToken@2@_N@Z
unsigned long CLexLexer::LexGetToken( SLexToken* outToken, bool inAdvance )
{
	return GetToken( inAdvance, outToken );
}

// LexMain.obj: ?GetToken@CLexLexer@FEAST@@QAEK_NPAUSLexToken@2@@Z
// The longest token at the text's position, by the DFA. Tokens of tag 0 are passed over. Carriage returns are
// passed over inside tokens. The line and column are counted for every character the DFA took, also those after
// the token's end when a longer match was tried and failed (the stock code does not take them back).
unsigned long CLexLexer::GetToken( bool inAdvance, SLexToken* outToken )
{
	char* SavedText = mText;
	unsigned long SavedLine = mLine;
	unsigned long SavedColumn = mColumn;

	if( !mFinalized )
		return GetTokenNFA( inAdvance, outToken );
	if( !mText )
		return 0;

	SLexToken Token;
	Token.mTag = 0;
	while( !Token.mTag )
	{
		unsigned long Length = 0;
		unsigned long Pos = 0;
		unsigned short State = (unsigned short)mDfa.mStart;
		CLexDfaAcceptItem* Accept = 0;
		Token.mTextLine = mLine;
		Token.mTextColumn = mColumn;

		while( mText[Pos] )
		{
			if( mText[Pos]=='\r' )
			{
				Pos++;
				continue;
			}
			// (The character indexes the table as a signed char, as in the stock code: one above 0x7f reads the
			// row of the state before, and nothing for state 0, where the stock code reads in front of the table.)
			long Index = (long)State * mDfa.mNumChars + (long)(signed char)mText[Pos];
			if( !mCaseSensitive && mText[Pos]>='A' && mText[Pos]<='Z' )
				Index += 'a' - 'A';
			State = Index>=0 ? mDfa.mTrans[Index] : (unsigned short)0xffff;
			if( State==0xffff )
				break;
			mColumn++;
			if( mText[Pos]=='\n' )
			{
				mLine++;
				mColumn = 0;
			}
			else if( mText[Pos]=='\t' )
				mColumn += mTabSpacing - 1;
			Pos++;
			if( mDfa.mAccept[State].mFlags & LEXNODE_Accept )
			{
				Accept = &mDfa.mAccept[State];
				Length = Pos;
			}
		}

		if( !Accept )
		{
			if( outToken )
			{
				outToken->mTag = 0;
				outToken->mLexeme = 0;
				outToken->mLexemeLen = 0;
			}
			if( !inAdvance )
			{
				mText = SavedText;
				mLine = SavedLine;
				mColumn = SavedColumn;
			}
			return 0;
		}

		Token.mTag = Accept->mTag;
		Token.mLexeme = mText;
		Token.mLexemeLen = Length;
		mText += Length;
		if( Accept->mIntercept )
		{
			try
			{
				Accept->mIntercept( this, &Token );
			}
			catch( XLibException& )
			{
				if( !inAdvance )
				{
					mText = SavedText;
					mLine = SavedLine;
					mColumn = SavedColumn;
				}
				if( outToken )
					*outToken = Token;
				throw XLibException();
			}
		}
	}

	if( !inAdvance )
	{
		mText = SavedText;
		mLine = SavedLine;
		mColumn = SavedColumn;
	}
	if( outToken )
		*outToken = Token;
	return Token.mTag;
}

// LexMain.obj: ?GetTokenNFA@CLexLexer@FEAST@@QAEK_NPAUSLexToken@2@@Z
// The same by the NFA, for a lexer that was not finalized.
unsigned long CLexLexer::GetTokenNFA( bool inAdvance, SLexToken* outToken )
{
	char* SavedText = mText;
	unsigned long SavedLine = mLine;
	unsigned long SavedColumn = mColumn;

	if( !mText )
		return 0;

	SLexToken Token;
	Token.mTag = 0;
	while( !Token.mTag )
	{
		CLexNfaNode* Accept = 0;
		unsigned long Length = 0;
		unsigned long Pos = 0;
		mNfaSet.Empty();
		mNfaSet += mNodeFactory.IdForNode( mRoot );
		ComputeEpsilonClosure( mNfaSet );
		Token.mTextLine = mLine;
		Token.mTextColumn = mColumn;

		while( mText[Pos] )
		{
			if( mText[Pos]=='\r' )
			{
				Pos++;
				continue;
			}
			if( !mCaseSensitive && mText[Pos]>='A' && mText[Pos]<='Z' )
				ComputeMove( mNfaSet, (unsigned char)(mText[Pos] + ('a' - 'A')) );
			else
				ComputeMove( mNfaSet, (unsigned char)mText[Pos] );
			ComputeEpsilonClosure( mNfaSet );
			if( mNfaSet.IsEmpty() )
				break;
			mColumn++;
			if( mText[Pos]=='\n' )
			{
				mLine++;
				mColumn = 0;
			}
			else if( mText[Pos]=='\t' )
				mColumn += mTabSpacing - 1;
			Pos++;

			// (The stock loop runs over every bit of the set, 0x800; no node above the factory's count is in it.)
			CLexNfaNode* Best = 0;
			for( unsigned long Id=0; Id<mNodeFactory.mCount; Id++ )
			{
				CLexNfaNode* Node = mNodeFactory.NodeForId(Id);
				if( (Node->mFlags & LEXNODE_Accept)
				&&	mNfaSet.Contains(Id)
				&&	(!Best || Best->mPriority<Node->mPriority) )
					Best = Node;
			}
			if( Best )
			{
				Accept = Best;
				Length = Pos;
			}
		}

		if( !Accept )
		{
			if( outToken )
			{
				outToken->mTag = 0;
				outToken->mLexeme = 0;
				outToken->mLexemeLen = 0;
			}
			if( !inAdvance )
			{
				mText = SavedText;
				mLine = SavedLine;
				mColumn = SavedColumn;
			}
			return 0;
		}

		Token.mTag = Accept->mTag;
		Token.mLexeme = mText;
		Token.mLexemeLen = Length;
		mText += Length;
		if( Accept->mIntercept )
		{
			try
			{
				Accept->mIntercept( this, &Token );
			}
			catch( XLibException& )
			{
				if( !inAdvance )
				{
					mText = SavedText;
					mLine = SavedLine;
					mColumn = SavedColumn;
				}
				if( outToken )
					*outToken = Token;
				throw XLibException();
			}
		}
	}

	if( !inAdvance )
	{
		mText = SavedText;
		mLine = SavedLine;
		mColumn = SavedColumn;
	}
	if( outToken )
		*outToken = Token;
	return Token.mTag;
}

} // namespace FEAST
