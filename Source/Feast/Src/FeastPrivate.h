/*=============================================================================
	FeastPrivate.h: the insides of FEAST, the "Front-End / Abstract Syntax
	Tree" library (version 1.03, Chris Hargrove 2001, written for Legend
	Entertainment), whose public interface is Thirdparty/Feast/Inc/feast.h.

	No source of FEAST is known to exist. This is the library written again
	from its Windows build, feast_mtdll.lib of the Unreal II XMP source drop
	(objects LibMain.obj, LexMain.obj, PrsMain.obj; its debug twin
	feastd_mtdll.lib keeps every function under its name). The classes, their
	members and the functions are the library's own (the names are those of
	its symbols); the layouts are not kept where they do not matter: nothing
	outside the library sees these classes.

	What the library is:
	- LibMain: the client interface (memory and errors go through an
	  ILibClient the application may replace).
	- LexMain: a lexer made from regular expressions: every token's expression
	  becomes a piece of one NFA; LexFinalize turns the NFA into a DFA (subset
	  construction) and minimises it; without it the lexer walks the NFA.
	- PrsMain: a parser made from productions: LR(0) item sets with the shift
	  preferred over the reduction, and optional backtracking over the last
	  "lookahead" tokens; the parse builds a concrete tree and from it the
	  abstract tree the application gets (which children of a production go
	  into the tree, and where, is said by ":<n>" markers in the production).

	The comment in front of each function names the object and the symbol it
	is written from. Where the stock code has a defect that was kept, or was
	not kept, the comment says so.
=============================================================================*/

#ifndef _INC_FEASTPRIVATE
#define _INC_FEASTPRIVATE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stddef.h>

#include "feast.h"

namespace FEAST {

/*-----------------------------------------------------------------------------
	LibMain.
-----------------------------------------------------------------------------*/

// The client in use (LIB_SetClient), and the default one (malloc, realloc, free; printf and exit).
ILibClient*& LIB_GetClientRef();
ILibClient* LIB_GetDefaultClient();

// Memory through the client. A block remembers the client it came from (in front of it), so it is freed by that
// client even when another one has been set since.
void* LIB_ClientMalloc( unsigned long inSize );
void* LIB_ClientRealloc( void* inPtr, unsigned long inNewSize );
void LIB_ClientFree( void* inPtr );

// A fatal error, to the client's LibError (which is not expected to return; the stock code goes on if it does).
void LIB_Errorf( char* inFmt, ... );

// The text of a format and the arguments that follow it on the caller's stack (see LibMain.cpp).
char* LIB_Va( char*& inFmt, char* outBuf );

/*-----------------------------------------------------------------------------
	LexMain.
-----------------------------------------------------------------------------*/

enum
{
	LEX_MAX_NFA_NODES	= 0x800,	// nodes and expressions of one lexer
	LEX_MAX_DFA_STATES	= 0x400,
	LEX_NUM_CHARS		= 0x100,
};

// Flags of an NFA node.
enum
{
	LEXNODE_Epsilon		= 1,	// leaves to Next1 and Next2 without a character
	LEXNODE_Accept		= 2,	// the end of a token's expression: Tag, Priority, Intercept
	LEXNODE_Set			= 4,	// leaves to Next1 on any character of Set
};

class CLexNfaNode;
class CLexNfaExpr;
class CLexLexer;

class CLexBitSet
{
public:
	unsigned char*	mBits;
	int				mNumBits;
	unsigned long	mNumBytes;

	static unsigned long defaultSize;	// the size of sets made without one (0: 0x800); ComputeDFA sets it for its arrays

