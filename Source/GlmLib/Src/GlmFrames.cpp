/*=============================================================================
	GlmFrames.cpp: Golem's frames (part 4 of the rewrite): texture UV frames,
	normal frames and quantised normal frames with their data, and the
	constructors and destructors of the other frames data (points,
	quantised points, colours) whose other functions are parts 3's and 5's.
	Written from the stock GlmLib.dll; each function names the stock
	function it is.

	The data of each kind of frames is an array of frames (FrameCount, an
	attribute of the object), each an array of values (TexUVCount,
	NormalCount); in the file the frames one after the other.

	Also here: the registration of RGemPointFrames and RGemQuantPointFrames
	(the game makes neither: no model file has point frames; the rest of the
	two classes is not written).
=============================================================================*/

#include "GlmModelPrivate.h"

namespace GLM
{

/*-----------------------------------------------------------------------------
	Array helpers of the frames (out-of-line copies in the part's range).
-----------------------------------------------------------------------------*/

GLM_HOOK( 0x100cce10, TDatArray<VVec3>::SetCountExact )
GLM_HOOK( 0x100d40c0, TDatArray<unsigned short>::SetCountExact )
GLM_HOOK( 0x100fa310, TDatArray<VTexUV>::SetCountExact )
GLM_HOOK( 0x100d4170, FModelArrayOfArrays<VVec3>::Add )
GLM_HOOK( 0x100d41e0, FModelArrayOfArrays<unsigned short>::Add )
GLM_HOOK( 0x100fa460, FModelArrayOfArrays<VTexUV>::Add )
GLM_HOOK( 0x100fa540, GlmCast<RGemTexUVFramesData> )

/*-----------------------------------------------------------------------------
	RGemTexUVFrames.
-----------------------------------------------------------------------------*/

RGemTexUVFrames::RGemTexUVFrames()
{
}

// (Stock 0x10094470.)
RGemTexUVFrames::~RGemTexUVFrames()
{
}
GLM_HOOK_SYM( 0x10094470, "??1RGemTexUVFrames@GLM@@UAE@XZ" )

// (Stock 0x100fa4d0.)
void RGemTexUVFrames::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemTexUVFrames";
	StaticGetClass()->mDataClass = RGemTexUVFramesData::StaticGetClass();
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x91;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Texture UV Frames";
	StaticGetClass()->mDescription = "These objects contain a set of frames with texture UV coordinates\ncapable of being animated on vertices for texturing in a given\ntexture stage.\n";
}
GLM_HOOK( 0x100fa4d0, RGemTexUVFrames::StaticClassInit )

// (Stock 0x100fa3a0.)
void RGemTexUVFrames::GemObjInitAttributes()
{
	IGemAttrTable* Attrs = mAttributes;
	GemModelAttrInit( Attrs, "FrameCount", IGemAttrTable::ATTR_Int, 0x14 );
	GemModelAttrInit( Attrs, "TexUVCount", IGemAttrTable::ATTR_Int, 0x14 );
}
GLM_HOOK_SYM( 0x100fa3a0, "?GemObjInitAttributes@RGemTexUVFrames@GLM@@UAEXXZ" )

// The counts are the data's. (Stock 0x100fa560.)
bool RGemTexUVFrames::GemObjAttributeGet( GlmUnsignedLong Attr )
{
	RGemTexUVFramesData* Data = GlmCast<RGemTexUVFramesData>( GemObjGetData( true ) );
	if( Data )
	{
		IGemAttrTable* Attrs = mAttributes;
		if( Attr==Attrs->AttrFind( "FrameCount", 0 ) )
		{
			Attrs->AttrSetInt( Attr, Data->mFrames.mCount );
			return true;
		}
		if( Attr==Attrs->AttrFind( "TexUVCount", 0 ) )
		{
			if( Data->mFrames.mCount )
			{
				Attrs->AttrSetInt( Attr, Data->mFrames.mData[0].mCount );
				return true;
			}
			Attrs->AttrSetInt( Attr, 0 );
		}
	}
	return true;
}
GLM_HOOK_SYM( 0x100fa560, "?GemObjAttributeGet@RGemTexUVFrames@GLM@@UAE_NK@Z" )

