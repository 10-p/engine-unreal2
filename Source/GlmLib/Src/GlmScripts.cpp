/*=============================================================================
	GlmScripts.cpp: the scripts of Golem's entities (part 5 of the rewrite):
	ability classes and their parameters, abilities, the scripts objects and
	their data, and the processes and threads that run a script on an
	entity. Written from the stock GlmLib.dll (range 100e8000-100f8000);
	each function names the stock function it is. Declarations: GlmScripts.h.
=============================================================================*/

#include "GlmScriptsPrivate.h"
#include "feast.h"

namespace GLM
{

//
// Adding to an array: the index first, in a statement of its own, then the element (`Index = A.Add( 1 );
// A.mData[Index] = X;`), never `A.mData[A.Add( 1 )] = X`. We build as C++14, where the order of the two
// operands of [] is unspecified, and clang loads A.mData before it calls Add: the element is then written into
// the memory as it was before Add grew it, which for an empty array is address 0. The stock compiler calls Add
// first (e.g. BuildThreadInfo, stock 0x100f1fbd-0x100f1fc6: the call, then `movl 0x20(%esp),%edx` reloads the
// data, then the store). This was the start-up crash of our RGemScriptsData::GemObjDataLoad (and of our
// RGemScriptsData::StaticNew, whose objects have our table and so our GemObjDataLoad): our build of
// BuildThreadInfo kept the temporary item list's data in -0x28(%ebp) across the growth and stored the first
// item at 0 (0x1103c450-0x1103c45a in build-retail-gs before the fix), AddParam (from CopyParams, for every
// item with an ability class) kept mData in %ebx across AddUninitialized (0x1103a2bf-0x1103a2ca), and
// ProcessAddNotify wrote the first notify's time and text through the old (null) data.
//

// Texts the stock code formats into variables of the DLL and returns.
GLM_VAR( char[256], GScriptIntText, 0x102b6790 )		// "%d"
GLM_VAR( char[256], GScriptFloatText, 0x102b6890 )	// "%f"
GLM_VAR( char[256], GScriptObjectText, 0x102b6990 )	// "Type'Name'"
GLM_VAR( char[256], GScriptFindText, 0x102b6a90 )		// a copy of a "Type'Name'" being looked up

// The C runtime's allocation (the stock DLL's copy of it in the hybrid build): the processes are made with it.
static void* ScriptCrtNew( unsigned int Size )
{
#if GLM_HYBRID
	return ((void* (__cdecl*)( unsigned int ))GlmStock( 0x1017de66 ))( Size );
#else
	return ::operator new( Size );
#endif
}
static void ScriptCrtDelete( void* Memory )
{
#if GLM_HYBRID
	((void (__cdecl*)( void* ))GlmStock( 0x1017de72 ))( Memory );
#else
	::operator delete( Memory );
#endif
}

// A gem object as the stock code names it in texts: "Type'Name'" (in GScriptObjectText). (Stock 0x100f0f90.)
static const char* ScriptObjectText( RObject* Object )
{
	RGemObject* GemObject = (RGemObject*)Object;
	if( !GemObject )
		return "";
	const char* Name = GemObject->GemItemGetName();
	sprintf( GScriptObjectText(), "%s'%s'", GemObject->GemObjGetTypeName(), Name );
	return GScriptObjectText();
}
GLM_HOOK( 0x100f0f90, ScriptObjectText )

// The gem object a "Type'Name'" names, or 0. (Stock 0x100f1000.)
static RGemObject* ScriptFindObject( const char* Text )
{
	char* Find = GScriptFindText();
	strcpy( Find, STR_TrimWhitespace( Text ) );
	if( Find[0] )
	{
		GlmUnsignedLong Len = strlen( Find );
		if( Find[Len-1]=='\'' )
		{
			Find[strlen( Find )-1] = 0;
			char* Quote = strchr( Find, '\'' );
			if( Quote )
			{
				*Quote = 0;
				CGemRefString Name( Quote+1 );
				CGemRefString Type( Find );
				return RGemObject::StaticFindObject( Type, Name );
			}
		}
	}
	return 0;
}
GLM_HOOK( 0x100f1000, ScriptFindObject )

/*-----------------------------------------------------------------------------
	Values of parameters.
-----------------------------------------------------------------------------*/

// (Stock 0x100ef6c0.)
void AClass::CValueInteger::ValueSetInt( GlmLong Value )		{ mValue = Value; }
// (Stock 0x100ef6d0.)
GlmLong AClass::CValueInteger::ValueGetInt()					{ return mValue; }
// (Stock 0x100ef6e0.)
void AClass::CValueInteger::ValueSetFloat( float Value )	{ mValue = (GlmLong)Value; }
// (Stock 0x100ef700.)
float AClass::CValueInteger::ValueGetFloat()				{ return (float)mValue; }
// (Stock 0x100ef710.)
void AClass::CValueInteger::ValueSetString( const char* Value )	{ mValue = atoi( Value ); }
// (Stock 0x100ef730.)
const char* AClass::CValueInteger::ValueGetString()
{
	sprintf( GScriptIntText(), "%d", mValue );
	return GScriptIntText();
}
// (Stock 0x100ef750.)
void AClass::CValueInteger::ValueSetObject( RObject* Value )	{ mValue = Value!=0; }
// (Stock 0x100ef770.)
RGemObject* AClass::CValueInteger::ValueGetObject()			{ return 0; }

GLM_HOOK_SYM( 0x100ef6c0, "?ValueSetInt@CValueInteger@AClass@GLM@@UAEXJ@Z" )
GLM_HOOK_SYM( 0x100ef6d0, "?ValueGetInt@CValueInteger@AClass@GLM@@UAEJXZ" )
GLM_HOOK_SYM( 0x100ef6e0, "?ValueSetFloat@CValueInteger@AClass@GLM@@UAEXM@Z" )
GLM_HOOK_SYM( 0x100ef700, "?ValueGetFloat@CValueInteger@AClass@GLM@@UAEMXZ" )
GLM_HOOK_SYM( 0x100ef710, "?ValueSetString@CValueInteger@AClass@GLM@@UAEXPBD@Z" )
GLM_HOOK_SYM( 0x100ef730, "?ValueGetString@CValueInteger@AClass@GLM@@UAEPBDXZ" )
GLM_HOOK_SYM( 0x100ef750, "?ValueSetObject@CValueInteger@AClass@GLM@@UAEXPAVRObject@3@@Z" )
GLM_HOOK_SYM( 0x100ef770, "?ValueGetObject@CValueInteger@AClass@GLM@@UAEPAVRGemObject@3@XZ" )

// (Stock 0x100ef790.)
void AClass::CValueFloat::ValueSetInt( GlmLong Value )			{ mValue = (float)Value; }
// (Stock 0x100ef7a0.)
GlmLong AClass::CValueFloat::ValueGetInt()						{ return (GlmLong)mValue; }
// (Stock 0x100ef7b0.)
void AClass::CValueFloat::ValueSetFloat( float Value )		{ mValue = Value; }
// (Stock 0x100ef7c0.)
float AClass::CValueFloat::ValueGetFloat()					{ return mValue; }
// (Stock 0x100ef7d0.)
void AClass::CValueFloat::ValueSetString( const char* Value )	{ mValue = (float)atof( Value ); }
// (Stock 0x100ef7f0.)
const char* AClass::CValueFloat::ValueGetString()
{
	sprintf( GScriptFloatText(), "%f", (double)mValue );
	return GScriptFloatText();
}
// (Stock 0x100ef820.)
void AClass::CValueFloat::ValueSetObject( RObject* Value )	{ mValue = (float)(Value!=0); }
// (Stock 0x100ef840.)
RGemObject* AClass::CValueFloat::ValueGetObject()			{ return 0; }

GLM_HOOK_SYM( 0x100ef790, "?ValueSetInt@CValueFloat@AClass@GLM@@UAEXJ@Z" )
GLM_HOOK_SYM( 0x100ef7a0, "?ValueGetInt@CValueFloat@AClass@GLM@@UAEJXZ" )
GLM_HOOK_SYM( 0x100ef7b0, "?ValueSetFloat@CValueFloat@AClass@GLM@@UAEXM@Z" )
GLM_HOOK_SYM( 0x100ef7c0, "?ValueGetFloat@CValueFloat@AClass@GLM@@UAEMXZ" )
GLM_HOOK_SYM( 0x100ef7d0, "?ValueSetString@CValueFloat@AClass@GLM@@UAEXPBD@Z" )
GLM_HOOK_SYM( 0x100ef7f0, "?ValueGetString@CValueFloat@AClass@GLM@@UAEPBDXZ" )
GLM_HOOK_SYM( 0x100ef820, "?ValueSetObject@CValueFloat@AClass@GLM@@UAEXPAVRObject@3@@Z" )
GLM_HOOK_SYM( 0x100ef840, "?ValueGetObject@CValueFloat@AClass@GLM@@UAEPAVRGemObject@3@XZ" )

// (Stock 0x100f0e60.)
void AClass::CValueString::ValueSetInt( GlmLong Value )
{
	sprintf( GScriptIntText(), "%d", Value );
	mValue = GScriptIntText();
}
// (Stock 0x100f0e90.)
GlmLong AClass::CValueString::ValueGetInt()					{ return atoi( *mValue ); }
// (Stock 0x100f0ec0.)
void AClass::CValueString::ValueSetFloat( float Value )
{
	sprintf( GScriptFloatText(), "%f", (double)Value );
	mValue = GScriptFloatText();
}
// (Stock 0x100f0f00.)
float AClass::CValueString::ValueGetFloat()					{ return (float)atof( *mValue ); }
// (Stock 0x100f0f30.)
void AClass::CValueString::ValueSetString( const char* Value )	{ mValue = Value; }
// (Stock 0x100f0f40.)
const char* AClass::CValueString::ValueGetString()			{ return *mValue; }
// (Stock 0x100f0f70.)
void AClass::CValueString::ValueSetObject( RObject* Value )	{ mValue = ScriptObjectText( Value ); }
// (Stock 0x100f0fd0.)
RGemObject* AClass::CValueString::ValueGetObject()			{ return ScriptFindObject( *mValue ); }

GLM_HOOK_SYM( 0x100f0e60, "?ValueSetInt@CValueString@AClass@GLM@@UAEXJ@Z" )
GLM_HOOK_SYM( 0x100f0e90, "?ValueGetInt@CValueString@AClass@GLM@@UAEJXZ" )
GLM_HOOK_SYM( 0x100f0ec0, "?ValueSetFloat@CValueString@AClass@GLM@@UAEXM@Z" )
GLM_HOOK_SYM( 0x100f0f00, "?ValueGetFloat@CValueString@AClass@GLM@@UAEMXZ" )
GLM_HOOK_SYM( 0x100f0f30, "?ValueSetString@CValueString@AClass@GLM@@UAEXPBD@Z" )
GLM_HOOK_SYM( 0x100f0f40, "?ValueGetString@CValueString@AClass@GLM@@UAEPBDXZ" )
GLM_HOOK_SYM( 0x100f0f70, "?ValueSetObject@CValueString@AClass@GLM@@UAEXPAVRObject@3@@Z" )
GLM_HOOK_SYM( 0x100f0fd0, "?ValueGetObject@CValueString@AClass@GLM@@UAEPAVRGemObject@3@XZ" )

// (Stock 0x100ef850.)
AClass::CValueObject::CValueObject()
:	mValue( 0 )
{}
GLM_HOOK_SYM( 0x100ef850, "??0CValueObject@AClass@GLM@@QAE@XZ" )
// (Stock 0x100ef8c0.)
void AClass::CValueObject::ValueSetInt( GlmLong Value )		{ mValue.Set( (RObject*)0 ); }
// (Stock 0x100f4840.)
GlmLong AClass::CValueObject::ValueGetInt()					{ return GlmCast<RGemObject>( mValue.mLink->mObject )!=0; }
// (Stock 0x100ef8d0.)
void AClass::CValueObject::ValueSetFloat( float Value )		{ mValue.Set( (RObject*)0 ); }
// (Stock 0x100f4860.)
float AClass::CValueObject::ValueGetFloat()					{ return (float)(GlmCast<RGemObject>( mValue.mLink->mObject )!=0); }
// (Stock 0x100f1110.)
void AClass::CValueObject::ValueSetString( const char* Value )	{ mValue.Set( ScriptFindObject( Value ) ); }
// (Stock 0x100f4880.)
const char* AClass::CValueObject::ValueGetString()
{
	RGemObject* Object = GlmCast<RGemObject>( mValue.mLink->mObject );
	if( !Object )
		return "";
	const char* Name = Object->GemItemGetName();
	sprintf( GScriptObjectText(), "%s'%s'", Object->GemObjGetTypeName(), Name );
	return GScriptObjectText();
}
// (Stock 0x100ef8e0.)
void AClass::CValueObject::ValueSetObject( RObject* Value )	{ mValue.Set( Value ); }
// (Stock 0x100f48d0.)
RGemObject* AClass::CValueObject::ValueGetObject()			{ return GlmCast<RGemObject>( mValue.mLink->mObject ); }
// (Stock 0x10071d50, shared: an empty string.)
CDatString AClass::CValueObject::RefPtrOwnerGetName()		{ return CDatString(); }
// (Stock 0x100701f0, shared: nothing.)
void AClass::CValueObject::RefPtrOwnerPtrModified()			{}

GLM_HOOK_SYM( 0x100ef8c0, "?ValueSetInt@CValueObject@AClass@GLM@@UAEXJ@Z" )
GLM_HOOK_SYM( 0x100f4840, "?ValueGetInt@CValueObject@AClass@GLM@@UAEJXZ" )
GLM_HOOK_SYM( 0x100ef8d0, "?ValueSetFloat@CValueObject@AClass@GLM@@UAEXM@Z" )
GLM_HOOK_SYM( 0x100f4860, "?ValueGetFloat@CValueObject@AClass@GLM@@UAEMXZ" )
GLM_HOOK_SYM( 0x100f1110, "?ValueSetString@CValueObject@AClass@GLM@@UAEXPBD@Z" )
GLM_HOOK_SYM( 0x100f4880, "?ValueGetString@CValueObject@AClass@GLM@@UAEPBDXZ" )
GLM_HOOK_SYM( 0x100ef8e0, "?ValueSetObject@CValueObject@AClass@GLM@@UAEXPAVRObject@3@@Z" )
GLM_HOOK_SYM( 0x100f48d0, "?ValueGetObject@CValueObject@AClass@GLM@@UAEPAVRGemObject@3@XZ" )

// The destructors of the values that have one (stock 0x100f0d70 string, 0x100ef620 object).
template<class T> class FScriptDestructor
{
public:
	void Destroy() { ((T*)this)->~T(); }
};
GLM_HOOK( 0x100f0d70, FScriptDestructor<AClass::CValueString>::Destroy )
GLM_HOOK( 0x100ef620, FScriptDestructor<AClass::CValueObject>::Destroy )

/*-----------------------------------------------------------------------------
	Parameters.
-----------------------------------------------------------------------------*/

// (Stock 0x100f21b0.)
AClass::IParam::IParam()
{}
// (Stock 0x100f2470: the lists, then the name.)
AClass::IParam::~IParam()
{}
GLM_HOOK_SYM( 0x100f21b0, "??0IParam@AClass@GLM@@QAE@XZ" )
GLM_HOOK_SYM( 0x100f2470, "??1IParam@AClass@GLM@@QAE@XZ" )

// (Stock 0x100f22a0.)
const char* AClass::IParam::ParamGetName()						{ return *mName; }
// (Stock 0x100f2210.)
const CGemRefString& AClass::IParam::ParamGetNameRef()			{ return mName; }
// (Stock 0x100f2220.)
GlmUnsignedLong AClass::IParam::ParamGetIndex()					{ return mIndex; }
// (Stock 0x100f2230.)
GlmUnsignedLong AClass::IParam::ParamGetCount()					{ return mCount; }
// (Stock 0x100f2240.)
GlmUnsignedLong AClass::IParam::ParamGetChoiceCount()				{ return mChoices.mCount; }
// (Stock 0x100f2250.)
const char* AClass::IParam::ParamGetChoice( GlmUnsignedLong Index )	{ return *mChoices.mData[Index]; }
// (Stock 0x100f2270.)
GlmUnsignedLong AClass::IParam::ParamGetChoice2Count()			{ return mChoices2.mCount; }
// (Stock 0x100f2280.)
const char* AClass::IParam::ParamGetChoice2( GlmUnsignedLong Index )	{ return *mChoices2.mData[Index]; }

// The list given the texts that follow Num (stock 0x100f22d0 and 0x100f23a0, one per list).
static void ScriptSetTexts( TDatArray<CDatString>& List, GlmUnsignedLong Num, va_list Texts )
{
	List.Remove( 0, List.mCount );
	List.Shrink();
	for( ; Num; Num-- )
	{
		CDatString Text;
		Text = va_arg( Texts, const char* );
		GlmUnsignedLong Index = List.Add( 1 );	// (before the data is read: see the top of the file)
		List.mData[Index] = *Text;
	}
}
// (Stock 0x100f22d0.)
void __cdecl AClass::IParam::ParamSetChoices( GlmUnsignedLong Num, ... )
{
	va_list Texts;
	va_start( Texts, Num );
	ScriptSetTexts( mChoices, Num, Texts );
	va_end( Texts );
}
// (Stock 0x100f23a0.)
void __cdecl AClass::IParam::ParamSetChoices2( GlmUnsignedLong Num, ... )
{
	va_list Texts;
	va_start( Texts, Num );
	ScriptSetTexts( mChoices2, Num, Texts );
	va_end( Texts );
}

GLM_HOOK_SYM( 0x100f22a0, "?ParamGetName@IParam@AClass@GLM@@UAEPBDXZ" )
GLM_HOOK_SYM( 0x100f2210, "?ParamGetNameRef@IParam@AClass@GLM@@UAEABVCGemRefString@3@XZ" )
GLM_HOOK_SYM( 0x100f2220, "?ParamGetIndex@IParam@AClass@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x100f2230, "?ParamGetCount@IParam@AClass@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x100f2240, "?ParamGetChoiceCount@IParam@AClass@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x100f2250, "?ParamGetChoice@IParam@AClass@GLM@@UAEPBDK@Z" )
GLM_HOOK_SYM( 0x100f22d0, "?ParamSetChoices@IParam@AClass@GLM@@UAAXKZZ" )
GLM_HOOK_SYM( 0x100f2270, "?ParamGetChoice2Count@IParam@AClass@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x100f2280, "?ParamGetChoice2@IParam@AClass@GLM@@UAEPBDK@Z" )
GLM_HOOK_SYM( 0x100f23a0, "?ParamSetChoices2@IParam@AClass@GLM@@UAAXKZZ" )

// (Stock 0x100f3db0 integer, 0x100f3e20 float, 0x100f3e90 string, 0x100f3f00 object: the values, then the base.)
template<class V, AClass::IParam::EParamType Type> AClass::TParam<V,Type>::~TParam()
{}
// (Stock 0x100f26b0, 0x100f2990, 0x100f2c70, 0x100f2f60.)
template<class V, AClass::IParam::EParamType Type> AClass::IParam::EParamType AClass::TParam<V,Type>::ParamGetType()
{
	return Type;
}
// (Stock 0x100f26c0, 0x100f29a0, 0x100f2c80, 0x100f2f70.)
template<class V, AClass::IParam::EParamType Type> GlmUnsignedLong AClass::TParam<V,Type>::ParamGetValueCount()
{
	return mValues.mCount;
}
// (Stock 0x100f28b0, 0x100f2b90, 0x100f2e70, 0x100f3160.)
template<class V, AClass::IParam::EParamType Type> AClass::IParamValue* AClass::TParam<V,Type>::ParamGetValue( GlmUnsignedLong Index, bool Grow )
{
	if( Index>=mValues.mCount )
	{
		if( !Grow )
			return 0;
		mValues.Add( Index-mValues.mCount+1 );
		mValues.Shrink();
	}
	return &mValues.mData[Index];
}
// (Stock 0x100f26d0, 0x100f29b0, 0x100f2f00 string, 0x100f3230 object.)
template<class V, AClass::IParam::EParamType Type> void AClass::TParam<V,Type>::ParamRemoveValues( GlmUnsignedLong Index, GlmUnsignedLong Num )
{
	mValues.Remove( Index, Num );
}
// (Stock 0x100f3d90, 0x100f3e00, 0x100f3e70, 0x100f3ee0.)
template<class V, AClass::IParam::EParamType Type> void AClass::TParam<V,Type>::ParamDestroy()
{
	delete this;
}
// (Stock 0x100f2720, 0x100f2a00, 0x100f2c90, 0x100f2f80.)
template<class V, AClass::IParam::EParamType Type> bool AClass::TParam<V,Type>::ParamCopyValues( IParam* Other )
{
	if( Other && Other->ParamGetType()==ParamGetType() )
	{
		mValues = ((TParam*)Other)->mValues;
		return true;
	}
	return false;
}

template class AClass::TParam<AClass::CValueInteger,AClass::IParam::PARAM_Integer>;
template class AClass::TParam<AClass::CValueFloat,AClass::IParam::PARAM_Float>;
template class AClass::TParam<AClass::CValueString,AClass::IParam::PARAM_String>;
template class AClass::TParam<AClass::CValueObject,AClass::IParam::PARAM_Object>;

#define SCRIPT_PARAM_HOOKS(Code,Type,Enum,Get,Count,Value,Remove,Destroy,Copy,Dtor,Free) \
	GLM_HOOK_SYM( Get, "?ParamGetType@?$TParam@VCValue" #Type "@AClass@GLM@@$0" #Code "@AClass@GLM@@UAE?AW4EParamType@IParam@23@XZ" ) \
	GLM_HOOK_SYM( Count, "?ParamGetValueCount@?$TParam@VCValue" #Type "@AClass@GLM@@$0" #Code "@AClass@GLM@@UAEKXZ" ) \
	GLM_HOOK_SYM( Value, "?ParamGetValue@?$TParam@VCValue" #Type "@AClass@GLM@@$0" #Code "@AClass@GLM@@UAEPAVIParamValue@23@K_N@Z" ) \
	GLM_HOOK_SYM( Remove, "?ParamRemoveValues@?$TParam@VCValue" #Type "@AClass@GLM@@$0" #Code "@AClass@GLM@@UAEXKK@Z" ) \
	GLM_HOOK_SYM( Destroy, "?ParamDestroy@?$TParam@VCValue" #Type "@AClass@GLM@@$0" #Code "@AClass@GLM@@UAEXXZ" ) \
	GLM_HOOK_SYM( Copy, "?ParamCopyValues@?$TParam@VCValue" #Type "@AClass@GLM@@$0" #Code "@AClass@GLM@@UAE_NPAVIParam@23@@Z" ) \
	GLM_HOOK_SYM( Dtor, "??1?$TParam@VCValue" #Type "@AClass@GLM@@$0" #Code "@AClass@GLM@@QAE@XZ" ) \
	GLM_HOOK( Free, AClass::TParam<AClass::CValue##Type GLM_COMMA AClass::IParam::Enum>::operator delete )
#define GLM_COMMA ,
SCRIPT_PARAM_HOOKS( 0, Integer, PARAM_Integer, 0x100f26b0, 0x100f26c0, 0x100f28b0, 0x100f26d0, 0x100f3d90, 0x100f2720, 0x100f3db0, 0x100ed280 )
SCRIPT_PARAM_HOOKS( 1, Float,   PARAM_Float,   0x100f2990, 0x100f29a0, 0x100f2b90, 0x100f29b0, 0x100f3e00, 0x100f2a00, 0x100f3e20, 0x100ed2c0 )
SCRIPT_PARAM_HOOKS( 2, String,  PARAM_String,  0x100f2c70, 0x100f2c80, 0x100f2e70, 0x100f2f00, 0x100f3e70, 0x100f2c90, 0x100f3e90, 0x100ed300 )
SCRIPT_PARAM_HOOKS( 3, Object,  PARAM_Object,  0x100f2f60, 0x100f2f70, 0x100f3160, 0x100f3230, 0x100f3ee0, 0x100f2f80, 0x100f3f00, 0x100ed340 )

// The constructors of the four (stock 0x100f2660, 0x100f2940, 0x100f2c20, 0x100f2f10), as the list makes them.
template<class P> class FScriptParamMaker
{
public:
	P* Construct() { return ::new( (void*)this, GlmPlacement ) P; }
};
GLM_HOOK( 0x100f2660, FScriptParamMaker<AClass::CParamInteger>::Construct )
GLM_HOOK( 0x100f2940, FScriptParamMaker<AClass::CParamFloat>::Construct )
GLM_HOOK( 0x100f2c20, FScriptParamMaker<AClass::CParamString>::Construct )
GLM_HOOK( 0x100f2f10, FScriptParamMaker<AClass::CParamObject>::Construct )

// (Stock 0x100f3520.)
AClass::IParam* AClass::CParamList::NewParam( IParam::EParamType Type )
{
	void* Memory;
	switch( Type )
	{
	case IParam::PARAM_Integer:
		if( (Memory = MEM_GetAlloc()->MemMalloc( sizeof(CParamInteger) ))!=0 )
			return GlmConstruct<CParamInteger>( Memory );
		break;
	case IParam::PARAM_Float:
		if( (Memory = MEM_GetAlloc()->MemMalloc( sizeof(CParamFloat) ))!=0 )
			return GlmConstruct<CParamFloat>( Memory );
		break;
	case IParam::PARAM_String:
		if( (Memory = MEM_GetAlloc()->MemMalloc( sizeof(CParamString) ))!=0 )
			return GlmConstruct<CParamString>( Memory );
		break;
	case IParam::PARAM_Object:
		if( (Memory = MEM_GetAlloc()->MemMalloc( sizeof(CParamObject) ))!=0 )
			return GlmConstruct<CParamObject>( Memory );
		break;
	}
	return 0;
}
GLM_HOOK( 0x100f3520, AClass::CParamList::NewParam )

// (Stock 0x100f3650.)
AClass::IParam* AClass::CParamList::AddParam( const char* Name, IParam::EParamType Type, GlmUnsignedLong Count )
{
	if( !Name )
		return 0;
	IParam* Param = NewParam( Type );
	if( !Param )
		return 0;
	Param->mName = Name;
	Param->mCount = Count;
	Param->mIndex = mCount;
	// The index, then the data (stock 0x100f3696-0x100f369d: the call of 0x100edd20, then `movl (%edi),%ecx`
	// reads mData, then the store): see the top of the file.
	GlmUnsignedLong Index = AddUninitialized( 1 );
	mData[Index] = Param;
	Shrink();
	return Param;
}
GLM_HOOK( 0x100f3650, AClass::CParamList::AddParam )

// (Stock 0x100ee180.)
AClass::IParam* AClass::CParamList::FindParam( const CGemRefString& Name )
{
	if( !Name.mIndex )
		return 0;
	for( GlmUnsignedLong i=0; i<mCount; i++ )
		if( mData[i] && mData[i]->ParamGetNameRef().mIndex==Name.mIndex )
			return mData[i];
	return 0;
}
GLM_HOOK_SYM( 0x100ee180, "?FindParam@CParamList@AClass@GLM@@QAEPAVIParam@23@ABVCGemRefString@3@@Z" )

// (Stock 0x100f1130.)
AClass::IParam* AClass::CParamList::FindParam( const char* Name )
{
	CGemRefString Find( Name );
	return FindParam( Find );
}
GLM_HOOK_SYM( 0x100f1130, "?FindParam@CParamList@AClass@GLM@@QAEPAVIParam@23@PBD@Z" )

// (Stock 0x100eeef0.)
void AClass::CParamList::DestroyParams()
{
	for( GlmUnsignedLong i=0; i<mCount; i++ )
		mData[i]->ParamDestroy();
	Remove( 0, mCount );
	Shrink();
}
GLM_HOOK( 0x100eeef0, AClass::CParamList::DestroyParams )

// (Stock 0x100f3fe0.)
void AClass::CParamList::CopyParams( CParamList& Other )
{
	DestroyParams();
	for( GlmUnsignedLong i=0; i<Other.mCount; i++ )
	{
		IParam* From = Other.mData[i];
		const char* Name = *From->mName;
		GlmUnsignedLong Count = From->mCount;
		IParam* Param = Name ? AddParam( Name, From->ParamGetType(), Count ) : 0;
		if( !Param )
			continue;	// (the stock code goes on into a null parameter: it never happens, the types are the four)
		Param->mChoices = From->mChoices;
		Param->mChoices2 = From->mChoices2;
		Param->ParamCopyValues( From );
	}
}
GLM_HOOK( 0x100f3fe0, AClass::CParamList::CopyParams )

/*-----------------------------------------------------------------------------
	AClass.
-----------------------------------------------------------------------------*/

// (Stock 0x100f36b0.)
AClass::AClass()
:	mCategory( -1 )
{}
GLM_HOOK_SYM( 0x100f36b0, "??0AClass@GLM@@QAE@XZ" )

// (Stock 0x100f3bc0.)
AClass::~AClass()
{
	mParams.DestroyParams();
}
GLM_HOOK_SYM( 0x100f3bc0, "??1AClass@GLM@@UAE@XZ" )
GLM_HOOK( 0x100f3c90, FScriptDeleter<AClass>::Delete )

// (Stock 0x100ee1e0.)
void* AClass::operator new( size_t Size )
{
	void* Memory = MEM_GetAlloc()->MemMalloc( Size );
	memset( Memory, 0, Size );
	return Memory;
}
// (Stock 0x100ee210.)
void AClass::operator delete( void* Memory )
{
	MEM_GetAlloc()->MemFree( Memory );
}

// (Stock 0x100f4140.)
AClass* AClass::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(AClass) );
	memset( Memory, 0, sizeof(AClass) );
	return Memory ? GlmConstruct<AClass>( Memory ) : 0;
}
GLM_HOOK( 0x100f4140, AClass::StaticNew )

// (Stock 0x100f41a0.)
RClass* AClass::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RClass::StaticNew();
		sClass->ClassInit( "AClass", RClass::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RClass::StaticGetClass(), 0 );
	}
	return sClass;
}
GLM_HOOK( 0x100f41a0, AClass::StaticGetClass )

// (Stock 0x100f48e0.)
RClass* AClass::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100f48e0, "?GetClass@AClass@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100ee230.)
GlmUnsignedLong AClass::StaticGetClassFlags()		{ return 0; }
// (Stock 0x100ee240.)
void AClass::StaticClassInit()					{}

// The parameter added at the end with Count values, each made with Init, and its description (the stock
// AbilityClassAddParam* functions have it inline).
template<class F> static AClass::IParam* ScriptAddParam( AClass* Class, const char* Name, AClass::IParam::EParamType Type, GlmUnsignedLong Count, const char* Desc, F Init )
{
	AClass::IParam* Param = Class->mParams.AddParam( Name, Type, Count );
	for( GlmUnsignedLong i=0; i<Count; i++ )
		Init( Param->ParamGetValue( i, true ) );
	CDatString Text;
	Text = Desc;
	GlmUnsignedLong Index = Class->mParamDescs.Add( 1 );	// (before the data is read: see the top of the file)
	Class->mParamDescs.mData[Index] = *Text;
	return Param;
}

// (Stock 0x100f3750.)
AClass::IParam* AClass::AbilityClassAddParamInteger( const char* Name, GlmUnsignedLong Count, const char* Desc )
{
	return ScriptAddParam( this, Name, IParam::PARAM_Integer, Count, Desc, []( IParamValue* Value ) { Value->ValueSetInt( 0 ); } );
}
GLM_HOOK( 0x100f3750, AClass::AbilityClassAddParamInteger )

// (Stock 0x100f3830.)
AClass::IParam* AClass::AbilityClassAddParamFloat( const char* Name, GlmUnsignedLong Count, const char* Desc )
{
	return ScriptAddParam( this, Name, IParam::PARAM_Float, Count, Desc, []( IParamValue* Value ) { Value->ValueSetFloat( 0.f ); } );
}
GLM_HOOK( 0x100f3830, AClass::AbilityClassAddParamFloat )

// (Stock 0x100f3910.)
AClass::IParam* AClass::AbilityClassAddParamString( const char* Name, GlmUnsignedLong Count, const char* Desc )
{
	return ScriptAddParam( this, Name, IParam::PARAM_String, Count, Desc, []( IParamValue* Value ) { Value->ValueSetString( "" ); } );
}
GLM_HOOK( 0x100f3910, AClass::AbilityClassAddParamString )

// (Stock 0x100f39f0.)
AClass::IParam* AClass::AbilityClassAddParamObject( const char* Name, GlmUnsignedLong Count, const char* Desc )
{
	return ScriptAddParam( this, Name, IParam::PARAM_Object, Count, Desc, []( IParamValue* Value ) { Value->ValueSetObject( 0 ); } );
}
GLM_HOOK( 0x100f39f0, AClass::AbilityClassAddParamObject )

// (Stock 0x100f3ad0: an integer whose choices are "False" and "True".)
AClass::IParam* AClass::AbilityClassAddParamBoolean( const char* Name, GlmUnsignedLong Count, const char* Desc )
{
	IParam* Param = ScriptAddParam( this, Name, IParam::PARAM_Integer, Count, Desc, []( IParamValue* Value ) { Value->ValueSetInt( 0 ); } );
	Param->ParamSetChoices( 2, "False", "True" );
	return Param;
}
GLM_HOOK( 0x100f3ad0, AClass::AbilityClassAddParamBoolean )

// (Stock 0x100f1240.)
void AClass::AbilityClassSetCategoryName( const char* Name )
{
	if( !Name || mCategory!=-1 )
		return;
	GlmUnsignedLong Index;
	SCategory* Category = 0;
	for( Index=0; Index<sCategories.mCount; Index++ )
		if( _stricmp( Name, *sCategories.mData[Index].mName )==0 )
		{
			Category = &sCategories.mData[Index];
			break;
		}
	if( !Category )
	{
		Index = sCategories.Add( 1 );
		Category = &sCategories.mData[Index];
		Category->mName = Name;
	}
	GlmUnsignedLong Slot = Category->mClasses.AddUninitialized( 1 );	// (before the data is read: see the top of the file)
	Category->mClasses.mData[Slot] = this;
	mCategory = Index;
}
GLM_HOOK( 0x100f1240, AClass::AbilityClassSetCategoryName )

// (Stock 0x100f11e0.)
void AClass::AbilityClassSetNames( const char* Name, const char* ShortName )
{
	mNames[0] = Name;
	mNames[1] = ShortName;
}
// (Stock 0x100f1210.)
const char* AClass::AbilityClassGetName( bool Short )						{ return *mNames[Short]; }
// (Stock 0x100ee2a0.)
const CGemRefString& AClass::AbilityClassGetNameRef( bool Short )			{ return mNames[Short]; }
// (Stock 0x100ef960.)
void AClass::AbilityClassSetDescription( const char* Text )				{ mDescription = Text; }
// (Stock 0x100ee2f0.)
const char* AClass::AbilityClassGetDescription()							{ return *mDescription; }
// (Stock 0x100ee300.)
AClass::CParamList& AClass::AbilityClassGetParams()						{ return mParams; }
// (Stock 0x100ee310.)
const char* AClass::AbilityClassGetParamDesc( GlmUnsignedLong Index )		{ return *mParamDescs.mData[Index]; }
// (Stock 0x100ee2e0.)
int AClass::AbilityClassGetCategoryIndex()									{ return mCategory; }
// (Stock 0x100ee2b0.)
const char* AClass::AbilityClassGetCategoryName()
{
	return mCategory==-1 ? "" : *sCategories.mData[mCategory].mName;
}
// (Stock 0x100ee250.)
GlmUnsignedLong AClass::StaticAbilityClassGetCategoryCount()					{ return sCategories.mCount; }
// (Stock 0x100ee260.)
const char* AClass::StaticAbilityClassGetCategoryName( GlmUnsignedLong Index )	{ return *sCategories.mData[Index].mName; }
// (Stock 0x100ee280.)
TDatArray<AClass*>& AClass::StaticAbilityClassGetCategoryClasses( GlmUnsignedLong Index )	{ return sCategories.mData[Index].mClasses; }

/*-----------------------------------------------------------------------------
	AAbility.
-----------------------------------------------------------------------------*/

// (Stock 0x100eefc0.)
AAbility::AAbility()
{}
// (Stock 0x100eefe0.)
AAbility::~AAbility()
{}

// (Stock 0x100ee480.)
void* AAbility::operator new( size_t Size )
{
	void* Memory = MEM_GetAlloc()->MemMalloc( Size );
	memset( Memory, 0, Size );
	return Memory;
}
// (Stock 0x100ee4a0.)
void AAbility::operator delete( void* Memory )
{
	MEM_GetAlloc()->MemFree( Memory );
}

// (Stock 0x100ee470: the class has no objects of its own.)
AAbility* AAbility::StaticNew()						{ return 0; }
GLM_HOOK( 0x100ee470, AAbility::StaticNew )
// (Stock 0x100ee4c0.)
GlmUnsignedLong AAbility::StaticGetClassFlags()		{ return 0; }
// (Stock 0x100ee4d0.)
void AAbility::StaticClassInit()					{}

// (Stock 0x100f4350.)
AClass* AAbility::StaticGetClass()
{
	if( !sClass )
	{
		sClass = AClass::StaticNew();
		sClass->ClassInit( "AAbility", RObject::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RObject::StaticGetClass(), 0 );
	}
	return sClass;
}
GLM_HOOK( 0x100f4350, AAbility::StaticGetClass )

// (Stock 0x100f48f0.)
RClass* AAbility::GetClass()
{
	return StaticGetClass();
}

// (Stock 0x100ee520.)
bool AAbility::AbilityInit()													{ return true; }
// (Stock 0x100ee530.)
bool AAbility::AbilityEval()													{ return false; }
// (Stock 0x100ee540.)
EEntVertexEvalBufferUse AAbility::AbilityVertexEvalGetUse( EEntVertexEvalBuffer Buffer )	{ return (EEntVertexEvalBufferUse)0; }
// (Stock 0x100ee550.)
bool AAbility::AbilityVertexEval( CEntVertexEval& Eval )						{ return false; }
// (Stock 0x100ee560.)
bool AAbility::AbilityExit()													{ return true; }
GLM_HOOK_SYM( 0x100ee530, "?AbilityEval@AAbility@GLM@@UAE_NXZ" )
GLM_HOOK_SYM( 0x100ee540, "?AbilityVertexEvalGetUse@AAbility@GLM@@UAE?AW4EEntVertexEvalBufferUse@2@W4EEntVertexEvalBuffer@2@@Z" )
GLM_HOOK_SYM( 0x100ee550, "?AbilityVertexEval@AAbility@GLM@@UAE_NAAVCEntVertexEval@2@@Z" )
GLM_HOOK_SYM( 0x100ee560, "?AbilityExit@AAbility@GLM@@UAE_NXZ" )

// (Stock 0x100ee500.)
void AAbility::AbilityCreate( IEntScriptThread* Thread, AClass::CParamList* Params )
{
	mThread = Thread;
	mParams = Params;
}
// (Stock 0x100ee4e0.)
IEntScriptThread* AAbility::AbilityGetThread()								{ return mThread; }
// (Stock 0x100ee4f0.)
REntEntity* AAbility::AbilityGetEntity()										{ return mThread->ThreadGetProcess()->ProcessGetEntity(); }
// (Stock 0x100f1320.)
AClass::IParam* AAbility::AbilityFindParam( const char* Name )				{ return mParams->FindParam( Name ); }

// The casts the stock DLL has out of line (stock 0x100f43a0 AClass, 0x100f43c0 AAbility).
static AClass* ScriptCastClass( RObject* Object )	{ return Object ? (AClass*)Object->Cast( AClass::StaticGetClass() ) : 0; }
static AAbility* ScriptCastAbility( RObject* Object )	{ return Object ? (AAbility*)Object->Cast( AAbility::StaticGetClass() ) : 0; }
GLM_HOOK( 0x100f43a0, ScriptCastClass )
GLM_HOOK( 0x100f43c0, ScriptCastAbility )

/*-----------------------------------------------------------------------------
	Scripts.
-----------------------------------------------------------------------------*/

// (Stock 0x100f0cc0.)
RGemScriptsData::SItem::~SItem()
{
	mParams.DestroyParams();
}
GLM_HOOK_SYM( 0x100f0cc0, "??1SItem@RGemScriptsData@GLM@@QAE@XZ" )

// (Stock 0x100f3240.)
RGemScriptsData::CScript::CScript()
:	mAttributes( 0 )
{}
GLM_HOOK_SYM( 0x100f3240, "??0CScript@RGemScriptsData@GLM@@QAE@XZ" )

// (Stock 0x100f32b0: then the threads, the items, the name.)
RGemScriptsData::CScript::~CScript()
{
	if( mAttributes )
		mAttributes->AttrRelease();
}
GLM_HOOK_SYM( 0x100f32b0, "??1CScript@RGemScriptsData@GLM@@QAE@XZ" )

// (Stock 0x100f13d0.)
const char* RGemScriptsData::CScript::EntScriptGetName()		{ return *mName; }
// (Stock 0x100ee6a0.)
float RGemScriptsData::CScript::EntScriptGetFrameCount()		{ return mFrameCount; }
// (Stock 0x100ee6b0.)
float RGemScriptsData::CScript::EntScriptGetFrameRate()		{ return mFrameRate; }
// (Stock 0x100ee6c0.)
IGemAttrTable* RGemScriptsData::CScript::EntScriptGetAttributes()	{ return mAttributes; }
// (Stock 0x100ee6d0.)
IEntScriptGroup* RGemScriptsData::CScript::EntScriptGetGroup()	{ return mScripts ? static_cast<IEntScriptGroup*>( mScripts ) : 0; }
GLM_HOOK_SYM( 0x100f13d0, "?EntScriptGetName@CScript@RGemScriptsData@GLM@@UAEPBDXZ" )
GLM_HOOK_SYM( 0x100ee6a0, "?EntScriptGetFrameCount@CScript@RGemScriptsData@GLM@@UAEMXZ" )
GLM_HOOK_SYM( 0x100ee6b0, "?EntScriptGetFrameRate@CScript@RGemScriptsData@GLM@@UAEMXZ" )
GLM_HOOK_SYM( 0x100ee6c0, "?EntScriptGetAttributes@CScript@RGemScriptsData@GLM@@UAEPAVIGemAttrTable@3@XZ" )
GLM_HOOK_SYM( 0x100ee6d0, "?EntScriptGetGroup@CScript@RGemScriptsData@GLM@@UAEPAVIEntScriptGroup@3@XZ" )

// (Stock 0x100f5f40.)
IEntScriptProcess* RGemScriptsData::CScript::EntScriptSpawnProcess( REntEntity* Entity )
{
	if( !Entity )
		return 0;
	// The entity the script's group came with (an attached entity's scripts run on it).
	REntEntity* Target = Entity->EntityGetScriptGroupEntity( EntScriptGetGroup() );
	if( !Target )
		Target = Entity;
	void* Memory = ScriptCrtNew( sizeof(CScriptProcess) );
	CScriptProcess* Process = Memory ? GlmConstruct<CScriptProcess>( Memory ) : 0;
	Process->ProcessStart( Target, this, true );
	Process->mBlend = 1.f;
	Process->mBlendTime = 0.f;
	Process->mFlags = 1;
	GlmUnsignedLong Notifies = mAttributes ? mAttributes->AttrGetInt( mAttributes->AttrFind( "NotifyCount", 0 ), 0 ) : 0;
	for( GlmUnsignedLong i=0; i<Notifies; i++ )
	{
		float Time = mAttributes->AttrGetFloat( mAttributes->AttrFind( "NotifyTime", i ), 0.f );
		const char* Text = mAttributes->AttrGetString( mAttributes->AttrFind( "NotifyText", i ), "" );
		static_cast<IEntScriptProcess*>( Process )->ProcessAddNotify( Time, Text );
	}
	return Process;
}
GLM_HOOK_SYM( 0x100f5f40, "?EntScriptSpawnProcess@CScript@RGemScriptsData@GLM@@UAEPAVIEntScriptProcess@3@PAVREntEntity@3@@Z" )

// The items of a thread in the order they begin (qsort; stock 0x100ecf70).
static int __cdecl ScriptCompareItems( const void* A, const void* B )
{
	const RGemScriptsData::SItem* ItemA = *(const RGemScriptsData::SItem* const*)A;
	const RGemScriptsData::SItem* ItemB = *(const RGemScriptsData::SItem* const*)B;
	if( ItemA->mStart < ItemB->mStart )
		return -1;
	if( ItemB->mStart < ItemA->mStart )
		return 1;
	return 0;
}
GLM_HOOK( 0x100ecf70, ScriptCompareItems )

// (Stock 0x100f1f00.)
void RGemScriptsData::CScript::BuildThreadInfo()
{
	GlmUnsignedLong Threads = 0;
	for( GlmUnsignedLong i=0; i<mItems.mCount; i++ )
		if( mItems.mData[i].mThread>=Threads )
			Threads = mItems.mData[i].mThread+1;
	mThreads.Remove( 0, mThreads.mCount );
	mThreads.Shrink();
	mThreads.Add( Threads );
	for( GlmUnsignedLong Thread=0; Thread<Threads; Thread++ )
	{
		TDatArray<SItem*> Items;
		for( GlmUnsignedLong i=0; i<mItems.mCount; i++ )
		{
			SItem* Item = &mItems.mData[i];
			if( !(Item->mFlags & 1) && Item->mThread==Thread )
			{
				// The index, then the data (stock 0x100f1fbd-0x100f1fc6): see the top of the file.
				GlmUnsignedLong Index = Items.AddUninitialized( 1 );
				Items.mData[Index] = Item;
			}
		}
		if( !Items.mCount )
			continue;
		qsort( Items.mData, Items.mCount, sizeof(SItem*), ScriptCompareItems );
		TDatArray<SThreadInfoBlock>& Blocks = mThreads.mData[Thread];
		for( GlmUnsignedLong i=0; i<Items.mCount; i++ )
		{
			SItem* Item = Items.mData[i];
			// (The stock code takes the address of the last block before adding one, which can move the blocks
			// when the memory grows: past 33 items of a thread. The index keeps what it means to do.)
			GlmUnsignedLong Last = Blocks.mCount;
			GlmUnsignedLong Index = Blocks.AddUninitialized( 1 );
			Blocks.mData[Index].mItem = Item;
			Blocks.mData[Index].mFrames = mFrameCount;
			if( Last )
			{
				SThreadInfoBlock& Before = Blocks.mData[Last-1];
				Before.mFrames = Item->mStart - Before.mItem->mStart;
				if( Before.mFrames < 1e-6f )
					Before.mFrames = 0.f;
			}
		}
	}
}
GLM_HOOK_SYM( 0x100f1f00, "?BuildThreadInfo@CScript@RGemScriptsData@GLM@@QAEXXZ" )

// (Stock 0x100eeb20.)
RGemScriptsData::SThreadInfoBlock* RGemScriptsData::CScript::ThreadInfoBlockForFrame( GlmUnsignedLong Thread, float Frame )
{
	if( Thread<mThreads.mCount )
	{
		float At = (float)fmod( Frame, mFrameCount );
		TDatArray<SThreadInfoBlock>& Blocks = mThreads.mData[Thread];
		for( GlmUnsignedLong i=0; i<Blocks.mCount; i++ )
		{
			SThreadInfoBlock* Block = &Blocks.mData[i];
			if( Block->mFrames!=0.f && Block->mItem->mStart<=At && At<Block->mItem->mStart+Block->mFrames )
				return Block;
		}
	}
	return 0;
}
GLM_HOOK_SYM( 0x100eeb20, "?ThreadInfoBlockForFrame@CScript@RGemScriptsData@GLM@@QAEPAUSThreadInfoBlock@23@KM@Z" )

/*-----------------------------------------------------------------------------
	Threads.
-----------------------------------------------------------------------------*/

// (Stock 0x100ed020.)
IEntScriptProcess* RGemScriptsData::CScriptThread::ThreadGetProcess()	{ return mProcess; }
// (Stock 0x100ed030.)
GlmUnsignedLong RGemScriptsData::CScriptThread::ThreadGetIndex()		{ return mIndex; }
// (Stock 0x100f4670: the short name of the ability's class.)
const char* RGemScriptsData::CScriptThread::ThreadGetAbilityName()
{
	if( !mAbility )
		return "";
	AClass* Class = ScriptCastClass( mAbility->GetClass() );
	return *Class->mNames[1];
}
// (Stock 0x100ed040.)
float RGemScriptsData::CScriptThread::ThreadGetTime()
{
	float Time = static_cast<IEntScriptProcess*>( mProcess )->ProcessGetFrame();
	if( mBlock )
		Time -= mBlock->mItem->mStart;
	return Time;
}
GLM_HOOK_SYM( 0x100ed020, "?ThreadGetProcess@CScriptThread@RGemScriptsData@GLM@@UAEPAVIEntScriptProcess@3@XZ" )
GLM_HOOK_SYM( 0x100ed030, "?ThreadGetIndex@CScriptThread@RGemScriptsData@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x100f4670, "?ThreadGetAbilityName@CScriptThread@RGemScriptsData@GLM@@UAEPBDXZ" )
GLM_HOOK_SYM( 0x100ed040, "?ThreadGetTime@CScriptThread@RGemScriptsData@GLM@@UAEMXZ" )

// (Stock 0x100f45d0.)
void RGemScriptsData::CScriptThread::ThreadSetFrame( float Frame )
{
	if( !mProcess || !mProcess->mScript )
		return;
	SThreadInfoBlock* Block = mProcess->mScript->ThreadInfoBlockForFrame( mIndex, Frame );
	if( Block==mBlock )
		return;
	if( mAbility )
	{
		mAbility->AbilityExit();
		if( mAbility )
			delete mAbility;
		mAbility = 0;
	}
	mBlock = Block;
	if( Block )
	{
		SItem* Item = Block->mItem;
		if( AClass* Class = Item->mClass )
		{
			AAbility* Ability = ScriptCastAbility( Class->mStaticNew() );
			Ability->mThread = this;
			Ability->mParams = &Item->mParams;
			if( !Ability->AbilityInit() )
			{
				delete Ability;
				return;
			}
			mAbility = Ability;
		}
	}
}
GLM_HOOK( 0x100f45d0, RGemScriptsData::CScriptThread::ThreadSetFrame )

// (Stock 0x100ecfc0.)
bool RGemScriptsData::CScriptThread::ThreadEval()
{
	return mAbility ? mAbility->AbilityEval() : false;
}
GLM_HOOK( 0x100ecfc0, RGemScriptsData::CScriptThread::ThreadEval )
// (Stock 0x100ecfe0.)
EEntVertexEvalBufferUse RGemScriptsData::CScriptThread::ThreadVertexEvalGetUse( EEntVertexEvalBuffer Buffer )
{
	return mAbility ? mAbility->AbilityVertexEvalGetUse( Buffer ) : (EEntVertexEvalBufferUse)0;
}
GLM_HOOK( 0x100ecfe0, RGemScriptsData::CScriptThread::ThreadVertexEvalGetUse )
// (Stock 0x100ed000.)
bool RGemScriptsData::CScriptThread::ThreadVertexEval( CEntVertexEval& Eval )
{
	return mAbility ? mAbility->AbilityVertexEval( Eval ) : false;
}
GLM_HOOK( 0x100ed000, RGemScriptsData::CScriptThread::ThreadVertexEval )

/*-----------------------------------------------------------------------------
	Processes.
-----------------------------------------------------------------------------*/

// (Stock 0x100f3cf0: the table and the two arrays.)
RGemScriptsData::CScriptProcess::CScriptProcess()
{}
GLM_HOOK_SYM( 0x100f3cf0, "??0CScriptProcess@RGemScriptsData@GLM@@QAE@XZ" )
// (Stock 0x100f3d40: the notifies, then the threads.)
RGemScriptsData::CScriptProcess::~CScriptProcess()
{}
GLM_HOOK_SYM( 0x100f3d40, "??1CScriptProcess@RGemScriptsData@GLM@@QAE@XZ" )

// (Stock 0x100eeba0.)
void RGemScriptsData::CScriptProcess::ProcessExitAbilities()
{
	for( GlmUnsignedLong i=0; i<mThreads.mCount; i++ )
	{
		CScriptThread& Thread = mThreads.mData[i];
		if( Thread.mAbility )
		{
			Thread.mAbility->AbilityExit();
			if( Thread.mAbility )
				delete Thread.mAbility;
		}
	}
}
GLM_HOOK( 0x100eeba0, RGemScriptsData::CScriptProcess::ProcessExitAbilities )

// (Stock 0x100f46b0.)
void RGemScriptsData::CScriptProcess::ProcessStart( REntEntity* Entity, CScript* Script, bool Rewind )
{
	ProcessExitAbilities();
	mEntity = Entity;
	mScript = Script;
	mSerial = Script->mSerial;
	if( Rewind )
		mFrame = 0.f;
	mThreads.Remove( 0, mThreads.mCount );
	mThreads.Shrink();
	mThreads.Add( Script->mThreads.mCount );
	for( GlmUnsignedLong i=0; i<mThreads.mCount; i++ )
	{
		CScriptThread& Thread = mThreads.mData[i];
		Thread.mProcess = this;
		Thread.mIndex = i;
		Thread.mBlock = 0;
		Thread.mAbility = 0;
		Thread.ThreadSetFrame( mFrame );
	}
}
GLM_HOOK( 0x100f46b0, RGemScriptsData::CScriptProcess::ProcessStart )

// (Stock 0x100f6080.)
void RGemScriptsData::CScriptProcess::ProcessDestroy()
{
	ProcessExitAbilities();
	this->~CScriptProcess();
	ScriptCrtDelete( this );
}
// (Stock 0x100ed060.)
IEntScript* RGemScriptsData::CScriptProcess::ProcessGetScript()		{ return mScript; }
// (Stock 0x100ed070.)
REntEntity* RGemScriptsData::CScriptProcess::ProcessGetEntity()		{ return mEntity; }
// (Stock 0x100f60a0.)
GlmUnsignedLong RGemScriptsData::CScriptProcess::ProcessGetThreadCount()
{
	ProcessCheckSerial();
	return mThreads.mCount;
}
// (Stock 0x100f60d0.)
IEntScriptThread* RGemScriptsData::CScriptProcess::ProcessGetThread( GlmUnsignedLong Index )
{
	ProcessCheckSerial();
	return Index<mThreads.mCount ? &mThreads.mData[Index] : 0;
}
// (Stock 0x100f6110.)
void RGemScriptsData::CScriptProcess::ProcessSetFrame( float Frame )
{
	ProcessCheckSerial();
	if( mFrame!=Frame )
	{
		mFrame = Frame;
		for( GlmUnsignedLong i=0; i<mThreads.mCount; i++ )
			mThreads.mData[i].ThreadSetFrame( mFrame );
	}
}
// (Stock 0x100ed080.)
float RGemScriptsData::CScriptProcess::ProcessGetFrame()				{ return mFrame; }
// (Stock 0x100ed090.)
void RGemScriptsData::CScriptProcess::ProcessSetBlend( float Blend )
{
	if( Blend<0.f )
		mBlend = 0.f;
	else if( 1.f<Blend )
		mBlend = 1.f;
	else
		mBlend = Blend;
}
// (Stock 0x100ed0d0.)
float RGemScriptsData::CScriptProcess::ProcessGetBlend()				{ return mBlend; }
// (Stock 0x100ed0e0.)
void RGemScriptsData::CScriptProcess::ProcessSetBlendTime( float Seconds )	{ mBlendTime = Seconds; }
// (Stock 0x100ed0f0.)
float RGemScriptsData::CScriptProcess::ProcessGetBlendTime()			{ return mBlendTime; }
// (Stock 0x100ed100.)
void RGemScriptsData::CScriptProcess::ProcessSetFlags( GlmUnsignedLong Flags )	{ mFlags = Flags; }
// (Stock 0x100ed110.)
GlmUnsignedLong RGemScriptsData::CScriptProcess::ProcessGetFlags()		{ return mFlags; }
// (Stock 0x100f3350.)
void RGemScriptsData::CScriptProcess::ProcessClearNotifies()
{
	mNotifies.Remove( 0, mNotifies.mCount );
	mNotifies.Shrink();
}
// (Stock 0x100f1d20.)
void RGemScriptsData::CScriptProcess::ProcessAddNotify( float Time, const char* Text )
{
	// The index, then the data (stock 0x100f1d28-0x100f1d2d: the call of 0x100f1c00, then `movl (%esi),%ecx`
	// reads mData): see the top of the file.
	GlmUnsignedLong Index = mNotifies.Add( 1 );
	SNotify& Notify = mNotifies.mData[Index];
	Notify.mTime = Time;
	Notify.mText = Text;
}
// (Stock 0x100eebf0.)
GlmUnsignedLong RGemScriptsData::CScriptProcess::ProcessGetNotifyCount()	{ return mNotifies.mCount; }
// (Stock 0x100eec00.)
float RGemScriptsData::CScriptProcess::ProcessGetNotifyTime( GlmUnsignedLong Index )
{
	return Index<mNotifies.mCount ? mNotifies.mData[Index].mTime : 0.f;
}
// (Stock 0x100f1980.)
const char* RGemScriptsData::CScriptProcess::ProcessGetNotifyText( GlmUnsignedLong Index )
{
	return Index<mNotifies.mCount ? *mNotifies.mData[Index].mText : 0;
}
// (Stock 0x100f6180.)
bool RGemScriptsData::CScriptProcess::ProcessUpdate()
{
	ProcessCheckSerial();
	bool Result = false;
	for( GlmUnsignedLong i=0; i<mThreads.mCount; i++ )
		Result |= mThreads.mData[i].ThreadEval();
	return Result;
}
// (Stock 0x100f61d0.)
EEntVertexEvalBufferUse RGemScriptsData::CScriptProcess::ProcessVertexEvalGetUse( EEntVertexEvalBuffer Buffer )
{
	ProcessCheckSerial();
	int Result = 0;
	for( GlmUnsignedLong i=0; i<mThreads.mCount; i++ )
	{
		int Use = mThreads.mData[i].ThreadVertexEvalGetUse( Buffer );
		if( Use==2 )
			return (EEntVertexEvalBufferUse)2;
		if( Use==1 )
			Result = 1;
	}
	return (EEntVertexEvalBufferUse)Result;
}
// (Stock 0x100f6250.)
bool RGemScriptsData::CScriptProcess::ProcessVertexEval( CEntVertexEval& Eval )
{
	ProcessCheckSerial();
	bool Result = false;
	for( GlmUnsignedLong i=0; i<mThreads.mCount; i++ )
		Result |= mThreads.mData[i].ThreadVertexEval( Eval );
	return Result;
}

#define SCRIPT_PROCESS_HOOK(address,name,signature) GLM_HOOK_SYM( address, "?" #name "@CScriptProcess@RGemScriptsData@GLM@@" signature )
SCRIPT_PROCESS_HOOK( 0x100f6080, ProcessDestroy, "UAEXXZ" )
SCRIPT_PROCESS_HOOK( 0x100ed060, ProcessGetScript, "UAEPAVIEntScript@3@XZ" )
SCRIPT_PROCESS_HOOK( 0x100ed070, ProcessGetEntity, "UAEPAVREntEntity@3@XZ" )
SCRIPT_PROCESS_HOOK( 0x100f60a0, ProcessGetThreadCount, "UAEKXZ" )
SCRIPT_PROCESS_HOOK( 0x100f60d0, ProcessGetThread, "UAEPAVIEntScriptThread@3@K@Z" )
SCRIPT_PROCESS_HOOK( 0x100f6110, ProcessSetFrame, "UAEXM@Z" )
SCRIPT_PROCESS_HOOK( 0x100ed080, ProcessGetFrame, "UAEMXZ" )
SCRIPT_PROCESS_HOOK( 0x100ed090, ProcessSetBlend, "UAEXM@Z" )
SCRIPT_PROCESS_HOOK( 0x100ed0d0, ProcessGetBlend, "UAEMXZ" )
SCRIPT_PROCESS_HOOK( 0x100ed0e0, ProcessSetBlendTime, "UAEXM@Z" )
SCRIPT_PROCESS_HOOK( 0x100ed0f0, ProcessGetBlendTime, "UAEMXZ" )
SCRIPT_PROCESS_HOOK( 0x100ed100, ProcessSetFlags, "UAEXK@Z" )
SCRIPT_PROCESS_HOOK( 0x100ed110, ProcessGetFlags, "UAEKXZ" )
SCRIPT_PROCESS_HOOK( 0x100f3350, ProcessClearNotifies, "UAEXXZ" )
SCRIPT_PROCESS_HOOK( 0x100f1d20, ProcessAddNotify, "UAEXMPBD@Z" )
SCRIPT_PROCESS_HOOK( 0x100eebf0, ProcessGetNotifyCount, "UAEKXZ" )
SCRIPT_PROCESS_HOOK( 0x100eec00, ProcessGetNotifyTime, "UAEMK@Z" )
SCRIPT_PROCESS_HOOK( 0x100f1980, ProcessGetNotifyText, "UAEPBDK@Z" )
SCRIPT_PROCESS_HOOK( 0x100f6180, ProcessUpdate, "UAE_NXZ" )
SCRIPT_PROCESS_HOOK( 0x100f61d0, ProcessVertexEvalGetUse, "UAE?AW4EEntVertexEvalBufferUse@3@W4EEntVertexEvalBuffer@3@@Z" )
SCRIPT_PROCESS_HOOK( 0x100f6250, ProcessVertexEval, "UAE_NAAVCEntVertexEval@3@@Z" )

/*-----------------------------------------------------------------------------
	RGemScriptsData.
-----------------------------------------------------------------------------*/

// (Stock 0x100f64e0.)
RGemScriptsData::RGemScriptsData()
{}
GLM_HOOK_SYM( 0x100f64e0, "??0RGemScriptsData@GLM@@QAE@XZ" )
// (Stock 0x100f6530.)
RGemScriptsData::~RGemScriptsData()
{}
GLM_HOOK_SYM( 0x100f6530, "??1RGemScriptsData@GLM@@UAE@XZ" )
GLM_HOOK( 0x100f66f0, FScriptDeleter<RGemScriptsData>::Delete )

// (Stock 0x100ee5d0.)
void* RGemScriptsData::operator new( size_t Size )
{
	void* Memory = MEM_GetAlloc()->MemMalloc( Size );
	memset( Memory, 0, Size );
	return Memory;
}
// (Stock 0x100ee5f0.)
void RGemScriptsData::operator delete( void* Memory )
{
	MEM_GetAlloc()->MemFree( Memory );
}
// (Stock 0x100ee650.)
GlmUnsignedLong RGemScriptsData::StaticGetClassFlags()	{ return 0; }

// (Stock 0x100f6910.)
RGemScriptsData* RGemScriptsData::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemScriptsData) );
	memset( Memory, 0, sizeof(RGemScriptsData) );
	return Memory ? GlmConstruct<RGemScriptsData>( Memory ) : 0;
}
GLM_HOOK( 0x100f6910, RGemScriptsData::StaticNew )

// (Stock 0x100eeb00: version 1, kept once read.)
void RGemScriptsData::StaticClassInit()
{
	StaticGetClass()->mVersion = 1;
	StaticGetClass()->mFlushable = false;
}
GLM_HOOK( 0x100eeb00, RGemScriptsData::StaticClassInit )

// (Stock 0x100f6970.)
RGemObjectDataClass* RGemScriptsData::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RGemObjectDataClass::StaticNew();
		sClass->ClassInit( "RGemScriptsData", RGemObjectData::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemObjectData::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x100f6970, RGemScriptsData::StaticGetClass )

// (Stock 0x100f6f00.)
RClass* RGemScriptsData::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100f6f00, "?GetClass@RGemScriptsData@GLM@@UAEPAVRClass@2@XZ" )

// The casts the stock DLL has out of line (stock 0x100f69c0, 0x100f6f10).
static RGemScriptsData* ScriptCastData( RObject* Object )	{ return Object ? (RGemScriptsData*)Object->Cast( RGemScriptsData::StaticGetClass() ) : 0; }
static RGemScripts* ScriptCastScripts( RObject* Object )	{ return Object ? (RGemScripts*)Object->Cast( RGemScripts::StaticGetClass() ) : 0; }
GLM_HOOK( 0x100f69c0, ScriptCastData )
GLM_HOOK( 0x100f6f10, ScriptCastScripts )

/*-----------------------------------------------------------------------------
	RGemScriptsBase (its functions in part 2's range that the class needs
	here: the share link, the group's name and attributes, the destructor).
-----------------------------------------------------------------------------*/

// (Stock 0x10093c50.)
RGemScriptsBase::CShareLink::CShareLink( RGemScriptsBase* Scripts )
:	mScripts( Scripts )
{}
GLM_HOOK_SYM( 0x10093c50, "??0CShareLink@RGemScriptsBase@GLM@@QAE@PAV12@@Z" )
// (Stock 0x10093d30, and TDatListItem's 0x10090340: out of the list.)
RGemScriptsBase::CShareLink::~CShareLink()
{
	ListUnlink();
}

// (Stock 0x10093cf0.)
const char* RGemScriptsBase::EntScriptGroupGetName()			{ return GemItemGetName(); }
// (Stock 0x10093d00.)
IGemAttrTable* RGemScriptsBase::EntScriptGroupGetAttributes()	{ return mAttributes; }
GLM_HOOK_SYM( 0x10093cf0, "?EntScriptGroupGetName@RGemScriptsBase@GLM@@UAEPBDXZ" )
GLM_HOOK_SYM( 0x10093d00, "?EntScriptGroupGetAttributes@RGemScriptsBase@GLM@@UAEPAVIGemAttrTable@2@XZ" )

// (Stock 0x10097780.)
RGemScriptsBase::~RGemScriptsBase()
{}
GLM_HOOK_SYM( 0x10097780, "??1RGemScriptsBase@GLM@@UAE@XZ" )

/*-----------------------------------------------------------------------------
	RGemScripts.
-----------------------------------------------------------------------------*/

// (Stock 0x10097740.)
RGemScriptsBase::RGemScriptsBase()
:	mShareLink( this )
{}
// (Stock 0x100ef0f0.)
RGemScripts::RGemScripts()
{}

// (Stock 0x100ef970: the constructors inline.)
RGemScripts* RGemScripts::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemScripts) );
	memset( Memory, 0, sizeof(RGemScripts) );
	return Memory ? GlmConstruct<RGemScripts>( Memory ) : 0;
}
GLM_HOOK( 0x100ef970, RGemScripts::StaticNew )

// (Stock 0x100ef130.)
RGemScripts::~RGemScripts()
{}
GLM_HOOK_SYM( 0x100ef130, "??1RGemScripts@GLM@@UAE@XZ" )
GLM_HOOK( 0x100ef1b0, FScriptDeleter<RGemScripts>::Delete )

// (Stock 0x100ee570.)
void* RGemScripts::operator new( size_t Size )
{
	void* Memory = MEM_GetAlloc()->MemMalloc( Size );
	memset( Memory, 0, Size );
	return Memory;
}
// (Stock 0x100ee5a0.)
void RGemScripts::operator delete( void* Memory )
{
	MEM_GetAlloc()->MemFree( Memory );
}
// (Stock 0x100ee5c0.)
GlmUnsignedLong RGemScripts::StaticGetClassFlags()	{ return 0; }

// (Stock 0x100f6a70.)
void RGemScripts::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemScripts";
	StaticGetClass()->mDataClass = RGemScriptsData::StaticGetClass();
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x9d;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Entity Scripts";
	StaticGetClass()->mDescription = "These objects contain command scripts for manipulating\nentities at runtime, using static animation frame sequences\nand/or dynamic animation effects.\n";
}
GLM_HOOK( 0x100f6a70, RGemScripts::StaticClassInit )