	CLexBitSet();
	CLexBitSet( int inNumBits ) { Init(inNumBits); }
	~CLexBitSet();
	void Init( int inNumBits );
	void Empty() { memset( mBits, 0, mNumBytes ); }
	void Invert() { for( unsigned long i=0; i<mNumBytes; i++ ) mBits[i] ^= 0xff; }
	int IsEmpty() { for( unsigned long i=0; i<mNumBytes; i++ ) if( mBits[i] ) return 0; return 1; }
	int Contains( unsigned long inBit );
	CLexBitSet& operator=( const CLexBitSet& inSet );
	CLexBitSet& operator|=( const CLexBitSet& inSet );
	CLexBitSet& operator+=( unsigned long inBit );
	CLexBitSet& operator-=( unsigned long inBit ) { mBits[inBit>>3] &= ~(unsigned char)(1<<(inBit&7)); return *this; }
	int operator==( const CLexBitSet& inSet )
	{
		unsigned long n = mNumBytes < inSet.mNumBytes ? mNumBytes : inSet.mNumBytes;
		for( unsigned long i=0; i<n; i++ )
			if( mBits[i]!=inSet.mBits[i] )
				return 0;
		return 1;
	}
private:
	CLexBitSet( const CLexBitSet& );
};

class CLexNfaNodeFactory
{
public:
	unsigned long	mCount;
	unsigned long	mMax;
	CLexNfaNode*	mNodes;

	CLexNfaNodeFactory( unsigned long inMax );
	~CLexNfaNodeFactory();
	CLexNfaNode* AllocNode();
	CLexNfaNode* NodeForId( unsigned long inId );
	unsigned long IdForNode( CLexNfaNode* inNode );
};

class CLexNfaExprFactory
{
public:
	unsigned long	mCount;
	unsigned long	mMax;
	CLexNfaExpr*	mExprs;

	CLexNfaExprFactory( unsigned long inMax );
	~CLexNfaExprFactory();
	CLexNfaExpr* AllocExpr();
	CLexNfaExpr* ExprForId( unsigned long inId );
	unsigned long IdForExpr( CLexNfaExpr* inExpr );
};

class CLexNfaNode
{
public:
	unsigned long	mFlags;			// LEXNODE_
	unsigned long	mTag;			// of an accepting node: the token's tag
	unsigned char	mChar;			// the character that leads to Next1 (no flag set)
	unsigned char	mPriority;		// of an accepting node
	CLexNfaNode*	mNext1;
	CLexNfaNode*	mNext2;
	void			(*mIntercept)( ILexLexer*, SLexToken* );
	CLexBitSet		mSet;

	CLexNfaNode();
	static void* operator new( size_t inSize, CLexNfaNodeFactory& inFactory ) { return inFactory.AllocNode(); }
	static void operator delete( void* inPtr, CLexNfaNodeFactory& inFactory );
};

// A piece of the NFA with one way in and one way out.
class CLexNfaExpr
{
public:
	CLexNfaNode*	mStart;
	CLexNfaNode*	mEnd;

	CLexNfaExpr() : mStart(0), mEnd(0) {}
	static void* operator new( size_t inSize, CLexNfaExprFactory& inFactory ) { return inFactory.AllocExpr(); }
	static void operator delete( void* inPtr, CLexNfaExprFactory& inFactory );
};

// What a DFA state accepts.
class CLexDfaAcceptItem
{
public:
	unsigned long	mTag;
	unsigned long	mFlags;			// LEXNODE_Accept, or 0
	void			(*mIntercept)( ILexLexer*, SLexToken* );
	unsigned char	mPriority;

	CLexDfaAcceptItem& operator=( const CLexDfaAcceptItem& inItem )
	{
		mTag = inItem.mTag; mFlags = inItem.mFlags; mIntercept = inItem.mIntercept; mPriority = inItem.mPriority;
		return *this;
	}
	int operator==( const CLexDfaAcceptItem& inItem )
	{
		return mTag==inItem.mTag && mFlags==inItem.mFlags && mIntercept==inItem.mIntercept && mPriority==inItem.mPriority;
	}
};

class CLexDfaTable
{
public:
	long				mNumChars;		// columns of the table
	long				mNumStates;
	long				mStart;
	unsigned short*		mTrans;			// [state*mNumChars+char]: the next state, 0xffff: none
	long*				mPartition;		// while the DFA is minimised: the partition of each state
	CLexDfaAcceptItem*	mAccept;

	CLexDfaTable() : mNumChars(0), mNumStates(0), mStart(0), mTrans(0), mPartition(0), mAccept(0) {}
	~CLexDfaTable();
};

// A set of DFA states that have not been told apart (yet).
class CLexDfaPartition
{
public:
	long			mLast;			// the highest slot in use
	long			mCount;
	long			mStates[LEX_MAX_DFA_STATES];	// -1: free
	long			mId;
	CLexDfaTable*	mDfa;