// (Stock 0x100fa2f0.)
bool RGemTexUVFrames::GemObjAttributeSet( GlmUnsignedLong Attr )
{
	return true;
}
GLM_HOOK_SYM( 0x100fa2f0, "?GemObjAttributeSet@RGemTexUVFrames@GLM@@UAE_NK@Z" )

// The texture coordinates of a stage: frame 0's, whatever the time. (Stock 0x100fa5f0.)
bool RGemTexUVFrames::TexUVFramesEval( REntEntity* Entity, CEntVertexEval& Eval, float Time, GlmUnsignedLong Stage )
{
	if( !Entity )
		return false;
	CEntVertexEvalBuffer& Buffer = Eval.mTexUVs[Stage];
	if( Buffer.mFlags & 1 )
	{
		VTexUV* Out = (VTexUV*)Buffer.mData;
		RGemTexUVFramesData* Data = GlmCast<RGemTexUVFramesData>( GemObjGetData( false ) );
		if( Data && Data->mFrames.mCount )
		{
			memcpy( Out + Buffer.mFirst, Data->mFrames.mData[0].mData + Buffer.mFirst, Buffer.mCount*sizeof(VTexUV) );
			return true;
		}
	}
	return false;
}
GLM_HOOK( 0x100fa5f0, RGemTexUVFrames::TexUVFramesEval )

/*-----------------------------------------------------------------------------
	RGemTexUVFramesData.
-----------------------------------------------------------------------------*/

// (Stock 0x100a1550.)
RGemTexUVFramesData::RGemTexUVFramesData()
{
}
GLM_HOOK_SYM( 0x100a1550, "??0RGemTexUVFramesData@GLM@@QAE@XZ" )

// (Stock 0x100a15a0.)
RGemTexUVFramesData::~RGemTexUVFramesData()
{
}
GLM_HOOK_SYM( 0x100a15a0, "??1RGemTexUVFramesData@GLM@@UAE@XZ" )

// (Stock 0x100fa450.)
void RGemTexUVFramesData::StaticClassInit()
{
	StaticGetClass()->mVersion = 1;
}
GLM_HOOK( 0x100fa450, RGemTexUVFramesData::StaticClassInit )

// (Stock 0x100fa670.)
bool RGemTexUVFramesData::GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version )
{
	if( !File || Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	GlmUnsignedLong FrameCount = GemModelAttrInt( Attrs, "FrameCount" );
	GlmUnsignedLong Count = GemModelAttrInt( Attrs, "TexUVCount" );
	if( FrameCount )
	{
		((FModelArrayOfArrays<VTexUV>&)mFrames).Add( FrameCount );
		if( Count )
			for( GlmUnsignedLong i=0; i<FrameCount; i++ )
			{
				TDatArray<VTexUV>& Frame = mFrames.mData[i];
				Frame.SetCountExact( Count );
				File->FileRead( Frame.mData, Count*sizeof(VTexUV) );
			}
	}
	return true;
}
GLM_HOOK_SYM( 0x100fa670, "?GemObjDataLoad@RGemTexUVFramesData@GLM@@UAE_NPAVIFileRead@2@K@Z" )

// (Stock 0x100fa730.)
bool RGemTexUVFramesData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	if( !File )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	GlmUnsignedLong FrameCount = GemModelAttrInt( Attrs, "FrameCount" );
	GlmUnsignedLong Count = GemModelAttrInt( Attrs, "TexUVCount" );
	if( FrameCount && Count )
		for( GlmUnsignedLong i=0; i<FrameCount; i++ )
			File->FileWrite( mFrames.mData[i].mData, Count*sizeof(VTexUV) );
	return true;
}
GLM_HOOK_SYM( 0x100fa730, "?GemObjDataSave@RGemTexUVFramesData@GLM@@UAE_NPAVIFileWrite@2@PAVIGemFixupTable@2@@Z" )

/*-----------------------------------------------------------------------------
	Normal frames.
-----------------------------------------------------------------------------*/

