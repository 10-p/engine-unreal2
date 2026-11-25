/*=============================================================================
	GlmMaterials.cpp: the materials and colour frames objects of a model
	(part 3 of the rewrite): RGemMaterials, the class and casts of
	RGemMaterialsData, RGemColorFrames and the functions of its data
	(RGemColorFramesData is declared by part 4, GlmModel.h). Written from the
	stock GlmLib.dll; each function names the stock function it is.

	Not written yet: RGemMaterialsData's constructor, destructor, GemObjDataLoad
	(0x100a02e0, 0x100a3e70, 0x100c6d00: the material records and their stages)
	and GemObjDataSave (0x100c9630): the stock DLL's in the hybrid build.
=============================================================================*/

#include "GlmEntityPrivate.h"

namespace GLM
{

//
// An attribute of an object that the class always has (inline in the stock code): added with its default when
// the file did not have it, then given user flags (0x14: read through GemObjAttributeGet, not saved).
//
static void InitIntAttr( IGemAttrTable* Attrs, const char* Name, long Default, unsigned long Flags )
{
	if( !Attrs->AttrFind( Name, 0 ) )
		Attrs->AttrSetInt( Attrs->AttrAdd( Name, 0 ), Default );
	if( Flags )
		if( unsigned long Attr = Attrs->AttrFind( Name, 0 ) )
			Attrs->AttrSetUser( Attr, Attrs->AttrGetUser( Attr ) | Flags );
}

/*-----------------------------------------------------------------------------
	RGemColorFrames.
-----------------------------------------------------------------------------*/

GLM_HOOK( 0x100bc0c0, GlmCast<RGemColorFramesData> )

// (Stock 0x100bc050.)
void RGemColorFrames::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemColorFrames";
	StaticGetClass()->mDataClass = RGemColorFramesData::StaticGetClass();
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x90;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Color/Alpha Frames";
	StaticGetClass()->mDescription = "These objects contain a set of frames with 32-bit ARGB values\ncapable of being animated on vertices for color & alpha effects.\n";
}
GLM_HOOK( 0x100bc050, RGemColorFrames::StaticClassInit )

// (Stock: inline in StaticNew 0x10097860.)
RGemColorFrames::RGemColorFrames()
{
}

// (Stock 0x10094300: RGemObject's.)
RGemColorFrames::~RGemColorFrames()
{
}
GLM_HOOK_SYM( 0x10094300, "??1RGemColorFrames@GLM@@UAE@XZ" )

// (Stock 0x100bbf00.)
void RGemColorFrames::GemObjInitAttributes()
{
	IGemAttrTable* Attrs = mAttributes;
	if( !Attrs->AttrFind( "PlayRate", 0 ) )
		Attrs->AttrSetFloat( Attrs->AttrAdd( "PlayRate", 0 ), 1.f );
	InitIntAttr( Attrs, "FrameCount", 0, 0x14 );
	InitIntAttr( Attrs, "ColorCount", 0, 0x14 );
}
GLM_HOOK_SYM( 0x100bbf00, "?GemObjInitAttributes@RGemColorFrames@GLM@@UAEXXZ" )

// The counts are the data's (when it is read). (Stock 0x100bc0e0.)
bool RGemColorFrames::GemObjAttributeGet( unsigned long Attr )
{
	RGemColorFramesData* Data = GlmCast<RGemColorFramesData>( GemObjGetData( true ) );
	if( !Data )
		return true;
	IGemAttrTable* Attrs = mAttributes;
	if( Attr==Attrs->AttrFind( "FrameCount", 0 ) )
	{
		Attrs->AttrSetInt( Attr, Data->mFrames.mCount );
		return true;
	}
	if( Attr==Attrs->AttrFind( "ColorCount", 0 ) )
		Attrs->AttrSetInt( Attr, Data->mFrames.mCount ? Data->mFrames[0].mCount : 0 );
	return true;
}
GLM_HOOK_SYM( 0x100bc0e0, "?GemObjAttributeGet@RGemColorFrames@GLM@@UAE_NK@Z" )

// (Stock 0x100bbe60.)
bool RGemColorFrames::GemObjAttributeSet( unsigned long Attr )
{
	return true;
}
GLM_HOOK_SYM( 0x100bbe60, "?GemObjAttributeSet@RGemColorFrames@GLM@@UAE_NK@Z" )