// (Stock 0x100f6eb0.)
RGemObjectClass* RGemScripts::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RGemObjectClass::StaticNew();
		sClass->ClassInit( "RGemScripts", RGemScriptsBase::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemScriptsBase::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x100f6eb0, RGemScripts::StaticGetClass )

// (Stock 0x100f7ce0.)
RClass* RGemScripts::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100f7ce0, "?GetClass@RGemScripts@GLM@@UAEPAVRClass@2@XZ" )

// The standard attributes: the counts the data is read with (made read-only, asked for on reading) and
// "AutoShare". (Stock 0x100ee910.)
void RGemScripts::GemObjInitAttributes()
{
	IGemAttrTable* Attrs = mAttributes;
	static const char* const Counts[] = { "ScriptCount", "ItemCount", "ParamCount", "ValueCount" };
	for( int i=0; i<4; i++ )
	{
		if( !Attrs->AttrFind( Counts[i], 0 ) )
			Attrs->AttrSetInt( Attrs->AttrAdd( Counts[i], 0 ), 0 );
		if( GlmUnsignedLong Attr = Attrs->AttrFind( Counts[i], 0 ) )
			Attrs->AttrSetUser( Attr, Attrs->AttrGetUser( Attr ) | 0x14 );
	}
	if( !Attrs->AttrFind( "AutoShare", 0 ) )
		Attrs->AttrSetString( Attrs->AttrAdd( "AutoShare", 0 ), 0 );
	if( GlmUnsignedLong Attr = Attrs->AttrFind( "AutoShare", 0 ) )
		Attrs->AttrSetUser( Attr, Attrs->AttrGetUser( Attr ) | 2 );
	GemScriptsSetShared( Attrs->AttrGetString( Attrs->AttrFind( "AutoShare", 0 ), 0 )!=0 );
}
GLM_HOOK_SYM( 0x100ee910, "?GemObjInitAttributes@RGemScripts@GLM@@UAEXXZ" )

