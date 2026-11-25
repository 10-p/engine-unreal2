/*=============================================================================
	PrsMain.cpp: FEAST's parser: abstract syntax trees from productions.
	Written from PrsMain.obj of feast_mtdll.lib (see FeastPrivate.h).

	Rules are terminals (a lexer tag) or non-terminals (productions: lists of
	rule names, 'c' and "text" literals, each optionally followed by ":<n>",
	which puts the item's tree at place n among the children of the node the
	production makes). PrsBuild makes the LR(0) item sets ("states") and the
	moves between them. The parse shifts when it can and reduces when it
	cannot; with a lookahead other than 0 it remembers the other choice and
	comes back to it when the parse gets stuck within that many tokens.
=============================================================================*/

#include "FeastPrivate.h"

namespace FEAST {

unsigned long CPrsCSTNode::sNodeCount = 0;
unsigned long CPrsASTNode::sNodeCount = 0;

/*-----------------------------------------------------------------------------
	The retail C runtime's qsort.
-----------------------------------------------------------------------------*/

// The order of a state's productions decides which of two possible reductions the parser takes, and the stock
// library sorts them with qsort (CPrsParseState::SortStateProductions), which leaves productions of one rule,
// equal to its comparison, in an order that is the C library's own. So that our build parses like the retail
// game on every platform, this is the algorithm of the retail game's C runtime (msvcr70.dll: read from its
// qsort and checked against the published one of Visual C++ 7): a selection sort for 8 elements or fewer,
// above that a quicksort on the median of the first, middle and last element.
static inline void SortSwap( void** a, void** b )
{
	if( a!=b )
	{
		void* t = *a; *a = *b; *b = t;
	}
}

static void SortShort( void** lo, void** hi, int (*comp)( const void*, const void* ) )
{
	while( hi > lo )
	{
		void** max = lo;
		for( void** p=lo+1; p<=hi; p++ )
			if( comp( p, max ) > 0 )
				max = p;
		SortSwap( max, hi );
		hi--;
	}
}

void PrsSortPointers( void** inBase, unsigned long inCount, int (*comp)( const void*, const void* ) )
{
	void** lostk[8*sizeof(void*)];
	void** histk[8*sizeof(void*)];
	int stkptr = 0;

	if( inCount < 2 )
		return;

	void** lo = inBase;
	void** hi = inBase + (inCount-1);

recurse:
	unsigned long size = (unsigned long)(hi - lo) + 1;
	if( size <= 8 )
	{
		SortShort( lo, hi, comp );
	}
	else
	{
		void** mid = lo + (size / 2);

		// The first, middle and last element in order.
		if( comp( lo, mid ) > 0 )
			SortSwap( lo, mid );
		if( comp( lo, hi ) > 0 )
			SortSwap( lo, hi );
		if( comp( mid, hi ) > 0 )
			SortSwap( mid, hi );

		void** loguy = lo;
		void** higuy = hi;
		for( ;; )
		{
			if( mid > loguy )
			{
				do { loguy++; } while( loguy < mid && comp( loguy, mid ) <= 0 );
			}
			if( mid <= loguy )
			{
				do { loguy++; } while( loguy <= hi && comp( loguy, mid ) <= 0 );
			}
			do { higuy--; } while( higuy > mid && comp( higuy, mid ) > 0 );
			if( higuy < loguy )
				break;
			SortSwap( loguy, higuy );
			if( mid == higuy )
				mid = loguy;
		}

		// The elements equal to the middle one stay where they are.
		higuy++;
		if( mid < higuy )
		{
			do { higuy--; } while( higuy > mid && comp( higuy, mid ) == 0 );
		}
		if( mid >= higuy )
		{
			do { higuy--; } while( higuy > lo && comp( higuy, mid ) == 0 );
		}

		// The smaller part first.
		if( higuy - lo >= hi - loguy )
		{
			if( lo < higuy )
			{
				lostk[stkptr] = lo; histk[stkptr] = higuy; ++stkptr;
			}
			if( loguy < hi )
			{
				lo = loguy;
				goto recurse;
			}
		}
		else
		{
			if( loguy < hi )
			{
				lostk[stkptr] = loguy; histk[stkptr] = hi; ++stkptr;
			}
			if( lo < higuy )
			{
				hi = higuy;
				goto recurse;
			}
		}
	}

	--stkptr;
	if( stkptr >= 0 )
	{
		lo = lostk[stkptr];
		hi = histk[stkptr];
		goto recurse;
	}
}

/*-----------------------------------------------------------------------------
	CDatArray.
-----------------------------------------------------------------------------*/

// PrsMain.obj: ?Realloc@CDatArray@FEAST@@IAEXK@Z
void CDatArray::Realloc( unsigned long inItemSize )
{
	mItemSize = inItemSize;
	if( !mData )
	{
		if( !mItemSize || !mMax )
			mData = 0;
		else
			mData = LIB_ClientMalloc( mMax * mItemSize );
	}
	else if( !mItemSize || !mMax )
	{
		LIB_ClientFree( mData );
		mData = 0;
	}
	else
		mData = LIB_ClientRealloc( mData, mMax * mItemSize );
}

// PrsMain.obj: ??1CDatArray@FEAST@@IAE@XZ
CDatArray::~CDatArray()
{
	if( mData )
		LIB_ClientFree( mData );
}

// PrsMain.obj: ?Remove@CDatArray@FEAST@@QAEXKKK@Z
void CDatArray::Remove( unsigned long inIndex, unsigned long inCount, unsigned long inItemSize )
{
	if( inCount )
	{
		memmove( (char*)mData + inIndex*inItemSize, (char*)mData + (inIndex+inCount)*inItemSize, (mCount-inIndex-inCount)*inItemSize );
		mCount -= inCount;
	}
}

// PrsMain.obj: ??1?$TDatArray@PAVCPrsCSTNode@FEAST@@@FEAST@@QAE@XZ
template< class T > TDatArray<T>::~TDatArray()
{
	RemoveAll();
}
template class TDatArray<CPrsCSTNode*>;

/*-----------------------------------------------------------------------------
	Rules.
-----------------------------------------------------------------------------*/

static char* PrsCopyString( const char* inText )
{
	char* Result = (char*)LIB_ClientMalloc( (unsigned long)strlen(inText) + 1 );
	strcpy( Result, inText );
	return Result;
}

// PrsMain.obj: ??0CPrsParseRule@FEAST@@QAE@XZ
CPrsParseRule::CPrsParseRule()
{
	mAlias = 0;
	mOrgName = 0;
	mName = 0;
	mProds = 0;
	mNodeTag = 0;
	mLexTag = 0;
	mIndex = 0;
	mFlags = 0;
}

// PrsMain.obj: ??1CPrsParseRule@FEAST@@QAE@XZ
CPrsParseRule::~CPrsParseRule()
{
	SetName( 0 );
	SetOrgName( 0 );
	SetAlias( 0 );
}

// feastd_mtdll.lib, PrsMain.obj: ?SetName@CPrsParseRule@FEAST@@QAEXPAD@Z (inline in the release library, as the two below)
void CPrsParseRule::SetName( char* inName )
{
	if( mName )
	{
		LIB_ClientFree( mName );
		mName = 0;
	}
	if( inName )
		mName = PrsCopyString( inName );
}

void CPrsParseRule::SetOrgName( char* inName )
{
	if( mOrgName )
	{
		LIB_ClientFree( mOrgName );
		mOrgName = 0;
	}
	if( inName )
		mOrgName = PrsCopyString( inName );
}

void CPrsParseRule::SetAlias( char* inName )
{
	if( mAlias )
	{
		LIB_ClientFree( mAlias );
		mAlias = 0;
	}
	if( inName )
		mAlias = PrsCopyString( inName );
}

// feastd_mtdll.lib, PrsMain.obj: ??8CPrsParseProd@FEAST@@QAEHAAV01@@Z (inline in the release library)
// (Only this production's items are compared: one that is the beginning of another equals it. Stock.)
int CPrsParseProd::operator==( const CPrsParseProd& inProd )
{
	if( mRule!=inProd.mRule )
		return 0;
	for( unsigned long i=0; i<mItemCount; i++ )
	{
#if !U2_STOCK_ABI
		// (The stock reads past a shorter production's items, into heap bookkeeping that is never a rule.)
		if( i>=inProd.mItemCount )
			return 0;
#endif
		if( mItemRules[i]!=inProd.mItemRules[i] )
			return 0;
	}
	return 1;
}

/*-----------------------------------------------------------------------------
	States.
-----------------------------------------------------------------------------*/

// PrsMain.obj: ??2CPrsParseState@FEAST@@SAPAXIPAVCPrsParser@1@K@Z
void* CPrsParseState::operator new( size_t inSize, CPrsParser* inParser, unsigned long inRuleCount )
{
	if( inParser->mStateCount >= PRS_MAX_STATES )
	{
		LIB_Errorf( (char*)"CPrsParseState: Too many states" );
		inParser->mStateCount = PRS_MAX_STATES-1;	// (if the client's error function returns: the stock code writes past the array)
	}
	CPrsParseState* State = &inParser->mStates[inParser->mStateCount++];
	State->mProds = 0;
	State->mGotos = (CPrsParseState**)LIB_ClientMalloc( inRuleCount * sizeof(CPrsParseState*) );
	memset( State->mGotos, 0, inRuleCount * sizeof(CPrsParseState*) );
	State->mGrouped = false;
	return State;
}

// PrsMain.obj: ??2CPrsParseStateProd@FEAST@@SAPAXIPAVCPrsParser@1@K@Z
void* CPrsParseStateProd::operator new( size_t inSize, CPrsParser* inParser, unsigned long inRuleCount )
{
	if( inParser->mStateProdCount >= PRS_MAX_STATEPRODS )
	{
		LIB_Errorf( (char*)"CPrsParseStateProd: Too many state kernel productions" );
		inParser->mStateProdCount = PRS_MAX_STATEPRODS-1;
	}
	CPrsParseStateProd* Prod = &inParser->mStateProds[inParser->mStateProdCount++];
	Prod->mNext = 0;
	Prod->mProd = 0;
	Prod->mMark = 0;
	Prod->mDot = 0;
	return Prod;
}

// PrsMain.obj: ??1CPrsParseState@FEAST@@QAE@XZ
CPrsParseState::~CPrsParseState()
{
	if( mGotos )
		LIB_ClientFree( mGotos );
}

// feastd_mtdll.lib, PrsMain.obj: ?Matches@CPrsParseStateProd@FEAST@@QAEHAAV12@K@Z (inline in the release library)
int CPrsParseStateProd::Matches( CPrsParseStateProd& inProd, unsigned long inAdvance )
{
	return (*mProd==*inProd.mProd) && mDot==inProd.mDot+inAdvance;
}

// feastd_mtdll.lib, PrsMain.obj: ?Matches@CPrsParseState@FEAST@@QAEHAAV12@HK@Z (inline in the release library)
// Whether this state has every item of a group of another state, advanced by so many places. (It may have
// more items than those: stock.)
int CPrsParseState::Matches( CPrsParseState& inState, int inGroup, unsigned long inAdvance )
{
	for( CPrsParseStateProd* Other=inState.mProds; Other; Other=Other->mNext )
	{
		if( !inState.mGrouped || Other->mMark==inGroup )
		{
			CPrsParseStateProd* Mine = mProds;
			while( Mine && !Mine->Matches( *Other, inAdvance ) )
				Mine = Mine->mNext;
			if( !Mine )
				return 0;
		}
	}
	return 1;
}

// PrsMain.obj: ?ProdSortCompare@CPrsParseState@FEAST@@CAHPBX0@Z
// Productions of the rule registered last come first.
int CPrsParseState::ProdSortCompare( const void* inA, const void* inB )
{
	CPrsParseStateProd* A = *(CPrsParseStateProd**)inA;
	CPrsParseStateProd* B = *(CPrsParseStateProd**)inB;
	if( B->mProd->mRule->mIndex < A->mProd->mRule->mIndex )
		return -1;
	if( A->mProd->mRule->mIndex < B->mProd->mRule->mIndex )
		return 1;
	return 0;
}

// feastd_mtdll.lib, PrsMain.obj: ?SortStateProductions@CPrsParseState@FEAST@@QAEXXZ (inline in the release library)
void CPrsParseState::SortStateProductions()
{
	static CPrsParseStateProd* prodArray[0x400];
	unsigned long Count = 0;
	for( CPrsParseStateProd* Prod=mProds; Prod; Prod=Prod->mNext )
		prodArray[Count++] = Prod;
	if( !Count )
		return;		// (the stock loop below would not end; no state is without productions)
	PrsSortPointers( (void**)prodArray, Count, ProdSortCompare );
	unsigned long i;
	for( i=0; i<Count-1; i++ )
		prodArray[i]->mNext = prodArray[i+1];
	prodArray[i]->mNext = 0;
	mProds = prodArray[0];
}

/*-----------------------------------------------------------------------------
	Tree nodes.
-----------------------------------------------------------------------------*/

// PrsMain.obj: ?NodeGetName@CPrsCSTNode@FEAST@@QAEPBDXZ
const char* CPrsCSTNode::NodeGetName()
{
	if( !mRule )
		return "";
	const char* Name = mRule->mAlias;
	if( !Name )
		Name = mRule->mOrgName;
	if( !Name )
		Name = mRule->mName;
	return Name;
}

// feastd_mtdll.lib, PrsMain.obj: ??1CPrsCSTNode@FEAST@@QAE@XZ (inline in the release library's ??_GCPrsCSTNode@FEAST@@QAEPAXI@Z)
CPrsCSTNode::~CPrsCSTNode()
{
	while( mFirstChild )
	{
		CPrsCSTNode* Next = mFirstChild->mNext;
		delete mFirstChild;
		mFirstChild = Next;
	}
}

// feastd_mtdll.lib, PrsMain.obj: ??1CPrsASTNode@FEAST@@QAE@XZ (inline in the release library's ??_GCPrsASTNode@FEAST@@QAEPAXI@Z)
CPrsASTNode::~CPrsASTNode()
{
	if( mChildren )
	{
		for( unsigned long i=0; i<mChildCount; i++ )
			if( mChildren[i] )
				delete mChildren[i];
		LIB_ClientFree( mChildren );
	}
	if( mAttr )
		mAttr->AttrDestroy();
}

// PrsMain.obj: ?NodeDestroy@CPrsASTNode@FEAST@@UAE_NXZ
bool CPrsASTNode::NodeDestroy()
{
	delete this;
	return true;
}

// PrsMain.obj: ?NodeGetTag@CPrsASTNode@FEAST@@UAEKXZ
unsigned long CPrsASTNode::NodeGetTag()
{
	return mTag;
}

// PrsMain.obj: ?NodeGetToken@CPrsASTNode@FEAST@@UAEPAUSLexToken@2@XZ
SLexToken* CPrsASTNode::NodeGetToken()
{
	return mToken.mTag ? &mToken : 0;
}

// PrsMain.obj: ?NodeGetParent@CPrsASTNode@FEAST@@UAEPAVIPrsNode@2@XZ
IPrsNode* CPrsASTNode::NodeGetParent()
{
	return mParent;
}

// PrsMain.obj: ?NodeGetChildCount@CPrsASTNode@FEAST@@UAEKXZ
unsigned long CPrsASTNode::NodeGetChildCount()
{
	return mChildCount;
}

// PrsMain.obj: ?NodeGetChild@CPrsASTNode@FEAST@@UAEPAVIPrsNode@2@K@Z
IPrsNode* CPrsASTNode::NodeGetChild( unsigned long inIndex )
{
	return inIndex<mChildCount ? mChildren[inIndex] : 0;
}

// PrsMain.obj: ?NodeSetAttr@CPrsASTNode@FEAST@@UAEXPAVIPrsAttr@2@@Z
void CPrsASTNode::NodeSetAttr( IPrsAttr* inAttr )
{
	mAttr = inAttr;
}

// PrsMain.obj: ?NodeGetAttr@CPrsASTNode@FEAST@@UAEPAVIPrsAttr@2@XZ
IPrsAttr* CPrsASTNode::NodeGetAttr()
{
	return mAttr;
}

/*-----------------------------------------------------------------------------
	CPrsParser: creation.
-----------------------------------------------------------------------------*/

// PrsMain.obj: ?PrsCreate@IPrsParser@FEAST@@SAPAV12@K@Z
IPrsParser* IPrsParser::PrsCreate( unsigned long inLookAhead )
{
	CPrsParser* Parser = new CPrsParser;
	Parser->mLookAhead = inLookAhead;
	return Parser;
}

// feastd_mtdll.lib, PrsMain.obj: ??0CPrsParser@FEAST@@QAE@XZ (inline in PrsCreate in the release library)
CPrsParser::CPrsParser()
{
	mStateProdCount = 0;
	mStateCount = 0;
	mRuleCount = 0;
	mProdLexer = 0;
	mLastError[0] = 0;
	mErrorColumn = 0;
	mErrorLine = 0;
	memset( (void*)mStates, 0, sizeof(mStates) );
	memset( (void*)mStateProds, 0, sizeof(mStateProds) );
	mLexer = ILexLexer::LexCreate();
	if( !mLexer )
		LIB_Errorf( (char*)"CPrsParser::CPrsParser(): Cannot create terminal lexer" );
	mBuilt = false;
	mLookAhead = 1;

	// The first two rules of every parser.
	RegisterNonTerminal( (char*)"NULL", (char*)"NULL", 0, 0 );
	RegisterTerminal( (char*)"!eoi", PRS_LEXTAG_EOI, 0, 0 );
}

// PrsMain.obj: ??1CPrsParser@FEAST@@QAE@XZ
// (The stock one leaves the productions allocated. Freed here.)
CPrsParser::~CPrsParser()
{
	if( mProdLexer )
		mProdLexer->LexDestroy();
	if( mLexer )
		mLexer->LexDestroy();
	for( unsigned long i=0; i<mRuleCount; i++ )
	{
		for( CPrsParseProd* Prod=mRules[i].mProds; Prod; )
		{
			CPrsParseProd* Next = Prod->mNext;
			LIB_ClientFree( Prod->mAstIndices );
			LIB_ClientFree( Prod->mText );
			LIB_ClientFree( Prod->mItemTokens );
			LIB_ClientFree( Prod->mItemRules );
			LIB_ClientFree( Prod );
			Prod = Next;
		}
		mRules[i].mProds = 0;
	}
}

// PrsMain.obj: ??3CPrsParser@FEAST@@SAXPAX@Z
void CPrsParser::operator delete( void* inPtr )
{
	LIB_ClientFree( inPtr );
}

// PrsMain.obj: ?PrsDestroy@CPrsParser@FEAST@@UAE_NXZ
bool CPrsParser::PrsDestroy()
{
	delete this;
	return true;
}

// PrsMain.obj: ?PrsGetLexer@CPrsParser@FEAST@@UAEPAVILexLexer@2@XZ
ILexLexer* CPrsParser::PrsGetLexer()
{
	return mLexer;
}

// PrsMain.obj: ?PrsGetLastError@CPrsParser@FEAST@@UAEPADPAK0@Z
char* CPrsParser::PrsGetLastError( unsigned long* outLine, unsigned long* outColumn )
{
	if( outLine )
		*outLine = mErrorLine;
	if( outColumn )
		*outColumn = mErrorColumn;
	return mLastError;
}

/*-----------------------------------------------------------------------------
	CPrsParser: registering rules.
-----------------------------------------------------------------------------*/

// PrsMain.obj: ?MakeRule@CPrsParser@FEAST@@QAEPAVCPrsParseRule@2@PADPA_N_N@Z
// The rule of a name; made when there is none and inCreate says so.
CPrsParseRule* CPrsParser::MakeRule( char* inName, bool* outExisted, bool inCreate )
{
	for( unsigned long i=0; i<mRuleCount; i++ )
	{
		if( !strcmp( inName, mRules[i].mName ) )
		{
			if( outExisted )
				*outExisted = true;
			return &mRules[i];
		}
	}
	if( outExisted )
		*outExisted = false;
	if( !inCreate )
		return 0;
	if( mRuleCount >= PRS_MAX_RULES )
	{
		LIB_Errorf( (char*)"CPrsParser::MakeRule: Exceeded maximum rule count" );
		mRuleCount = PRS_MAX_RULES-1;	// (if the client's error function returns: the stock code writes past the array)
	}
	CPrsParseRule* Rule = &mRules[mRuleCount];
	Rule->SetName( inName );
	Rule->mFlags = 0;
	Rule->mIndex = mRuleCount;
	Rule->mLexTag = 0;
	Rule->mProds = 0;
	mRuleCount++;
	return Rule;
}

// feastd_mtdll.lib, PrsMain.obj: ?RuleForLexTag@CPrsParser@FEAST@@QAEPAVCPrsParseRule@2@K@Z (inline in the release library)
CPrsParseRule* CPrsParser::RuleForLexTag( unsigned long inLexTag )
{
	for( unsigned long i=0; i<mRuleCount; i++ )
		if( mRules[i].mLexTag==inLexTag )
			return &mRules[i];
	return 0;
}

// PrsMain.obj: ?PrsRegisterT@CPrsParser@FEAST@@UAE_NPBDKK@Z
bool CPrsParser::PrsRegisterT( const char* inRule, unsigned long inLexTag, unsigned long inNodeTag )
{
	RegisterTerminal( (char*)inRule, inLexTag, inNodeTag, 0 );
	return true;
}

// feastd_mtdll.lib, PrsMain.obj: ?RegisterTerminal@CPrsParser@FEAST@@QAEXPADKKPAX@Z (inline in the release library)
void CPrsParser::RegisterTerminal( char* inRule, unsigned long inLexTag, unsigned long inNodeTag, void* inUnused )
{
	if( !inRule || !inLexTag )
		return;
	bool Existed;
	CPrsParseRule* Rule = MakeRule( inRule, &Existed, true );
	if( Existed )
		LIB_Errorf( (char*)"CPrsParser::RegisterTerminal: Rule \"%s\" already exists; terminal tags cannot share rules (share tags instead)", inRule );
	CPrsParseRule* Other = RuleForLexTag( inLexTag );
	if( Other )
		LIB_Errorf( (char*)"CPrsParser::RegisterTerminal: Rule \"%s\" has same tag as rule \"%s\"", inRule, Other->mName );
	Rule->mFlags |= PRSRULE_Terminal;
	Rule->mLexTag = inLexTag;
	Rule->mNodeTag = inNodeTag;
}

// PrsMain.obj: ?PrsRegisterNT@CPrsParser@FEAST@@UAE_NPBD0K@Z
bool CPrsParser::PrsRegisterNT( const char* inRule, const char* inProduction, unsigned long inNodeTag )
{
	RegisterNonTerminal( (char*)inRule, (char*)inProduction, inNodeTag, 0 );
	return true;
}

// PrsMain.obj: ?InitProductionLexer@CPrsParser@FEAST@@QAEXXZ
// The lexer that reads productions: 'c', "text", names (which may have '!' in them), numbers, and ':'. Any
// other character and blanks are passed over.
void CPrsParser::InitProductionLexer()
{
	if( mProdLexer )
		return;
	mProdLexer = ILexLexer::LexCreate();
	if( !mProdLexer )
		LIB_Errorf( (char*)"CPrsParser::RegisterNonTerminal: Cannot create production lexer" );
	mProdLexer->LexTokenPriority( 0 );
	mProdLexer->LexRegisterToken( 0, "." );
	mProdLexer->LexTokenPriority( 1 );
	mProdLexer->LexRegisterToken( 0, mProdLexer->LexGetStockRegex( LEXREGEX_Whitespace ) );
	mProdLexer->LexRegisterToken( PRODTOK_Char, mProdLexer->LexGetStockRegex( LEXREGEX_Character ) );
	mProdLexer->LexRegisterToken( PRODTOK_String, mProdLexer->LexGetStockRegex( LEXREGEX_String ) );
	mProdLexer->LexRegisterToken( PRODTOK_Identifier, "[a-zA-Z_!]([a-zA-Z_!]|[0-9])*" );
	mProdLexer->LexRegisterToken( PRODTOK_Integer, mProdLexer->LexGetStockRegex( LEXREGEX_DecInteger ) );
	mProdLexer->LexRegisterToken( PRODTOK_Marker, "\\:" );
	mProdLexer->LexFinalize();
}

// PrsMain.obj: ?RegisterNonTerminal@CPrsParser@FEAST@@QAEXPAD0KPAX@Z
// One production of a rule. Its items stay tokens of the production's text until ResolveProductionItemRules.
// With no ":<n>" marker in the production, its first item is the node's first child.
void CPrsParser::RegisterNonTerminal( char* inRule, char* inProduction, unsigned long inNodeTag, void* inUnused )
{
	static SLexToken token;
	static SLexToken tempTokens[PRS_MAX_PROD_ITEMS];
	static unsigned long tempAstIndices[PRS_MAX_PROD_ITEMS];

	InitProductionLexer();
	if( !inRule || !inProduction )
		return;

	CPrsParseRule* Rule = MakeRule( inRule, 0, true );
	if( Rule->mFlags & PRSRULE_Terminal )
		LIB_Errorf( (char*)"CPrsParser::RegisterNonTerminal: Rule \"%s\" is used by a terminal", inRule );

	CPrsParseProd* Prod = (CPrsParseProd*)LIB_ClientMalloc( sizeof(CPrsParseProd) );
	Prod->mNext = 0;
	Prod->mRule = Rule;
	Prod->mItemCount = 0;
	Prod->mText = PrsCopyString( inProduction );
	Prod->mItemTokens = 0;
	Prod->mItemRules = 0;
	Prod->mAstIndices = 0;
	Prod->mNodeTag = inNodeTag;

	mProdLexer->LexSetText( Prod->mText, 0, 0, 0 );
	bool HasMarker = false;
	while( mProdLexer->LexGetToken( &token, true ) )
	{
		if( token.mTag==PRODTOK_Marker )
		{
			if( !Prod->mItemCount )
				LIB_Errorf( (char*)"CPrsParser::RegisterNonTerminal: Rule \"%s\" has a production with an invalid AST marker", inRule );
			if( mProdLexer->LexGetToken( &token, true )!=PRODTOK_Integer )
				LIB_Errorf( (char*)"CPrsParser::RegisterNonTerminal: Rule \"%s\" has a production with an invalid AST marker", inRule );
			char Number[256];
			sprintf( Number, "%.*s", (int)(token.mLexemeLen<255 ? token.mLexemeLen : 255), token.mLexeme ? token.mLexeme : "" );
			if( Prod->mItemCount )		// (the stock code writes in front of the array when the marker comes first and the error function returns)
				tempAstIndices[Prod->mItemCount-1] = (unsigned long)atoi( Number );
			HasMarker = true;
		}
		else if( Prod->mItemCount<PRS_MAX_PROD_ITEMS )	// (the stock code has no limit: 256 items is the size of its arrays)
		{
			tempTokens[Prod->mItemCount] = token;
			tempAstIndices[Prod->mItemCount] = 0;
			Prod->mItemCount++;
		}
	}
	if( !Prod->mItemCount )
		LIB_Errorf( (char*)"CPrsParser::RegisterNonTerminal: Rule \"%s\" has production with no valid items", inRule );

	Prod->mItemTokens = (SLexToken*)LIB_ClientMalloc( Prod->mItemCount * sizeof(SLexToken) );
	Prod->mAstIndices = (unsigned long*)LIB_ClientMalloc( Prod->mItemCount * sizeof(unsigned long) );
	for( unsigned long i=0; i<Prod->mItemCount; i++ )
	{
		Prod->mItemTokens[i] = tempTokens[i];
		Prod->mAstIndices[i] = tempAstIndices[i];
	}
	if( !HasMarker && Prod->mItemCount )
		Prod->mAstIndices[0] = 1;

	Prod->mNext = Rule->mProds;
	Rule->mProds = Prod;
}

// PrsMain.obj: ?PrsSetRuleAlias@CPrsParser@FEAST@@UAE_NPBD0@Z
bool CPrsParser::PrsSetRuleAlias( const char* inRule, const char* inAlias )
{
	if( !inRule )
		return false;
	bool Existed;
	CPrsParseRule* Rule = MakeRule( (char*)inRule, &Existed, false );
	if( !Rule )
		return false;
	Rule->SetAlias( (char*)inAlias );
	return true;
}

/*-----------------------------------------------------------------------------
	CPrsParser: building.
-----------------------------------------------------------------------------*/

// PrsMain.obj: ?PrsBuild@CPrsParser@FEAST@@UAE_NXZ
bool CPrsParser::PrsBuild()
{
	if( mBuilt )
		return false;
	FinalizeParser( (char*)"start" );
	return true;
}

// feastd_mtdll.lib, PrsMain.obj: ?FinalizeParser@CPrsParser@FEAST@@QAEXPAD@Z (inline in PrsBuild in the release library)
// The grammar is "!start" = the start rule followed by the end of the input, or the end of the input alone.
void CPrsParser::FinalizeParser( char* inStartRule )
{
	char Production[256];
	RegisterNonTerminal( (char*)"!start", (char*)"!eoi", 0, 0 );
	sprintf( Production, "%s !eoi", inStartRule );
	RegisterNonTerminal( (char*)"!start", Production, 0, 0 );
	ResolveProductionItemRules();
	GenerateStates();
	mLexer->LexFinalize();
	mBuilt = true;
}

// PrsMain.obj: ?ResolveProductionItemRules@CPrsParser@FEAST@@QAEXXZ
// Every item of every production becomes a rule. A 'c' or "text" item is a terminal of its own, made here on
// first use: its name is '$' and the text as a regular expression (operators escaped), its lexer token that
// expression at the highest priority.
void CPrsParser::ResolveProductionItemRules()
{
	static char buf[0x400];
	static char namebuf[0x100];
	static const char* literals = "|*+?()[]^-\\.";

	for( unsigned long r=0; r<mRuleCount; r++ )
	{
		for( CPrsParseProd* Prod=mRules[r].mProds; Prod; Prod=Prod->mNext )
		{
			if( Prod->mItemRules )
				continue;	// (resolved by an earlier build; the stock code can only be built once)
			Prod->mItemRules = (CPrsParseRule**)LIB_ClientMalloc( Prod->mItemCount * sizeof(CPrsParseRule*) );
			for( unsigned long i=0; i<Prod->mItemCount; i++ )
			{
				SLexToken* Item = &Prod->mItemTokens[i];
				bool Existed;
				sprintf( buf, "%.*s", (int)(Item->mLexemeLen<sizeof(buf)-1 ? Item->mLexemeLen : sizeof(buf)-1), Item->mLexeme );
				if( Item->mLexeme[0]!='\'' && Item->mLexeme[0]!='\"' )
				{
					Prod->mItemRules[i] = MakeRule( buf, &Existed, false );
					if( !Existed )
						LIB_Errorf( (char*)"CPrsParser::ResolveProductionItemRules: Unknown terminal/nonterminal \"%s\"", buf );
					continue;
				}

				if( buf[0]=='\'' )
				{
					namebuf[0] = '$';
					namebuf[1] = '\\';
					namebuf[2] = buf[1];
					namebuf[3] = 0;
				}
				else
				{
					namebuf[0] = '$';
					char* Dest = namebuf+1;
					for( char* Src=buf+1; *Src && *Src!='\"' && Dest<namebuf+sizeof(namebuf)-3; Src++ )
					{
						for( const char* Lit=literals; *Lit; Lit++ )
						{
							if( *Src==*Lit )
							{
								*Dest++ = '\\';
								break;
							}
						}
						*Dest++ = *Src;
					}
					*Dest = 0;
				}

				CPrsParseRule* Rule = MakeRule( namebuf, &Existed, false );
				if( !Existed )
				{
					RegisterTerminal( namebuf, PRS_LEXTAG_NEWLITERAL, 0, 0 );
					Rule = MakeRule( namebuf, 0, false );
					Rule->mLexTag = Rule->mIndex | PRS_LEXTAG_LITERAL;
					Rule->mFlags |= PRSRULE_Literal;
					unsigned char Priority = mLexer->LexTokenPriority( 0xff );
					if( !mLexer->LexRegisterToken( Rule->mLexTag, namebuf+1 ) )
						LIB_Errorf( (char*)"CPrsParser::ResolveProductionItemRules: RegisterToken failure on \"%s\", tag %d", namebuf+1, (int)Rule->mLexTag );
					mLexer->LexTokenPriority( Priority );
				}
				Prod->mItemRules[i] = Rule;
				sprintf( buf, "%.*s", (int)(Item->mLexemeLen<sizeof(buf)-1 ? Item->mLexemeLen : sizeof(buf)-1), Item->mLexeme );
				Rule->SetOrgName( buf );
			}
			LIB_ClientFree( Prod->mItemTokens );
			Prod->mItemTokens = 0;
			LIB_ClientFree( Prod->mText );
			Prod->mText = 0;
		}
	}
}

// PrsMain.obj: ?GenerateStates@CPrsParser@FEAST@@QAEXXZ
// The LR(0) item sets. State 0 holds the productions of "!start"; each state is closed (the productions of the
// rule after each position are added), its items are grouped by the rule after their position, and each group,
// advanced by one place, is another state: one that exists and has those items, or a new one.
void CPrsParser::GenerateStates()
{
	CPrsParseRule* StartRule = MakeRule( (char*)"!start", 0, false );
	if( !StartRule )
	{
		LIB_Errorf( (char*)"CPrsParser::GenerateStates: No start rule" );
		return;		// (the stock code goes on through the null pointer)
	}

	CPrsParseState* First = new(this,mRuleCount) CPrsParseState;
	StartRule->mFlags |= PRSRULE_Closed;
	for( CPrsParseProd* Prod=StartRule->mProds; Prod; Prod=Prod->mNext )
	{
		CPrsParseStateProd* Item = new(this,mRuleCount) CPrsParseStateProd;
		Item->mProd = Prod;
		Item->mDot = 0;
		Item->mMark = 0;
		Item->mNext = First->mProds;
		First->mProds = Item;
	}

	unsigned long Done = 0;
	while( mStateCount!=Done )
	{
		unsigned long Index = Done;
		Done = mStateCount;
		for( ; Index<Done; Index++ )
		{
			CPrsParseState* State = &mStates[Index];

			// Close the state.
			bool Added;
			do
			{
				Added = false;
				for( CPrsParseStateProd* Item=State->mProds; Item; Item=Item->mNext )
				{
					if( Item->mMark!=0 )
						continue;
					Item->mMark = 1;
					if( Item->mDot==Item->mProd->mItemCount )
						continue;
					CPrsParseRule* Rule = Item->mProd->mItemRules[Item->mDot];
					if( Rule->mFlags & PRSRULE_Closed )
						continue;
					Rule->mFlags |= PRSRULE_Closed;
					for( CPrsParseProd* Prod=Rule->mProds; Prod; Prod=Prod->mNext )
					{
						CPrsParseStateProd* New = new(this,mRuleCount) CPrsParseStateProd;
						New->mProd = Prod;
						New->mMark = 0;
						New->mDot = 0;
						New->mNext = State->mProds;
						State->mProds = New;
						Added = true;
					}
				}
			} while( Added );
			for( unsigned long r=0; r<mRuleCount; r++ )
				mRules[r].mFlags &= ~PRSRULE_Closed;

			// Group the items by the rule after their position: 0 for those at their end, 1 and up for the others.
			for( CPrsParseStateProd* Item=State->mProds; Item; Item=Item->mNext )
				Item->mMark = -1;
			long Groups = 1;
			bool Changed;
			do
			{
				Changed = false;
				for( CPrsParseStateProd* Item=State->mProds; Item; Item=Item->mNext )
				{
					if( Item->mMark>=0 )
						continue;
					Changed = true;
					if( Item->mDot==Item->mProd->mItemCount )
					{
						Item->mMark = 0;
						continue;
					}
					for( CPrsParseStateProd* Other=State->mProds; Other; Other=Other->mNext )
					{
						if( Other->mMark>0 && Item->mProd->mItemRules[Item->mDot]==Other->mProd->mItemRules[Other->mDot] )
						{
							Item->mMark = Other->mMark;
							break;
						}
					}
					if( Item->mMark<0 )
						Item->mMark = Groups++;
				}
			} while( Changed );

			// The state each group leads to.
			State->mGrouped = true;
			for( long Group=1; Group<Groups; Group++ )
			{
				CPrsParseState* Target = 0;
				CPrsParseRule* TransRule = 0;
				for( CPrsParseStateProd* Item=State->mProds; Item; Item=Item->mNext )
				{
					if( Item->mMark==Group )
					{
						TransRule = Item->mProd->mItemRules[Item->mDot];
						break;
					}
				}
				if( !TransRule )
				{
					LIB_Errorf( (char*)"CPrsParser::GenerateStates: No TransRule" );
					continue;
				}
				for( unsigned long i=0; i<mStateCount; i++ )
				{
					if( mStates[i].Matches( *State, (int)Group, 1 ) )
					{
						Target = &mStates[i];
						break;
					}
				}
				if( !Target )
				{
					Target = new(this,mRuleCount) CPrsParseState;
					for( CPrsParseStateProd* Item=State->mProds; Item; Item=Item->mNext )
					{
						if( Item->mMark==Group )
						{
							CPrsParseStateProd* New = new(this,mRuleCount) CPrsParseStateProd;
							New->mProd = Item->mProd;
							New->mDot = Item->mDot + 1;
							New->mMark = 0;
							New->mNext = Target->mProds;
							Target->mProds = New;
						}
					}
				}
				if( !Target->mProds )
					LIB_Errorf( (char*)"CPrsParser::GenerateStates: No production to link on" );
				State->mGotos[TransRule->mIndex] = Target;
			}
			State->mGrouped = false;
			for( CPrsParseStateProd* Item=State->mProds; Item; Item=Item->mNext )
				Item->mMark = 0;
		}
	}

	for( unsigned long i=0; i<mStateCount; i++ )
		mStates[i].SortStateProductions();
}

/*-----------------------------------------------------------------------------
	CPrsParser: parsing.
-----------------------------------------------------------------------------*/

// PrsMain.obj: ?PrsExecute@CPrsParser@FEAST@@UAEPAVIPrsNode@2@PBDK@Z
IPrsNode* CPrsParser::PrsExecute( const char* inText, unsigned long inTabSpacing )
{
	TDatArray<CPrsCSTNode*> Nodes( 0 );
	CPrsCSTNode* Root = Parse( (char*)inText, inTabSpacing, mLastError, &mErrorLine, &mErrorColumn, Nodes );
	CPrsASTNode* Result = 0;
	if( Root )
		Result = Root->NodeGetASTNode();

	// The concrete tree has done its work: every node of it is in the array.
	for( unsigned long i=0; i<Nodes.GetCount(); i++ )
	{
		Nodes[i]->mFirstChild = 0;
		Nodes[i]->NodeDestroy();
	}
	return Result;
}

// feastd_mtdll.lib, PrsMain.obj: ?DestroyParseNode@CPrsParser@FEAST@@QAEXPAVCPrsCSTNode@2@@Z (inline in the release library)
// Takes a node of an abandoned try out of the tree (the node itself is freed with all others, by PrsExecute).
void CPrsParser::DestroyParseNode( CPrsCSTNode* inNode )
{
	CPrsCSTNode* Prev = 0;
	if( inNode->mParent )
	{
		for( CPrsCSTNode* Node=inNode->mParent->mFirstChild; Node && Node!=inNode; Node=Node->mNext )
			Prev = Node;
		if( !Prev && inNode!=inNode->mParent->mFirstChild )
			LIB_Errorf( (char*)"DestroyParseNode: Badly formed node tree\n" );
	}
	if( !Prev )
	{
		if( inNode->mParent && inNode->mParent->mFirstChild==inNode )
			inNode->mParent->mFirstChild = inNode->mNext;
	}
	else
		Prev->mNext = inNode->mNext;
	for( CPrsCSTNode* Node=inNode->mFirstChild; Node; Node=Node->mNext )
		Node->mParent = 0;
}

// What is said when the parse cannot go on: the token found and the rules with an alias that could have come.
static void PrsReportError( CPrsParser* inParser, CPrsParseState* inState, SLexToken& inToken, char* outError, unsigned long* outLine, unsigned long* outColumn )
{
	if( !outError )
		return;
	sprintf( outError, "Found \"%.*s\"", (int)inToken.mLexemeLen, inToken.mLexeme );
	int Count = 0;
	for( unsigned long r=0; r<inParser->mRuleCount; r++ )
	{
		if( inState->mGotos[r] && inParser->mRules[r].mAlias )
		{
			if( !Count )
				sprintf( outError + strlen(outError), ", expecting %s", inParser->mRules[r].mAlias );
			else
				sprintf( outError + strlen(outError), ", %s", inParser->mRules[r].mAlias );
			Count++;
		}
	}
	if( outLine )
		*outLine = inToken.mTextLine + 1;
	if( outColumn )
		*outColumn = inToken.mTextColumn + 1;
}

// PrsMain.obj: ?Parse@CPrsParser@FEAST@@QAEPAVCPrsCSTNode@2@PADK0PAK1AAV?$TDatArray@PAVCPrsCSTNode@FEAST@@@2@@Z
// The parse. Returns the concrete node of the start rule with its abstract trees made, or null with the error
// in outError. Every concrete node made, also on abandoned tries, is added to ioNodes.
CPrsCSTNode* CPrsParser::Parse( char* inText, unsigned long inTabSpacing, char* outError, unsigned long* outLine, unsigned long* outColumn, TDatArray<CPrsCSTNode*>& ioNodes )
{
	// Where a parse is: the stack of states with the node each one came from, what is left of the text, and the
	// reduction to do next if one is decided. Copies of it are the choices the parse can come back to.
	struct parsePosition_t
	{
		unsigned long			mCount;			// the stack's depth (in the constructor: its capacity)
		int*					mStates;
		CPrsCSTNode**			mNodes;
		CPrsParseStateProd*		mReduce;
		char*					mText;
		unsigned long			mLine;
		unsigned long			mColumn;
		parsePosition_t*		mNextAlt;
		CPrsCSTNode*			mCreated;		// the nodes made since the last copy was taken
		unsigned long			mTokenCount;	// tokens shifted

		parsePosition_t( unsigned long inCount, int* inStates, CPrsCSTNode** inNodes, CPrsParseStateProd* inReduce, char* inText, unsigned long inLine, unsigned long inColumn )
		{
			mCount = inCount;
			mStates = (int*)LIB_ClientMalloc( mCount * sizeof(int) );
			if( inStates )
				memcpy( mStates, inStates, mCount * sizeof(int) );
			mNodes = (CPrsCSTNode**)LIB_ClientMalloc( mCount * sizeof(CPrsCSTNode*) );
			if( inNodes )
				memcpy( mNodes, inNodes, mCount * sizeof(CPrsCSTNode*) );
			mReduce = inReduce;
			mText = inText;
			mLine = inLine;
			mColumn = inColumn;
			mNextAlt = 0;
			mCreated = 0;
			mTokenCount = 0;
		}
		parsePosition_t( const parsePosition_t& inOther )
		{
			CopyFrom( inOther, true );
		}
		parsePosition_t& operator=( const parsePosition_t& inOther )
		{
			CopyFrom( inOther, false );
			return *this;
		}
		~parsePosition_t()
		{
			if( mStates )
				LIB_ClientFree( mStates );
			if( mNodes )
				LIB_ClientFree( mNodes );
		}
		// (A copy has room for the depth of the stack it copies, no more: only the position the parse works
		// in has the full stack, and it is only ever assigned to.)
		void CopyFrom( const parsePosition_t& inOther, bool inAllocate )
		{
			mCount = inOther.mCount;
			if( inAllocate )
				mStates = (int*)LIB_ClientMalloc( mCount * sizeof(int) );
			memcpy( mStates, inOther.mStates, mCount * sizeof(int) );
			if( inAllocate )
				mNodes = (CPrsCSTNode**)LIB_ClientMalloc( mCount * sizeof(CPrsCSTNode*) );
			memcpy( mNodes, inOther.mNodes, mCount * sizeof(CPrsCSTNode*) );
			mReduce = inOther.mReduce;
			mText = inOther.mText;
			mLine = inOther.mLine;
			mColumn = inOther.mColumn;
			mNextAlt = 0;
			mCreated = inOther.mCreated;
			mTokenCount = inOther.mTokenCount;
		}
		static void* operator new( size_t inSize ) { return LIB_ClientMalloc( (unsigned long)inSize ); }
		static void operator delete( void* inPtr ) { LIB_ClientFree( inPtr ); }
	};

	CPrsParseRule* StartRule = MakeRule( (char*)"!start", 0, false );
	if( !StartRule )
		LIB_Errorf( (char*)"CPrsParser::Parse: No start rule" );
	if( !mBuilt )
		FinalizeParser( (char*)"start" );

	parsePosition_t* Alts = 0;
	long AltCount = 0;
	parsePosition_t Cur( PRS_MAX_STACK, 0, 0, 0, inText, 0, 0 );
	Cur.mStates[0] = 0;
	Cur.mNodes[0] = 0;
	Cur.mCount = 1;

	SLexToken Token;
	Token.mTag = 0; Token.mLexeme = 0; Token.mLexemeLen = 0;
	Token.mTextLine = 0; Token.mTextColumn = 0;		// (not set in the stock code: an error at the very start reports what was on the stack)

	for( ;; )
	{
		// Choices older than the lookahead are given up.
		if( Alts && mLookAhead!=(unsigned long)-1 )
		{
			parsePosition_t* Prev = 0;
			parsePosition_t* Alt = Alts;
			for( ; Alt && Cur.mTokenCount<=Alt->mTokenCount+mLookAhead; Alt=Alt->mNextAlt )
				Prev = Alt;
			if( Alt )
			{
				if( !Prev )
					Alts = 0;
				else
					Prev->mNextAlt = 0;
				while( Alt )
				{
					parsePosition_t* Next = Alt->mNextAlt;
					delete Alt;
					AltCount--;
					Alt = Next;
				}
			}
		}

		// The next token. (After a reduction it is the same one, read again.)
		mLexer->LexSetText( Cur.mText, Cur.mLine, Cur.mColumn, inTabSpacing );
		bool Caught = false;
		unsigned long Tag = 0;
		try
		{
			Tag = mLexer->LexGetToken( &Token, true );
		}
		catch( XLibException& Exception )
		{
			// An intercept function of the application gave up.
			if( outLine )
				*outLine = Token.mTextLine + 1;
			if( outColumn )
				*outColumn = Token.mTextColumn + 1;
			if( outError )
				sprintf( outError, "%s", Exception.LibExceptionGetText() );	// (the stock code passes the text as the format)
			Caught = true;
		}
		if( Caught )
		{
			while( Alts )	// (left allocated by the stock code)
			{
				parsePosition_t* Next = Alts->mNextAlt;
				delete Alts;
				Alts = Next;
			}
			return 0;
		}
		if( !Tag )
		{
			Token.mTag = MakeRule( (char*)"!eoi", 0, false )->mLexTag;
			Token.mLexeme = (char*)"(eoi)";
			Token.mLexemeLen = 5;
		}
		CPrsParseRule* TokenRule = RuleForLexTag( Token.mTag );
		if( !TokenRule )
		{
			LIB_Errorf( (char*)"CPrsParser::Parse: No rule matching terminal tag %d", (int)Token.mTag );
			while( Alts )	// (if the client's error function returns: the stock code goes on through the null pointer)
			{
				parsePosition_t* Next = Alts->mNextAlt;
				delete Alts;
				Alts = Next;
			}
			return 0;
		}

		CPrsParseState* State = &mStates[ Cur.mStates[Cur.mCount-1] ];
		CPrsParseState* Target = 0;

		if( !Cur.mReduce )
		{
			// Decide: shift the token, or reduce by a production the state has at its end.
			Target = State->mGotos[TokenRule->mIndex];
			bool CanShift = Target!=0;
			long Complete = 0;
			for( CPrsParseStateProd* Item=State->mProds; Item; Item=Item->mNext )
			{
				if( Item->mDot==Item->mProd->mItemCount )
				{
					Complete++;
					Cur.mReduce = Item;
				}
			}
			bool CanReduce = Cur.mReduce!=0;

			if( ((CanShift && CanReduce) || Complete>1) && mLookAhead!=0 )
			{
				// Remember the choices not taken now. (Of several reductions the last item of the list is never
				// remembered, and the one taken now is when it is not that last item: stock.)
				if( Complete>1 )
				{
					for( CPrsParseStateProd* Item=State->mProds; Item && Item->mNext; Item=Item->mNext )
					{
						if( Item->mDot==Item->mProd->mItemCount )
						{
							parsePosition_t* Alt = new parsePosition_t( Cur );
							Alt->mReduce = Item;
							Alt->mNextAlt = Alts;
							Alts = Alt;
							AltCount++;
							Cur.mCreated = 0;
						}
					}
				}
				if( CanShift && CanReduce )
				{
					parsePosition_t* Alt = new parsePosition_t( Cur );
					Alt->mReduce = Cur.mReduce;
					Alt->mNextAlt = Alts;
					Alts = Alt;
					AltCount++;
					Cur.mCreated = 0;
				}
			}

			if( !CanShift && !CanReduce )
			{
				// Stuck.
				if( !AltCount )
				{
					PrsReportError( this, State, Token, outError, outLine, outColumn );
					return 0;
				}
				// Go back to the last choice: what was built since is taken apart.
				for( CPrsCSTNode* Node=Cur.mCreated; Node; )
				{
					CPrsCSTNode* Next = Node->mCreated;
					DestroyParseNode( Node );
					Node = Next;
				}
				Cur = *Alts;
				parsePosition_t* Next = Alts->mNextAlt;
				delete Alts;
				Alts = Next;
				AltCount--;
				continue;
			}
			if( CanShift )
				Cur.mReduce = 0;
		}

		if( Cur.mCount>=PRS_MAX_STACK )
		{
			// (The stock code has no such test and writes past its stack.)
			LIB_Errorf( (char*)"CPrsParser::Parse: Stack overflow" );
			while( Alts )
			{
				parsePosition_t* Next = Alts->mNextAlt;
				delete Alts;
				Alts = Next;
			}
			return 0;
		}

		if( !Cur.mReduce )
		{
			// Shift: the token becomes a node on the stack.
			Cur.mText = mLexer->LexGetText( &Cur.mLine, &Cur.mColumn );
			Cur.mTokenCount++;
			CPrsCSTNode* Node = new CPrsCSTNode;
			ioNodes.AddItem( Node );
			Node->mParent = 0;
			Node->mFirstChild = 0;
			Node->mNext = 0;
			Node->mToken = Token;
			Node->mProd = 0;
			Node->mRule = TokenRule;
			Node->mCreated = Cur.mCreated;
			Cur.mCreated = Node;
			Cur.mNodes[Cur.mCount] = Node;
			Cur.mStates[Cur.mCount] = (int)(Target - mStates);
		}
		else
		{
			// Reduce: the production's items leave the stack and become the children of one node.
			CPrsParseProd* Prod = Cur.mReduce->mProd;
			unsigned long Items = Cur.mReduce->mDot;
			Cur.mCount -= Items;
			State = &mStates[ Cur.mStates[Cur.mCount-1] ];
			if( Prod->mRule==StartRule )
			{
				// Done.
				while( Alts )
				{
					parsePosition_t* Next = Alts->mNextAlt;
					delete Alts;
					Alts = Next;
				}
				CPrsCSTNode* Root = Cur.mNodes[1];
				RecursiveFireEvents( Root );
				return Root;
			}
			Target = State->mGotos[Prod->mRule->mIndex];
			if( !Target )
			{
				// (No going back from here in the stock code either.)
				PrsReportError( this, State, Token, outError, outLine, outColumn );
				while( Alts )
				{
					parsePosition_t* Next = Alts->mNextAlt;
					delete Alts;
					Alts = Next;
				}
				return 0;
			}
			CPrsCSTNode* Node = new CPrsCSTNode;
			ioNodes.AddItem( Node );
			Node->mParent = 0;
			Node->mFirstChild = 0;
			Node->mNext = 0;
			Node->mToken.mTag = 0;
			Node->mToken.mLexeme = (char*)"";
			Node->mToken.mLexemeLen = 0;
			Node->mToken.mTextColumn = 0;
			Node->mToken.mTextLine = 0;
			Node->mProd = Prod;
			Node->mRule = Prod->mRule;
			Node->mCreated = Cur.mCreated;
			Cur.mCreated = Node;
			Node->mFirstChild = Cur.mNodes[Cur.mCount];
			unsigned long i;
			for( i=Cur.mCount; i<Cur.mCount-1+Items; i++ )
			{
				Cur.mNodes[i]->mParent = Node;
				Cur.mNodes[i]->mNext = Cur.mNodes[i+1];
			}
			Cur.mNodes[i]->mParent = Node;
			Cur.mNodes[i]->mNext = 0;
			Cur.mNodes[Cur.mCount] = Node;
			Cur.mStates[Cur.mCount] = (int)(Target - mStates);
			Cur.mReduce = 0;
		}
		Cur.mCount++;
	}
}

// PrsMain.obj: ?RecursiveFireEvents@CPrsParser@FEAST@@QAEXPAVCPrsCSTNode@2@@Z
// The abstract tree of a concrete node, children first. A terminal with a node tag gives a node with its
// token. A production gives a node of its tag whose children are the trees of its marked items, at the places
// the markers say; a production without a tag gives the tree of the item marked 1. (Trees of items that are
// not marked are not freed: stock.)
void CPrsParser::RecursiveFireEvents( CPrsCSTNode* inNode )
{
	CPrsParseRule* Rule = inNode->mRule;
	CPrsParseProd* Prod = inNode->mProd;

	for( CPrsCSTNode* Child=inNode->mFirstChild; Child; Child=Child->NodeGetNext() )
		RecursiveFireEvents( Child );

	if( !Prod )
	{
		if( !Rule || !Rule->mNodeTag || !inNode->NodeGetToken() )
		{
			inNode->NodeSetASTNode( inNode->mFirstChild ? inNode->mFirstChild->NodeGetASTNode() : 0 );
		}
		else
		{
			CPrsASTNode* Node = new CPrsASTNode;
			Node->mTag = Rule->mNodeTag;
			Node->mToken = *inNode->NodeGetToken();
			inNode->NodeSetASTNode( Node );
		}
		return;
	}

	CPrsASTNode* Slots[PRS_MAX_AST_SLOTS];
	for( int i=0; i<PRS_MAX_AST_SLOTS; i++ )
		Slots[i] = 0;
	unsigned long Item = 0;
	for( CPrsCSTNode* Child=inNode->mFirstChild; Child; Child=Child->NodeGetNext() )
	{
		unsigned long Place = Prod->mAstIndices[Item];
		if( Place && Place<=PRS_MAX_AST_SLOTS )		// (the stock code has no upper limit and writes past its array)
			Slots[Place-1] = Child->NodeGetASTNode();
		Item++;
	}

	if( !Prod->mNodeTag )
	{
		inNode->NodeSetASTNode( Slots[0] );
		return;
	}

	unsigned long Count = 0;
	for( int i=PRS_MAX_AST_SLOTS-1; i>=0; i-- )
	{
		if( Slots[i] )
		{
			Count = i+1;
			break;
		}
	}
	CPrsASTNode* Node = new CPrsASTNode;
	Node->mTag = Prod->mNodeTag;
	Node->mChildCount = Count;
	Node->mChildren = (CPrsASTNode**)LIB_ClientMalloc( Count * sizeof(CPrsASTNode*) );
	for( unsigned long i=0; i<Count; i++ )
	{
		if( Slots[i] )
			Slots[i]->mParent = Node;
		Node->mChildren[i] = Slots[i];
	}
	inNode->NodeSetASTNode( Node );
}

} // namespace FEAST
