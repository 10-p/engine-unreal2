/*=============================================================================
	GlmBones.cpp: Golem's bones (part 4 of the rewrite): the bone hierarchy
	(RGemBoneHierarchy, its data: the nodes, RGemBoneHierarchyNode, and the
	relays), the bone points (RGemBonePoints, the skin: points, normals and
	tangents weighted to bones, bound to the hierarchy's nodes and turned
	into the runtime programs RGemBonePoints::BonePointsEval runs) and the
	bone frames (RGemBoneFrames, an animation: its data is read here, played
	by AApplyBoneFrames). Written from the stock GlmLib.dll; each function
	names the stock function it is.

	The data in the files (data version 1; checked against every model file
	of the game):
	- hierarchy: BoneCount nodes of 88 bytes (name, parent index or ~0,
	  translation, rotation (a quaternion), scale, then the same three of the
	  node's box), RelayCount relays of 8 bytes (object, count and first of
	  its values), RelayAdjustCount values of 8 bytes (name, number);
	- bone points: BoneCount names, PointCount points of 16 bytes (position,
	  weight count and first), WeightCount weights of 8 (bone byte, weight
	  float), NormalCount normals of 16 (normal, point word), TangentCount
	  tangents of 28 (two vectors, point word);
	- bone frames: UsedBoneCount names, then when FrameCount and bones: three
	  arrays of a bit per bone per frame, FrameCount records of 16 bytes;
	  then TranslateCount translations (12 bytes), RotateCount rotations (5),
	  ScaleCount scales (12).
=============================================================================*/

#include "GlmModelPrivate.h"

namespace GLM
{

/*-----------------------------------------------------------------------------
	Out-of-line copies the stock compiler made in the part's range.
-----------------------------------------------------------------------------*/

GLM_HOOK( 0x100d1d00, GlmCast<RGemBoneHierarchyData> )
GLM_HOOK( 0x100cf590, GlmCast<RGemBonePointsData> )
GLM_HOOK( 0x100cf5b0, GlmCast<RGemBoneFramesData> )
GLM_HOOK( 0x100cec10, FModelRefPtrArray::AddNull )
GLM_HOOK( 0x100cf510, TDatArray<RGemBoneHierarchyData::SRelay>::Add )
GLM_HOOK( 0x100cf1f0, TDatArray<SEntModelSkinPoint>::Add )
GLM_HOOK( 0x100cf180, TDatArray<SEntModelSkinNormal>::Add )
GLM_HOOK( 0x100cf270, TDatArray<RGemBonePointsData::STangent>::Add )
GLM_HOOK( 0x100cdda0, FModelArrayOf<VCoords3>::Construct )
GLM_HOOK( 0x100ccea0, TDatArray< FModelBytes<0x18> >::SetCountExact )
GLM_HOOK( 0x100cdc90, FModelArray<12>::Add )
GLM_HOOK( 0x100cd060, FModelArray<8>::Fit )
GLM_HOOK( 0x100cd0d0, FModelArray<8>::Fit )
GLM_HOOK( 0x100cd140, FModelArray<0x3c>::Fit )
GLM_HOOK( 0x100cd1b0, FModelArray<0x10>::Fit )
GLM_HOOK( 0x100cd220, FModelArray<8>::Fit )
GLM_HOOK( 0x100cd290, FModelArray<0x10>::Fit )
GLM_HOOK( 0x100cd300, FModelArray<0x1c>::Fit )
GLM_HOOK( 0x100cece0, FModelArray<8>::Destroy )
GLM_HOOK( 0x100ced70, FModelArray<8>::Destroy )
GLM_HOOK( 0x100cee00, FModelArray<0x3c>::Destroy )
GLM_HOOK( 0x100cee90, FModelArray<0x10>::Destroy )
GLM_HOOK( 0x100cef20, FModelArray<8>::Destroy )
GLM_HOOK( 0x100cefb0, FModelArray<0x10>::Destroy )
GLM_HOOK( 0x100cf040, FModelArray<0x1c>::Destroy )
GLM_HOOK( 0x100ce750, FModelArray<0x3c>::Empty )

// Whether a reference pointer points at something (stock 0x100cdce0).
class FModelRefPtrTest : public CRefPtr
{
public:
	bool IsSet()
	{
		return mLink && mLink->mObject;
	}
};
GLM_HOOK( 0x100cdce0, FModelRefPtrTest::IsSet )

/*-----------------------------------------------------------------------------
	RGemBoneHierarchy.
-----------------------------------------------------------------------------*/

RGemBoneHierarchy::RGemBoneHierarchy()
{
}

// (Stock 0x10094d10.)
RGemBoneHierarchy::~RGemBoneHierarchy()
{
}
GLM_HOOK_SYM( 0x10094d10, "??1RGemBoneHierarchy@GLM@@UAE@XZ" )

// (Stock 0x100d1c90.)
void RGemBoneHierarchy::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemBoneHierarchy";
	StaticGetClass()->mDataClass = RGemBoneHierarchyData::StaticGetClass();
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x96;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Bone Hierarchy";
	StaticGetClass()->mDescription = "These objects contain a collection of bones organized in a hierarchy,\nused by bone points and frames objects for skeletal animation.\n";
}
GLM_HOOK( 0x100d1c90, RGemBoneHierarchy::StaticClassInit )

// (Stock 0x100cd5c0.)
void RGemBoneHierarchy::GemObjInitAttributes()
{
	IGemAttrTable* Attrs = mAttributes;
	GemModelAttrInit( Attrs, "BoneCount", IGemAttrTable::ATTR_Int, 0x14 );
	GemModelAttrInit( Attrs, "RelayCount", IGemAttrTable::ATTR_Int, 0x14 );
	GemModelAttrInit( Attrs, "RelayAdjustCount", IGemAttrTable::ATTR_Int, 0x14 );
}
GLM_HOOK_SYM( 0x100cd5c0, "?GemObjInitAttributes@RGemBoneHierarchy@GLM@@UAEXXZ" )