// (Stock 0x100eeac0.)
bool RGemScripts::GemObjAttributeSet( GlmUnsignedLong Attr )
{
	IGemAttrTable* Attrs = mAttributes;
	if( Attr==Attrs->AttrFind( "AutoShare", 0 ) )
		GemScriptsSetShared( Attrs->AttrGetString( Attr, 0 )!=0 );
	return true;
}
GLM_HOOK_SYM( 0x100eeac0, "?GemObjAttributeSet@RGemScripts@GLM@@UAE_NK@Z" )

// The counts, from the data (when it is read). (Stock 0x100f6ae0.)
bool RGemScripts::GemObjAttributeGet( GlmUnsignedLong Attr )
{
	RGemScriptsData* Data = ScriptCastData( GemObjGetData( true ) );
	if( !Data )
		return true;
	IGemAttrTable* Attrs = mAttributes;
	GlmLong Count = 0;
	if( Attr==Attrs->AttrFind( "ScriptCount", 0 ) )
		Count = Data->mScripts.mCount;
	else if( Attr==Attrs->AttrFind( "ItemCount", 0 ) )
	{
		for( GlmUnsignedLong i=0; i<Data->mScripts.mCount; i++ )
			Count += Data->mScripts.mData[i].mItems.mCount;
	}
	else if( Attr==Attrs->AttrFind( "ParamCount", 0 ) )
	{
		// Records: the attributes of each script that are its own (user flag 1 clear), and the parameters.
		for( GlmUnsignedLong i=0; i<Data->mScripts.mCount; i++ )
		{
			RGemScriptsData::CScript& Script = Data->mScripts.mData[i];
			for( GlmUnsignedLong a=1; a<=Script.mAttributes->AttrGetCount(); a++ )
				if( Script.mAttributes->AttrGetType( a ) && !(Script.mAttributes->AttrGetUser( a ) & 1) )
					Count++;
			for( GlmUnsignedLong k=0; k<Script.mItems.mCount; k++ )
				Count += Script.mItems.mData[k].mParams.mCount;
		}
	}
	else if( Attr==Attrs->AttrFind( "ValueCount", 0 ) )
	{
		// Values: one for each of those attributes, and the parameters' values.
		for( GlmUnsignedLong i=0; i<Data->mScripts.mCount; i++ )
		{
			RGemScriptsData::CScript& Script = Data->mScripts.mData[i];
			for( GlmUnsignedLong a=1; a<=Script.mAttributes->AttrGetCount(); a++ )
				if( Script.mAttributes->AttrGetType( a ) && !(Script.mAttributes->AttrGetUser( a ) & 1) )
					Count++;
			for( GlmUnsignedLong k=0; k<Script.mItems.mCount; k++ )
			{
				AClass::CParamList& Params = Script.mItems.mData[k].mParams;
				for( GlmUnsignedLong p=0; p<Params.mCount; p++ )
					Count += Params.mData[p]->ParamGetValueCount();
			}
		}
	}
	else
		return true;
	Attrs->AttrSetInt( Attr, Count );
	return true;
}
GLM_HOOK_SYM( 0x100f6ae0, "?GemObjAttributeGet@RGemScripts@GLM@@UAE_NK@Z" )

