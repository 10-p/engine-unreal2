/*=============================================================================
	GlmModel.cpp: Golem's models and vertices (part 4 of the rewrite):
	RGemModel, the object the engine's meshes name, which refers to the
	objects it is made of; RGemVertices and their data. Written from the
	stock GlmLib.dll; each function names the stock function it is.
=============================================================================*/

#include "GlmModelPrivate.h"

namespace GLM
{

/*-----------------------------------------------------------------------------
	Out-of-line copies the stock compiler made in the part's range.
-----------------------------------------------------------------------------*/

GLM_HOOK( 0x100cb9d0, GlmCast<RGemTrianglesBase> )
GLM_HOOK( 0x100cba70, GlmCast<RGemBonePoints> )
GLM_HOOK( 0x100cba90, GlmCast<RGemPointFramesBase> )
GLM_HOOK( 0x100cbab0, GlmCast<RGemColorFrames> )
GLM_HOOK( 0x100cbad0, GlmCast<RGemTexUVFrames> )
GLM_HOOK( 0x100cbaf0, GlmCast<RGemVerticesData> )
GLM_HOOK( 0x100cbb10, GlmCast<RGemBoneHierarchy> )

// A reference pointer given an object, the pointer returned (stock 0x100cb650, 0x100cb670, 0x100cb690).
class FModelRefPtr : public CRefPtr
{
public:
	CRefPtr* Assign( RObject* Object )
	{
		Set( Object );
		return this;
	}
};
GLM_HOOK( 0x100cb650, FModelRefPtr::Assign )
GLM_HOOK( 0x100cb670, FModelRefPtr::Assign )
GLM_HOOK( 0x100cb690, FModelRefPtr::Assign )

GLM_HOOK( 0x100cb6f0, FModelRefPtrArray::AddNull )
GLM_HOOK( 0x100cb7c0, FModelRefPtrArray::AddNull )

/*-----------------------------------------------------------------------------
	RGemModel.
-----------------------------------------------------------------------------*/

RGemModelBase::RGemModelBase()
{
}

RGemModelBase::~RGemModelBase()
{
}

// (Stock 0x1009fe20.)
RGemModel::RGemModel()
:	mVertices( GEM_NULL_REFPTR ), mTriangles( GEM_NULL_REFPTR ), mBonePoints( GEM_NULL_REFPTR ),
	mPointFrames( GEM_NULL_REFPTR ), mColorFrames( GEM_NULL_REFPTR )
{
}
GLM_HOOK_SYM( 0x1009fe20, "??0RGemModel@GLM@@QAE@XZ" )

// (Stock 0x100a0070.)
RGemModel::~RGemModel()
{
}
GLM_HOOK_SYM( 0x100a0070, "??1RGemModel@GLM@@UAE@XZ" )

// (Stock 0x100cb9f0.)
void RGemModel::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemModel";
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x8d;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Model";
	StaticGetClass()->mDescription = "These objects describe the structure of a polygonal model used by Entity\nobjects.  Models are a combination of various other object types including\ntriangle, vertex, and bone information.\n";
}
GLM_HOOK( 0x100cb9f0, RGemModel::StaticClassInit )