// The counts are the data's. (Stock 0x100d1d20.)
bool RGemBoneHierarchy::GemObjAttributeGet( unsigned long Attr )
{
	if( RGemBoneHierarchyData* Data = GlmCast<RGemBoneHierarchyData>( GemObjGetData( true ) ) )
	{
		IGemAttrTable* Attrs = mAttributes;
		if( Attr==Attrs->AttrFind( "BoneCount", 0 ) )
			Attrs->AttrSetInt( Attr, Data->mNodes.mCount );
		else if( Attr==Attrs->AttrFind( "RelayCount", 0 ) )
			Attrs->AttrSetInt( Attr, Data->mRelays.mCount );
		else if( Attr==Attrs->AttrFind( "RelayAdjustCount", 0 ) )
		{
			unsigned long Count = 0;
			for( unsigned long i=0; i<Data->mRelays.mCount; i++ )
				Count += Data->mRelays.mData[i].mAdjusts.mCount;
			Attrs->AttrSetInt( Attr, Count );
		}
	}
	return true;
}
GLM_HOOK_SYM( 0x100d1d20, "?GemObjAttributeGet@RGemBoneHierarchy@GLM@@UAE_NK@Z" )

// (Stock 0x100ccb60; the editor's, not reached.)
unsigned long RGemBoneHierarchy::GemObjGetEditDialogClassCount()
{
	return 1;
}

// (Stock 0x100ccb70.)
const char* RGemBoneHierarchy::GemObjGetEditDialogName( unsigned long Index )
{
	return Index ? 0 : "Hierarchy";
}
GLM_HOOK_SYM( 0x100ccb70, "?GemObjGetEditDialogName@RGemBoneHierarchy@GLM@@UAEPBDK@Z" )

// (Stock 0x100cd6b0.)
unsigned long RGemBoneHierarchy::HierGetNodeCount()
{
	return GemModelAttrInt( mAttributes, "BoneCount" );
}
GLM_HOOK( 0x100cd6b0, RGemBoneHierarchy::HierGetNodeCount )

// (Stock 0x100d1dd0.)
REntNode* RGemBoneHierarchy::HierGetNode( unsigned long Index )
{
	RGemBoneHierarchyData* Data = GlmCast<RGemBoneHierarchyData>( GemObjGetData( false ) );
	if( Data && Index<Data->mNodes.mCount )
		return GlmCast<RGemBoneHierarchyNode>( Data->mNodes.mData[Index].mLink->mObject );
	return 0;
}
GLM_HOOK( 0x100d1dd0, RGemBoneHierarchy::HierGetNode )

// (Stock 0x100d1e10.)
REntNode* RGemBoneHierarchy::HierGetNodeNamed( const char* Name )
{
	if( !Name )
		return 0;
	RGemBoneHierarchyData* Data = GlmCast<RGemBoneHierarchyData>( GemObjGetData( false ) );
	if( !Data )
		return 0;
	CGemRefString Ref( Name );
	for( unsigned long i=0; i<Data->mNodes.mCount; i++ )
	{
		RGemBoneHierarchyNode* Node = GlmCast<RGemBoneHierarchyNode>( Data->mNodes.mData[i].mLink->mObject );
		if( Node && Node->mName.mIndex==Ref.mIndex )
			return Node;
	}
	return 0;
}
GLM_HOOK( 0x100d1e10, RGemBoneHierarchy::HierGetNodeNamed )

/*-----------------------------------------------------------------------------
	RGemBoneHierarchyData.
-----------------------------------------------------------------------------*/

// (The constructor, stock 0x100a4060, is not written: GemObjDataSave is not.)

// The nodes are taken out of their tree, then deleted. (Stock 0x100a40c0.)
RGemBoneHierarchyData::~RGemBoneHierarchyData()
{
	for( unsigned long i=0; i<mNodes.mCount; i++ )
		if( RGemBoneHierarchyNode* Node = GlmCast<RGemBoneHierarchyNode>( mNodes.mData[i].mLink->mObject ) )
			Node->TreeSetParent( 0, false );
	for( unsigned long i=0; i<mNodes.mCount; i++ )
		if( GlmCast<RGemBoneHierarchyNode>( mNodes.mData[i].mLink->mObject ) )
			if( RGemBoneHierarchyNode* Node = GlmCast<RGemBoneHierarchyNode>( mNodes.mData[i].mLink->mObject ) )
				delete Node;
}
GLM_HOOK_SYM( 0x100a40c0, "??1RGemBoneHierarchyData@GLM@@UAE@XZ" )

// (Stock 0x100cd6d0.)
void RGemBoneHierarchyData::StaticClassInit()
{
	StaticGetClass()->mVersion = 1;
}
GLM_HOOK( 0x100cd6d0, RGemBoneHierarchyData::StaticClassInit )

// The nodes, made here, and the relays (see the top). (Stock 0x100d1470.)
bool RGemBoneHierarchyData::GemObjDataLoad( IFileRead* File, unsigned long Version )
{
	if( !File || Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	unsigned long BoneCount = GemModelAttrInt( Attrs, "BoneCount" );
	unsigned long RelayCount = GemModelAttrInt( Attrs, "RelayCount" );
	unsigned long AdjustCount = GemModelAttrInt( Attrs, "RelayAdjustCount" );
	if( !BoneCount )
		return true;
	((FModelRefPtrArray&)mNodes).AddNull( BoneCount );
	for( unsigned long i=0; i<BoneCount; i++ )
	{
		void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemBoneHierarchyNode) );
		memset( Memory, 0, sizeof(RGemBoneHierarchyNode) );
		RGemBoneHierarchyNode* Node = Memory ? GlmConstruct<RGemBoneHierarchyNode>( Memory ) : 0;
		mNodes.mData[i].Set( Node );
	}
	for( unsigned long i=0; i<BoneCount; i++ )
	{
		RGemBoneHierarchyNode* Node = GlmCast<RGemBoneHierarchyNode>( mNodes.mData[i].mLink->mObject );
		Node->mEntity.Set( (RObject*)0 );
		Node->mIndex = i;
		Node->mName = GemModelReadDword( File );
		RGemBoneHierarchyNode* Parent;
		if( !File->FileRead( &GGemModelReadDword(), 4 ) )
			Parent = GlmCast<RGemBoneHierarchyNode>( mNodes.mData[0].mLink->mObject );
		else if( GGemModelReadDword()==~0ul )
			Parent = 0;
		else
			Parent = GlmCast<RGemBoneHierarchyNode>( mNodes.mData[GGemModelReadDword()].mLink->mObject );
		Node->TreeSetParent( Parent, false );
		float Q[4];
		File->FileRead( &Node->mCoords.t, 12 );
		File->FileRead( Q, 16 );
		GemModelQuatAxes( Q, Node->mCoords.r );
		File->FileRead( &Node->mCoords.s, 12 );
		File->FileRead( &Node->mBox.t, 12 );
		File->FileRead( Q, 16 );
		GemModelQuatAxes( Q, Node->mBox.r );
		File->FileRead( &Node->mBox.s, 12 );
		Node->mBlend = 1.f;
	}
	if( RelayCount )
	{
		struct SRecord { RObject* mObject; unsigned short mCount, mFirst; };
		struct SAdjustRecord { unsigned long mName; unsigned long mValue; };
		TDatArray<SRecord> Records( RelayCount );
		File->FileRead( Records.mData, RelayCount*sizeof(SRecord) );
		TDatArray<SAdjustRecord> Adjusts( AdjustCount );
		if( AdjustCount )
			File->FileRead( Adjusts.mData, AdjustCount*sizeof(SAdjustRecord) );
		mRelays.Add( RelayCount );
		for( unsigned long i=0; i<RelayCount; i++ )
		{
			SRelay& Relay = mRelays.mData[i];
			SRecord& Record = Records.mData[i];
			Relay.mObject.Set( Record.mObject );
			if( Record.mCount )
			{
				unsigned long First = Relay.mAdjusts.AddUninitialized( Record.mCount );
				for( unsigned long k=First; k<First+Record.mCount; k++ )
					::new( &Relay.mAdjusts.mData[k].mName, GlmPlacement ) CGemRefString;
				for( unsigned long j=0; j<Record.mCount; j++ )
				{
					Relay.mAdjusts.mData[j].mName = Adjusts.mData[Record.mFirst+j].mName;
					Relay.mAdjusts.mData[j].mValue = Adjusts.mData[Record.mFirst+j].mValue;
				}
			}
		}
	}
	return true;
}
GLM_HOOK_SYM( 0x100d1470, "?GemObjDataLoad@RGemBoneHierarchyData@GLM@@UAE_NPAVIFileRead@2@K@Z" )