// (Stock 0x100f6d40.)
GlmUnsignedLong RGemScripts::EntScriptGroupGetScriptCount()
{
	RGemScriptsData* Data = ScriptCastData( GemObjGetData( false ) );
	return Data ? Data->mScripts.mCount : 0;
}
GLM_HOOK_SYM( 0x100f6d40, "?EntScriptGroupGetScriptCount@RGemScripts@GLM@@UAEKXZ" )

// (Stock 0x100f6d70.)
IEntScript* RGemScripts::EntScriptGroupGetScript( GlmUnsignedLong Index )
{
	RGemScriptsData* Data = ScriptCastData( GemObjGetData( false ) );
	if( Data && Index<Data->mScripts.mCount )
		return &Data->mScripts.mData[Index];
	return 0;
}
GLM_HOOK_SYM( 0x100f6d70, "?EntScriptGroupGetScript@RGemScripts@GLM@@UAEPAVIEntScript@2@K@Z" )

// (Stock 0x100f6db0.)
IEntScript* RGemScripts::EntScriptGroupGetScriptNamed( const char* Name )
{
	if( !Name )
		return 0;
	RGemScriptsData* Data = ScriptCastData( GemObjGetData( false ) );
	if( !Data )
		return 0;
	CGemRefString Find( Name );
	for( GlmUnsignedLong i=0; i<Data->mScripts.mCount; i++ )
		if( Data->mScripts.mData[i].mName.mIndex==Find.mIndex )
			return &Data->mScripts.mData[i];
	return 0;
}
GLM_HOOK_SYM( 0x100f6db0, "?EntScriptGroupGetScriptNamed@RGemScripts@GLM@@UAEPAVIEntScript@2@PBD@Z" )