//
// The attributes naming the objects the model is made of, and the references to them taken from the attributes.
// (Stock 0x100cbb30.)
//
void RGemModel::GemObjInitAttributes()
{
	IGemAttrTable* Attrs = mAttributes;
	static const char* const Names[] = { "Vertices", "Triangles", "BonePoints", "PointFrames", "ColorFrames", "TexUVFrames", "Materials" };
	for( GlmUnsignedLong i=0; i<7; i++ )
		GemModelAttrInit( Attrs, Names[i], IGemAttrTable::ATTR_Object, 2 );

	mVertices.Set( GlmCast<RGemVertices>( Attrs->AttrGetObject( Attrs->AttrFind( "Vertices", 0 ), 0 ) ) );
	mTriangles.Set( GlmCast<RGemTrianglesBase>( Attrs->AttrGetObject( Attrs->AttrFind( "Triangles", 0 ), 0 ) ) );
	mBonePoints.Set( GlmCast<RGemBonePoints>( Attrs->AttrGetObject( Attrs->AttrFind( "BonePoints", 0 ), 0 ) ) );
	mPointFrames.Set( GlmCast<RGemPointFramesBase>( Attrs->AttrGetObject( Attrs->AttrFind( "PointFrames", 0 ), 0 ) ) );
	mColorFrames.Set( GlmCast<RGemColorFrames>( Attrs->AttrGetObject( Attrs->AttrFind( "ColorFrames", 0 ), 0 ) ) );

	mTexUVFrames.Remove( 0, mTexUVFrames.mCount );
	mTexUVFrames.Shrink();
	GlmUnsignedLong Index = 0;
	for( RGemTexUVFrames* Frames = GlmCast<RGemTexUVFrames>( Attrs->AttrGetObject( Attrs->AttrFind( "TexUVFrames", Index ), 0 ) ); Frames;
		Frames = GlmCast<RGemTexUVFrames>( Attrs->AttrGetObject( Attrs->AttrFind( "TexUVFrames", ++Index ), 0 ) ) )
	{
		CRefPtr Ptr( Frames );
		GlmUnsignedLong At = ((FModelRefPtrArray&)mTexUVFrames).AddNull( 1 );
		mTexUVFrames.mData[At].Set( Ptr.mLink->mObject );
	}

	mMaterials.Remove( 0, mMaterials.mCount );
	mMaterials.Shrink();
	Index = 0;
	for( RGemMaterials* Materials = GlmCast<RGemMaterials>( Attrs->AttrGetObject( Attrs->AttrFind( "Materials", Index ), 0 ) ); Materials;
		Materials = GlmCast<RGemMaterials>( Attrs->AttrGetObject( Attrs->AttrFind( "Materials", ++Index ), 0 ) ) )
	{
		CRefPtr Ptr( Materials );
		GlmUnsignedLong At = ((FModelRefPtrArray&)mMaterials).AddNull( 1 );
		mMaterials.mData[At].Set( Ptr.mLink->mObject );
	}
}
GLM_HOOK_SYM( 0x100cbb30, "?GemObjInitAttributes@RGemModel@GLM@@UAEXXZ" )

// An attribute naming one of the objects was changed: the reference follows. (Stock 0x100cc0f0.)
bool RGemModel::GemObjAttributeSet( GlmUnsignedLong Attr )
{
	IGemAttrTable* Attrs = mAttributes;
	if( Attr==Attrs->AttrFind( "Vertices", 0 ) )
	{
		mVertices.Set( GlmCast<RGemVertices>( Attrs->AttrGetObject( Attr, 0 ) ) );
		return true;
	}
	if( Attr==Attrs->AttrFind( "Triangles", 0 ) )
	{
		mTriangles.Set( GlmCast<RGemTrianglesBase>( Attrs->AttrGetObject( Attr, 0 ) ) );
		return true;
	}
	if( Attr==Attrs->AttrFind( "BonePoints", 0 ) )
	{
		mBonePoints.Set( GlmCast<RGemBonePoints>( Attrs->AttrGetObject( Attr, 0 ) ) );
		return true;
	}
	if( Attr==Attrs->AttrFind( "PointFrames", 0 ) )
	{
		mPointFrames.Set( GlmCast<RGemPointFramesBase>( Attrs->AttrGetObject( Attr, 0 ) ) );
		return true;
	}
	if( Attr==Attrs->AttrFind( "ColorFrames", 0 ) )
	{
		((FModelRefPtr&)mColorFrames).Assign( GlmCast<RGemColorFrames>( Attrs->AttrGetObject( Attr, 0 ) ) );
		return true;
	}
	if( !_stricmp( Attrs->AttrGetName( Attr ), "TexUVFrames" ) )
	{
		GlmUnsignedLong Index = Attrs->AttrGetIndex( Attr );
		if( Index>=mTexUVFrames.mCount )
			((FModelRefPtrArray&)mTexUVFrames).AddNull( Index - mTexUVFrames.mCount + 1 );
		CRefPtr* Ptr = &mTexUVFrames.mData[Index];
		((FModelRefPtr*)Ptr)->Assign( GlmCast<RGemTexUVFrames>( Attrs->AttrGetObject( Attr, 0 ) ) );
		return true;
	}
	if( !_stricmp( Attrs->AttrGetName( Attr ), "Materials" ) )
	{
		GlmUnsignedLong Index = Attrs->AttrGetIndex( Attr );
		if( Index>=mMaterials.mCount )
			((FModelRefPtrArray&)mMaterials).AddNull( Index - mMaterials.mCount + 1 );
		CRefPtr* Ptr = &mMaterials.mData[Index];
		((FModelRefPtr*)Ptr)->Assign( GlmCast<RGemMaterials>( Attrs->AttrGetObject( Attr, 0 ) ) );
	}
	return true;
}
GLM_HOOK_SYM( 0x100cc0f0, "?GemObjAttributeSet@RGemModel@GLM@@UAE_NK@Z" )