// The colours wanted, from the first frame whatever the frame asked for (as the stock code does). (Stock 0x100bc170.)
bool RGemColorFrames::ColorFramesEval( REntEntity* Entity, CEntVertexEval& Eval, float Frame )
{
	if( !Entity || !(Eval.mColors.mFlags & ENTVEBF_Evaluate) )
		return false;
	unsigned long* Out = (unsigned long*)Eval.mColors.mData;
	RGemColorFramesData* Data = GlmCast<RGemColorFramesData>( GemObjGetData( false ) );
	if( !Data || !Data->mFrames.mCount )
		return false;
	memcpy( Out + Eval.mColors.mFirst, Data->mFrames[0].mData + Eval.mColors.mFirst, Eval.mColors.mCount*4 );
	return true;
}
GLM_HOOK( 0x100bc170, RGemColorFrames::ColorFramesEval )

// (Stock 0x100bbfd0.)
void RGemColorFramesData::StaticClassInit()
{
	StaticGetClass()->mVersion = 1;
}
GLM_HOOK( 0x100bbfd0, RGemColorFramesData::StaticClassInit )

// (Stock 0x100bc1e0: FrameCount frames of ColorCount colours.)
bool RGemColorFramesData::GemObjDataLoad( IFileRead* File, unsigned long Version )
{
	if( !File || Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GlmCast<RGemObject>( mParent )->mAttributes;
	unsigned long FrameCount = Attrs->AttrGetInt( Attrs->AttrFind( "FrameCount", 0 ), 0 );
	unsigned long ColorCount = Attrs->AttrGetInt( Attrs->AttrFind( "ColorCount", 0 ), 0 );
	if( FrameCount )
	{
		((FEntColorFrames&)mFrames).Add( FrameCount );
		if( ColorCount )
			for( unsigned long i=0; i<FrameCount; i++ )
			{
				mFrames[i].SetCountExact( ColorCount );		// (stock 0x100a4850)
				File->FileRead( mFrames[i].mData, ColorCount*4 );
			}
	}
	return true;
}
GLM_HOOK_SYM( 0x100bc1e0, "?GemObjDataLoad@RGemColorFramesData@GLM@@UAE_NPAVIFileRead@2@K@Z" )

// (Stock 0x100bc2a0.)
bool RGemColorFramesData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	if( !File )
		return false;
	IGemAttrTable* Attrs = GlmCast<RGemObject>( mParent )->mAttributes;
	unsigned long FrameCount = Attrs->AttrGetInt( Attrs->AttrFind( "FrameCount", 0 ), 0 );
	unsigned long ColorCount = Attrs->AttrGetInt( Attrs->AttrFind( "ColorCount", 0 ), 0 );
	if( FrameCount && ColorCount )
		for( unsigned long i=0; i<FrameCount; i++ )
			File->FileWrite( mFrames[i].mData, ColorCount*4 );
	return true;
}
GLM_HOOK_SYM( 0x100bc2a0, "?GemObjDataSave@RGemColorFramesData@GLM@@UAE_NPAVIFileWrite@2@PAVIGemFixupTable@2@@Z" )

/*-----------------------------------------------------------------------------
	RGemMaterials.
-----------------------------------------------------------------------------*/

GLM_HOOK( 0x100c6cd0, GlmCast<RGemMaterialsData> )
GLM_HOOK( 0x100c7670, GlmCast<RGemMaterials> )

// (Stock 0x100c6c20.)
void RGemMaterials::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemMaterials";
	StaticGetClass()->mDataClass = RGemMaterialsData::StaticGetClass();
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x9a;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Materials";
	StaticGetClass()->mDescription = "These objects contain a set of materials composed of various rendering\nsettings, potentially using multiple texture stages.  Each triangle in\na model has a material index that refers to one of these materials.\n";
}
GLM_HOOK( 0x100c6c20, RGemMaterials::StaticClassInit )

// (Stock: inline in StaticNew 0x10098110.)
RGemMaterials::RGemMaterials()
{
}

// (Stock 0x10095250: RGemObject's.)
RGemMaterials::~RGemMaterials()
{
}
GLM_HOOK_SYM( 0x10095250, "??1RGemMaterials@GLM@@UAE@XZ" )