// The editor's dialogs: one, "Scripts" (stock 0x100ecf40, 0x100ecf50; the dialog class 0x100f45b0 is the editor's).
GlmUnsignedLong RGemScripts::GemObjGetEditDialogClassCount()		{ return 1; }
const char* RGemScripts::GemObjGetEditDialogName( GlmUnsignedLong Index )
{
	return Index ? 0 : "Scripts";
}
GLM_HOOK_SYM( 0x100ecf50, "?GemObjGetEditDialogName@RGemScripts@GLM@@UAEPBDK@Z" )
WDialogClass* RGemScripts::GemObjGetEditDialogClass( GlmUnsignedLong Index )
{
#if GLM_HYBRID
	return ((WDialogClass* (__thiscall*)( RGemScripts*, GlmUnsignedLong ))GlmStock( 0x100f45b0 ))( this, Index );
#else
	return 0;	// (the game has no editor)
#endif
}

// The data as the file has it: the scripts (48 bytes each: name, item count and first item, frame rate and count,
// attribute count and first record, 7 dwords not used), the items (32 bytes: ability class name, start frame,
// thread, parameter count, first record, flags, 3 dwords), the records of the scripts' attributes and of the
// items' parameters (16 bytes: name, type, index or value count, first value, a dword), the values (4 bytes
// each). The object's attributes ScriptCount, ItemCount, ParamCount (records) and ValueCount give the counts.
// (Stock 0x100f6f30.)
//
// Compared with the stock code instruction by instruction (2026-11-25), every read, seek, call and argument
// count is the stock's; the stock frame's slots (esp after the pushes, 0x6c bytes below the entry): +0x20
// ScriptCount, +0x2c ItemCount, +0x30 ParamCount (ValueCount is read and dropped, 0x100f6fdf), +0x1c/+0x4c
// the script's item count and first item (0x100f7066, 0x100f7088), +0x74/+0x38 its attribute count and first
// record (0x100f7128, 0x100f7145); records at (ScriptCount*3 + ItemCount*2 + first)*16 (0x100f719c-0x100f71aa,
// 0x100f7803-0x100f781d), values at ((that + ParamCount)*4 + value)*4 (0x100f71bd-0x100f71c6, 0x100f728a,
// 0x100f7985-0x100f79a8); the type switches 0x100f7ca0 (attributes: slots 0x3c/0x44/0x4c/0x54 of the table
// after AttrAdd 0x14) and 0x100f7cb0 (values: slots 0/2/4/6 after ParamGetValue( v, true ) 0x14). Checked
// against all 232 scripts objects of retail/Meshes: (records + ParamCount)*4 + ValueCount dwords is each data
// block's size exactly. The start-up crash this function caused was not here but in callees (AddParam through
// CopyParams, BuildThreadInfo), which wrote the first element of an empty array at address 0: see the top of
// the file.
bool RGemScriptsData::GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version )
{
	if( !File || Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GlmCast<RGemObject>( mParent )->mAttributes;
	GlmUnsignedLong ScriptCount = Attrs->AttrGetInt( Attrs->AttrFind( "ScriptCount", 0 ), 0 );
	GlmUnsignedLong ItemCount = Attrs->AttrGetInt( Attrs->AttrFind( "ItemCount", 0 ), 0 );
	GlmUnsignedLong RecordCount = Attrs->AttrGetInt( Attrs->AttrFind( "ParamCount", 0 ), 0 );
	Attrs->AttrGetInt( Attrs->AttrFind( "ValueCount", 0 ), 0 );
	if( !ScriptCount )
		return true;
	mScripts.Add( ScriptCount );
	GlmUnsignedLong Records = ScriptCount*3 + ItemCount*2;		// where the records begin, in 16 bytes
	GlmUnsignedLong Values = (Records + RecordCount)*4;			// where the values begin, in 4 bytes
	for( GlmUnsignedLong s=0; s<ScriptCount; s++ )
	{
		CScript& Script = mScripts.mData[s];
		Script.mName = ScriptReadDword( File );
		GlmUnsignedLong Items = ScriptReadWord( File );
		GlmUnsignedLong FirstItem = ScriptReadWord( File );
		Script.mFrameRate = ScriptReadFloat( File );
		Script.mFrameCount = ScriptReadFloat( File );
		Script.mAttributes = GlmCast<RGemObject>( mParent )->GemObjCreatePrivateAttributes( 0 );
		Script.mScripts = ScriptCastScripts( GlmCast<RGemObject>( mParent ) );
		Script.mSerial = 0;
		GlmUnsignedLong Attributes = ScriptReadWord( File );
		GlmUnsignedLong FirstAttribute = ScriptReadWord( File );
		for( int i=0; i<7; i++ )
			ScriptReadDword( File );

		// The script's attributes.
		if( Attributes )
		{
			Script.mAttributes->AttrSetNotifyModify( false );
			GlmUnsignedLong Back = File->FileTell();
			File->FileSeek( (Records + FirstAttribute)*16 );
			for( GlmUnsignedLong a=0; a<Attributes; a++ )
			{
				CGemRefString Name( ScriptReadDword( File ) );
				GlmUnsignedLong Type = ScriptReadWord( File );
				GlmUnsignedLong Index = ScriptReadWord( File );
				GlmUnsignedLong Value = ScriptReadDword( File );
				ScriptReadDword( File );
				GlmUnsignedLong Next = File->FileTell();
				File->FileSeek( (Values + Value)*4 );
				IGemAttrTable* ScriptAttrs = Script.mAttributes;
				switch( Type )
				{
				case IGemAttrTable::ATTR_Int:
				{
					GlmLong Int = ScriptReadDword( File );
					ScriptAttrs->AttrSetInt( ScriptAttrs->AttrAdd( *Name, Index ), Int );
					break;
				}
				case IGemAttrTable::ATTR_Float:
				{
					float Float = ScriptReadFloat( File );
					ScriptAttrs->AttrSetFloat( ScriptAttrs->AttrAdd( *Name, Index ), Float );
					break;
				}
				case IGemAttrTable::ATTR_String:
				{
					CGemRefString Text( ScriptReadDword( File ) );
					ScriptAttrs->AttrSetString( ScriptAttrs->AttrAdd( *Name, Index ), *Text );
					break;
				}
				case IGemAttrTable::ATTR_Object:
				{
					RObject* Object = GemFixupObject( ScriptReadDword( File ) );	// (an object: the data's fixups made it one)
					ScriptAttrs->AttrSetObject( ScriptAttrs->AttrAdd( *Name, Index ), Object );
					break;
				}
				}
				File->FileSeek( Next );
			}
			File->FileSeek( Back );
			Script.mAttributes->AttrSetNotifyModify( true );
		}

		// The items: each takes its class's parameters, with the values of the file.
		if( Items )
		{
			GlmUnsignedLong Back = File->FileTell();
			Script.mItems.Add( Items );
			File->FileSeek( ScriptCount*48 + FirstItem*32 );
			for( GlmUnsignedLong k=0; k<Items; k++ )
			{
				SItem& Item = Script.mItems.mData[k];
				Item.mClassName = ScriptReadDword( File );
				Item.mClass = 0;
				if( Item.mClassName.mIndex )
				{
					GlmUnsignedLong Classes = RClass::StaticGetClassCount();
					for( GlmUnsignedLong c=0; c<Classes; c++ )
					{
						AClass* Class = ScriptCastClass( RClass::StaticGetClassIndexed( c ) );
						if( Class && Class->mNames[0].mIndex==Item.mClassName.mIndex )
						{
							Item.mClass = Class;
							Item.mParams.CopyParams( Class->mParams );
							break;
						}
					}
					if( !Item.mClass )
					{
						LOG_Logf( (char*)"Unable to find ability class \"%s\"", *Item.mClassName );
						Item.mClassName = GlmUnsignedLong( 0 );
					}
				}
				Item.mStart = ScriptReadFloat( File );
				Item.mThread = ScriptReadWord( File );
				GlmUnsignedLong Params = ScriptReadWord( File );
				GlmUnsignedLong FirstParam = ScriptReadDword( File );
				Item.mFlags = ScriptReadDword( File );
				for( int i=0; i<3; i++ )
					ScriptReadDword( File );
				if( !Params )
					continue;
				GlmUnsignedLong ItemBack = File->FileTell();
				File->FileSeek( (Records + FirstParam)*16 );
				for( GlmUnsignedLong p=0; p<Params; p++ )
				{
					CGemRefString Name( ScriptReadDword( File ) );
					GlmUnsignedLong Type = ScriptReadWord( File );
					GlmUnsignedLong Count = ScriptReadWord( File );
					GlmUnsignedLong Value = ScriptReadDword( File );
					ScriptReadDword( File );
					if( !Count )
						continue;
					AClass::IParam* Param = Item.mParams.FindParam( Name );
					if( !Param )
						continue;
					if( Param->ParamGetCount() && Count>Param->ParamGetCount() )
						Count = Param->ParamGetCount();
					Param->ParamRemoveValues( 0, Param->ParamGetValueCount() );
					if( !Count )
						continue;
					GlmUnsignedLong Next = File->FileTell();
					File->FileSeek( (Values + Value)*4 );
					switch( Type )
					{
					case AClass::IParam::PARAM_Integer:
						for( GlmUnsignedLong v=0; v<Count; v++ )
						{
							AClass::IParamValue* Slot = Param->ParamGetValue( v, true );
							Slot->ValueSetInt( ScriptReadDword( File ) );
						}
						break;
					case AClass::IParam::PARAM_Float:
						for( GlmUnsignedLong v=0; v<Count; v++ )
						{
							AClass::IParamValue* Slot = Param->ParamGetValue( v, true );
							Slot->ValueSetFloat( ScriptReadFloat( File ) );
						}
						break;
					case AClass::IParam::PARAM_String:
						for( GlmUnsignedLong v=0; v<Count; v++ )
						{
							CGemRefString Text( ScriptReadDword( File ) );
							Param->ParamGetValue( v, true )->ValueSetString( *Text );
						}
						break;
					case AClass::IParam::PARAM_Object:
						for( GlmUnsignedLong v=0; v<Count; v++ )
						{
							AClass::IParamValue* Slot = Param->ParamGetValue( v, true );
							Slot->ValueSetObject( GemFixupObject( ScriptReadDword( File ) ) );
						}
						break;
					}
					File->FileSeek( Next );
				}
				File->FileSeek( ItemBack );
			}
			File->FileSeek( Back );
		}
	}
	for( GlmUnsignedLong s=0; s<ScriptCount; s++ )
		mScripts.mData[s].BuildThreadInfo();
	return true;
}
GLM_HOOK_SYM( 0x100f6f30, "?GemObjDataLoad@RGemScriptsData@GLM@@UAE_NPAVIFileRead@2@K@Z" )

// A value written from a temporary, as the stock code writes them (Size bytes of it: a word is the low half).
template<class T> static inline void ScriptWrite( IFileWrite* File, T Value, GlmUnsignedLong Size )
{
	File->FileWrite( &Value, Size );
}

// Whether a script's attribute is saved with it: a used entry that is the script's own (user flag 1 clear).
static inline bool ScriptAttrSaved( IGemAttrTable* Attrs, GlmUnsignedLong Attr )
{
	return Attrs->AttrGetType( Attr ) && !(Attrs->AttrGetUser( Attr ) & 1);
}

//
// The data as GemObjDataLoad reads it: the scripts (their attribute records counted first), the items, the
// records of the scripts' attributes, then of the items' parameters (record and value numbers running on across
// all of them), the attributes' values, the parameters' values. Names and objects noted in the fixups. Nothing
// at all (not even the fixups' end) when there are no scripts; ItemCount, ParamCount and ValueCount are read and
// not used. (Stock 0x100f5360, the editor's.)
//
bool RGemScriptsData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	if( !File )
		return false;
	IGemAttrTable* Attrs = GlmCast<RGemObject>( mParent )->mAttributes;
	GlmUnsignedLong ScriptCount = Attrs->AttrGetInt( Attrs->AttrFind( "ScriptCount", 0 ), 0 );
	Attrs->AttrGetInt( Attrs->AttrFind( "ItemCount", 0 ), 0 );
	Attrs->AttrGetInt( Attrs->AttrFind( "ParamCount", 0 ), 0 );
	Attrs->AttrGetInt( Attrs->AttrFind( "ValueCount", 0 ), 0 );
	if( !ScriptCount )
		return true;
	if( !Fixups )
		return false;
	Fixups->FixupClear();
	GlmUnsignedLong FirstItem = 0, FirstRecord = 0, FirstValue = 0;

	// The scripts (48 bytes each).
	for( GlmUnsignedLong s=0; s<ScriptCount; s++ )
	{
		CScript& Script = mScripts.mData[s];
		GlmUnsignedLong Attributes = 0;
		for( GlmUnsignedLong a=1; a<=Script.mAttributes->AttrGetCount(); a++ )
			if( ScriptAttrSaved( Script.mAttributes, a ) )
				Attributes++;
		Fixups->FixupAddNames( File->FileTell(), 1 );
		ScriptWrite<GlmUnsignedLong>( File, Script.mName.mIndex, 4 );
		ScriptWrite<GlmUnsignedLong>( File, Script.mItems.mCount, 2 );
		ScriptWrite<GlmUnsignedLong>( File, FirstItem, 2 );
		FirstItem += Script.mItems.mCount;
		ScriptWrite<float>( File, Script.mFrameRate, 4 );
		ScriptWrite<float>( File, Script.mFrameCount, 4 );
		ScriptWrite<GlmUnsignedLong>( File, Attributes, 2 );
		ScriptWrite<GlmUnsignedLong>( File, FirstRecord, 2 );
		FirstRecord += Attributes;
		for( int i=7; i; i-- )
			ScriptWrite<GlmUnsignedLong>( File, 0, 4 );
	}

	// The items (32 bytes each).
	for( GlmUnsignedLong s=0; s<ScriptCount; s++ )
	{
		CScript& Script = mScripts.mData[s];
		for( GlmUnsignedLong k=0; k<Script.mItems.mCount; k++ )
		{
			SItem& Item = Script.mItems.mData[k];
			Fixups->FixupAddNames( File->FileTell(), 1 );
			ScriptWrite<GlmUnsignedLong>( File, Item.mClassName.mIndex, 4 );
			ScriptWrite<float>( File, Item.mStart, 4 );
			ScriptWrite<GlmUnsignedLong>( File, (unsigned short)Item.mThread, 2 );
			ScriptWrite<GlmUnsignedLong>( File, Item.mParams.mCount, 2 );
			ScriptWrite<GlmUnsignedLong>( File, FirstRecord, 4 );
			FirstRecord += Item.mParams.mCount;
			ScriptWrite<GlmUnsignedLong>( File, Item.mFlags, 4 );
			for( int i=3; i; i-- )
				ScriptWrite<GlmUnsignedLong>( File, 0, 4 );
		}
	}

	// The records (16 bytes each) of the scripts' attributes: one value each.
	for( GlmUnsignedLong s=0; s<ScriptCount; s++ )
	{
		CScript& Script = mScripts.mData[s];
		for( GlmUnsignedLong a=1; a<=Script.mAttributes->AttrGetCount(); a++ )
		{
			if( !ScriptAttrSaved( Script.mAttributes, a ) )
				continue;
			CGemRefString Name( Script.mAttributes->AttrGetName( a ) );
			Fixups->FixupAddNames( File->FileTell(), 1 );
			ScriptWrite<GlmUnsignedLong>( File, Name.mIndex, 4 );
			ScriptWrite<GlmUnsignedLong>( File, Script.mAttributes->AttrGetType( a ), 2 );
			ScriptWrite<GlmUnsignedLong>( File, Script.mAttributes->AttrGetIndex( a ), 2 );
			ScriptWrite<GlmUnsignedLong>( File, FirstValue, 4 );
			FirstValue++;
			ScriptWrite<GlmUnsignedLong>( File, 0, 4 );
		}
	}

	// The records of the items' parameters: their values' count and first.
	for( GlmUnsignedLong s=0; s<ScriptCount; s++ )
	{
		CScript& Script = mScripts.mData[s];
		for( GlmUnsignedLong k=0; k<Script.mItems.mCount; k++ )
		{
			AClass::CParamList& Params = Script.mItems.mData[k].mParams;
			for( GlmUnsignedLong p=0; p<Params.mCount; p++ )
			{
				AClass::IParam* Param = Params.mData[p];
				Fixups->FixupAddNames( File->FileTell(), 1 );
				ScriptWrite<GlmUnsignedLong>( File, Param->ParamGetNameRef().mIndex, 4 );
				ScriptWrite<GlmUnsignedLong>( File, Param->ParamGetType(), 2 );
				ScriptWrite<GlmUnsignedLong>( File, Param->ParamGetValueCount(), 2 );
				ScriptWrite<GlmUnsignedLong>( File, FirstValue, 4 );
				FirstValue += Param->ParamGetValueCount();
				ScriptWrite<GlmUnsignedLong>( File, 0, 4 );
			}
		}
	}

	// The scripts' attributes' values (4 bytes each).
	for( GlmUnsignedLong s=0; s<ScriptCount; s++ )
	{
		IGemAttrTable* ScriptAttrs = mScripts.mData[s].mAttributes;
		for( GlmUnsignedLong a=1; a<=ScriptAttrs->AttrGetCount(); a++ )
		{
			if( !ScriptAttrSaved( ScriptAttrs, a ) )
				continue;
			switch( ScriptAttrs->AttrGetType( a ) )
			{
			case IGemAttrTable::ATTR_Int:
				ScriptWrite<GlmLong>( File, ScriptAttrs->AttrGetInt( a, 0 ), 4 );
				break;
			case IGemAttrTable::ATTR_Float:
				ScriptWrite<float>( File, ScriptAttrs->AttrGetFloat( a, 0.f ), 4 );
				break;
			case IGemAttrTable::ATTR_String:
			{
				CGemRefString Text( ScriptAttrs->AttrGetString( a, 0 ) );
				Fixups->FixupAddNames( File->FileTell(), 1 );
				ScriptWrite<GlmUnsignedLong>( File, Text.mIndex, 4 );
				break;
			}
			case IGemAttrTable::ATTR_Object:
				Fixups->FixupAddObjects( File->FileTell(), 1 );
				ScriptWrite<GlmUnsignedLong>( File, GemFixupValue( ScriptAttrs->AttrGetObject( a, 0 ) ), 4 );
				break;
			}
		}
	}

	// The items' parameters' values.
	for( GlmUnsignedLong s=0; s<ScriptCount; s++ )
	{
		CScript& Script = mScripts.mData[s];
		for( GlmUnsignedLong k=0; k<Script.mItems.mCount; k++ )
		{
			AClass::CParamList& Params = Script.mItems.mData[k].mParams;
			for( GlmUnsignedLong p=0; p<Params.mCount; p++ )
			{
				AClass::IParam* Param = Params.mData[p];
				switch( Param->ParamGetType() )
				{
				case AClass::IParam::PARAM_Integer:
					for( GlmUnsignedLong v=0; v<Param->ParamGetValueCount(); v++ )
						ScriptWrite<GlmLong>( File, Param->ParamGetValue( v, true )->ValueGetInt(), 4 );
					break;
				case AClass::IParam::PARAM_Float:
					for( GlmUnsignedLong v=0; v<Param->ParamGetValueCount(); v++ )
						ScriptWrite<float>( File, Param->ParamGetValue( v, true )->ValueGetFloat(), 4 );
					break;
				case AClass::IParam::PARAM_String:
					for( GlmUnsignedLong v=0; v<Param->ParamGetValueCount(); v++ )
					{
						Fixups->FixupAddNames( File->FileTell(), 1 );
						CGemRefString Text( Param->ParamGetValue( v, true )->ValueGetString() );
						ScriptWrite<GlmUnsignedLong>( File, Text.mIndex, 4 );
					}
					break;
				case AClass::IParam::PARAM_Object:
					for( GlmUnsignedLong v=0; v<Param->ParamGetValueCount(); v++ )
					{
						Fixups->FixupAddObjects( File->FileTell(), 1 );
						ScriptWrite<GlmUnsignedLong>( File, GemFixupValue( Param->ParamGetValue( v, true )->ValueGetObject() ), 4 );
					}
					break;
				}
			}
		}
	}
	Fixups->FixupEnd();
	return true;
}
GLM_HOOK_SYM( 0x100f5360, "?GemObjDataSave@RGemScriptsData@GLM@@UAE_NPAVIFileWrite@2@PAVIGemFixupTable@2@@Z" )