	CLexDfaPartition() { Init(); }
	void Init();
	bool Owns( long inState, long* outSlot );
	bool Add( long inState );
	bool Remove( long inState );
	long Next( long inSlot, long* outNextSlot )
	{
		while( inSlot<=mLast && mStates[inSlot]==-1 )
			inSlot++;
		if( inSlot>mLast )
			return -1;
		if( outNextSlot )
			*outNextSlot = inSlot+1;
		return mStates[inSlot];
	}
};

class CLexDfaPartitionSet
{
public:
	CLexDfaPartition	mParts[LEX_MAX_DFA_STATES];
	long				mCurrent;
	bool				mMarked;		// the current partition is closed: the next state moved "to the current one" opens a new one
	CLexDfaTable*		mDfa;

	CLexDfaPartitionSet() { Init(); }
	void Init();
	void SetDFA( CLexDfaTable* inDfa ) { mDfa = inDfa; for( int i=0; i<LEX_MAX_DFA_STATES; i++ ) mParts[i].mDfa = inDfa; }
	void Mark() { mMarked = true; }
	long Num() { return mCurrent+1; }
	long PendingCurrent() { return mMarked ? mCurrent+1 : mCurrent; }
	void MoveTo( long inState, long inPart );
	void MoveToCurrent( long inState )
	{
		if( mMarked )
			mCurrent++;
		mMarked = false;
		MoveTo( inState, mCurrent );
	}
	CLexDfaPartition& operator[]( int inPart ) { return mParts[inPart]; }
};

class CLexLexer : public ILexLexer
{
public:
	CLexNfaNodeFactory	mNodeFactory;
	CLexNfaExprFactory	mExprFactory;
	char*				mText;				// what is left to read
	CLexNfaNode*		mRoot;				// the start of the NFA: every token's expression hangs on it
	unsigned char		mPriority;			// of the tokens registered from now on
	CLexDfaTable		mDfa;
	unsigned long		mLine;
	unsigned long		mColumn;
	unsigned long		mTabSpacing;
	bool				mFinalized;			// the DFA is made and is what GetToken walks
	bool				mCaseSensitive;
	CLexBitSet			mAlphabet;			// the characters some token's expression mentions
	char				mLastError[0x400];
	CLexBitSet			mMoveSet;			// scratch of ComputeMove
	CLexBitSet			mNfaSet;			// the NFA states GetTokenNFA is in

	CLexLexer();
	~CLexLexer();
	static void* operator new( size_t inSize ) { return LIB_ClientMalloc( (unsigned long)inSize ); }
	static void operator delete( void* inPtr );

	// ILexLexer interface.
	virtual bool LexDestroy();
	virtual bool LexCaseSensitivity( bool inIsCaseSensitive );
	virtual bool LexRegisterToken( unsigned long inTag, const char* inRegex );
	virtual unsigned char LexTokenPriority( unsigned char inPriority );
	virtual bool LexTokenIntercept( unsigned long inTag, void (*inIntercept)(ILexLexer*, SLexToken*) );
	virtual bool LexFinalize();
	virtual bool LexSetText( const char* inText, unsigned long inLine=0, unsigned long inColumn=0, unsigned long inTabSpacing=8 );
	virtual char* LexGetText( unsigned long* outLine=0, unsigned long* outColumn=0 );
	virtual char LexGetChar( bool inAdvance=true );
	virtual unsigned long LexGetToken( SLexToken* outToken, bool inAdvance=true );
	virtual char* LexGetLastError();
	virtual const char* LexGetStockRegex( ELexStockRegex inStockRegex );

	// Registration.
	bool RegisterToken( char* inRegex, unsigned long inTag, char* outError );
	void RegisterExpr( CLexNfaExpr* inExpr, unsigned long inTag );
	void SetIntercept( unsigned long inTag, void (*inIntercept)(ILexLexer*, SLexToken*) );

	// The regular expression parser: Expr = Term ('|' Term)*, Term = Factor+, Factor = FactorPrime ('*'|'+'|'?')?,
	// FactorPrime = '(' Expr ')' | '[' Range ']' | Letter. They throw the error's text (a char*).
	CLexNfaExpr* RegexExpr( char*& ioRegex );
	CLexNfaExpr* RegexTerm( char*& ioRegex );
	CLexNfaExpr* RegexFactor( char*& ioRegex );
	CLexNfaExpr* RegexFactorPrime( char*& ioRegex );
	CLexNfaExpr* RegexRange( char*& ioRegex );
	bool RegexGroup( char*& ioRegex, CLexBitSet& ioSet );
	unsigned char RegexLetter( char*& ioRegex, bool& outLiteral );

