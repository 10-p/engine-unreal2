/*=============================================================================
	GlmLipsync.h: lip sync curves (part 5 of the rewrite): the gem object
	that holds a curve of mouth shapes for a line of speech, read by the lip
	sync ability (AApplyLipsyncCurve, part 6). Its data class and its class
	registration are in part 6's range.
=============================================================================*/

#ifndef _INC_GLMLIPSYNC
#define _INC_GLMLIPSYNC

namespace FEAST { class ILexLexer; }

namespace GLM
{

//
// A lip sync curve ("GemLipsyncCurve"; 0x90 bytes: nothing of its own). Attributes: TextLength, PlayRate,
// FrameCount, SrcFileName. (Stock constructor inline in StaticNew 0x10156e40.)
//
class GLM_API RGemLipsyncCurve : public RGemObject
{
public:
	RGemLipsyncCurve( const RGemLipsyncCurve& );
	RGemLipsyncCurve();
	virtual ~RGemLipsyncCurve();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemLipsyncCurve& operator=( const RGemLipsyncCurve& );
	virtual bool GemObjAttributeGet( GlmUnsignedLong Attr );
	virtual bool GemObjAttributeSet( GlmUnsignedLong Attr );
	virtual void GemObjInitAttributes();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemLipsyncCurve* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

// The FEAST lexer of the curves' source text (made at the first call) and its readers (stdcall, as the stock;
// the curve reader is part 6's). (Stock 0x10155f90, 0x101560d0, 0x10156150, 0x101561d0.)
FEAST::ILexLexer* GEM_LipsyncLexer();
GlmLong __stdcall GEM_LipsyncReadInt( FEAST::ILexLexer* Lexer );
float __stdcall GEM_LipsyncReadFloat( FEAST::ILexLexer* Lexer );
const char* __stdcall GEM_LipsyncReadText( FEAST::ILexLexer* Lexer );

GLM_LAYOUT( sizeof(RGemLipsyncCurve)==0x90 );

} // namespace GLM

#endif