/*-----------------------------------------------------------------------------
	The out-of-line array helpers of the range (element, stock address).
-----------------------------------------------------------------------------*/

GLM_HOOK( 0x100ed180, FScriptArray<FScriptBytes<4>>::Fit )
GLM_HOOK( 0x100ed4e0, FScriptArray<AClass::SCategory>::Add )
GLM_HOOK( 0x100ed580, FScriptArray<AClass::CValueInteger>::Fit )
GLM_HOOK( 0x100ed640, FScriptArray<AClass::CValueFloat>::Fit )
GLM_HOOK( 0x100ed700, FScriptArray<AClass::CValueString>::Fit )
GLM_HOOK( 0x100ed780, FScriptArray<AClass::CValueObject>::Fit )
GLM_HOOK( 0x100ed840, FScriptArray<RGemScriptsData::SThreadInfoBlock>::Add )
GLM_HOOK( 0x100ed8e0, FScriptArray<RGemScriptsData::SItem>::Add )
GLM_HOOK( 0x100ed980, FScriptArray<TDatArray<RGemScriptsData::SThreadInfoBlock>>::Fit )
GLM_HOOK( 0x100ed9f0, FScriptArray<TDatArray<RGemScriptsData::SThreadInfoBlock>>::Add )
GLM_HOOK( 0x100eda90, FScriptArray<RGemScriptsData::CScript>::Add )
GLM_HOOK( 0x100edb20, FScriptArray<RGemScriptsData::CScriptThread>::Fit )
GLM_HOOK( 0x100edb90, FScriptArray<RGemScriptsData::CScriptThread>::Add )
GLM_HOOK( 0x100edc20, FScriptArray<RGemScriptsData::SNotify>::Fit )
GLM_HOOK( 0x100edc90, FScriptArray<RGemScriptsData::SNotify>::Add )
GLM_HOOK( 0x100edd20, FScriptArray<AClass::IParam*>::Add )
GLM_HOOK( 0x100eddb0, FScriptArray<AClass*>::Add )
GLM_HOOK( 0x100edf20, FScriptArray<RGemScriptsData::SItem>::Fit )
GLM_HOOK( 0x100edf90, FScriptArray<RGemScriptsData::CScript>::Fit )
GLM_HOOK( 0x100ee050, FScriptArray<RGemScriptsData::SItem*>::Fit )
GLM_HOOK( 0x100ee0c0, FScriptArray<RGemScriptsData::SItem*>::Add )
GLM_HOOK( 0x100ee3a0, FScriptArray<RGemScriptsData::SThreadInfoBlock>::Fit )
GLM_HOOK( 0x100f2820, FScriptArray<AClass::CValueInteger>::Add )
GLM_HOOK( 0x100f2b00, FScriptArray<AClass::CValueFloat>::Add )
GLM_HOOK( 0x100f2de0, FScriptArray<AClass::CValueString>::Add )
GLM_HOOK( 0x100f30d0, FScriptArray<AClass::CValueObject>::Add )
GLM_HOOK( 0x100ef2c0, FScriptArray<AClass::IParam*>::Destroy )
GLM_HOOK( 0x100ef390, FScriptArray<AClass::CValueInteger>::Destroy )
GLM_HOOK( 0x100ef420, FScriptArray<AClass::CValueFloat>::Destroy )
GLM_HOOK( 0x100f2560, FScriptArray<AClass::CValueString>::Destroy )
GLM_HOOK( 0x100f1a30, FScriptArray<AClass::CValueObject>::Destroy )
GLM_HOOK( 0x100efeb0, FScriptArray<RGemScriptsData::CScriptThread>::Destroy )
GLM_HOOK( 0x100eff40, FScriptArray<RGemScriptsData::SItem*>::Destroy )
GLM_HOOK( 0x100f0060, FScriptArray<RGemScriptsData::SThreadInfoBlock>::Destroy )
GLM_HOOK( 0x100f0110, FScriptArray<RGemScriptsData::SThreadInfoBlock>::Destroy )
GLM_HOOK( 0x100f20d0, FScriptArray<TDatArray<RGemScriptsData::SThreadInfoBlock>>::Destroy )
GLM_HOOK( 0x100f25d0, FScriptArray<RGemScriptsData::SItem>::Destroy )
GLM_HOOK( 0x100f3490, FScriptArray<RGemScriptsData::SNotify>::Destroy )
GLM_HOOK( 0x100f6470, FScriptArray<RGemScriptsData::CScript>::Destroy )
GLM_HOOK( 0x100f0790, FScriptArray<AClass::CValueObject>::RemoveAt )
GLM_HOOK( 0x100f0da0, FScriptArray<TDatArray<RGemScriptsData::SThreadInfoBlock>>::RemoveAt )
GLM_HOOK( 0x100f1d50, FScriptArray<RGemScriptsData::SItem>::RemoveAt )
GLM_HOOK( 0x100f1df0, FScriptArray<AClass::CValueString>::RemoveAt )
GLM_HOOK( 0x100f1e90, FScriptArray<RGemScriptsData::SNotify>::RemoveAt )
GLM_HOOK( 0x100f3f50, FScriptArray<RGemScriptsData::CScript>::RemoveAt )
GLM_HOOK( 0x100f0930, FScriptArray<AClass::SCategory>::AddNew )
GLM_HOOK( 0x100f0c00, FScriptArray<TDatArray<RGemScriptsData::SThreadInfoBlock>>::AddNew )
GLM_HOOK( 0x100f1b30, FScriptArray<RGemScriptsData::SItem>::AddNew )
GLM_HOOK( 0x100f1c00, FScriptArray<RGemScriptsData::SNotify>::AddNew )
GLM_HOOK( 0x100f2900, FScriptArray<AClass::CValueInteger>::AddNew )
GLM_HOOK( 0x100f2be0, FScriptArray<AClass::CValueFloat>::AddNew )
GLM_HOOK( 0x100f2ec0, FScriptArray<AClass::CValueString>::AddNew )
GLM_HOOK( 0x100f31b0, FScriptArray<AClass::CValueObject>::AddNew )
GLM_HOOK( 0x100f3410, FScriptArray<RGemScriptsData::CScript>::AddNew )
GLM_HOOK( 0x100f0890, FScriptArray<AClass::SCategory>::Construct )
GLM_HOOK( 0x100f09b0, FScriptArray<TDatArray<RGemScriptsData::SThreadInfoBlock>>::Construct )
GLM_HOOK( 0x100f1aa0, FScriptArray<RGemScriptsData::SItem>::Construct )
GLM_HOOK( 0x100efe00, FScriptArray<AClass::CValueObject>::Construct )
GLM_HOOK( 0x100f3370, FScriptArray<RGemScriptsData::CScript>::Construct )
GLM_HOOK( 0x100f0600, FScriptArray<CDatString>::Assign )
GLM_HOOK( 0x100f2760, FScriptArray<AClass::CValueInteger>::Assign )
GLM_HOOK( 0x100f2a40, FScriptArray<AClass::CValueFloat>::Assign )
GLM_HOOK( 0x100f2cd0, FScriptArray<AClass::CValueString>::Assign )
GLM_HOOK( 0x100f2fc0, FScriptArray<AClass::CValueObject>::Assign )
GLM_HOOK( 0x100f0e20, FScriptDestructor<RGemScriptsData::SNotify>::Destroy )