/*-----------------------------------------------------------------------------
	RGemBonePoints.
-----------------------------------------------------------------------------*/

// (Stock 0x1009a370.)
RGemBonePoints::RGemBonePoints()
:	mHierarchy( GEM_NULL_REFPTR )
{
}
GLM_HOOK_SYM( 0x1009a370, "??0RGemBonePoints@GLM@@QAE@XZ" )

// (Stock 0x1009a420.)
RGemBonePoints::~RGemBonePoints()
{
}
GLM_HOOK_SYM( 0x1009a420, "??1RGemBonePoints@GLM@@UAE@XZ" )

// (Stock 0x100cf430.)
void RGemBonePoints::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemBonePoints";
	StaticGetClass()->mDataClass = RGemBonePointsData::StaticGetClass();
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x97;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Bone Weighted Points";
	StaticGetClass()->mDescription = "These objects contain a set of points and their normals, which\nare weighted to the bones of a bone hierarchy for smooth skinning.\nThese weighted points are necessary in order to generate point\npositions from skeletal animation data.\n";
}
GLM_HOOK( 0x100cf430, RGemBonePoints::StaticClassInit )

// (Stock 0x100d1f10.)
void RGemBonePoints::GemObjInitAttributes()
{
	IGemAttrTable* Attrs = mAttributes;
	GemModelAttrInit( Attrs, "BoneHierarchy", IGemAttrTable::ATTR_Object, 2 );
	mHierarchy.Set( GlmCast<RGemBoneHierarchy>( Attrs->AttrGetObject( Attrs->AttrFind( "BoneHierarchy", 0 ), 0 ) ) );
	GemModelAttrInit( Attrs, "BoneCount", IGemAttrTable::ATTR_Int, 0x14 );
	GemModelAttrInit( Attrs, "PointCount", IGemAttrTable::ATTR_Int, 0x14 );
	GemModelAttrInit( Attrs, "WeightCount", IGemAttrTable::ATTR_Int, 0x14 );
	GemModelAttrInit( Attrs, "NormalCount", IGemAttrTable::ATTR_Int, 0x14 );
	GemModelAttrInit( Attrs, "TangentCount", IGemAttrTable::ATTR_Int, 0x14 );
}
GLM_HOOK_SYM( 0x100d1f10, "?GemObjInitAttributes@RGemBonePoints@GLM@@UAEXXZ" )

// The counts are the data's. (Stock 0x100cf5e0.)
bool RGemBonePoints::GemObjAttributeGet( unsigned long Attr )
{
	if( RGemBonePointsData* Data = GlmCast<RGemBonePointsData>( GemObjGetData( true ) ) )
	{
		IGemAttrTable* Attrs = mAttributes;
		if( Attr==Attrs->AttrFind( "BoneCount", 0 ) )
			Attrs->AttrSetInt( Attr, Data->mBones.mCount );
		else if( Attr==Attrs->AttrFind( "PointCount", 0 ) )
			Attrs->AttrSetInt( Attr, Data->mPoints.mCount );
		else if( Attr==Attrs->AttrFind( "WeightCount", 0 ) )
		{
			unsigned long Count = 0;
			for( unsigned long i=0; i<Data->mPoints.mCount; i++ )
				Count += Data->mPoints.mData[i].mWeights.mCount;
			Attrs->AttrSetInt( Attr, Count );
		}
		else if( Attr==Attrs->AttrFind( "NormalCount", 0 ) )
			Attrs->AttrSetInt( Attr, Data->mNormals.mCount );
		else if( Attr==Attrs->AttrFind( "TangentCount", 0 ) )
			Attrs->AttrSetInt( Attr, Data->mTangents.mCount );
	}
	return true;
}
GLM_HOOK_SYM( 0x100cf5e0, "?GemObjAttributeGet@RGemBonePoints@GLM@@UAE_NK@Z" )

// The hierarchy changed: the data is bound to it again. (Stock 0x100d4040.)
bool RGemBonePoints::GemObjAttributeSet( unsigned long Attr )
{
	IGemAttrTable* Attrs = mAttributes;
	if( Attr==Attrs->AttrFind( "BoneHierarchy", 0 ) )
	{
		mHierarchy.Set( GlmCast<RGemBoneHierarchy>( Attrs->AttrGetObject( Attr, 0 ) ) );
		if( RGemBonePointsData* Data = GlmCast<RGemBonePointsData>( GemObjGetData( true ) ) )
		{
			Data->BonePointsBindHierarchy();
			Data->BonePointsBuildRuntimeWeights();
		}
	}
	return true;
}
GLM_HOOK_SYM( 0x100d4040, "?GemObjAttributeSet@RGemBonePoints@GLM@@UAE_NK@Z" )