	// NFA pieces.
	CLexNfaExpr* ExprCreate( unsigned char inChar );
	CLexNfaExpr* ExprCreate( CLexBitSet& inSet );
	void ExprCat( CLexNfaExpr* ioExpr, CLexNfaExpr* inExpr );
	void ExprOr( CLexNfaExpr* ioExpr, CLexNfaExpr* inExpr );
	void ExprOneOrMore( CLexNfaExpr* ioExpr );
	void ExprZeroOrMore( CLexNfaExpr* ioExpr );
	void ExprZeroOrOne( CLexNfaExpr* ioExpr );

	// The DFA.
	void FinalizeDFA();
	void ComputeDFA();
	void MinimizeDFA();
	void ComputeEpsilonClosure( CLexBitSet& ioSet );
	void ComputeMove( CLexBitSet& ioSet, unsigned char inChar );

	// Scanning.
	unsigned long GetToken( bool inAdvance, SLexToken* outToken );
	unsigned long GetTokenNFA( bool inAdvance, SLexToken* outToken );
};

/*-----------------------------------------------------------------------------
	PrsMain.
-----------------------------------------------------------------------------*/

enum
{
	PRS_MAX_RULES		= 0x200,
	PRS_MAX_STATES		= 0x400,
	PRS_MAX_STATEPRODS	= 0x4000,
	PRS_MAX_STACK		= 0x400,
	PRS_MAX_AST_SLOTS	= 0x100,
	PRS_MAX_PROD_ITEMS	= 0x100,
};

// Flags of a rule.
enum
{
	PRSRULE_Terminal	= 1,
	PRSRULE_Closed		= 2,	// GenerateStates: the rule's productions are in the item set being closed
	PRSRULE_Literal		= 4,	// a terminal made from a 'c' or "text" item of a production
};

// The lexer tags of the parser's own terminals.
#define PRS_LEXTAG_EOI			0xffff1234ul
#define PRS_LEXTAG_NEWLITERAL	0xffff5150ul
#define PRS_LEXTAG_LITERAL		0x40000000ul	// ored with the rule's index

// Tokens of the production lexer.
enum
{
	PRODTOK_Char = 1, PRODTOK_String, PRODTOK_Identifier, PRODTOK_Integer, PRODTOK_Marker,
};

class CPrsParser;
class CPrsParseRule;
class CPrsASTNode;

// An array of things that can be moved as bytes.
class CDatArray
{
public:
	void*			mData;
	unsigned long	mCount;
	unsigned long	mMax;
	unsigned long	mItemSize;

	void Remove( unsigned long inIndex, unsigned long inCount, unsigned long inItemSize );
protected:
	CDatArray( unsigned long inCount, unsigned long inItemSize ) : mData(0), mCount(inCount), mMax(inCount), mItemSize(inItemSize) { Realloc(inItemSize); }
	~CDatArray();
	void Realloc( unsigned long inItemSize );
};

template< class T > class TDatArray : public CDatArray
{
public:
	TDatArray( unsigned long inCount=0 ) : CDatArray( inCount, sizeof(T) ) {}
	~TDatArray();
	T& operator[]( int inIndex ) { return ((T*)mData)[inIndex]; }
	unsigned long GetCount() const { return mCount; }
	unsigned long AddNoConstruct( unsigned long inCount )
	{
		unsigned long Index = mCount;
		mCount += inCount;
		if( mCount > mMax )
		{
			mMax = mCount + 0x20 + (mCount>>2);
			Realloc( sizeof(T) );
		}
		return Index;
	}
	unsigned long Add( unsigned long inCount ) { return AddNoConstruct(inCount); }
	unsigned long AddItem( const T& inItem ) { unsigned long Index = Add(1); (*this)[Index] = inItem; return Index; }
	void Remove( unsigned long inIndex, unsigned long inCount ) { CDatArray::Remove( inIndex, inCount, sizeof(T) ); }
	void Purge() { Remove( 0, mCount ); }
	void Shrink() { if( mMax!=mCount ) { mMax = mCount; Realloc( sizeof(T) ); } }
	void RemoveAll() { Purge(); Shrink(); }
};

// One production of a rule.
class CPrsParseProd
{
public:
	CPrsParseProd*	mNext;			// of the same rule
	CPrsParseRule*	mRule;
	unsigned long	mItemCount;
	unsigned long*	mAstIndices;	// per item: 0, or 1 + the item's place among the children of the AST node
	unsigned long	mNodeTag;		// of the AST node the production makes; 0: none, its first marked child stands for it
	char*			mText;			// the production as registered (until the items are resolved)
	SLexToken*		mItemTokens;	// the items as tokens of mText (until they are resolved)
	CPrsParseRule**	mItemRules;