/*-----------------------------------------------------------------------------
	The grammar of the agents' scripts (RGemAgent's text: channels, inputs,
	actions, tests, transitions), parsed with FEAST. The parser is made once;
	the agent code (part 3) parses with it. Node tags are the agent code's.
-----------------------------------------------------------------------------*/

// FEAST in the hybrid build: the stock DLL's copy (it keeps the client it allocates through).
#if GLM_HYBRID
static FEAST::ILibClient* ScriptFeastSetClient( FEAST::ILibClient* Client )
{
	return ((FEAST::ILibClient* (__cdecl*)( FEAST::ILibClient* ))GlmStock( 0x101c6510 ))( Client );
}
static FEAST::IPrsParser* ScriptFeastPrsCreate( GlmUnsignedLong LookAhead )
{
	return ((FEAST::IPrsParser* (__cdecl*)( GlmUnsignedLong ))GlmStock( 0x101c6820 ))( LookAhead );
}
#else
static FEAST::ILibClient* ScriptFeastSetClient( FEAST::ILibClient* Client )	{ return FEAST::LIB_SetClient( Client ); }
static FEAST::IPrsParser* ScriptFeastPrsCreate( GlmUnsignedLong LookAhead )		{ return FEAST::IPrsParser::PrsCreate( LookAhead ); }
#endif

GLM_API FEAST::ILibClient* SCR_FeastGetClient();

#if !GLM_HYBRID
// What the block comment's lexer callback throws (stock: a 0x100-byte exception object, 0x100ad9c0/0x100ad9f0).
class XAgentScriptError : public FEAST::XLibException
{
public:
	char	mText[252];
	XAgentScriptError( const char* Text )	{ strncpy( mText, Text, sizeof(mText)-1 ); mText[sizeof(mText)-1] = 0; }
	const char* LibExceptionGetText()		{ return mText; }
};

// A block comment: skipped to its "*/". (Stock 0x100adae0, in part 2's range; the hybrid build takes the stock one,
// whose exception the stock FEAST catches.)
static void AgentScriptBlockComment( FEAST::ILexLexer* Lexer, FEAST::SLexToken* Token )
{
	char Ch = Lexer->LexGetChar( true );
	for( ;; )
	{
		if( !Ch )
			throw XAgentScriptError( "Found block comment without terminating \"*/\"" );
		if( Ch=='*' && Lexer->LexGetChar( false )=='/' )
			break;
		Ch = Lexer->LexGetChar( true );
	}
	Lexer->LexGetChar( true );
	Token->mTag = 0;
}
#endif

GLM_VAR( FEAST::IPrsParser*, GAgentScriptParser, 0x102ae428 )