// IEntModelSkin. (Stock 0x100cd6f0.)
unsigned long RGemBonePoints::SkinGetPointCount()
{
	return GemModelAttrInt( mAttributes, "PointCount" );
}
GLM_HOOK_SYM( 0x100cd6f0, "?SkinGetPointCount@RGemBonePoints@GLM@@UAEKXZ" )

// (Stock 0x100cf6e0.)
SEntModelSkinPoint* RGemBonePoints::SkinGetPoints()
{
	RGemBonePointsData* Data = GlmCast<RGemBonePointsData>( GemObjGetData( false ) );
	return Data && Data->mPoints.mCount ? Data->mPoints.mData : 0;
}
GLM_HOOK_SYM( 0x100cf6e0, "?SkinGetPoints@RGemBonePoints@GLM@@UAEPAUSEntModelSkinPoint@2@XZ" )

// (Stock 0x100cd710.)
unsigned long RGemBonePoints::SkinGetNormalCount()
{
	return GemModelAttrInt( mAttributes, "NormalCount" );
}
GLM_HOOK_SYM( 0x100cd710, "?SkinGetNormalCount@RGemBonePoints@GLM@@UAEKXZ" )

// (Stock 0x100cf710.)
SEntModelSkinNormal* RGemBonePoints::SkinGetNormals()
{
	RGemBonePointsData* Data = GlmCast<RGemBonePointsData>( GemObjGetData( false ) );
	return Data && Data->mNormals.mCount ? Data->mNormals.mData : 0;
}
GLM_HOOK_SYM( 0x100cf710, "?SkinGetNormals@RGemBonePoints@GLM@@UAEPAUSEntModelSkinNormal@2@XZ" )

// (Stock 0x100cd730.)
unsigned long RGemBonePoints::SkinGetNodeCount()
{
	return GemModelAttrInt( mAttributes, "BoneCount" );
}
GLM_HOOK_SYM( 0x100cd730, "?SkinGetNodeCount@RGemBonePoints@GLM@@UAEKXZ" )

// (Stock 0x100cf740.)
const char* RGemBonePoints::SkinGetNodeName( unsigned long Index )
{
	RGemBonePointsData* Data = GlmCast<RGemBonePointsData>( GemObjGetData( false ) );
	if( Data && Index<Data->mBones.mCount )
		return *Data->mBones.mData[Index];
	return 0;
}
GLM_HOOK_SYM( 0x100cf740, "?SkinGetNodeName@RGemBonePoints@GLM@@UAEPBDK@Z" )

/*-----------------------------------------------------------------------------
	RGemBonePointsData.
-----------------------------------------------------------------------------*/

// (Stock 0x100a1870.)
RGemBonePointsData::RGemBonePointsData()
{
}
GLM_HOOK_SYM( 0x100a1870, "??0RGemBonePointsData@GLM@@QAE@XZ" )

// (Stock 0x100a1940.)
RGemBonePointsData::~RGemBonePointsData()
{
}
GLM_HOOK_SYM( 0x100a1940, "??1RGemBonePointsData@GLM@@UAE@XZ" )

// (Stock 0x100cd6e0.)
void RGemBonePointsData::StaticClassInit()
{
	StaticGetClass()->mVersion = 1;
}
GLM_HOOK( 0x100cd6e0, RGemBonePointsData::StaticClassInit )