// The bones are the skin's hierarchy's. (Stock 0x100cc470.)
GlmUnsignedLong RGemModel::GemModelGetNodeCount()
{
	if( !GlmCast<RGemBonePoints>( mBonePoints.mLink->mObject ) )
		return 0;
	if( !GlmCast<RGemBoneHierarchy>( GlmCast<RGemBonePoints>( mBonePoints.mLink->mObject )->mHierarchy.mLink->mObject ) )
		return 0;
	return GlmCast<RGemBoneHierarchy>( GlmCast<RGemBonePoints>( mBonePoints.mLink->mObject )->mHierarchy.mLink->mObject )->HierGetNodeCount();
}
GLM_HOOK_SYM( 0x100cc470, "?GemModelGetNodeCount@RGemModel@GLM@@UAEKXZ" )

// (Stock 0x100cc4f0.)
REntNode* RGemModel::GemModelGetNode( GlmUnsignedLong Index )
{
	if( !GlmCast<RGemBonePoints>( mBonePoints.mLink->mObject ) )
		return 0;
	if( !GlmCast<RGemBoneHierarchy>( GlmCast<RGemBonePoints>( mBonePoints.mLink->mObject )->mHierarchy.mLink->mObject ) )
		return 0;
	return GlmCast<RGemBoneHierarchy>( GlmCast<RGemBonePoints>( mBonePoints.mLink->mObject )->mHierarchy.mLink->mObject )->HierGetNode( Index );
}
GLM_HOOK_SYM( 0x100cc4f0, "?GemModelGetNode@RGemModel@GLM@@UAEPAVREntNode@2@K@Z" )

// (Stock 0x100cc580.)
REntNode* RGemModel::GemModelGetNodeNamed( const char* Name )
{
	if( !Name || !GlmCast<RGemBonePoints>( mBonePoints.mLink->mObject ) )
		return 0;
	if( !GlmCast<RGemBoneHierarchy>( GlmCast<RGemBonePoints>( mBonePoints.mLink->mObject )->mHierarchy.mLink->mObject ) )
		return 0;
	return GlmCast<RGemBoneHierarchy>( GlmCast<RGemBonePoints>( mBonePoints.mLink->mObject )->mHierarchy.mLink->mObject )->HierGetNodeNamed( Name );
}
GLM_HOOK_SYM( 0x100cc580, "?GemModelGetNodeNamed@RGemModel@GLM@@UAEPAVREntNode@2@PBD@Z" )

// The triangles' MaterialCount. (Stock 0x100cc2e0.)
GlmUnsignedLong RGemModel::GemModelGetMaterialCount()
{
	if( !GlmCast<RGemTrianglesBase>( mTriangles.mLink->mObject ) )
		return 0;
	return GemModelAttrInt( GlmCast<RGemTrianglesBase>( mTriangles.mLink->mObject )->mAttributes, "MaterialCount" );
}
GLM_HOOK_SYM( 0x100cc2e0, "?GemModelGetMaterialCount@RGemModel@GLM@@UAEKXZ" )

// The material named by the model's MaterialName[Index], from its materials objects. (Stock 0x100cb8f0.)
REntMaterial* RGemModel::GemModelGetMaterial( GlmUnsignedLong Index )
{
	if( Index>=GemModelGetMaterialCount() )
		return 0;
	IGemAttrTable* Attrs = mAttributes;
	CDatString Name( Attrs->AttrGetString( Attrs->AttrFind( "MaterialName", Index ), 0 ) );
	if( !Name.mCount || !(Name.mCount-1) )
		return 0;
	return GemModelGetMaterialNamed( *Name );
}
GLM_HOOK_SYM( 0x100cb8f0, "?GemModelGetMaterial@RGemModel@GLM@@UAEPAVREntMaterial@2@K@Z" )