	int operator==( const CPrsParseProd& inProd );
};

class CPrsParseRule
{
public:
	char*			mName;
	char*			mOrgName;		// of a literal: the item as written in the production
	char*			mAlias;			// PrsSetRuleAlias: the name error messages use
	unsigned long	mFlags;			// PRSRULE_
	unsigned long	mIndex;
	unsigned long	mLexTag;		// of a terminal
	CPrsParseProd*	mProds;			// of a non-terminal
	unsigned long	mNodeTag;		// of a terminal: the tag of its AST nodes (0: none)

	CPrsParseRule();
	~CPrsParseRule();
	void SetName( char* inName );
	void SetOrgName( char* inName );
	void SetAlias( char* inName );
};

// A production with a position in it (an LR(0) item), in a state's list.
class CPrsParseStateProd
{
public:
	CPrsParseStateProd*	mNext;
	CPrsParseProd*		mProd;
	unsigned long		mDot;		// items before the position
	long				mMark;		// scratch of GenerateStates

	static void* operator new( size_t inSize, CPrsParser* inParser, unsigned long inRuleCount );
	static void operator delete( void* inPtr, CPrsParser* inParser, unsigned long inRuleCount ) {}
	int Matches( CPrsParseStateProd& inProd, unsigned long inAdvance );
};

class CPrsParseState
{
public:
	CPrsParseStateProd*	mProds;
	CPrsParseState**	mGotos;		// per rule index: the state after that rule, or null
	bool				mGrouped;	// GenerateStates: the items carry their group in mMark

	~CPrsParseState();
	static void* operator new( size_t inSize, CPrsParser* inParser, unsigned long inRuleCount );
	static void operator delete( void* inPtr, CPrsParser* inParser, unsigned long inRuleCount ) {}
	static void operator delete( void* inPtr ) {}
	int Matches( CPrsParseState& inState, int inGroup, unsigned long inAdvance );
	void SortStateProductions();
private:
	static int ProdSortCompare( const void* inA, const void* inB );
};

// A node of the concrete tree: one per token read and per production reduced. They live as long as the parse.
class CPrsCSTNode
{
public:
	union
	{
		CPrsCSTNode*	mCreated;	// during the parse: the node made before this one since the last saved position
		CPrsASTNode*	mAstNode;	// afterwards (RecursiveFireEvents): the abstract node that stands for this one
	};
	CPrsCSTNode*	mParent;
	CPrsCSTNode*	mFirstChild;
	CPrsCSTNode*	mNext;			// sibling
	SLexToken		mToken;			// of a terminal
	CPrsParseRule*	mRule;
	CPrsParseProd*	mProd;			// of a non-terminal

	static unsigned long sNodeCount;

	CPrsCSTNode() : mCreated(0), mParent(0), mFirstChild(0), mNext(0), mRule(0), mProd(0) { mToken.mTag = 0; }
	~CPrsCSTNode();
	static void* operator new( size_t inSize ) { sNodeCount++; return LIB_ClientMalloc( (unsigned long)inSize ); }
	static void operator delete( void* inPtr ) { sNodeCount--; LIB_ClientFree( inPtr ); }
	bool NodeDestroy() { delete this; return true; }
	const char* NodeGetName();
	CPrsASTNode* NodeGetASTNode() { return mAstNode; }
	bool NodeSetASTNode( CPrsASTNode* inNode ) { mAstNode = inNode; return true; }
	SLexToken* NodeGetToken() { return mToken.mTag ? &mToken : 0; }
	CPrsCSTNode* NodeGetNext() { return mNext; }
};

// A node of the abstract tree: what the application gets.
class CPrsASTNode : public IPrsNode
{
public:
	unsigned long	mTag;
	CPrsASTNode*	mParent;
	unsigned long	mChildCount;
	CPrsASTNode**	mChildren;
	SLexToken		mToken;
	IPrsAttr*		mAttr;