// (Stock 0x100a21c0.)
RGemObjectClass* RGemNormalFramesBase::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RGemObjectClass::StaticNew();
		sClass->ClassInit( "RGemNormalFramesBase", RGemObject::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemObject::StaticGetClass(), 0 );
	}
	return sClass;
}
GLM_HOOK( 0x100a21c0, RGemNormalFramesBase::StaticGetClass )

// (Stock 0x100a25a0.)
RGemObjectClass* RGemNormalFrames::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RGemObjectClass::StaticNew();
		sClass->ClassInit( "RGemNormalFrames", RGemNormalFramesBase::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemNormalFramesBase::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x100a25a0, RGemNormalFrames::StaticGetClass )

// (Stock 0x100a26a0.)
RGemObjectClass* RGemQuantNormalFrames::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RGemObjectClass::StaticNew();
		sClass->ClassInit( "RGemQuantNormalFrames", RGemNormalFramesBase::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemNormalFramesBase::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x100a26a0, RGemQuantNormalFrames::StaticGetClass )

// (Stock 0x100d4250.)
void RGemNormalFrames::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemNormalFrames";
	StaticGetClass()->mDataClass = RGemNormalFramesData::StaticGetClass();
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x8f;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Point Normal Frames";
	StaticGetClass()->mDescription = "These objects contain a set of frames with uncompressed point normals,\nused for lighting information during vertex animation.\n";
}
GLM_HOOK( 0x100d4250, RGemNormalFrames::StaticClassInit )

// (Stock 0x100d42c0.)
void RGemQuantNormalFrames::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemQuantNormalFrames";
	StaticGetClass()->mDataClass = RGemQuantNormalFramesData::StaticGetClass();
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x8f;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Quantized Point Normal Frames";
	StaticGetClass()->mDescription = "These objects contain a set of frames with quantized (compressed) point\nnormals, used for lighting information during vertex animation.\n";
}
GLM_HOOK( 0x100d42c0, RGemQuantNormalFrames::StaticClassInit )

// (Stock 0x100a10a0.)
RGemNormalFramesData::RGemNormalFramesData()
{
}
GLM_HOOK_SYM( 0x100a10a0, "??0RGemNormalFramesData@GLM@@QAE@XZ" )

// (Stock 0x100a10f0.)
RGemNormalFramesData::~RGemNormalFramesData()
{
}
GLM_HOOK_SYM( 0x100a10f0, "??1RGemNormalFramesData@GLM@@UAE@XZ" )

// (Stock 0x100d4150.)
void RGemNormalFramesData::StaticClassInit()
{
	StaticGetClass()->mVersion = 1;
}
GLM_HOOK( 0x100d4150, RGemNormalFramesData::StaticClassInit )

// (Stock 0x100d45a0.)
bool RGemNormalFramesData::GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version )
{
	if( !File || Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	GlmUnsignedLong FrameCount = GemModelAttrInt( Attrs, "FrameCount" );
	GlmUnsignedLong Count = GemModelAttrInt( Attrs, "NormalCount" );
	if( FrameCount )
	{
		((FModelArrayOfArrays<VVec3>&)mFrames).Add( FrameCount );
		if( Count )
			for( GlmUnsignedLong i=0; i<FrameCount; i++ )
			{
				TDatArray<VVec3>& Frame = mFrames.mData[i];
				Frame.SetCountExact( Count );
				File->FileRead( Frame.mData, Count*sizeof(VVec3) );
			}
	}
	return true;
}
GLM_HOOK_SYM( 0x100d45a0, "?GemObjDataLoad@RGemNormalFramesData@GLM@@UAE_NPAVIFileRead@2@K@Z" )

// (Stock 0x100d4680.)
bool RGemNormalFramesData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	if( !File )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	GlmUnsignedLong FrameCount = GemModelAttrInt( Attrs, "FrameCount" );
	GlmUnsignedLong Count = GemModelAttrInt( Attrs, "NormalCount" );
	if( FrameCount && Count )
		for( GlmUnsignedLong i=0; i<FrameCount; i++ )
			File->FileWrite( mFrames.mData[i].mData, Count*sizeof(VVec3) );
	return true;
}
GLM_HOOK_SYM( 0x100d4680, "?GemObjDataSave@RGemNormalFramesData@GLM@@UAE_NPAVIFileWrite@2@PAVIGemFixupTable@2@@Z" )