// (Stock 0x100cc610.)
REntMaterial* RGemModel::GemModelGetMaterialNamed( const char* Name )
{
	if( !Name )
		return 0;
	for( GlmUnsignedLong i=0; i<mMaterials.mCount; i++ )
		if( GlmCast<RGemMaterials>( mMaterials.mData[i].mLink->mObject ) )
			if( REntMaterial* Material = GlmCast<RGemMaterials>( mMaterials.mData[i].mLink->mObject )->MaterialsGetMatNamed( Name ) )
				return Material;
	return 0;
}
GLM_HOOK_SYM( 0x100cc610, "?GemModelGetMaterialNamed@RGemModel@GLM@@UAEPAVREntMaterial@2@PBD@Z" )

// The vertices' ColorCount. (Stock 0x100cc680.)
GlmUnsignedLong RGemModel::GemModelGetColorCount()
{
	if( !GlmCast<RGemVertices>( mVertices.mLink->mObject ) )
		return 0;
	return GemModelAttrInt( GlmCast<RGemVertices>( mVertices.mLink->mObject )->mAttributes, "ColorCount" );
}
GLM_HOOK_SYM( 0x100cc680, "?GemModelGetColorCount@RGemModel@GLM@@UAEKXZ" )

// The vertices' TextureStageCount. (Stock 0x100cc6d0.)
GlmUnsignedLong RGemModel::GemModelGetTextureStageCount()
{
	if( !GlmCast<RGemVertices>( mVertices.mLink->mObject ) )
		return 0;
	return GemModelAttrInt( GlmCast<RGemVertices>( mVertices.mLink->mObject )->mAttributes, "TextureStageCount" );
}
GLM_HOOK_SYM( 0x100cc6d0, "?GemModelGetTextureStageCount@RGemModel@GLM@@UAEKXZ" )

// The vertices' TexUVCount[Stage]. (Stock 0x100cc720.)
GlmUnsignedLong RGemModel::GemModelGetTexUVCount( GlmUnsignedLong Stage )
{
	if( !GlmCast<RGemVertices>( mVertices.mLink->mObject ) )
		return 0;
	IGemAttrTable* Attrs = GlmCast<RGemVertices>( mVertices.mLink->mObject )->mAttributes;
	return Attrs->AttrGetInt( Attrs->AttrFind( "TexUVCount", Stage ), 0 );
}
GLM_HOOK_SYM( 0x100cc720, "?GemModelGetTexUVCount@RGemModel@GLM@@UAEKK@Z" )

//
// The model's part of working out an entity's vertices: points, normals and tangents by the skin (or rest values
// without one), colours by the colour frames (or white), texture coordinates by each stage's UV frames (or the
// middle of the texture). (Stock 0x100cc780.)
//
bool RGemModel::GemModelVertexEval( REntEntity* Entity, CEntVertexEval& Eval )
{
	if( !Entity )
		return false;
	if( (Eval.mPoints.mFlags & 1) || (Eval.mNormals.mFlags & 1) || (Eval.mTangents.mFlags & 1) )
	{
		if( GlmCast<RGemBonePoints>( mBonePoints.mLink->mObject ) )
			GlmCast<RGemBonePoints>( mBonePoints.mLink->mObject )->BonePointsEval( Entity, Eval );
		else
		{
			if( Eval.mPoints.mFlags & 1 )
			{
				VVec3* Points = (VVec3*)Eval.mPoints.mData;
				for( GlmUnsignedLong i=Eval.mPoints.mFirst; i<Eval.mPoints.mFirst+Eval.mPoints.mCount; i++ )
				{
					Points[i].x = 0.f;
					Points[i].y = 0.f;
					Points[i].z = 0.f;
				}
			}
			if( Eval.mNormals.mFlags & 1 )
			{
				VVec3* Normals = (VVec3*)Eval.mNormals.mData;
				for( GlmUnsignedLong i=Eval.mNormals.mFirst; i<Eval.mNormals.mFirst+Eval.mNormals.mCount; i++ )
				{
					Normals[i].x = 0.f;
					Normals[i].y = 0.f;
					Normals[i].z = 1.f;
				}
			}
			if( Eval.mTangents.mFlags & 1 )
			{
				VVec3* Tangents = (VVec3*)Eval.mTangents.mData;
				for( GlmUnsignedLong i=Eval.mTangents.mFirst; i<Eval.mTangents.mFirst+Eval.mTangents.mCount; i++ )
				{
					Tangents[i*2].x = 1.f;
					Tangents[i*2].y = 0.f;
					Tangents[i*2].z = 0.f;
					Tangents[i*2+1].x = 0.f;
					Tangents[i*2+1].y = 1.f;
					Tangents[i*2+1].z = 0.f;
				}
			}
		}
	}
	if( Eval.mColors.mFlags & 1 )
	{
		if( GlmCast<RGemColorFrames>( mColorFrames.mLink->mObject ) )
			GlmCast<RGemColorFrames>( mColorFrames.mLink->mObject )->ColorFramesEval( Entity, Eval, 0.f );
		else
		{
			GlmUnsignedLong* Colors = (GlmUnsignedLong*)Eval.mColors.mData;
			for( GlmUnsignedLong i=Eval.mColors.mFirst; i<Eval.mColors.mFirst+Eval.mColors.mCount; i++ )
				Colors[i] = ~0u;
		}
	}
	for( GlmUnsignedLong Stage=0; Stage<8; Stage++ )
	{
		CEntVertexEvalBuffer& Buffer = Eval.mTexUVs[Stage];
		if( Buffer.mFlags & 1 )
		{
			if( Stage<mTexUVFrames.mCount && GlmCast<RGemTexUVFrames>( mTexUVFrames.mData[Stage].mLink->mObject ) )
				GlmCast<RGemTexUVFrames>( mTexUVFrames.mData[Stage].mLink->mObject )->TexUVFramesEval( Entity, Eval, 0.f, Stage );
			else
			{
				VTexUV* UVs = (VTexUV*)Buffer.mData;
				for( GlmUnsignedLong i=Buffer.mFirst; i<Buffer.mFirst+Buffer.mCount; i++ )
				{
					UVs[i].u = 0.5f;
					UVs[i].v = 0.5f;
				}
			}
		}
	}
	return true;
}
GLM_HOOK_SYM( 0x100cc780, "?GemModelVertexEval@RGemModel@GLM@@UAE_NPAVREntEntity@2@AAVCEntVertexEval@2@@Z" )