// (Stock 0x100c6330.)
void RGemMaterials::GemObjInitAttributes()
{
	InitIntAttr( mAttributes, "MaterialCount", 0, 0x14 );
	InitIntAttr( mAttributes, "LevelCount", 0, 0x14 );
}
GLM_HOOK_SYM( 0x100c6330, "?GemObjInitAttributes@RGemMaterials@GLM@@UAEXXZ" )

// The counts are the data's: the materials, and their records together. (Stock 0x100c9430, in part 4's addresses.)
bool RGemMaterials::GemObjAttributeGet( unsigned long Attr )
{
	RGemMaterialsData* Data = GlmCast<RGemMaterialsData>( GemObjGetData( true ) );
	if( !Data )
		return true;
	IGemAttrTable* Attrs = mAttributes;
	if( Attr==Attrs->AttrFind( "MaterialCount", 0 ) )
	{
		Attrs->AttrSetInt( Attr, Data->mMaterials.mCount );
		return true;
	}
	if( Attr==Attrs->AttrFind( "LevelCount", 0 ) )
	{
		unsigned long Count = 0;
		for( unsigned long i=0; i<Data->mMaterials.mCount; i++ )
			if( GlmCast<RGemMaterialsMat>( Data->mMaterials[i].mLink->mObject ) )
				Count += GlmCast<RGemMaterialsMat>( Data->mMaterials[i].mLink->mObject )->mRecords.mCount;
		Attrs->AttrSetInt( Attr, Count );
	}
	return true;
}
GLM_HOOK_SYM( 0x100c9430, "?GemObjAttributeGet@RGemMaterials@GLM@@UAE_NK@Z" )

// (Stock 0x100c61a0: the editor's materials dialog.)
unsigned long RGemMaterials::GemObjGetEditDialogClassCount()
{
	return 1;
}

// (Stock 0x100c6c90: the editor's materials dialog class, tool side; a game has none.)
WDialogClass* RGemMaterials::GemObjGetEditDialogClass( unsigned long Index )
{
	return 0;
}

// (Stock 0x100c61b0.)
const char* RGemMaterials::GemObjGetEditDialogName( unsigned long Index )
{
	return Index ? 0 : "Materials";
}
GLM_HOOK_SYM( 0x100c61b0, "?GemObjGetEditDialogName@RGemMaterials@GLM@@UAEPBDK@Z" )

// (Stock 0x100c63e0.)
unsigned long RGemMaterials::MaterialsGetMatCount()
{
	IGemAttrTable* Attrs = mAttributes;
	return Attrs->AttrGetInt( Attrs->AttrFind( "MaterialCount", 0 ), 0 );
}

// (Stock 0x100c94f0.)
REntMaterial* RGemMaterials::MaterialsGetMat( unsigned long Index )
{
	RGemMaterialsData* Data = GlmCast<RGemMaterialsData>( GemObjGetData( false ) );
	if( !Data || Index>=Data->mMaterials.mCount )
		return 0;
	return GlmCast<RGemMaterialsMat>( Data->mMaterials[Index].mLink->mObject );
}

// A material by name (the names are reference strings: compared by index). (Stock 0x100c9530.)
REntMaterial* RGemMaterials::MaterialsGetMatNamed( const char* Name )
{
	if( !Name )
		return 0;
	RGemMaterialsData* Data = GlmCast<RGemMaterialsData>( GemObjGetData( false ) );
	if( !Data )
		return 0;
	CGemRefString Key( Name );
	for( unsigned long i=0; i<Data->mMaterials.mCount; i++ )
	{
		RGemMaterialsMat* Material = GlmCast<RGemMaterialsMat>( Data->mMaterials[i].mLink->mObject );
		if( Material && Material->mName.mIndex==Key.mIndex )
			return Material;
	}
	return 0;
}
GLM_HOOK_SYM( 0x100c9530, "?MaterialsGetMatNamed@RGemMaterials@GLM@@QAEPAVREntMaterial@2@PBD@Z" )

// (Stock 0x100c6400.)
void RGemMaterialsData::StaticClassInit()
{
	StaticGetClass()->mVersion = 2;
}
GLM_HOOK( 0x100c6400, RGemMaterialsData::StaticClassInit )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