// (Stock 0x100a1230.)
RGemQuantNormalFramesData::RGemQuantNormalFramesData()
{
}
GLM_HOOK_SYM( 0x100a1230, "??0RGemQuantNormalFramesData@GLM@@QAE@XZ" )

// (Stock 0x100a1280.)
RGemQuantNormalFramesData::~RGemQuantNormalFramesData()
{
}
GLM_HOOK_SYM( 0x100a1280, "??1RGemQuantNormalFramesData@GLM@@UAE@XZ" )

// (Stock 0x100d4160.)
void RGemQuantNormalFramesData::StaticClassInit()
{
	StaticGetClass()->mVersion = 1;
}
GLM_HOOK( 0x100d4160, RGemQuantNormalFramesData::StaticClassInit )

// (Stock 0x100d4940.)
bool RGemQuantNormalFramesData::GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version )
{
	if( !File || Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	GlmUnsignedLong FrameCount = GemModelAttrInt( Attrs, "FrameCount" );
	GlmUnsignedLong Count = GemModelAttrInt( Attrs, "NormalCount" );
	if( FrameCount )
	{
		((FModelArrayOfArrays<unsigned short>&)mFrames).Add( FrameCount );
		if( Count )
			for( GlmUnsignedLong i=0; i<FrameCount; i++ )
			{
				TDatArray<unsigned short>& Frame = mFrames.mData[i];
				Frame.SetCountExact( Count );
				File->FileRead( Frame.mData, Count*sizeof(unsigned short) );
			}
	}
	return true;
}
GLM_HOOK_SYM( 0x100d4940, "?GemObjDataLoad@RGemQuantNormalFramesData@GLM@@UAE_NPAVIFileRead@2@K@Z" )

// (Stock 0x100d4a00.)
bool RGemQuantNormalFramesData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	if( !File )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	GlmUnsignedLong FrameCount = GemModelAttrInt( Attrs, "FrameCount" );
	GlmUnsignedLong Count = GemModelAttrInt( Attrs, "NormalCount" );
	if( FrameCount && Count )
		for( GlmUnsignedLong i=0; i<FrameCount; i++ )
			File->FileWrite( mFrames.mData[i].mData, Count*sizeof(unsigned short) );
	return true;
}
GLM_HOOK_SYM( 0x100d4a00, "?GemObjDataSave@RGemQuantNormalFramesData@GLM@@UAE_NPAVIFileWrite@2@PAVIGemFixupTable@2@@Z" )

/*-----------------------------------------------------------------------------
	The other frames data: constructors and destructors (their load and save
	are parts 5's, GlmScripts.cpp, and 3's, GlmMaterials.cpp).
-----------------------------------------------------------------------------*/

// The arrays of frames with a count (out of line in part 2's range; the frames data constructors make them empty).
GLM_HOOK( 0x1009ba00, FModelArrayOf<SGemPointFrame>::Construct )
GLM_HOOK( 0x1009e240, FModelArrayOf<SGemQuantPointFrame>::Construct )
GLM_HOOK( 0x1009c160, FModelArrayOf< TDatArray<unsigned long> >::Construct )

// (Stock 0x100a0d80.)
RGemPointFramesData::RGemPointFramesData()
{
}
GLM_HOOK_SYM( 0x100a0d80, "??0RGemPointFramesData@GLM@@QAE@XZ" )

// (Stock 0x100a0f10.)
RGemQuantPointFramesData::RGemQuantPointFramesData()
{
}
GLM_HOOK_SYM( 0x100a0f10, "??0RGemQuantPointFramesData@GLM@@QAE@XZ" )

// (Stock 0x100a13c0.)
RGemColorFramesData::RGemColorFramesData()
{
}
GLM_HOOK_SYM( 0x100a13c0, "??0RGemColorFramesData@GLM@@QAE@XZ" )