// IEntModel: the vertices' VertexCount. (Stock 0x100cc980.)
GlmUnsignedLong RGemModel::ModelGetVertexCount()
{
	if( !GlmCast<RGemVertices>( mVertices.mLink->mObject ) )
		return 0;
	return GemModelAttrInt( GlmCast<RGemVertices>( mVertices.mLink->mObject )->mAttributes, "VertexCount" );
}
GLM_HOOK_SYM( 0x100cc980, "?ModelGetVertexCount@RGemModel@GLM@@UAEKXZ" )

// (Stock 0x100cc9d0.)
SEntModelVertex* RGemModel::ModelGetVertices()
{
	if( GlmCast<RGemVertices>( mVertices.mLink->mObject ) )
	{
		RGemVerticesData* Data = GlmCast<RGemVerticesData>( GlmCast<RGemVertices>( mVertices.mLink->mObject )->GemObjGetData( false ) );
		if( Data && Data->mVertices.mCount )
			return Data->mVertices.mData;
	}
	return 0;
}
GLM_HOOK_SYM( 0x100cc9d0, "?ModelGetVertices@RGemModel@GLM@@UAEPAUSEntModelVertex@2@XZ" )

// (Stock 0x100cb530.)
GlmUnsignedLong RGemModel::ModelGetTextureStageCount()
{
	return GemModelGetTextureStageCount();
}
GLM_HOOK_SYM( 0x100cb530, "?ModelGetTextureStageCount@RGemModel@GLM@@UAEKXZ" )

// (Stock 0x100cca20.)
unsigned short* RGemModel::ModelGetVertexUVs( GlmUnsignedLong Stage )
{
	if( Stage<ModelGetTextureStageCount() && GlmCast<RGemVertices>( mVertices.mLink->mObject ) )
	{
		RGemVerticesData* Data = GlmCast<RGemVerticesData>( GlmCast<RGemVertices>( mVertices.mLink->mObject )->GemObjGetData( false ) );
		if( Data && Data->mVertices.mCount && Data->mTexUVs.mCount )
			return Data->mTexUVs.mData + Data->mVertices.mCount*Stage;
	}
	return 0;
}
GLM_HOOK_SYM( 0x100cca20, "?ModelGetVertexUVs@RGemModel@GLM@@UAEPAGK@Z" )

