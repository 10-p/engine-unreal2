/*=============================================================================
	GlmLipsync.cpp: lip sync curves (part 5 of the rewrite): RGemLipsyncCurve
	and the FEAST lexer the curves' source text is read with, written from
	the stock GlmLib.dll; each function names the stock function it is.
	Declarations: GlmLipsync.h.
=============================================================================*/

#include "GlmScriptsPrivate.h"
#include "feast.h"

namespace GLM
{

/*-----------------------------------------------------------------------------
	RGemLipsyncCurve.
-----------------------------------------------------------------------------*/

// (Stock: inline in StaticNew 0x10156e40.)
RGemLipsyncCurve::RGemLipsyncCurve()
{}
// (Stock 0x101562e0.)
RGemLipsyncCurve::~RGemLipsyncCurve()
{}
GLM_HOOK_SYM( 0x101562e0, "??1RGemLipsyncCurve@GLM@@UAE@XZ" )
GLM_HOOK( 0x10156340, FScriptDeleter<RGemLipsyncCurve>::Delete )

// (Stock 0x10156260.)
void* RGemLipsyncCurve::operator new( size_t Size )
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemLipsyncCurve) );
	memset( Memory, 0, sizeof(RGemLipsyncCurve) );
	return Memory;
}
// (Stock 0x10156290.)
void RGemLipsyncCurve::operator delete( void* Memory )
{
	MEM_GetAlloc()->MemFree( Memory );
}
// (Stock 0x101562b0.)
GlmUnsignedLong RGemLipsyncCurve::StaticGetClassFlags()	{ return 0; }

// (Stock 0x10156e40.)
RGemLipsyncCurve* RGemLipsyncCurve::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemLipsyncCurve) );
	memset( Memory, 0, sizeof(RGemLipsyncCurve) );
	return Memory ? GlmConstruct<RGemLipsyncCurve>( Memory ) : 0;
}
GLM_HOOK( 0x10156e40, RGemLipsyncCurve::StaticNew )

// (Stock 0x1015ab00, in part 6's range.)
void RGemLipsyncCurve::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemLipsyncCurve";
	StaticGetClass()->mDataClass = RGemLipsyncCurveData::StaticGetClass();
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x9f;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Lipsync Curve";
	StaticGetClass()->mDescription = "These objects contain a function curve applied to a set of\nviseme frames at runtime, for lip-syncing.\n";
}
GLM_HOOK( 0x1015ab00, RGemLipsyncCurve::StaticClassInit )

// (Stock 0x1015ad70, in part 6's range.)
RGemObjectClass* RGemLipsyncCurve::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RGemObjectClass::StaticNew();
		sClass->ClassInit( "RGemLipsyncCurve", RGemObject::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemObject::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x1015ad70, RGemLipsyncCurve::StaticGetClass )

// (Stock 0x1015ca60, in part 6's range.)
RClass* RGemLipsyncCurve::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x1015ca60, "?GetClass@RGemLipsyncCurve@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x101562f0.)
bool RGemLipsyncCurve::GemObjAttributeGet( GlmUnsignedLong Attr )	{ return true; }
// (Stock 0x10156300.)
bool RGemLipsyncCurve::GemObjAttributeSet( GlmUnsignedLong Attr )	{ return true; }
GLM_HOOK_SYM( 0x101562f0, "?GemObjAttributeGet@RGemLipsyncCurve@GLM@@UAE_NK@Z" )
GLM_HOOK_SYM( 0x10156300, "?GemObjAttributeSet@RGemLipsyncCurve@GLM@@UAE_NK@Z" )

// (Stock 0x10156eb0: read-only attributes, user flag 0x10.)
void RGemLipsyncCurve::GemObjInitAttributes()
{
	IGemAttrTable* Attrs = mAttributes;
	if( !Attrs->AttrFind( "TextLength", 0 ) )
		Attrs->AttrSetInt( Attrs->AttrAdd( "TextLength", 0 ), 0 );
	if( GlmUnsignedLong Attr = Attrs->AttrFind( "TextLength", 0 ) )
		Attrs->AttrSetUser( Attr, Attrs->AttrGetUser( Attr ) | 0x10 );
	if( !Attrs->AttrFind( "PlayRate", 0 ) )
		Attrs->AttrSetFloat( Attrs->AttrAdd( "PlayRate", 0 ), 1.f );
	if( GlmUnsignedLong Attr = Attrs->AttrFind( "PlayRate", 0 ) )
		Attrs->AttrSetUser( Attr, Attrs->AttrGetUser( Attr ) | 0x10 );
	if( !Attrs->AttrFind( "FrameCount", 0 ) )
		Attrs->AttrSetInt( Attrs->AttrAdd( "FrameCount", 0 ), 0 );
	if( GlmUnsignedLong Attr = Attrs->AttrFind( "FrameCount", 0 ) )
		Attrs->AttrSetUser( Attr, Attrs->AttrGetUser( Attr ) | 0x10 );
	if( !Attrs->AttrFind( "SrcFileName", 0 ) )
		Attrs->AttrSetString( Attrs->AttrAdd( "SrcFileName", 0 ), 0 );
	if( GlmUnsignedLong Attr = Attrs->AttrFind( "SrcFileName", 0 ) )
		Attrs->AttrSetUser( Attr, Attrs->AttrGetUser( Attr ) | 0x10 );
}
GLM_HOOK_SYM( 0x10156eb0, "?GemObjInitAttributes@RGemLipsyncCurve@GLM@@UAEXXZ" )