// (Stock 0x100adb70.)
FEAST::IPrsParser* GEM_AgentScriptParser()
{
	if( GAgentScriptParser() )
		return GAgentScriptParser();
	FEAST::ILibClient* OldClient = ScriptFeastSetClient( SCR_FeastGetClient() );
	FEAST::IPrsParser* Parser = GAgentScriptParser() = ScriptFeastPrsCreate( 0 );
	FEAST::ILexLexer* Lexer = Parser->PrsGetLexer();
	Lexer->LexCaseSensitivity( false );
	Lexer->LexTokenPriority( 0 );
	Lexer->LexRegisterToken( 0, "." );
	Lexer->LexTokenPriority( 1 );
	Lexer->LexRegisterToken( 0, Lexer->LexGetStockRegex( FEAST::LEXREGEX_Whitespace ) );
	Lexer->LexRegisterToken( 0, Lexer->LexGetStockRegex( FEAST::LEXREGEX_EolComment ) );
	Lexer->LexRegisterToken( 1, "\\/\\*" );	// (\/\*)
#if GLM_HYBRID
	Lexer->LexTokenIntercept( 1, (void (*)( FEAST::ILexLexer*, FEAST::SLexToken* ))GlmStock( 0x100adae0 ) );
#else
	Lexer->LexTokenIntercept( 1, AgentScriptBlockComment );
#endif
	Lexer->LexRegisterToken( 2, Lexer->LexGetStockRegex( FEAST::LEXREGEX_Identifier ) );
	Lexer->LexRegisterToken( 3, Lexer->LexGetStockRegex( FEAST::LEXREGEX_String ) );
	Lexer->LexRegisterToken( 4, Lexer->LexGetStockRegex( FEAST::LEXREGEX_DecInteger ) );
	Lexer->LexRegisterToken( 5, Lexer->LexGetStockRegex( FEAST::LEXREGEX_Float ) );
	GAgentScriptParser()->PrsRegisterT( "IDENTIFIER", 2, 1 );
	GAgentScriptParser()->PrsRegisterT( "STRING", 3, 2 );
	GAgentScriptParser()->PrsRegisterT( "INTEGER", 4, 3 );
	GAgentScriptParser()->PrsRegisterT( "FLOAT", 5, 4 );
	GAgentScriptParser()->PrsRegisterNT( "start", "global_item_list", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "global_item_list", "global_item", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "global_item_list", "global_item_list:1 global_item:2", 0x05 );
	GAgentScriptParser()->PrsRegisterNT( "global_item", "\"channels\" '{' channel_item_list:1 '}'", 0x06 );
	GAgentScriptParser()->PrsRegisterNT( "global_item", "\"inputs\" '{' input_item_list:1 '}'", 0x08 );
	GAgentScriptParser()->PrsRegisterNT( "global_item", "\"action\" IDENTIFIER:1 action_statement_list:2", 0x0c );
	GAgentScriptParser()->PrsRegisterNT( "global_item", "\"test\" '{' test_item_list:1 '}'", 0x2e );
	GAgentScriptParser()->PrsRegisterNT( "global_item", "\"transition\" IDENTIFIER:1 '{' trans_item_list:2 '}'", 0x0d );
	GAgentScriptParser()->PrsRegisterNT( "channel_item_list", "channel_item", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "channel_item_list", "channel_item_list:1 channel_item:2", 0x05 );
	GAgentScriptParser()->PrsRegisterNT( "channel_item", "IDENTIFIER:1 ';'", 0x07 );
	GAgentScriptParser()->PrsRegisterNT( "input_item_list", "input_item", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "input_item_list", "input_item_list:1 input_item:2", 0x05 );
	GAgentScriptParser()->PrsRegisterNT( "input_item", "IDENTIFIER:1 '=' input_item_choice_list:2 ';'", 0x09 );
	GAgentScriptParser()->PrsRegisterNT( "input_item", "'.' IDENTIFIER:1 '=' input_item_choice_list:2 ';'", 0x0a );
	GAgentScriptParser()->PrsRegisterNT( "input_item_choice_list", "input_item_choice", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "input_item_choice_list", "input_item_choice_list:1 ',' input_item_choice:2", 0x05 );
	GAgentScriptParser()->PrsRegisterNT( "input_item_choice", "IDENTIFIER", 0x0b );
	GAgentScriptParser()->PrsRegisterNT( "input_item_choice", "IDENTIFIER:1 STRING:2", 0x0b );
	GAgentScriptParser()->PrsRegisterNT( "test_item_list", "test_item", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "test_item_list", "test_item_list:1 test_item:2", 0x05 );
	GAgentScriptParser()->PrsRegisterNT( "test_item", "\"onpress\" STRING:1 test_item_bind:2", 0x2f );
	GAgentScriptParser()->PrsRegisterNT( "test_item", "\"onpress\" STRING:1 '{' test_item_bind_list:2 '}'", 0x2f );
	GAgentScriptParser()->PrsRegisterNT( "test_item", "\"onrelease\" STRING:1 test_item_bind:2", 0x30 );
	GAgentScriptParser()->PrsRegisterNT( "test_item", "\"onrelease\" STRING:1 '{' test_item_bind_list:2 '}'", 0x30 );
	GAgentScriptParser()->PrsRegisterNT( "test_item_bind_list", "test_item_bind", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "test_item_bind_list", "test_item_bind_list:1 test_item_bind:2", 0x05 );
	GAgentScriptParser()->PrsRegisterNT( "test_item_bind", "\"bind\" IDENTIFIER:1 '=' IDENTIFIER:2 ';'", 0x31 );
	GAgentScriptParser()->PrsRegisterNT( "test_item_bind", "\"call\" IDENTIFIER:1 ';'", 0x1b );
	GAgentScriptParser()->PrsRegisterNT( "trans_item_list", "trans_item", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "trans_item_list", "trans_item_list:1 trans_item:2", 0x05 );
	GAgentScriptParser()->PrsRegisterNT( "trans_item", "\"from\" IDENTIFIER:1 '=' IDENTIFIER:3 ';'", 0x0e );
	GAgentScriptParser()->PrsRegisterNT( "trans_item", "\"from\" IDENTIFIER:1 \"to\" IDENTIFIER:2 '=' IDENTIFIER:3 ';'", 0x0e );
	GAgentScriptParser()->PrsRegisterNT( "trans_item", "\"to\" IDENTIFIER:2 '=' IDENTIFIER:3 ';'", 0x0e );
	GAgentScriptParser()->PrsRegisterNT( "action_statement_list", "action_statement", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "action_statement_list", "action_statement_list:1 action_statement:2", 0x05 );
	GAgentScriptParser()->PrsRegisterNT( "action_statement", "action_compound_statement", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "action_statement", "action_selection_statement", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "action_statement", "action_block_statement", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "action_statement", "action_command_statement", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "action_compound_statement", "'{' '}'", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "action_compound_statement", "'{' action_statement_list:1 '}'", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "action_selection_statement", "\"if\" '(' action_condition_expr:1 ')' action_statement:2", 0x0f );
	GAgentScriptParser()->PrsRegisterNT( "action_selection_statement", "\"if\" '(' action_condition_expr:1 ')' action_statement:2 \"else\" action_statement:3", 0x0f );
	GAgentScriptParser()->PrsRegisterNT( "action_block_statement", "\"set\" IDENTIFIER:1 action_statement:2", 0x14 );
	GAgentScriptParser()->PrsRegisterNT( "action_block_statement", "\"set\" '(' INTEGER:3 ')' IDENTIFIER:1 action_statement:2", 0x14 );
	GAgentScriptParser()->PrsRegisterNT( "action_block_statement", "\"force\" IDENTIFIER:1 action_statement:2", 0x15 );
	GAgentScriptParser()->PrsRegisterNT( "action_block_statement", "\"force\" '(' INTEGER:3 ')' IDENTIFIER:1 action_statement:2", 0x15 );
	GAgentScriptParser()->PrsRegisterNT( "action_block_statement", "\"random\" action_statement:1", 0x16 );
	GAgentScriptParser()->PrsRegisterNT( "action_block_statement", "\"chance\" INTEGER:1 action_statement:2", 0x17 );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"return\" ';'", 0x1a );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"call\" IDENTIFIER:1 ';'", 0x1b );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"script\" action_command_string:1 ';'", 0x1c );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"blend\" int_or_float:1 ';'", 0x1d );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"rate\" int_or_float:1 ';'", 0x1e );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"duration\" int_or_float:1 ';'", 0x1f );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"looping\" INTEGER:1 ';'", 0x20 );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"restart\" INTEGER:1 ';'", 0x21 );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"waitblend\" INTEGER:1 ';'", 0x22 );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"waitblendin\" INTEGER:1 ';'", 0x22 );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"waitblendout\" INTEGER:1 ';'", 0x23 );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"blendin\" INTEGER:1 ';'", 0x24 );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"blendnull\" INTEGER:1 ';'", 0x25 );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"notify\" int_or_float:1 action_command_string:2 ';'", 0x26 );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"timer\" int_or_float:1 IDENTIFIER:2 ';'", 0x27 );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"syncchannel\" IDENTIFIER:1 ';'", 0x28 );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"resetchannel\" IDENTIFIER:1 ';'", 0x29 );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"startframe\" int_or_float:1 int_or_float:2 ';'", 0x2a );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"keepchance\" int_or_float:1 int_or_float:2 ';'", 0x2b );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"keepset\" int_or_float:1 int_or_float:2 ';'", 0x2c );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"localbind\" IDENTIFIER:1 '=' IDENTIFIER:2 ';'", 0x31 );
	GAgentScriptParser()->PrsRegisterNT( "action_command_statement", "\"localbind\" IDENTIFIER:1 IDENTIFIER:2 ';'", 0x31 );
	GAgentScriptParser()->PrsRegisterNT( "int_or_float", "INTEGER", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "int_or_float", "FLOAT", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "action_command_string", "STRING", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "action_command_string", "\"str\" '(' action_command_string_param_list:1 ')'", 0x2d );
	GAgentScriptParser()->PrsRegisterNT( "action_command_string_param_list", "action_command_string_param", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "action_command_string_param_list", "action_command_string_param_list:1 ',' action_command_string_param:2", 0x05 );
	GAgentScriptParser()->PrsRegisterNT( "action_command_string_param", "STRING", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "action_command_string_param", "IDENTIFIER", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "action_condition_expr", "action_condition_or_expr", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "action_condition_or_expr", "action_condition_and_expr", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "action_condition_or_expr", "action_condition_or_expr:1 \"or\" action_condition_and_expr:2", 0x10 );
	GAgentScriptParser()->PrsRegisterNT( "action_condition_and_expr", "action_condition_rel_expr", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "action_condition_and_expr", "action_condition_and_expr:1 \"and\" action_condition_rel_expr:2", 0x11 );
	GAgentScriptParser()->PrsRegisterNT( "action_condition_rel_expr", "'(' action_condition_expr:1 ')'", 0x00 );
	GAgentScriptParser()->PrsRegisterNT( "action_condition_rel_expr", "IDENTIFIER:1 '=' IDENTIFIER:2", 0x12 );
	GAgentScriptParser()->PrsRegisterNT( "action_condition_rel_expr", "IDENTIFIER:1 \"!=\" IDENTIFIER:2", 0x13 );
	GAgentScriptParser()->PrsRegisterNT( "action_condition_rel_expr", "\"has\" '(' action_command_string:1 ')'", 0x18 );
	GAgentScriptParser()->PrsRegisterNT( "action_condition_rel_expr", "\"hasno\" '(' action_command_string:1 ')'", 0x19 );
	GAgentScriptParser()->PrsBuild();
	ScriptFeastSetClient( OldClient );
	return GAgentScriptParser();
}
GLM_HOOK( 0x100adb70, GEM_AgentScriptParser )

/*-----------------------------------------------------------------------------
	The data of point frames (part 4's classes, GlmModel.h; their loading
	and saving are in part 5's range): per frame two vectors (name?) and the
	points (full, or quantised in groups).
-----------------------------------------------------------------------------*/

// (Stock 0x100eb910.)
void RGemPointFramesData::StaticClassInit()			{ StaticGetClass()->mVersion = 1; }
GLM_HOOK( 0x100eb910, RGemPointFramesData::StaticClassInit )
// (Stock 0x100eb920.)
void RGemQuantPointFramesData::StaticClassInit()	{ StaticGetClass()->mVersion = 1; }
GLM_HOOK( 0x100eb920, RGemQuantPointFramesData::StaticClassInit )

// (Stock 0x100ec070.)
bool RGemPointFramesData::GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version )
{
	if( !File || Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GlmCast<RGemObject>( mParent )->mAttributes;
	GlmUnsignedLong Frames = Attrs->AttrGetInt( Attrs->AttrFind( "FrameCount", 0 ), 0 );
	GlmUnsignedLong Points = Attrs->AttrGetInt( Attrs->AttrFind( "PointCount", 0 ), 0 );
	if( Frames )
	{
		mFrames.Add( Frames );
		for( GlmUnsignedLong i=0; i<Frames; i++ )
		{
			File->FileRead( &mFrames.mData[i].mRetailUnknown10[0], 12 );
			File->FileRead( &mFrames.mData[i].mRetailUnknown10[12], 12 );
		}
		if( Points && Frames )
			for( GlmUnsignedLong i=0; i<Frames; i++ )
			{
				mFrames.mData[i].mPoints.SetCountExact( Points );
				File->FileRead( mFrames.mData[i].mPoints.mData, Points*12 );
			}
	}
	return true;
}
GLM_HOOK_SYM( 0x100ec070, "?GemObjDataLoad@RGemPointFramesData@GLM@@UAE_NPAVIFileRead@2@K@Z" )

// (Stock 0x100ec1a0.)
bool RGemPointFramesData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	if( !File )
		return false;
	IGemAttrTable* Attrs = GlmCast<RGemObject>( mParent )->mAttributes;
	GlmUnsignedLong Frames = Attrs->AttrGetInt( Attrs->AttrFind( "FrameCount", 0 ), 0 );
	GlmUnsignedLong Points = Attrs->AttrGetInt( Attrs->AttrFind( "PointCount", 0 ), 0 );
	if( Frames )
	{
		for( GlmUnsignedLong i=0; i<Frames; i++ )
		{
			File->FileWrite( &mFrames.mData[i].mRetailUnknown10[0], 12 );
			File->FileWrite( &mFrames.mData[i].mRetailUnknown10[12], 12 );
		}
		if( Points && Frames )
			for( GlmUnsignedLong i=0; i<Frames; i++ )
				File->FileWrite( mFrames.mData[i].mPoints.mData, Points*12 );
	}
	return true;
}
GLM_HOOK_SYM( 0x100ec1a0, "?GemObjDataSave@RGemPointFramesData@GLM@@UAE_NPAVIFileWrite@2@PAVIGemFixupTable@2@@Z" )

// (Stock 0x100ec820.)
bool RGemQuantPointFramesData::GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version )
{
	if( !File || Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GlmCast<RGemObject>( mParent )->mAttributes;
	GlmUnsignedLong Frames = Attrs->AttrGetInt( Attrs->AttrFind( "FrameCount", 0 ), 0 );
	GlmUnsignedLong Groups = Attrs->AttrGetInt( Attrs->AttrFind( "GroupCount", 0 ), 0 );
	GlmUnsignedLong Points = Attrs->AttrGetInt( Attrs->AttrFind( "PointCount", 0 ), 0 );
	if( Frames )
	{
		mFrames.Add( Frames );
		for( GlmUnsignedLong i=0; i<Frames; i++ )
		{
			File->FileRead( &mFrames.mData[i].mRetailUnknown20[0], 12 );
			File->FileRead( &mFrames.mData[i].mRetailUnknown20[12], 12 );
		}
		if( Groups && Frames )
			for( GlmUnsignedLong i=0; i<Frames; i++ )
			{
				mFrames.mData[i].mRetailUnknown10.SetCountExact( Groups );
				File->FileRead( mFrames.mData[i].mRetailUnknown10.mData, Groups*0x18 );
			}
		if( Points && Frames )
			for( GlmUnsignedLong i=0; i<Frames; i++ )
			{
				mFrames.mData[i].mPoints.SetCountExact( Points );
				File->FileRead( mFrames.mData[i].mPoints.mData, Points*4 );
			}
	}
	return true;
}
GLM_HOOK_SYM( 0x100ec820, "?GemObjDataLoad@RGemQuantPointFramesData@GLM@@UAE_NPAVIFileRead@2@K@Z" )

// (Stock 0x100ec9c0.)
bool RGemQuantPointFramesData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	if( !File )
		return false;
	IGemAttrTable* Attrs = GlmCast<RGemObject>( mParent )->mAttributes;
	GlmUnsignedLong Frames = Attrs->AttrGetInt( Attrs->AttrFind( "FrameCount", 0 ), 0 );
	GlmUnsignedLong Groups = Attrs->AttrGetInt( Attrs->AttrFind( "GroupCount", 0 ), 0 );
	GlmUnsignedLong Points = Attrs->AttrGetInt( Attrs->AttrFind( "PointCount", 0 ), 0 );
	if( Frames )
	{
		for( GlmUnsignedLong i=0; i<Frames; i++ )
		{
			File->FileWrite( &mFrames.mData[i].mRetailUnknown20[0], 12 );
			File->FileWrite( &mFrames.mData[i].mRetailUnknown20[12], 12 );
		}
		if( Groups && Frames )
			for( GlmUnsignedLong i=0; i<Frames; i++ )
				File->FileWrite( mFrames.mData[i].mRetailUnknown10.mData, Groups*0x18 );
		if( Points && Frames )
			for( GlmUnsignedLong i=0; i<Frames; i++ )
				File->FileWrite( mFrames.mData[i].mPoints.mData, Points*4 );
	}
	return true;
}
GLM_HOOK_SYM( 0x100ec9c0, "?GemObjDataSave@RGemQuantPointFramesData@GLM@@UAE_NPAVIFileWrite@2@PAVIGemFixupTable@2@@Z" )

GLM_HOOK( 0x100eb7f0, FScriptArray<FScriptBytes<4>>::SetCount )
GLM_HOOK( 0x100eb880, FScriptArray<FScriptBytes<0x18>>::SetCount )
GLM_HOOK( 0x100eb950, FScriptArray<SGemPointFrame>::AddNew )
GLM_HOOK( 0x100eb9c0, FScriptArray<SGemQuantPointFrame>::AddNew )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