// The skin as the file has it (see the top), then bound and turned into the programs. (Stock 0x100d3940.)
bool RGemBonePointsData::GemObjDataLoad( IFileRead* File, unsigned long Version )
{
	if( !File || Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	unsigned long BoneCount = GemModelAttrInt( Attrs, "BoneCount" );
	unsigned long PointCount = GemModelAttrInt( Attrs, "PointCount" );
	unsigned long WeightCount = GemModelAttrInt( Attrs, "WeightCount" );
	unsigned long NormalCount = GemModelAttrInt( Attrs, "NormalCount" );
	unsigned long TangentCount = GemModelAttrInt( Attrs, "TangentCount" );
	if( BoneCount )
	{
		unsigned long First = mBones.AddUninitialized( BoneCount );
		for( unsigned long i=First; i<First+BoneCount; i++ )
			::new( &mBones.mData[i], GlmPlacement ) CGemRefString;
		for( unsigned long i=0; i<BoneCount; i++ )
			mBones.mData[i] = GemModelReadDword( File );
	}
	struct SPointRecord { VVec3 mPoint; unsigned short mCount, mFirst; };
	struct SWeightRecord { unsigned char mBone; unsigned char mPad[3]; float mWeight; };
	struct SNormalRecord { VVec3 mNormal; unsigned short mPoint, mPad; };
	struct STangentRecord { VVec3 mVectors[2]; unsigned short mPoint, mPad; };
	TDatArray<SPointRecord> Points( PointCount );
	TDatArray<SWeightRecord> Weights( WeightCount );
	TDatArray<SNormalRecord> Normals( NormalCount );
	TDatArray<STangentRecord> Tangents( TangentCount );
	if( PointCount )
		File->FileRead( Points.mData, PointCount*sizeof(SPointRecord) );
	if( WeightCount )
		File->FileRead( Weights.mData, WeightCount*sizeof(SWeightRecord) );
	if( NormalCount )
		File->FileRead( Normals.mData, NormalCount*sizeof(SNormalRecord) );
	if( TangentCount )
		File->FileRead( Tangents.mData, TangentCount*sizeof(STangentRecord) );
	if( PointCount )
	{
		mPoints.Add( PointCount );
		for( unsigned long i=0; i<mPoints.mCount; i++ )
		{
			SEntModelSkinPoint& Point = mPoints.mData[i];
			SPointRecord& Record = Points.mData[i];
			Point.mPoint = Record.mPoint;
			if( Record.mCount )
			{
				Point.mWeights.AddUninitialized( Record.mCount );
				for( unsigned long j=0; j<Record.mCount; j++ )
				{
					Point.mWeights.mData[j].mBone = Weights.mData[Record.mFirst+j].mBone;
					Point.mWeights.mData[j].mWeight = Weights.mData[Record.mFirst+j].mWeight;
				}
			}
		}
	}
	if( NormalCount )
	{
		mNormals.Add( NormalCount );
		for( unsigned long i=0; i<mNormals.mCount; i++ )
		{
			mNormals.mData[i].mNormal = Normals.mData[i].mNormal;
			mNormals.mData[i].mPoint = Normals.mData[i].mPoint;
		}
	}
	if( TangentCount )
	{
		mTangents.Add( TangentCount );
		for( unsigned long i=0; i<mTangents.mCount; i++ )
		{
			mTangents.mData[i].mVectors[0] = Tangents.mData[i].mVectors[0];
			mTangents.mData[i].mVectors[1] = Tangents.mData[i].mVectors[1];
			mTangents.mData[i].mPoint = Tangents.mData[i].mPoint;
		}
	}
	BonePointsBindHierarchy();
	BonePointsBuildRuntimeWeights();
	return true;
}
GLM_HOOK_SYM( 0x100d3940, "?GemObjDataLoad@RGemBonePointsData@GLM@@UAE_NPAVIFileRead@2@K@Z" )

// As the file has it (see the top); the names are noted in the fixups. (Stock 0x100d0ca0.)
bool RGemBonePointsData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	if( !File )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	unsigned long BoneCount = GemModelAttrInt( Attrs, "BoneCount" );
	unsigned long PointCount = GemModelAttrInt( Attrs, "PointCount" );
	GemModelAttrInt( Attrs, "WeightCount" );
	unsigned long NormalCount = GemModelAttrInt( Attrs, "NormalCount" );
	unsigned long TangentCount = GemModelAttrInt( Attrs, "TangentCount" );
	if( !Fixups )
		return false;
	Fixups->FixupClear();
	if( BoneCount )
	{
		Fixups->FixupAddNames( File->FileTell(), BoneCount );
		for( unsigned long i=0; i<BoneCount; i++ )
		{
			unsigned long Name = mBones.mData[i].mIndex;
			File->FileWrite( &Name, 4 );
		}
	}
	if( PointCount )
	{
		unsigned long First = 0;
		for( unsigned long i=0; i<PointCount; i++ )
		{
			SEntModelSkinPoint& Point = mPoints.mData[i];
			File->FileWrite( &Point.mPoint, sizeof(VVec3) );
			unsigned long Word = (unsigned short)Point.mWeights.mCount;
			File->FileWrite( &Word, 2 );
			Word = First;
			File->FileWrite( &Word, 2 );
			First += Point.mWeights.mCount;
		}
		for( unsigned long i=0; i<PointCount; i++ )
		{
			SEntModelSkinPoint& Point = mPoints.mData[i];
			for( unsigned long j=0; j<Point.mWeights.mCount; j++ )
			{
				unsigned long Bone = Point.mWeights.mData[j].mBone & 0xff;
				File->FileWrite( &Bone, 4 );
				float Weight = Point.mWeights.mData[j].mWeight;
				File->FileWrite( &Weight, 4 );
			}
		}
	}
	for( unsigned long i=0; i<NormalCount; i++ )
	{
		File->FileWrite( &mNormals.mData[i].mNormal, sizeof(VVec3) );
		unsigned long Word = (unsigned short)mNormals.mData[i].mPoint;
		File->FileWrite( &Word, 2 );
		Word = 0;
		File->FileWrite( &Word, 2 );
	}
	for( unsigned long i=0; i<TangentCount; i++ )
	{
		File->FileWrite( &mTangents.mData[i].mVectors[0], sizeof(VVec3) );
		File->FileWrite( &mTangents.mData[i].mVectors[1], sizeof(VVec3) );
		unsigned long Word = (unsigned short)mTangents.mData[i].mPoint;
		File->FileWrite( &Word, 2 );
		Word = 0;
		File->FileWrite( &Word, 2 );
	}
	Fixups->FixupEnd();
	return true;
}
GLM_HOOK_SYM( 0x100d0ca0, "?GemObjDataSave@RGemBonePointsData@GLM@@UAE_NPAVIFileWrite@2@PAVIGemFixupTable@2@@Z" )

//
// Each bone to its node of the object's hierarchy (by name), and each point, normal and tangent into the frames of
// the nodes of its weights (the nodes' frames in the entity, as the hierarchy has them). (Stock 0x100d2c60.)
//
bool RGemBonePointsData::BonePointsBindHierarchy()
{
	mBoneNodes.Remove( 0, mBoneNodes.mCount );
	mBoneNodes.Shrink();
	RGemBonePoints* Points = GlmCast<RGemBonePoints>( GemModelDataObject( this ) );
	if( !Points || !GlmCast<RGemBoneHierarchy>( Points->mHierarchy.mLink->mObject ) )
		return false;
	mBoneNodes.AddUninitialized( mBones.mCount );
	TDatArray<VCoords3> Coords( mBones.mCount );
	for( unsigned long i=0; i<mBoneNodes.mCount; i++ )
	{
		REntNode* Node = GlmCast<RGemBoneHierarchy>( Points->mHierarchy.mLink->mObject )->HierGetNodeNamed( *mBones.mData[i] );
		mBoneNodes.mData[i] = Node ? Node->NodeGetIndex() : ~0ul;
		if( Node )
			Coords.mData[i] = Node->NodeGetCoords( true );
		else
			LOG_Logf( (char*)"DEBUG: BindHierarchy: Could not locate bone \"%s\"", *mBones.mData[i] );
	}
	for( unsigned long i=0; i<mPoints.mCount; i++ )
	{
		SEntModelSkinPoint& Point = mPoints.mData[i];
		unsigned long Count = Point.mWeights.mCount;
		if( !Count )
			continue;
		Point.mLocal.SetCountExact( Count );
		for( unsigned long j=0; j<Count; j++ )
		{
			VCoords3& C = Coords.mData[Point.mWeights.mData[j].mBone];
			VVec3 D;
			D.x = Point.mPoint.x - C.t.x;
			D.y = Point.mPoint.y - C.t.y;
			D.z = Point.mPoint.z - C.t.z;
			VVec3 R = GemModelRotate( D, C.r );
			Point.mLocal.mData[j].x = R.x / C.s.x;
			Point.mLocal.mData[j].y = R.y / C.s.y;
			Point.mLocal.mData[j].z = R.z / C.s.z;
		}
	}
	for( unsigned long i=0; i<mNormals.mCount; i++ )
	{
		SEntModelSkinNormal& Normal = mNormals.mData[i];
		SEntModelSkinPoint& Point = mPoints.mData[Normal.mPoint];
		unsigned long Count = Point.mWeights.mCount;
		if( !Count )
			continue;
		Normal.mLocal.SetCountExact( Count );
		for( unsigned long j=0; j<Count; j++ )
			Normal.mLocal.mData[j] = GemModelRotate( Normal.mNormal, Coords.mData[Point.mWeights.mData[j].mBone].r );
	}
	for( unsigned long i=0; i<mTangents.mCount; i++ )
	{
		STangent& Tangent = mTangents.mData[i];
		SEntModelSkinPoint& Point = mPoints.mData[Tangent.mPoint];
		unsigned long Count = Point.mWeights.mCount;
		if( !Count )
			continue;
		Tangent.mLocal.SetCountExact( Count );
		for( unsigned long j=0; j<Count; j++ )
		{
			VVec3* Out = (VVec3*)&Tangent.mLocal.mData[j];
			VAxes3& R = Coords.mData[Point.mWeights.mData[j].mBone].r;
			Out[0] = GemModelRotate( Tangent.mVectors[0], R );
			Out[1] = GemModelRotate( Tangent.mVectors[1], R );
		}
	}
	return true;
}
GLM_HOOK( 0x100d2c60, RGemBonePointsData::BonePointsBindHierarchy )