/*-----------------------------------------------------------------------------
	The lexer of a curve's source text: numbers, names and minus signs.
-----------------------------------------------------------------------------*/

#if GLM_HYBRID
static FEAST::ILibClient* LipsyncFeastSetClient( FEAST::ILibClient* Client )
{
	return ((FEAST::ILibClient* (__cdecl*)( FEAST::ILibClient* ))GlmStock( 0x101c6510 ))( Client );
}
static FEAST::ILexLexer* LipsyncFeastLexCreate()
{
	return ((FEAST::ILexLexer* (__cdecl*)())GlmStock( 0x101c2eb0 ))();
}
#else
static FEAST::ILibClient* LipsyncFeastSetClient( FEAST::ILibClient* Client )	{ return FEAST::LIB_SetClient( Client ); }
static FEAST::ILexLexer* LipsyncFeastLexCreate()								{ return FEAST::ILexLexer::LexCreate(); }
#endif
GLM_API FEAST::ILibClient* SCR_FeastGetClient();

enum
{
	LIPTOK_Integer	= 1,
	LIPTOK_Float	= 2,
	LIPTOK_Name		= 3,
	LIPTOK_Minus	= 4,
};

GLM_VAR( FEAST::ILexLexer*, GLipsyncLexer, 0x102b73e8 )
GLM_VAR( char[64], GLipsyncIntText, 0x102b73f0 )
GLM_VAR( char[64], GLipsyncFloatText, 0x102b7430 )
GLM_VAR( char[256], GLipsyncNameText, 0x102b7470 )

// (Stock 0x10155f90.)
FEAST::ILexLexer* GEM_LipsyncLexer()
{
	if( !GLipsyncLexer() )
	{
		FEAST::ILibClient* OldClient = LipsyncFeastSetClient( SCR_FeastGetClient() );
		FEAST::ILexLexer* Lexer = GLipsyncLexer() = LipsyncFeastLexCreate();
		Lexer->LexCaseSensitivity( false );
		Lexer->LexTokenPriority( 0 );
		Lexer->LexRegisterToken( 0, "." );
		Lexer->LexTokenPriority( 1 );
		Lexer->LexRegisterToken( 0, Lexer->LexGetStockRegex( FEAST::LEXREGEX_Whitespace ) );
		Lexer->LexRegisterToken( LIPTOK_Integer, Lexer->LexGetStockRegex( FEAST::LEXREGEX_DecInteger ) );
		Lexer->LexRegisterToken( LIPTOK_Float, Lexer->LexGetStockRegex( FEAST::LEXREGEX_Float ) );
		Lexer->LexRegisterToken( LIPTOK_Name, Lexer->LexGetStockRegex( FEAST::LEXREGEX_Identifier ) );
		Lexer->LexRegisterToken( LIPTOK_Minus, "\\-" );
		Lexer->LexFinalize();
		LipsyncFeastSetClient( OldClient );
	}
	return GLipsyncLexer();
}
GLM_HOOK( 0x10155f90, GEM_LipsyncLexer )

// The next number, with its minus sign. (Stock 0x101560d0.)
GlmLong __stdcall GEM_LipsyncReadInt( FEAST::ILexLexer* Lexer )
{
	FEAST::SLexToken Token;
	bool Minus = false;
	if( Lexer->LexGetToken( &Token, false )==LIPTOK_Minus )
	{
		Lexer->LexGetToken( &Token, true );
		Minus = true;
	}
	Lexer->LexGetToken( &Token, true );
	sprintf( GLipsyncIntText(), "%0.*s", (int)Token.mLexemeLen, Token.mLexeme );
	GlmLong Value = atoi( GLipsyncIntText() );
	return Minus ? -Value : Value;
}
GLM_HOOK( 0x101560d0, GEM_LipsyncReadInt )