	static unsigned long sNodeCount;

	CPrsASTNode() : mTag(0), mParent(0), mChildCount(0), mChildren(0), mAttr(0) { mToken.mTag = 0; }
	~CPrsASTNode();		// (not virtual: the stock table has IPrsNode's eight slots only)
	static void* operator new( size_t inSize ) { sNodeCount++; return LIB_ClientMalloc( (unsigned long)inSize ); }
	static void operator delete( void* inPtr ) { sNodeCount--; LIB_ClientFree( inPtr ); }

	// IPrsNode interface.
	virtual bool NodeDestroy();
	virtual unsigned long NodeGetTag();
	virtual SLexToken* NodeGetToken();
	virtual IPrsNode* NodeGetParent();
	virtual unsigned long NodeGetChildCount();
	virtual IPrsNode* NodeGetChild( unsigned long inIndex );
	virtual void NodeSetAttr( IPrsAttr* inAttr );
	virtual IPrsAttr* NodeGetAttr();
};

class CPrsParser : public IPrsParser
{
public:
	CPrsParseRule		mRules[PRS_MAX_RULES];
	unsigned long		mRuleCount;
	CPrsParseState		mStates[PRS_MAX_STATES];
	unsigned long		mStateCount;
	CPrsParseStateProd	mStateProds[PRS_MAX_STATEPRODS];
	unsigned long		mStateProdCount;
	ILexLexer*			mProdLexer;			// reads productions
	char				mLastError[0x400];
	unsigned long		mErrorLine;
	unsigned long		mErrorColumn;
	ILexLexer*			mLexer;				// reads the text to parse
	bool				mBuilt;
	unsigned long		mLookAhead;			// 0: never go back; -1: go back as far as it takes

	CPrsParser();
	~CPrsParser();
	static void* operator new( size_t inSize ) { return LIB_ClientMalloc( (unsigned long)inSize ); }
	static void operator delete( void* inPtr );

	// IPrsParser interface.
	virtual bool PrsDestroy();
	virtual ILexLexer* PrsGetLexer();
	virtual bool PrsRegisterT( const char* inRule, unsigned long inLexTag, unsigned long inNodeTag );
	virtual bool PrsRegisterNT( const char* inRule, const char* inProduction, unsigned long inNodeTag );
	virtual bool PrsBuild();
	virtual bool PrsSetRuleAlias( const char* inRule, const char* inAlias );
	virtual IPrsNode* PrsExecute( const char* inText, unsigned long inTabSpacing=8 );
	virtual char* PrsGetLastError( unsigned long* outLine=0, unsigned long* outColumn=0 );

	CPrsParseRule* MakeRule( char* inName, bool* outExisted, bool inCreate );
	CPrsParseRule* RuleForLexTag( unsigned long inLexTag );
	void RegisterTerminal( char* inRule, unsigned long inLexTag, unsigned long inNodeTag, void* inUnused );
	void RegisterNonTerminal( char* inRule, char* inProduction, unsigned long inNodeTag, void* inUnused );
	void InitProductionLexer();
	void FinalizeParser( char* inStartRule );
	void ResolveProductionItemRules();
	void GenerateStates();
	CPrsCSTNode* Parse( char* inText, unsigned long inTabSpacing, char* outError, unsigned long* outLine, unsigned long* outColumn, TDatArray<CPrsCSTNode*>& ioNodes );
	void RecursiveFireEvents( CPrsCSTNode* inNode );
	void DestroyParseNode( CPrsCSTNode* inNode );
};

// The C runtime's qsort of the retail game (msvcr70.dll), for arrays of pointers: the order it leaves equal
// elements in decides which production of a rule the parser tries first, and other C libraries' qsort leave
// another (PrsMain.cpp).
void PrsSortPointers( void** inBase, unsigned long inCount, int (*inCompare)( const void*, const void* ) );

} // namespace FEAST

#endif