//
// The programs BonePointsEval runs: for each point (normal) its vector and its weights, the heaviest weight's bone
// noted in the point's operation; then the end. (Stock 0x100ce940.)
//
static void GemModelBuildProgram( TDatArray<unsigned long>& Program, const VVec3& Vector, const SEntModelSkinPoint& Point )
{
	unsigned long Count = Point.mWeights.mCount;
	unsigned long At = Program.AddUninitialized( 1 );
	((unsigned char*)&Program.mData[At])[0] = RGemBonePointsData::BONEOP_Point;
	At = Program.AddUninitialized( 3 );
	memcpy( &Program.mData[At], &Vector, sizeof(VVec3) );
	if( !Count )
		return;
	At = Program.AddUninitialized( Count );
	unsigned char* Ops = (unsigned char*)&Program.mData[At];
	float Best = -1.f;
	for( unsigned long j=0; j<Count; j++ )
	{
		unsigned char* Op = Ops + j*4;
		Op[0] = RGemBonePointsData::BONEOP_Weight;
		Op[1] = (unsigned char)Point.mWeights.mData[j].mBone;
		*(unsigned short*)( Op+2 ) = (unsigned short)(long)( Point.mWeights.mData[j].mWeight * 65535.f );
		if( Best<Point.mWeights.mData[j].mWeight )
		{
			Best = Point.mWeights.mData[j].mWeight;
			Ops[-16+1] = (unsigned char)Point.mWeights.mData[j].mBone;
			*(unsigned short*)( Ops-16+2 ) = 0xffff;
		}
	}
}

bool RGemBonePointsData::BonePointsBuildRuntimeWeights()
{
	mPointProgram.Remove( 0, mPointProgram.mCount );
	mPointProgram.Shrink();
	mNormalProgram.Remove( 0, mNormalProgram.mCount );
	mNormalProgram.Shrink();
	for( unsigned long i=0; i<mPoints.mCount; i++ )
		GemModelBuildProgram( mPointProgram, mPoints.mData[i].mPoint, mPoints.mData[i] );
	unsigned long PointEnd = mPointProgram.AddUninitialized( 1 );	// (first: the array may move)
	((unsigned char*)&mPointProgram.mData[PointEnd])[0] = BONEOP_End;
	for( unsigned long i=0; i<mNormals.mCount; i++ )
		GemModelBuildProgram( mNormalProgram, mNormals.mData[i].mNormal, mPoints.mData[mNormals.mData[i].mPoint] );
	unsigned long NormalEnd = mNormalProgram.AddUninitialized( 1 );	// (first: the array may move)
	((unsigned char*)&mNormalProgram.mData[NormalEnd])[0] = BONEOP_End;
	return true;
}
GLM_HOOK( 0x100ce940, RGemBonePointsData::BonePointsBuildRuntimeWeights )

/*-----------------------------------------------------------------------------
	Pieces of RGemBonePoints::BonePointsEval (stock 0x100cf7a0; the function
	itself is not written yet: see PART4-STATE.md).
-----------------------------------------------------------------------------*/

//
// The frame of a node in its entity: its own frame put into its parent's, which is worked out first; once per node
// (Done, by the node's index). The stock sums in this order. (Stock 0x100ce380, cdecl.)
//
static void GemModelNodeFrame( REntNode* Node, VCoords3* Frames, unsigned char* Done )
{
	unsigned long Index = Node->NodeGetIndex();
	if( Done[Index] )
		return;
	VCoords3& C = Frames[Index];
	C = Node->NodeGetCoords( false );
	if( REntNode* Parent = Node->mParent )
	{
		GemModelNodeFrame( Parent, Frames, Done );
		VCoords3& P = Frames[Parent->NodeGetIndex()];
		float SZ = C.s.z*P.s.z;
		float SY = C.s.y*P.s.y;
		float SX = C.s.x*P.s.x;
		float A = C.t.x*P.s.x, B = P.s.y*C.t.y, Cz = P.s.z*C.t.z;
		float X = A*P.r.vX.x + Cz*P.r.vZ.x + B*P.r.vY.x;
		float Y = A*P.r.vX.y + Cz*P.r.vZ.y + B*P.r.vY.y;
		float Z = A*P.r.vX.z + Cz*P.r.vZ.z + B*P.r.vY.z;
		float TX = X + P.t.x, TY = Y + P.t.y, TZ = Z + P.t.z;
		float R20 = P.r.vZ.x*C.r.vZ.z + P.r.vY.x*C.r.vZ.y + P.r.vX.x*C.r.vZ.x;
		float R21 = P.r.vZ.y*C.r.vZ.z + P.r.vY.y*C.r.vZ.y + P.r.vX.y*C.r.vZ.x;
		float R22 = P.r.vZ.z*C.r.vZ.z + P.r.vY.z*C.r.vZ.y + P.r.vX.z*C.r.vZ.x;
		float R10 = P.r.vX.x*C.r.vY.x + P.r.vZ.x*C.r.vY.z + P.r.vY.x*C.r.vY.y;
		float R11 = C.r.vY.z*P.r.vZ.y + C.r.vY.y*P.r.vY.y + P.r.vX.y*C.r.vY.x;
		float R12 = C.r.vY.z*P.r.vZ.z + C.r.vY.y*P.r.vY.z + P.r.vX.z*C.r.vY.x;
		float R00 = P.r.vX.x*C.r.vX.x + P.r.vZ.x*C.r.vX.z + P.r.vY.x*C.r.vX.y;
		float R01 = P.r.vZ.y*C.r.vX.z + P.r.vY.y*C.r.vX.y + P.r.vX.y*C.r.vX.x;
		float R02 = P.r.vZ.z*C.r.vX.z + P.r.vY.z*C.r.vX.y + P.r.vX.z*C.r.vX.x;
		C.r.vX.x = R00; C.r.vX.y = R01; C.r.vX.z = R02;
		C.r.vY.x = R10; C.r.vY.y = R11; C.r.vY.z = R12;
		C.r.vZ.x = R20; C.r.vZ.y = R21; C.r.vZ.z = R22;
		C.t.z = TZ; C.t.x = TX; C.t.y = TY;
		C.s.z = SZ; C.s.x = SX; C.s.y = SY;
	}
	Done[Index] = 1;
}
GLM_HOOK( 0x100ce380, GemModelNodeFrame )