// (Stock 0x10156150.)
float __stdcall GEM_LipsyncReadFloat( FEAST::ILexLexer* Lexer )
{
	FEAST::SLexToken Token;
	bool Minus = false;
	if( Lexer->LexGetToken( &Token, false )==LIPTOK_Minus )
	{
		Lexer->LexGetToken( &Token, true );
		Minus = true;
	}
	Lexer->LexGetToken( &Token, true );
	sprintf( GLipsyncFloatText(), "%0.*s", (int)Token.mLexemeLen, Token.mLexeme );
	double Value = atof( GLipsyncFloatText() );
	return (float)(Minus ? -Value : Value);
}
GLM_HOOK( 0x10156150, GEM_LipsyncReadFloat )

// The next token's text. (Stock 0x101561d0.)
const char* __stdcall GEM_LipsyncReadText( FEAST::ILexLexer* Lexer )
{
	FEAST::SLexToken Token;
	Lexer->LexGetToken( &Token, true );
	sprintf( GLipsyncNameText(), "%0.*s", (int)Token.mLexemeLen, Token.mLexeme );
	return GLipsyncNameText();
}
GLM_HOOK( 0x101561d0, GEM_LipsyncReadText )

/*-----------------------------------------------------------------------------
	The out-of-line array helpers of the lip sync range (used by the lip sync
	and bone abilities, part 6): vectors (12 bytes), quaternions (16), and
	the abilities' own records (44, 968 bytes).
-----------------------------------------------------------------------------*/

GLM_HOOK( 0x10156430, FScriptArray<FScriptBytes<12>>::SetCount )
GLM_HOOK( 0x101565f0, FScriptArray<FScriptBytes<12>>::Add )
GLM_HOOK( 0x101566b0, FScriptArray<FScriptBytes<16>>::Add )
GLM_HOOK( 0x10156750, FScriptArray<FScriptBytes<44>>::Add )
GLM_HOOK( 0x10156800, FScriptArray<FScriptBytes<968>>::Add )
GLM_HOOK( 0x101568a0, FScriptArray<FScriptBytes<12>>::Fit )
GLM_HOOK( 0x10156910, FScriptArray<FScriptBytes<16>>::Fit )
GLM_HOOK( 0x10156980, FScriptArray<FScriptBytes<16>>::SetCount )
GLM_HOOK( 0x10156a00, FScriptArray<FScriptBytes<44>>::Fit )
GLM_HOOK( 0x10156a70, FScriptArray<FScriptBytes<968>>::Fit )
GLM_HOOK( 0x10156be0, FScriptArray<FScriptBytes<4>>::Fit )
GLM_HOOK( 0x10157000, FScriptArray<FScriptBytes<12>>::Assign )
GLM_HOOK( 0x101570c0, FScriptArray<FScriptBytes<16>>::Assign )
GLM_HOOK( 0x10157f40, FScriptArray<FScriptBytes<12>>::Destroy )
GLM_HOOK( 0x10157fd0, FScriptArray<FScriptBytes<16>>::Destroy )

// The copy constructor of the arrays (stock 0x10157360 for 12 bytes, 0x10157460 for 16): memory for Other's
// count, then each element added and copied.
template<GlmUnsignedLong N> class FScriptArrayCopy : public TDatArray< FScriptBytes<N> >
{
public:
	FScriptArrayCopy* Copy( const TDatArray< FScriptBytes<N> >& Other )
	{
		this->mData = 0;
		this->mCount = Other.mCount;
		this->mAlloc = Other.mCount;
		this->mElemSize = N;
		this->mData = Other.mCount ? (FScriptBytes<N>*)MEM_GetAlloc()->MemMalloc( this->mAlloc*this->mElemSize ) : 0;
		this->mCount = 0;
		for( GlmUnsignedLong i=0; i<Other.mCount; i++ )
		{
			GlmUnsignedLong CopyIndex = this->AddUninitialized( 1 );	// (first: the array may move)
			this->mData[CopyIndex] = Other.mData[i];
		}
		return this;
	}
};
GLM_HOOK( 0x10157360, FScriptArrayCopy<12>::Copy )
GLM_HOOK( 0x10157460, FScriptArrayCopy<16>::Copy )

// A record of the lip sync ability (part 6): 8 bytes, then 16 frames (0x3c8 bytes; stock constructor 0x10157300,
// array adder 0x10157d30). (name?)
struct SLipsyncBoneFrames
{
	unsigned char	mRetailUnknown00[8];	// 0x00 (not made by the constructor)
	VCoords3		mCoords[16];			// 0x08 (identity)
	SLipsyncBoneFrames() {}
};
GLM_LAYOUT( sizeof(SLipsyncBoneFrames)==0x3c8 );
template<class T> class FLipsyncMaker
{
public:
	T* Construct() { return ::new( (void*)this, GlmPlacement ) T; }
};
GLM_HOOK( 0x10157300, FLipsyncMaker<SLipsyncBoneFrames>::Construct )
GLM_HOOK( 0x10157d30, FScriptArray<SLipsyncBoneFrames>::AddNew )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