// (Stock 0x100a0dd0.)
RGemPointFramesData::~RGemPointFramesData()
{
}
GLM_HOOK_SYM( 0x100a0dd0, "??1RGemPointFramesData@GLM@@UAE@XZ" )

// (Stock 0x100a0f60.)
RGemQuantPointFramesData::~RGemQuantPointFramesData()
{
}
GLM_HOOK_SYM( 0x100a0f60, "??1RGemQuantPointFramesData@GLM@@UAE@XZ" )

// (Stock 0x100a1410.)
RGemColorFramesData::~RGemColorFramesData()
{
}
GLM_HOOK_SYM( 0x100a1410, "??1RGemColorFramesData@GLM@@UAE@XZ" )

/*-----------------------------------------------------------------------------
	RGemPointFrames and RGemQuantPointFrames: registration only.
-----------------------------------------------------------------------------*/

// The two classes as far as their registration needs them (0x98 bytes each; tables of 24 slots; not made by the
// game, so the rest of them is the stock's).
class GLM_API RGemPointFrames : public RGemPointFramesBase
{
public:
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static RGemPointFrames* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};
class GLM_API RGemQuantPointFrames : public RGemPointFramesBase
{
public:
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static RGemQuantPointFrames* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

// (Stock 0x100a23a0.)
RGemObjectClass* RGemPointFrames::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RGemObjectClass::StaticNew();
		sClass->ClassInit( "RGemPointFrames", RGemPointFramesBase::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemPointFramesBase::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x100a23a0, RGemPointFrames::StaticGetClass )

// (Stock 0x100a24a0.)
RGemObjectClass* RGemQuantPointFrames::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RGemObjectClass::StaticNew();
		sClass->ClassInit( "RGemQuantPointFrames", RGemPointFramesBase::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemPointFramesBase::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x100a24a0, RGemQuantPointFrames::StaticGetClass )

// (Stock 0x100eba40, in part 5's range.)
void RGemPointFrames::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemPointFrames";
	StaticGetClass()->mDataClass = RGemPointFramesData::StaticGetClass();
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x8e;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Point Position Frames";
	StaticGetClass()->mDescription = "These objects contain a set of frames with uncompressed point positions,\nused for vertex animation.\n";
}
GLM_HOOK( 0x100eba40, RGemPointFrames::StaticClassInit )

// (Stock 0x100ebab0, in part 5's range.)
void RGemQuantPointFrames::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemQuantPointFrames";
	StaticGetClass()->mDataClass = RGemQuantPointFramesData::StaticGetClass();
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x8e;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Quantized Point Position Frames";
	StaticGetClass()->mDescription = "These objects contain a set of frames with quantized (compressed) point\npositions, used for vertex animation.\n";
}
GLM_HOOK( 0x100ebab0, RGemQuantPointFrames::StaticClassInit )

#if !U2_STOCK_ABI
// The two registrations for GlmStandalone.cpp, which registers every class at load (the wine build calls them by
// their MSVC linker names).
RGemObjectClass* GlmStandalonePointFramesClass() { return RGemPointFrames::StaticGetClass(); }
RGemObjectClass* GlmStandaloneQuantPointFramesClass() { return RGemQuantPointFrames::StaticGetClass(); }

// What the DLL takes from the generated stubs (GlmNative.cpp says why): the class objects' storage, and StaticNew
// (stock 0x1009b390, 0x1009b3f0: not written; the game makes neither class).
RGemObjectClass* RGemPointFrames::sClass = 0;
RGemObjectClass* RGemQuantPointFrames::sClass = 0;
RGemPointFrames* RGemPointFrames::StaticNew()
{
	LOG_Logf( (char*)"!!NOT PORTED: %s", "RGemPointFrames::StaticNew" );
	return 0;
}
RGemQuantPointFrames* RGemQuantPointFrames::StaticNew()
{
	LOG_Logf( (char*)"!!NOT PORTED: %s", "RGemQuantPointFrames::StaticNew" );
	return 0;
}
#endif

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