// A point by a 4x4 matrix (rows; the translation in the last), summed in the stock's order. (Stock 0x100cd750, cdecl.)
static VVec3* GemModelTransformPoint( VVec3* Out, const VVec3* P, const float* M )
{
	float Z = M[10]*P->z + M[2]*P->x + M[6]*P->y + M[14];
	float Y = M[9]*P->z + M[1]*P->x + M[5]*P->y + M[13];
	float X = M[8]*P->z + M[4]*P->y + P->x*M[0] + M[12];
	Out->x = X;
	Out->y = Y;
	Out->z = Z;
	return Out;
}
GLM_HOOK( 0x100cd750, GemModelTransformPoint )

// A walk over a node's children, forward (mNext) or back (stock 0x100ce660: its constructor).
struct FModelNodeIterator
{
	TDatTreeItem<REntNode>*	mLink;		// 0x00
	TDatTreeItem<REntNode>*	mNext;		// 0x04
	bool					mForward;	// 0x08
	FModelNodeIterator* Init( REntNode* Node, bool Forward )
	{
		mNext = 0;
		mLink = 0;
		if( Node )
		{
			TDatTreeItem<REntNode>* Head = static_cast<TDatTreeItem<REntNode>*>( Node )->ChildHead();
			mForward = Forward;
			mLink = Forward ? Head->mNext : Head->mPrev;
			mNext = mLink;
			mNext = Forward ? mLink->mNext : mLink->mPrev;
		}
		return this;
	}
};
GLM_HOOK( 0x100ce660, FModelNodeIterator::Init )

/*-----------------------------------------------------------------------------
	RGemBoneFrames.
-----------------------------------------------------------------------------*/

// (Stock 0x1009a4d0.)
RGemBoneFrames::RGemBoneFrames()
:	mHierarchy( GEM_NULL_REFPTR )
{
}
GLM_HOOK_SYM( 0x1009a4d0, "??0RGemBoneFrames@GLM@@QAE@XZ" )

// (Stock 0x1009a570.)
RGemBoneFrames::~RGemBoneFrames()
{
	SetHierarchy( 0 );
}
GLM_HOOK_SYM( 0x1009a570, "??1RGemBoneFrames@GLM@@UAE@XZ" )

// (Stock 0x100cf4a0.)
void RGemBoneFrames::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemBoneFrames";
	StaticGetClass()->mDataClass = RGemBoneFramesData::StaticGetClass();
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x98;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Bone Frames";
	StaticGetClass()->mDescription = "These objects contain a set of frames with bone transform information\nbased on a particular bone hierarchy, used for skeletal animation.\n";
}
GLM_HOOK( 0x100cf4a0, RGemBoneFrames::StaticClassInit )

// (Stock 0x100d3da0.)
void RGemBoneFrames::SetHierarchy( RGemBoneHierarchy* Hierarchy )
{
	if( GlmCast<RGemBoneHierarchy>( mHierarchy.mLink->mObject )!=Hierarchy )
		mHierarchy.Set( Hierarchy );
}
GLM_HOOK_SYM( 0x100d3da0, "?SetHierarchy@RGemBoneFrames@GLM@@IAEXPAVRGemBoneHierarchy@2@@Z" )

// (Stock 0x100d3dd0.)
void RGemBoneFrames::GemObjInitAttributes()
{
	IGemAttrTable* Attrs = mAttributes;
	if( !Attrs->AttrFind( "PlayRate", 0 ) )
		Attrs->AttrSetFloat( Attrs->AttrAdd( "PlayRate", 0 ), 1.f );
	GemModelAttrInit( Attrs, "BoneHierarchy", IGemAttrTable::ATTR_Object, 2 );
	SetHierarchy( GlmCast<RGemBoneHierarchy>( Attrs->AttrGetObject( Attrs->AttrFind( "BoneHierarchy", 0 ), 0 ) ) );
	GemModelAttrInit( Attrs, "UsedBoneCount", IGemAttrTable::ATTR_Int, 0x14 );
	GemModelAttrInit( Attrs, "FrameCount", IGemAttrTable::ATTR_Int, 0x14 );
	GemModelAttrInit( Attrs, "TranslateCount", IGemAttrTable::ATTR_Int, 0x14 );
	GemModelAttrInit( Attrs, "RotateCount", IGemAttrTable::ATTR_Int, 0x14 );
	GemModelAttrInit( Attrs, "ScaleCount", IGemAttrTable::ATTR_Int, 0x14 );
}
GLM_HOOK_SYM( 0x100d3dd0, "?GemObjInitAttributes@RGemBoneFrames@GLM@@UAEXXZ" )

// The counts are the data's. (Stock 0x100d0f80.)
bool RGemBoneFrames::GemObjAttributeGet( unsigned long Attr )
{
	if( RGemBoneFramesData* Data = GlmCast<RGemBoneFramesData>( GemObjGetData( true ) ) )
	{
		IGemAttrTable* Attrs = mAttributes;
		if( Attr==Attrs->AttrFind( "UsedBoneCount", 0 ) )
			Attrs->AttrSetInt( Attr, Data->mBones.mCount );
		else if( Attr==Attrs->AttrFind( "FrameCount", 0 ) )
			Attrs->AttrSetInt( Attr, Data->mFrames.mCount );
		else if( Attr==Attrs->AttrFind( "TranslateCount", 0 ) )
			Attrs->AttrSetInt( Attr, Data->mTranslations.mCount );
		else if( Attr==Attrs->AttrFind( "RotateCount", 0 ) )
			Attrs->AttrSetInt( Attr, Data->mRotations.mCount/5 );
		else if( Attr==Attrs->AttrFind( "ScaleCount", 0 ) )
			Attrs->AttrSetInt( Attr, Data->mScales.mCount );
	}
	return true;
}
GLM_HOOK_SYM( 0x100d0f80, "?GemObjAttributeGet@RGemBoneFrames@GLM@@UAE_NK@Z" )