// (Stock 0x100cc330.)
GlmUnsignedLong RGemModel::ModelGetLevelCount()
{
	if( !GlmCast<RGemTrianglesBase>( mTriangles.mLink->mObject ) )
		return 0;
	return GlmCast<RGemTrianglesBase>( mTriangles.mLink->mObject )->TrisGetLevelCount();
}
GLM_HOOK_SYM( 0x100cc330, "?ModelGetLevelCount@RGemModel@GLM@@UAEKXZ" )

// (Stock 0x100cc360.)
IEntModelLevel* RGemModel::ModelGetLevel( GlmUnsignedLong Index )
{
	if( !GlmCast<RGemTrianglesBase>( mTriangles.mLink->mObject ) )
		return 0;
	return GlmCast<RGemTrianglesBase>( mTriangles.mLink->mObject )->TrisGetLevel( Index );
}
GLM_HOOK_SYM( 0x100cc360, "?ModelGetLevel@RGemModel@GLM@@UAEPAVIEntModelLevel@2@K@Z" )

// (Stock 0x100cc3a0.)
IEntModelLevel* RGemModel::ModelGetLevelForDetail( float Detail )
{
	if( !GlmCast<RGemTrianglesBase>( mTriangles.mLink->mObject ) )
		return 0;
	return GlmCast<RGemTrianglesBase>( mTriangles.mLink->mObject )->TrisGetLevelForDetail( Detail );
}
GLM_HOOK_SYM( 0x100cc3a0, "?ModelGetLevelForDetail@RGemModel@GLM@@UAEPAVIEntModelLevel@2@M@Z" )

// (Stock 0x100cca90.)
IEntModelSkin* RGemModel::ModelGetSkin()
{
	RGemBonePoints* Points = GlmCast<RGemBonePoints>( mBonePoints.mLink->mObject );
	return Points ? Points : 0;
}
GLM_HOOK_SYM( 0x100cca90, "?ModelGetSkin@RGemModel@GLM@@UAEPAVIEntModelSkin@2@XZ" )

GLM_HOOK( 0x100a0280, FModelDeleter<RGemModel>::Delete )

/*-----------------------------------------------------------------------------
	RGemVertices.
-----------------------------------------------------------------------------*/

RGemVertices::RGemVertices()
{
}

// (Stock 0x100945e0.)
RGemVertices::~RGemVertices()
{
}
GLM_HOOK_SYM( 0x100945e0, "??1RGemVertices@GLM@@UAE@XZ" )

// (Stock 0x101064d0.)
void RGemVertices::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemVertices";
	StaticGetClass()->mDataClass = RGemVerticesData::StaticGetClass();
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x92;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Vertices";
	StaticGetClass()->mDescription = "These objects contain model vertices which refer to a given point\nindex, normal index, color index, and multiple texture UV indices.\n";
}
GLM_HOOK( 0x101064d0, RGemVertices::StaticClassInit )

// (Stock 0x101062d0.)
void RGemVertices::GemObjInitAttributes()
{
	IGemAttrTable* Attrs = mAttributes;
	GemModelAttrInit( Attrs, "VertexCount", IGemAttrTable::ATTR_Int, 0x14 );
	GemModelAttrInit( Attrs, "TextureStageCount", IGemAttrTable::ATTR_Int, 0x14 );
	GemModelAttrInit( Attrs, "PointCount", IGemAttrTable::ATTR_Int, 0x10 );
	GemModelAttrInit( Attrs, "NormalCount", IGemAttrTable::ATTR_Int, 0x10 );
	GemModelAttrInit( Attrs, "ColorCount", IGemAttrTable::ATTR_Int, 0x10 );
	GemModelAttrInit( Attrs, "TexUVCount", IGemAttrTable::ATTR_Int, 0x10 );
}
GLM_HOOK_SYM( 0x101062d0, "?GemObjInitAttributes@RGemVertices@GLM@@UAEXXZ" )

// VertexCount and TextureStageCount are the data's. (Stock 0x10106540.)
bool RGemVertices::GemObjAttributeGet( GlmUnsignedLong Attr )
{
	RGemVerticesData* Data = GlmCast<RGemVerticesData>( GemObjGetData( true ) );
	if( Data )
	{
		IGemAttrTable* Attrs = mAttributes;
		if( Attr==Attrs->AttrFind( "VertexCount", 0 ) )
		{
			Attrs->AttrSetInt( Attr, Data->mVertices.mCount );
			return true;
		}
		if( Attr==Attrs->AttrFind( "TextureStageCount", 0 ) )
		{
			GlmUnsignedLong Stages = 0;
			if( Data->mVertices.mCount && Data->mTexUVs.mCount && !(Data->mTexUVs.mCount % Data->mVertices.mCount) )
				Stages = Data->mTexUVs.mCount / Data->mVertices.mCount;
			Attrs->AttrSetInt( Attr, Stages );
		}
	}
	return true;
}
GLM_HOOK_SYM( 0x10106540, "?GemObjAttributeGet@RGemVertices@GLM@@UAE_NK@Z" )

/*-----------------------------------------------------------------------------
	RGemVerticesData.
-----------------------------------------------------------------------------*/

// (Stock 0x1009b510.)
RGemVerticesData::RGemVerticesData()
{
}
GLM_HOOK_SYM( 0x1009b510, "??0RGemVerticesData@GLM@@QAE@XZ" )

// (Stock 0x1009b570.)
RGemVerticesData::~RGemVerticesData()
{
}
GLM_HOOK_SYM( 0x1009b570, "??1RGemVerticesData@GLM@@UAE@XZ" )

// (Stock 0x101064b0.)
void RGemVerticesData::StaticClassInit()
{
	StaticGetClass()->mVersion = 1;
}
GLM_HOOK( 0x101064b0, RGemVerticesData::StaticClassInit )

// (Stock 0x101065d0.)
bool RGemVerticesData::GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version )
{
	if( !File || Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	GlmUnsignedLong Count = GemModelAttrInt( Attrs, "VertexCount" );
	GlmUnsignedLong Stages = GemModelAttrInt( Attrs, "TextureStageCount" );
	if( Count )
	{
		mVertices.AddUninitialized( Count );
		File->FileRead( mVertices.mData, Count*sizeof(SEntModelVertex) );
		if( Stages )
		{
			mTexUVs.AddUninitialized( Stages*Count );
			File->FileRead( mTexUVs.mData, Stages*Count*sizeof(unsigned short) );
		}
	}
	return true;
}
GLM_HOOK_SYM( 0x101065d0, "?GemObjDataLoad@RGemVerticesData@GLM@@UAE_NPAVIFileRead@2@K@Z" )

// (Stock 0x10106690.)
bool RGemVerticesData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	if( !File )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	GlmUnsignedLong Count = GemModelAttrInt( Attrs, "VertexCount" );
	GlmUnsignedLong Stages = GemModelAttrInt( Attrs, "TextureStageCount" );
	if( Count )
	{
		File->FileWrite( mVertices.mData, Count*sizeof(SEntModelVertex) );
		if( Stages )
			File->FileWrite( mTexUVs.mData, Stages*Count*sizeof(unsigned short) );
	}
	return true;
}
GLM_HOOK_SYM( 0x10106690, "?GemObjDataSave@RGemVerticesData@GLM@@UAE_NPAVIFileWrite@2@PAVIGemFixupTable@2@@Z" )

/*-----------------------------------------------------------------------------
	Functions of other parts' classes that the stock DLL has in part 4's
	range: RGemScriptsBase's sharing (the class is part 5's, GlmScripts.h).
-----------------------------------------------------------------------------*/

GLM_HOOK( 0x100d4a90, FModelArray<4>::Add )

// Into the list of shared groups (at its end), or out of it. (Stock 0x100d4b50.)
void RGemScriptsBase::GemScriptsSetShared( bool Shared )
{
	if( Shared )
		mShareLink.ListLinkAfter( &sShareDummy );
	else
		mShareLink.ListUnlink();
}
GLM_HOOK( 0x100d4b50, RGemScriptsBase::GemScriptsSetShared )

// Every shared group; their count. (Stock 0x100d4bd0.)
GlmUnsignedLong RGemScriptsBase::StaticGemScriptsGetSharedScripts( TDatArray<RGemScriptsBase*>& Scripts )
{
	Scripts.Remove( 0, Scripts.mCount );
	Scripts.Shrink();
	for( CShareLink* Link = sShareDummy.mPrev; Link!=&sShareDummy; Link = Link->mPrev )
		if( Link->mScripts )
		{
			GlmUnsignedLong Index = Scripts.AddUninitialized( 1 );
			Scripts.mData[Index] = Link->mScripts;
		}
	return Scripts.mCount;
}
GLM_HOOK( 0x100d4bd0, RGemScriptsBase::StaticGemScriptsGetSharedScripts )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