// (Stock 0x100d4000.)
bool RGemBoneFrames::GemObjAttributeSet( unsigned long Attr )
{
	IGemAttrTable* Attrs = mAttributes;
	if( Attr==Attrs->AttrFind( "BoneHierarchy", 0 ) )
		SetHierarchy( GlmCast<RGemBoneHierarchy>( Attrs->AttrGetObject( Attr, 0 ) ) );
	return true;
}
GLM_HOOK_SYM( 0x100d4000, "?GemObjAttributeSet@RGemBoneFrames@GLM@@UAE_NK@Z" )

/*-----------------------------------------------------------------------------
	RGemBoneFramesData.
-----------------------------------------------------------------------------*/

// (Stock 0x100a1b40.)
RGemBoneFramesData::RGemBoneFramesData()
{
}
GLM_HOOK_SYM( 0x100a1b40, "??0RGemBoneFramesData@GLM@@QAE@XZ" )

// (Stock 0x100a1c20.)
RGemBoneFramesData::~RGemBoneFramesData()
{
}
GLM_HOOK_SYM( 0x100a1c20, "??1RGemBoneFramesData@GLM@@UAE@XZ" )

// (Stock 0x100cd7b0.)
void RGemBoneFramesData::StaticClassInit()
{
	StaticGetClass()->mVersion = 1;
}
GLM_HOOK( 0x100cd7b0, RGemBoneFramesData::StaticClassInit )

// (Stock 0x100d1080; the format at the top.)
bool RGemBoneFramesData::GemObjDataLoad( IFileRead* File, unsigned long Version )
{
	if( !File || Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	unsigned long BoneCount = GemModelAttrInt( Attrs, "UsedBoneCount" );
	unsigned long FrameCount = GemModelAttrInt( Attrs, "FrameCount" );
	unsigned long TranslateCount = GemModelAttrInt( Attrs, "TranslateCount" );
	unsigned long RotateCount = GemModelAttrInt( Attrs, "RotateCount" );
	unsigned long ScaleCount = GemModelAttrInt( Attrs, "ScaleCount" );
	if( BoneCount )
	{
		unsigned long First = mBones.AddUninitialized( BoneCount );
		for( unsigned long i=First; i<First+BoneCount; i++ )
			::new( &mBones.mData[i], GlmPlacement ) CGemRefString;
		for( unsigned long i=0; i<BoneCount; i++ )
			mBones.mData[i] = GemModelReadDword( File );
	}
	if( FrameCount && BoneCount )
	{
		unsigned long Bytes = (((BoneCount-1) >> 3) + 1) * FrameCount;
		mTranslateBits.AddUninitialized( Bytes );
		File->FileRead( mTranslateBits.mData, Bytes );
		mRotateBits.AddUninitialized( Bytes );
		File->FileRead( mRotateBits.mData, Bytes );
		mScaleBits.AddUninitialized( Bytes );
		File->FileRead( mScaleBits.mData, Bytes );
		mFrames.AddUninitialized( FrameCount );
		File->FileRead( mFrames.mData, FrameCount*16 );
	}
	if( TranslateCount )
	{
		mTranslations.AddUninitialized( TranslateCount );
		File->FileRead( mTranslations.mData, TranslateCount*sizeof(VVec3) );
	}
	if( RotateCount )
	{
		mRotations.AddUninitialized( RotateCount*5 );
		File->FileRead( mRotations.mData, RotateCount*5 );
	}
	if( ScaleCount )
	{
		mScales.AddUninitialized( ScaleCount );
		File->FileRead( mScales.mData, ScaleCount*sizeof(VVec3) );
	}
	return true;
}
GLM_HOOK_SYM( 0x100d1080, "?GemObjDataLoad@RGemBoneFramesData@GLM@@UAE_NPAVIFileRead@2@K@Z" )

// As the file has it (see the top); the names are noted in the fixups. (Stock 0x100d12a0.)
bool RGemBoneFramesData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	if( !File )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	unsigned long BoneCount = GemModelAttrInt( Attrs, "UsedBoneCount" );
	unsigned long FrameCount = GemModelAttrInt( Attrs, "FrameCount" );
	unsigned long TranslateCount = GemModelAttrInt( Attrs, "TranslateCount" );
	unsigned long RotateCount = GemModelAttrInt( Attrs, "RotateCount" );
	unsigned long ScaleCount = GemModelAttrInt( Attrs, "ScaleCount" );
	if( !Fixups )
		return false;
	Fixups->FixupClear();
	if( BoneCount )
	{
		Fixups->FixupAddNames( File->FileTell(), BoneCount );
		for( unsigned long i=0; i<BoneCount; i++ )
		{
			unsigned long Name = mBones.mData[i].mIndex;
			File->FileWrite( &Name, 4 );
		}
	}
	if( FrameCount && BoneCount )
	{
		unsigned long Bytes = (((BoneCount-1) >> 3) + 1) * FrameCount;
		File->FileWrite( mTranslateBits.mData, Bytes );
		File->FileWrite( mRotateBits.mData, Bytes );
		File->FileWrite( mScaleBits.mData, Bytes );
		File->FileWrite( mFrames.mData, FrameCount*16 );
	}
	if( TranslateCount )
		File->FileWrite( mTranslations.mData, TranslateCount*sizeof(VVec3) );
	if( RotateCount )
		File->FileWrite( mRotations.mData, RotateCount*5 );
	if( ScaleCount )
		File->FileWrite( mScales.mData, ScaleCount*sizeof(VVec3) );
	Fixups->FixupEnd();
	return true;
}
GLM_HOOK_SYM( 0x100d12a0, "?GemObjDataSave@RGemBoneFramesData@GLM@@UAE_NPAVIFileWrite@2@PAVIGemFixupTable@2@@Z" )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
