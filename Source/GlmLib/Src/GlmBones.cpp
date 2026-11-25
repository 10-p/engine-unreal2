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
bool RGemBoneHierarchy::GemObjAttributeGet( GlmUnsignedLong Attr )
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
			GlmUnsignedLong Count = 0;
			for( GlmUnsignedLong i=0; i<Data->mRelays.mCount; i++ )
				Count += Data->mRelays.mData[i].mAdjusts.mCount;
			Attrs->AttrSetInt( Attr, Count );
		}
	}
	return true;
}
GLM_HOOK_SYM( 0x100d1d20, "?GemObjAttributeGet@RGemBoneHierarchy@GLM@@UAE_NK@Z" )

// (Stock 0x100ccb60; the editor's, not reached.)
GlmUnsignedLong RGemBoneHierarchy::GemObjGetEditDialogClassCount()
{
	return 1;
}

// (Stock 0x100ccb70.)
const char* RGemBoneHierarchy::GemObjGetEditDialogName( GlmUnsignedLong Index )
{
	return Index ? 0 : "Hierarchy";
}
GLM_HOOK_SYM( 0x100ccb70, "?GemObjGetEditDialogName@RGemBoneHierarchy@GLM@@UAEPBDK@Z" )

// (Stock 0x100cd6b0.)
GlmUnsignedLong RGemBoneHierarchy::HierGetNodeCount()
{
	return GemModelAttrInt( mAttributes, "BoneCount" );
}
GLM_HOOK( 0x100cd6b0, RGemBoneHierarchy::HierGetNodeCount )

// (Stock 0x100d1dd0.)
REntNode* RGemBoneHierarchy::HierGetNode( GlmUnsignedLong Index )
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
	for( GlmUnsignedLong i=0; i<Data->mNodes.mCount; i++ )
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

// The tree item, then the two arrays empty (count constructors with 0: 0x100990b0, 0x100a38e0). (Stock 0x100a4060.)
RGemBoneHierarchyData::RGemBoneHierarchyData()
{
}
GLM_HOOK_SYM( 0x100a4060, "??0RGemBoneHierarchyData@GLM@@QAE@XZ" )

// The nodes are taken out of their tree, then deleted. (Stock 0x100a40c0.)
RGemBoneHierarchyData::~RGemBoneHierarchyData()
{
	for( GlmUnsignedLong i=0; i<mNodes.mCount; i++ )
		if( RGemBoneHierarchyNode* Node = GlmCast<RGemBoneHierarchyNode>( mNodes.mData[i].mLink->mObject ) )
			Node->TreeSetParent( 0, false );
	for( GlmUnsignedLong i=0; i<mNodes.mCount; i++ )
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
bool RGemBoneHierarchyData::GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version )
{
	if( !File || Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	GlmUnsignedLong BoneCount = GemModelAttrInt( Attrs, "BoneCount" );
	GlmUnsignedLong RelayCount = GemModelAttrInt( Attrs, "RelayCount" );
	GlmUnsignedLong AdjustCount = GemModelAttrInt( Attrs, "RelayAdjustCount" );
	if( !BoneCount )
		return true;
	((FModelRefPtrArray&)mNodes).AddNull( BoneCount );
	for( GlmUnsignedLong i=0; i<BoneCount; i++ )
	{
		void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemBoneHierarchyNode) );
		memset( Memory, 0, sizeof(RGemBoneHierarchyNode) );
		RGemBoneHierarchyNode* Node = Memory ? GlmConstruct<RGemBoneHierarchyNode>( Memory ) : 0;
		mNodes.mData[i].Set( Node );
	}
	for( GlmUnsignedLong i=0; i<BoneCount; i++ )
	{
		RGemBoneHierarchyNode* Node = GlmCast<RGemBoneHierarchyNode>( mNodes.mData[i].mLink->mObject );
		Node->mEntity.Set( (RObject*)0 );
		Node->mIndex = i;
		Node->mName = GemModelReadDword( File );
		RGemBoneHierarchyNode* Parent;
		if( !File->FileRead( &GGemModelReadDword(), 4 ) )
			Parent = GlmCast<RGemBoneHierarchyNode>( mNodes.mData[0].mLink->mObject );
		else if( GGemModelReadDword()==~0u )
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
		struct SRecord { GlmUnsignedLong mObject; unsigned short mCount, mFirst; };	// (mObject: GemFixupValue)
		struct SAdjustRecord { GlmUnsignedLong mName; GlmUnsignedLong mValue; };
		TDatArray<SRecord> Records( RelayCount );
		File->FileRead( Records.mData, RelayCount*sizeof(SRecord) );
		TDatArray<SAdjustRecord> Adjusts( AdjustCount );
		if( AdjustCount )
			File->FileRead( Adjusts.mData, AdjustCount*sizeof(SAdjustRecord) );
		mRelays.Add( RelayCount );
		for( GlmUnsignedLong i=0; i<RelayCount; i++ )
		{
			SRelay& Relay = mRelays.mData[i];
			SRecord& Record = Records.mData[i];
			Relay.mObject.Set( GemFixupObject( Record.mObject ) );
			if( Record.mCount )
			{
				GlmUnsignedLong First = Relay.mAdjusts.AddUninitialized( Record.mCount );
				for( GlmUnsignedLong k=First; k<First+Record.mCount; k++ )
					::new( &Relay.mAdjusts.mData[k].mName, GlmPlacement ) CGemRefString;
				for( GlmUnsignedLong j=0; j<Record.mCount; j++ )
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

// A value written from a temporary, as the stock code writes them (Size bytes of it: a word is the low half).
template<class T> static inline void BonesWrite( IFileWrite* File, T Value, GlmUnsignedLong Size )
{
	File->FileWrite( &Value, Size );
}

//
// As GemObjDataLoad reads it (see the top): the nodes (a missing one is made first), each frame's rotation made a
// quaternion again (rows made unit; the node's frame with every row's squares summed (x x + z z) + y y, the box's
// (z z + y y) + x x); then the relays (their objects as the hierarchy objects they are, the values' count and
// first), then every relay's values. Names and objects noted in the fixups. Nothing at all (not even the fixups'
// end) when there are no bones; RelayAdjustCount is read and not used. (Stock 0x100d23a0, the editor's.)
//
bool RGemBoneHierarchyData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	if( !File )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	GlmUnsignedLong BoneCount = GemModelAttrInt( Attrs, "BoneCount" );
	GlmUnsignedLong RelayCount = GemModelAttrInt( Attrs, "RelayCount" );
	GemModelAttrInt( Attrs, "RelayAdjustCount" );
	if( !BoneCount )
		return true;
	if( !Fixups )
		return false;
	Fixups->FixupClear();
	for( GlmUnsignedLong i=0; i<BoneCount; i++ )
	{
		if( !GlmCast<RGemBoneHierarchyNode>( mNodes.mData[i].mLink->mObject ) )
		{
			void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemBoneHierarchyNode) );
			memset( Memory, 0, sizeof(RGemBoneHierarchyNode) );
			RGemBoneHierarchyNode* Made = Memory ? GlmConstruct<RGemBoneHierarchyNode>( Memory ) : 0;
			mNodes.mData[i].Set( Made );
		}
		RGemBoneHierarchyNode* Node = GlmCast<RGemBoneHierarchyNode>( mNodes.mData[i].mLink->mObject );
		Fixups->FixupAddNames( File->FileTell(), 1 );
		BonesWrite<GlmUnsignedLong>( File, Node->mName.mIndex, 4 );
		BonesWrite<GlmUnsignedLong>( File, Node->mParent ? Node->mParent->NodeGetIndex() : ~0u, 4 );
		float Q[4];
		File->FileWrite( &Node->mCoords.t, 12 );
		GemModelAxesQuat( Node->mCoords.r, Q, 0 );
		File->FileWrite( Q, 16 );
		File->FileWrite( &Node->mCoords.s, 12 );
		File->FileWrite( &Node->mBox.t, 12 );
		GemModelAxesQuat( Node->mBox.r, Q, 7 );
		File->FileWrite( Q, 16 );
		File->FileWrite( &Node->mBox.s, 12 );
	}
	if( RelayCount )
	{
		GlmUnsignedLong First = 0;
		for( GlmUnsignedLong i=0; i<RelayCount; i++ )
		{
			SRelay& Relay = mRelays.mData[i];
			Fixups->FixupAddObjects( File->FileTell(), 1 );
			BonesWrite<GlmUnsignedLong>( File, GemFixupValue( GlmCast<RGemBoneHierarchy>( Relay.mObject.mLink->mObject ) ), 4 );
			BonesWrite<GlmUnsignedLong>( File, (unsigned short)Relay.mAdjusts.mCount, 2 );
			BonesWrite<GlmUnsignedLong>( File, First, 2 );
			First += Relay.mAdjusts.mCount;
		}
		for( GlmUnsignedLong i=0; i<RelayCount; i++ )
		{
			SRelay& Relay = mRelays.mData[i];
			for( GlmUnsignedLong j=0; j<Relay.mAdjusts.mCount; j++ )
			{
				SRelayAdjust& Adjust = Relay.mAdjusts.mData[j];
				Fixups->FixupAddNames( File->FileTell(), 1 );
				BonesWrite<GlmUnsignedLong>( File, Adjust.mName.mIndex, 4 );
				BonesWrite<GlmUnsignedLong>( File, Adjust.mValue, 4 );
			}
		}
	}
	Fixups->FixupEnd();
	return true;
}
GLM_HOOK_SYM( 0x100d23a0, "?GemObjDataSave@RGemBoneHierarchyData@GLM@@UAE_NPAVIFileWrite@2@PAVIGemFixupTable@2@@Z" )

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
bool RGemBonePoints::GemObjAttributeGet( GlmUnsignedLong Attr )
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
			GlmUnsignedLong Count = 0;
			for( GlmUnsignedLong i=0; i<Data->mPoints.mCount; i++ )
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
bool RGemBonePoints::GemObjAttributeSet( GlmUnsignedLong Attr )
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
GlmUnsignedLong RGemBonePoints::SkinGetPointCount()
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
GlmUnsignedLong RGemBonePoints::SkinGetNormalCount()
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
GlmUnsignedLong RGemBonePoints::SkinGetNodeCount()
{
	return GemModelAttrInt( mAttributes, "BoneCount" );
}
GLM_HOOK_SYM( 0x100cd730, "?SkinGetNodeCount@RGemBonePoints@GLM@@UAEKXZ" )

// (Stock 0x100cf740.)
const char* RGemBonePoints::SkinGetNodeName( GlmUnsignedLong Index )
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
bool RGemBonePointsData::GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version )
{
	if( !File || Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	GlmUnsignedLong BoneCount = GemModelAttrInt( Attrs, "BoneCount" );
	GlmUnsignedLong PointCount = GemModelAttrInt( Attrs, "PointCount" );
	GlmUnsignedLong WeightCount = GemModelAttrInt( Attrs, "WeightCount" );
	GlmUnsignedLong NormalCount = GemModelAttrInt( Attrs, "NormalCount" );
	GlmUnsignedLong TangentCount = GemModelAttrInt( Attrs, "TangentCount" );
	if( BoneCount )
	{
		GlmUnsignedLong First = mBones.AddUninitialized( BoneCount );
		for( GlmUnsignedLong i=First; i<First+BoneCount; i++ )
			::new( &mBones.mData[i], GlmPlacement ) CGemRefString;
		for( GlmUnsignedLong i=0; i<BoneCount; i++ )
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
		for( GlmUnsignedLong i=0; i<mPoints.mCount; i++ )
		{
			SEntModelSkinPoint& Point = mPoints.mData[i];
			SPointRecord& Record = Points.mData[i];
			Point.mPoint = Record.mPoint;
			if( Record.mCount )
			{
				Point.mWeights.AddUninitialized( Record.mCount );
				for( GlmUnsignedLong j=0; j<Record.mCount; j++ )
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
		for( GlmUnsignedLong i=0; i<mNormals.mCount; i++ )
		{
			mNormals.mData[i].mNormal = Normals.mData[i].mNormal;
			mNormals.mData[i].mPoint = Normals.mData[i].mPoint;
		}
	}
	if( TangentCount )
	{
		mTangents.Add( TangentCount );
		for( GlmUnsignedLong i=0; i<mTangents.mCount; i++ )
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
	GlmUnsignedLong BoneCount = GemModelAttrInt( Attrs, "BoneCount" );
	GlmUnsignedLong PointCount = GemModelAttrInt( Attrs, "PointCount" );
	GemModelAttrInt( Attrs, "WeightCount" );
	GlmUnsignedLong NormalCount = GemModelAttrInt( Attrs, "NormalCount" );
	GlmUnsignedLong TangentCount = GemModelAttrInt( Attrs, "TangentCount" );
	if( !Fixups )
		return false;
	Fixups->FixupClear();
	if( BoneCount )
	{
		Fixups->FixupAddNames( File->FileTell(), BoneCount );
		for( GlmUnsignedLong i=0; i<BoneCount; i++ )
		{
			GlmUnsignedLong Name = mBones.mData[i].mIndex;
			File->FileWrite( &Name, 4 );
		}
	}
	if( PointCount )
	{
		GlmUnsignedLong First = 0;
		for( GlmUnsignedLong i=0; i<PointCount; i++ )
		{
			SEntModelSkinPoint& Point = mPoints.mData[i];
			File->FileWrite( &Point.mPoint, sizeof(VVec3) );
			GlmUnsignedLong Word = (unsigned short)Point.mWeights.mCount;
			File->FileWrite( &Word, 2 );
			Word = First;
			File->FileWrite( &Word, 2 );
			First += Point.mWeights.mCount;
		}
		for( GlmUnsignedLong i=0; i<PointCount; i++ )
		{
			SEntModelSkinPoint& Point = mPoints.mData[i];
			for( GlmUnsignedLong j=0; j<Point.mWeights.mCount; j++ )
			{
				GlmUnsignedLong Bone = Point.mWeights.mData[j].mBone & 0xff;
				File->FileWrite( &Bone, 4 );
				float Weight = Point.mWeights.mData[j].mWeight;
				File->FileWrite( &Weight, 4 );
			}
		}
	}
	for( GlmUnsignedLong i=0; i<NormalCount; i++ )
	{
		File->FileWrite( &mNormals.mData[i].mNormal, sizeof(VVec3) );
		GlmUnsignedLong Word = (unsigned short)mNormals.mData[i].mPoint;
		File->FileWrite( &Word, 2 );
		Word = 0;
		File->FileWrite( &Word, 2 );
	}
	for( GlmUnsignedLong i=0; i<TangentCount; i++ )
	{
		File->FileWrite( &mTangents.mData[i].mVectors[0], sizeof(VVec3) );
		File->FileWrite( &mTangents.mData[i].mVectors[1], sizeof(VVec3) );
		GlmUnsignedLong Word = (unsigned short)mTangents.mData[i].mPoint;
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
	for( GlmUnsignedLong i=0; i<mBoneNodes.mCount; i++ )
	{
		REntNode* Node = GlmCast<RGemBoneHierarchy>( Points->mHierarchy.mLink->mObject )->HierGetNodeNamed( *mBones.mData[i] );
		mBoneNodes.mData[i] = Node ? Node->NodeGetIndex() : ~0u;
		if( Node )
			Coords.mData[i] = Node->NodeGetCoords( true );
		else
			LOG_Logf( (char*)"DEBUG: BindHierarchy: Could not locate bone \"%s\"", *mBones.mData[i] );
	}
	for( GlmUnsignedLong i=0; i<mPoints.mCount; i++ )
	{
		SEntModelSkinPoint& Point = mPoints.mData[i];
		GlmUnsignedLong Count = Point.mWeights.mCount;
		if( !Count )
			continue;
		Point.mLocal.SetCountExact( Count );
		for( GlmUnsignedLong j=0; j<Count; j++ )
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
	for( GlmUnsignedLong i=0; i<mNormals.mCount; i++ )
	{
		SEntModelSkinNormal& Normal = mNormals.mData[i];
		SEntModelSkinPoint& Point = mPoints.mData[Normal.mPoint];
		GlmUnsignedLong Count = Point.mWeights.mCount;
		if( !Count )
			continue;
		Normal.mLocal.SetCountExact( Count );
		for( GlmUnsignedLong j=0; j<Count; j++ )
			Normal.mLocal.mData[j] = GemModelRotate( Normal.mNormal, Coords.mData[Point.mWeights.mData[j].mBone].r );
	}
	for( GlmUnsignedLong i=0; i<mTangents.mCount; i++ )
	{
		STangent& Tangent = mTangents.mData[i];
		SEntModelSkinPoint& Point = mPoints.mData[Tangent.mPoint];
		GlmUnsignedLong Count = Point.mWeights.mCount;
		if( !Count )
			continue;
		Tangent.mLocal.SetCountExact( Count );
		for( GlmUnsignedLong j=0; j<Count; j++ )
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
static void GemModelBuildProgram( TDatArray<GlmUnsignedLong>& Program, const VVec3& Vector, const SEntModelSkinPoint& Point )
{
	GlmUnsignedLong Count = Point.mWeights.mCount;
	GlmUnsignedLong At = Program.AddUninitialized( 1 );
	((unsigned char*)&Program.mData[At])[0] = RGemBonePointsData::BONEOP_Point;
	At = Program.AddUninitialized( 3 );
	memcpy( &Program.mData[At], &Vector, sizeof(VVec3) );
	if( !Count )
		return;
	At = Program.AddUninitialized( Count );
	unsigned char* Ops = (unsigned char*)&Program.mData[At];
	float Best = -1.f;
	for( GlmUnsignedLong j=0; j<Count; j++ )
	{
		unsigned char* Op = Ops + j*4;
		Op[0] = RGemBonePointsData::BONEOP_Weight;
		Op[1] = (unsigned char)Point.mWeights.mData[j].mBone;
		*(unsigned short*)( Op+2 ) = (unsigned short)(GlmLong)( Point.mWeights.mData[j].mWeight * 65535.f );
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
	for( GlmUnsignedLong i=0; i<mPoints.mCount; i++ )
		GemModelBuildProgram( mPointProgram, mPoints.mData[i].mPoint, mPoints.mData[i] );
	GlmUnsignedLong PointEnd = mPointProgram.AddUninitialized( 1 );	// (first: the array may move)
	((unsigned char*)&mPointProgram.mData[PointEnd])[0] = BONEOP_End;
	for( GlmUnsignedLong i=0; i<mNormals.mCount; i++ )
		GemModelBuildProgram( mNormalProgram, mNormals.mData[i].mNormal, mPoints.mData[mNormals.mData[i].mPoint] );
	GlmUnsignedLong NormalEnd = mNormalProgram.AddUninitialized( 1 );	// (first: the array may move)
	((unsigned char*)&mNormalProgram.mData[NormalEnd])[0] = BONEOP_End;
	return true;
}
GLM_HOOK( 0x100ce940, RGemBonePointsData::BonePointsBuildRuntimeWeights )

/*-----------------------------------------------------------------------------
	RGemBonePoints::BonePointsEval (the skinning of an entity's vertices, every
	frame) and its pieces. The sums and products are grouped as the stock's
	x87 code groups them (read from its disassembly): ((a + b) + c).
-----------------------------------------------------------------------------*/

//
// The frame of a node in its entity: its own frame put into its parent's, which is worked out first; once per node
// (Done, by the node's index). The stock sums in this order. (Stock 0x100ce380, cdecl.)
//
static void GemModelNodeFrame( REntNode* Node, VCoords3* Frames, unsigned char* Done )
{
	GlmUnsignedLong Index = Node->NodeGetIndex();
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

// The stock's working memory of BonePointsEval: per node of the entity its frame (constructed once, at the first
// call), whether the frame is worked out yet, and the 4x4 matrix the points are moved by.
#if GLM_HYBRID
GLM_VAR( GlmUnsignedLong,		GSkinFramesGuard,	0x102b65b8 )
GLM_VAR( VCoords3[256],		GSkinFrames,		0x102b29b8 )
#endif
#if GLM_HYBRID || U2_STOCK_ABI
GLM_VAR( unsigned char[256],	GSkinFrameDone,		0x102b28b8 )
#else
// (Natively the frames follow the done-bytes in one block, as in the stock DLL's data, 0x102b28b8 and 0x102b29b8:
// the frame of a bone without a node, -1, then lies over the last 60 done-bytes as there, not outside any variable.)
struct FSkinFrameBlock
{
	unsigned char	mDone[256];
	VCoords3		mFrames[256];
};
static FSkinFrameBlock GSkinFrameBlock;
static inline unsigned char* GSkinFrameDone() { return GSkinFrameBlock.mDone; }
#endif
GLM_VAR( float[256][16],		GSkinMatrices,		0x102ae8b8 )

static VCoords3* GemSkinFrames()
{
#if GLM_HYBRID
	if( !(GSkinFramesGuard() & 1) )
	{
		GSkinFramesGuard() |= 1;
		for( GlmUnsignedLong i=0; i<256; i++ )
			GlmConstruct<VCoords3>( &GSkinFrames()[i] );
	}
	return GSkinFrames();
#elif U2_STOCK_ABI
	static VCoords3 Frames[256];
	return Frames;
#else
	return GSkinFrameBlock.mFrames;
#endif
}

// The x87's square root (clang calls the C runtime's sqrtf otherwise; natively the C library's).
#if U2_STOCK_ABI
static inline float GemSkinSqrt( float X ) { float R; __asm__( "fsqrt" : "=t" (R) : "0" (X) ); return R; }
#else
static inline float GemSkinSqrt( float X ) { return (float)__builtin_sqrt( (double)X ); }
#endif

// A vector of a program (BONEOP_Point's three dwords).
static inline VVec3 GemSkinOpVector( const GlmUnsignedLong* Op )
{
	VVec3 V;
	V.x = *(const float*)&Op[1];
	V.y = *(const float*)&Op[2];
	V.z = *(const float*)&Op[3];
	return V;
}

// A program's first operation for the evaluation's first point (normal): the stock walks the program from the start,
// counting points; Index ends one before First. (Stock 0x100d0168-0x100d018d, 0x100d037e-0x100d03a0.)
static GlmUnsignedLong* GemSkinProgramStart( GlmUnsignedLong* Op, GlmUnsignedLong First, GlmLong& Index )
{
	Index = -1;
	if( (GlmLong)First>-1 )
	{
		do
		{
			if( *(unsigned char*)Op==RGemBonePointsData::BONEOP_Point )
			{
				Op += 3;
				Index++;
			}
			Op++;
		}
		while( Index<(GlmLong)First );
	}
	Index--;
	return Op-4;
}

//
// An entity's points, normals and tangents (those the evaluation asks for, Eval's buffers from mFirst, mCount of
// them) from the skin: each bone's node frame in the entity (GemModelNodeFrame) put into the entity's origin, then
// made relative to the node's frame in the model (the inverse of the model's frame and the result inverted again),
// as a 4x4 matrix for the points. Points and normals run the programs (BonePointsBuildRuntimeWeights): eval style
// (mEvalStyle) 1 moves each by its heaviest bone alone, otherwise by the sum of its weighted bones; normals of
// style 2 are the skin's as they are. Tangents are weighted, then made unit length. The stock indexes frames and
// matrices by node index with the skin's bone numbers and works on a bone without a node (index ~0) at frame -1,
// which lies over the done-bytes before the frames; kept. (Stock 0x100cf7a0.)
//
bool RGemBonePoints::BonePointsEval( REntEntity* Entity, CEntVertexEval& Eval )
{
	if( !Entity || ( !(Eval.mPoints.mFlags & 1) && !(Eval.mNormals.mFlags & 1) && !(Eval.mTangents.mFlags & 1) ) )
		return false;
	RGemBonePointsData* Data = GlmCast<RGemBonePointsData>( GemObjGetData( false ) );
	if( !Data || !Data->mBoneNodes.mCount )
		return false;
	VCoords3* Frames = GemSkinFrames();
	unsigned char* Done = GSkinFrameDone();
	float (*Matrices)[16] = GSkinMatrices();
	memset( Done, 0, 256 );

	// The nodes' frames in the entity. (Stock 0x100cf85b.)
	for( GlmUnsignedLong b=0; b<Data->mBoneNodes.mCount; b++ )
	{
		GlmUnsignedLong Index = Data->mBoneNodes.mData[b];
		REntNode* Node;
		if( Index!=~0u && (Node = Entity->EntityGetNode( Index, false ))!=0 )
			GemModelNodeFrame( Node, Frames, Done );
		else
		{
			VCoords3& C = Frames[(GlmLong)Index];		// (~0: frame -1)
			C.r.vX.x = 1.f; C.r.vX.y = 0.f; C.r.vX.z = 0.f;
			C.r.vY.x = 0.f; C.r.vY.y = 1.f; C.r.vY.z = 0.f;
			C.r.vZ.x = 0.f; C.r.vZ.y = 0.f; C.r.vZ.z = 1.f;
			C.t.x = 0.f; C.t.y = 0.f; C.t.z = 0.f;
			C.s.x = 1.f; C.s.y = 1.f; C.s.z = 1.f;
		}
	}

	// Into the entity's origin (asked again for each bone; a bone without a node too). (Stock 0x100cf8d8.)
	for( GlmUnsignedLong b=0; b<Data->mBoneNodes.mCount; b++ )
	{
		GlmUnsignedLong Index = Data->mBoneNodes.mData[b];
		VCoords3 E = Entity->EntityGetOriginCoords();
		VCoords3& C = Frames[(GlmLong)Index];		// (~0: frame -1)
		float SX = E.s.x*C.s.x;
		float SY = C.s.y*E.s.y;
		float SZ = C.s.z*E.s.z;
		float A = C.t.x*E.s.x;
		float B = E.s.y*C.t.y;
		float Cz = E.s.z*C.t.z;
		float X = Cz*E.r.vZ.x + B*E.r.vY.x + A*E.r.vX.x;
		float Y = B*E.r.vY.y + A*E.r.vX.y + Cz*E.r.vZ.y;
		float Z = B*E.r.vY.z + A*E.r.vX.z + Cz*E.r.vZ.z;
		float TX = X + E.t.x;
		float TY = Y + E.t.y;
		float TZ = Z + E.t.z;
		float R20 = C.r.vZ.z*E.r.vZ.x + C.r.vZ.y*E.r.vY.x + E.r.vX.x*C.r.vZ.x;
		float R21 = C.r.vZ.z*E.r.vZ.y + C.r.vZ.x*E.r.vX.y + C.r.vZ.y*E.r.vY.y;
		float R22 = C.r.vZ.z*E.r.vZ.z + C.r.vZ.x*E.r.vX.z + C.r.vZ.y*E.r.vY.z;
		float R10 = E.r.vX.x*C.r.vY.x + E.r.vZ.x*C.r.vY.z + E.r.vY.x*C.r.vY.y;
		float R11 = C.r.vY.x*E.r.vX.y + E.r.vY.y*C.r.vY.y + C.r.vY.z*E.r.vZ.y;
		float R12 = C.r.vY.x*E.r.vX.z + E.r.vY.z*C.r.vY.y + C.r.vY.z*E.r.vZ.z;
		float R00 = E.r.vZ.x*C.r.vX.z + E.r.vY.x*C.r.vX.y + E.r.vX.x*C.r.vX.x;
		float R01 = C.r.vX.x*E.r.vX.y + E.r.vY.y*C.r.vX.y + E.r.vZ.y*C.r.vX.z;
		float R02 = C.r.vX.x*E.r.vX.z + E.r.vY.z*C.r.vX.y + E.r.vZ.z*C.r.vX.z;
		C.r.vX.x = R00; C.r.vX.y = R01; C.r.vX.z = R02;
		C.r.vY.x = R10; C.r.vY.y = R11; C.r.vY.z = R12;
		C.r.vZ.x = R20; C.r.vZ.y = R21; C.r.vZ.z = R22;
		C.t.x = TX; C.t.z = TZ; C.t.y = TY;
		C.s.z = SZ; C.s.x = SX; C.s.y = SY;
	}

	// Relative to the node's frame in the model: F = inverse( M * inverse( F ) ), and F as a matrix. (Stock
	// 0x100cfad8.)
	for( GlmUnsignedLong b=0; b<Data->mBoneNodes.mCount; b++ )
	{
		GlmUnsignedLong Index = Data->mBoneNodes.mData[b];
		REntNode* ModelNode;
		if( Index==~0u || !Entity->EntityGetNode( Index, false ) || (ModelNode = Entity->EntityGetNode( Index, true ))==0 )
			continue;
		VCoords3& F = Frames[Index];
		VCoords3 M = ModelNode->NodeGetCoords( true );
		// The inverse of F: scale, translation, axes (the stock transposes by a product with zeros).
		float ISX = 1.f/F.s.x;
		float ISY = 1.f/F.s.y;
		float ISZ = 1.f/F.s.z;
		float NX = -F.t.x, NY = -F.t.y, NZ = -F.t.z;
		float IT0 = (NX*F.r.vX.x + NZ*F.r.vX.z + NY*F.r.vX.y)/F.s.x;
		float IT1 = (NZ*F.r.vY.z + NY*F.r.vY.y + NX*F.r.vY.x)/F.s.y;
		float IT2 = (NZ*F.r.vZ.z + NY*F.r.vZ.y + NX*F.r.vZ.x)/F.s.z;
		float Z0 = F.r.vX.x*0.f;
		float Z1 = F.r.vX.y*0.f;
		float IR2x = Z0 + Z1 + F.r.vX.z;
		float IR2y = (F.r.vY.y + F.r.vY.x)*0.f + F.r.vY.z;
		float IR2z = (F.r.vZ.y + F.r.vZ.x)*0.f + F.r.vZ.z;
		float Z2 = F.r.vX.z*0.f;
		float IR1x = Z2 + Z0 + F.r.vX.y;
		float IR1y = (F.r.vY.z + F.r.vY.x)*0.f + F.r.vY.y;
		float IR1z = (F.r.vZ.z + F.r.vZ.x)*0.f + F.r.vZ.y;
		float IR0x = Z2 + Z1 + F.r.vX.x;
		float IR0y = (F.r.vY.z + F.r.vY.y)*0.f + F.r.vY.x;
		float IR0z = (F.r.vZ.z + F.r.vZ.y)*0.f + F.r.vZ.x;
		// G = M * inverse( F ).
		float GSX = ISX*M.s.x;
		float GSY = ISY*M.s.y;
		float GSZ = ISZ*M.s.z;
		float U2 = IT2*M.s.z, U1 = IT1*M.s.y, U0 = IT0*M.s.x;
		float GTX = (U2*M.r.vZ.x + U1*M.r.vY.x + U0*M.r.vX.x) + M.t.x;
		float GTY = (U2*M.r.vZ.y + U1*M.r.vY.y + U0*M.r.vX.y) + M.t.y;
		float GTZ = U2*M.r.vZ.z + U1*M.r.vY.z + U0*M.r.vX.z + M.t.z;
		float G2x = IR2z*M.r.vZ.x + IR2y*M.r.vY.x + IR2x*M.r.vX.x;
		float G2y = IR2z*M.r.vZ.y + IR2y*M.r.vY.y + IR2x*M.r.vX.y;
		float G2z = IR2z*M.r.vZ.z + IR2y*M.r.vY.z + IR2x*M.r.vX.z;
		float G1x = IR1z*M.r.vZ.x + IR1y*M.r.vY.x + IR1x*M.r.vX.x;
		float G1y = IR1z*M.r.vZ.y + IR1y*M.r.vY.y + IR1x*M.r.vX.y;
		float G1z = IR1z*M.r.vZ.z + IR1y*M.r.vY.z + IR1x*M.r.vX.z;
		float G0x = IR0z*M.r.vZ.x + IR0y*M.r.vY.x + IR0x*M.r.vX.x;
		float G0y = IR0z*M.r.vZ.y + IR0y*M.r.vY.y + IR0x*M.r.vX.y;
		float G0z = IR0z*M.r.vZ.z + IR0y*M.r.vY.z + IR0x*M.r.vX.z;
		// Its inverse.
		float SX = 1.f/GSX;
		float SY = 1.f/GSY;
		float SZ = 1.f/GSZ;
		float NGX = -GTX, NGY = -GTY, NGZ = -GTZ;
		float H0 = G0z*NGZ + NGY*G0y + NGX*G0x;
		float H1 = G1z*NGZ + NGY*G1y + NGX*G1x;
		float H2 = NGZ*G2z + NGY*G2y + NGX*G2x;
		float W0x = G0x*0.f, W0y = G0y*0.f, W0z = G0z*0.f;
		float W1x = G1x*0.f, W1y = G1y*0.f, W1z = G1z*0.f;
		float W2x = G2x*0.f, W2y = G2y*0.f, W2z = G2z*0.f;
		F.r.vX.x = G0x + W0z + W0y;
		F.r.vX.y = G1x + W1z + W1y;
		F.r.vX.z = G2x + W2z + W2y;
		F.r.vY.x = W0z + W0x + G0y;
		F.r.vY.z = W2z + W2x + G2y;
		F.r.vY.y = W1z + W1x + G1y;
		F.r.vZ.x = W0x + W0y + G0z;
		F.r.vZ.y = W1x + W1y + G1z;
		F.r.vZ.z = W2x + W2y + G2z;
		F.t.x = H0*SX;
		F.t.z = H2*SZ;
		F.t.y = H1*SY;
		F.s.z = SZ;
		F.s.x = SX;
		F.s.y = SY;
		float* Matrix = Matrices[Index];
		Matrix[3] = 0.f;
		Matrix[0] = F.s.x*F.r.vX.x;
		Matrix[1] = F.r.vX.y*F.s.x;
		Matrix[2] = F.r.vX.z*F.s.x;
		Matrix[4] = F.r.vY.x*F.s.y;
		Matrix[5] = F.r.vY.y*F.s.y;
		Matrix[6] = F.r.vY.z*F.s.y;
		Matrix[7] = 0.f;
		Matrix[11] = 0.f;
		Matrix[12] = F.t.x;
		Matrix[8] = F.r.vZ.x*F.s.z;
		Matrix[13] = F.t.y;
		Matrix[14] = F.t.z;
		Matrix[15] = 1.f;
		Matrix[9] = F.r.vZ.y*F.s.z;
		Matrix[10] = F.r.vZ.z*F.s.z;
	}

	// Points. (Stock 0x100d0111.)
	if( Eval.mPoints.mFlags & 1 )
	{
		GlmUnsignedLong First = Eval.mPoints.mFirst;
		GlmLong Last = (GlmLong)( Eval.mPoints.mCount-1+First );
		VVec3* Out = (VVec3*)Eval.mPoints.mData + First;
		memset( Out, 0, Eval.mPoints.mCount*sizeof(VVec3) );
		if( Data->mPointProgram.mCount )
		{
			GlmLong i;
			GlmUnsignedLong* Op = GemSkinProgramStart( Data->mPointProgram.mData, First, i );
			Out--;
			VVec3 P;
			if( Eval.mPoints.mEvalStyle==1 )
			{
				while( i<=Last )
				{
					GlmUnsignedLong Code = *Op;
					switch( Code & 0xff )
					{
						case RGemBonePointsData::BONEOP_End:
							i = Last+1;
							Op++;
							break;
						case RGemBonePointsData::BONEOP_Weight:
							Op++;
							break;
						case RGemBonePointsData::BONEOP_Point:
						{
							P = GemSkinOpVector( Op );
							i++;
							Out++;
							VVec3 R;
							*Out = *GemModelTransformPoint( &R, &P, Matrices[(Code >> 8) & 0xff] );
							Op += 4;
							break;
						}
					}
				}
			}
			else
			{
				while( i<=Last )
				{
					GlmUnsignedLong Code = *Op;
					switch( Code & 0xff )
					{
						case RGemBonePointsData::BONEOP_End:
							i = Last+1;
							Op++;
							break;
						case RGemBonePointsData::BONEOP_Weight:
						{
							float Weight = (float)(GlmLong)( Code >> 16 ) * 0x1.0001p-16f;	// (1/65535)
							VVec3 R;
							GemModelTransformPoint( &R, &P, Matrices[(Code >> 8) & 0xff] );
							float WZ = Weight*R.z;
							Out->x = Weight*R.x + Out->x;
							Out->y = Weight*R.y + Out->y;
							Out->z = WZ + Out->z;
							Op++;
							break;
						}
						case RGemBonePointsData::BONEOP_Point:
							P = GemSkinOpVector( Op );
							i++;
							Out++;
							Op += 4;
							break;
					}
				}
			}
		}
	}

	// Normals: rotated by the frames. (Stock 0x100d02ce.)
	if( Eval.mNormals.mFlags & 1 )
	{
		GlmUnsignedLong First = Eval.mNormals.mFirst;
		GlmUnsignedLong Count = Eval.mNormals.mCount;
		GlmLong Last = (GlmLong)( Count-1+First );
		if( Eval.mNormals.mEvalStyle==2 )
		{
			VVec3* Out = (VVec3*)Eval.mNormals.mData + First;
			SEntModelSkinNormal* Normal = &Data->mNormals.mData[First];
			if( Count )
			{
				do
					*Out++ = (Normal++)->mNormal;
				while( --Count );
			}
		}
		else
		{
			VVec3* Out = (VVec3*)Eval.mNormals.mData + First;
			memset( Out, 0, Count*sizeof(VVec3) );
			if( Data->mNormalProgram.mCount )
			{
				GlmLong i;
				GlmUnsignedLong* Op = GemSkinProgramStart( Data->mNormalProgram.mData, First, i );
				Out--;
				VVec3 N;
				if( Eval.mNormals.mEvalStyle==1 )
				{
					while( i<=Last )
					{
						GlmUnsignedLong Code = *Op;
						switch( Code & 0xff )
						{
							case RGemBonePointsData::BONEOP_End:
								i = Last+1;
								Op++;
								break;
							case RGemBonePointsData::BONEOP_Weight:
								Op++;
								break;
							case RGemBonePointsData::BONEOP_Point:
							{
								N = GemSkinOpVector( Op );
								VAxes3& R = Frames[(Code >> 8) & 0xff].r;
								Out++;
								i++;
								Op += 4;
								float X = N.z*R.vZ.x + N.y*R.vY.x + N.x*R.vX.x;
								float Y = N.x*R.vX.y + N.z*R.vZ.y + N.y*R.vY.y;
								float Z = N.x*R.vX.z + N.z*R.vZ.z + N.y*R.vY.z;
								Out->x = X;
								Out->z = Z;
								Out->y = Y;
								break;
							}
						}
					}
				}
				else
				{
					while( i<=Last )
					{
						GlmUnsignedLong Code = *Op;
						switch( Code & 0xff )
						{
							case RGemBonePointsData::BONEOP_End:
								i = Last+1;
								Op++;
								break;
							case RGemBonePointsData::BONEOP_Weight:
							{
								VAxes3& R = Frames[(Code >> 8) & 0xff].r;
								float X = N.z*R.vZ.x + N.y*R.vY.x + N.x*R.vX.x;
								float Y = N.x*R.vX.y + N.z*R.vZ.y + N.y*R.vY.y;
								float Z = N.x*R.vX.z + N.z*R.vZ.z + N.y*R.vY.z;
								float Weight = (float)(GlmLong)( Code >> 16 ) * 0x1.0001p-16f;	// (1/65535)
								float WX = X*Weight;
								float WY = Weight*Y;
								float WZ = Weight*Z;
								Out->x = WX + Out->x;
								Out->y = WY + Out->y;
								Out->z = WZ + Out->z;
								Op++;
								break;
							}
							case RGemBonePointsData::BONEOP_Point:
								N = GemSkinOpVector( Op );
								i++;
								Out++;
								Op += 4;
								break;
						}
					}
				}
			}
		}
	}

	// Tangents: the two vectors weighted by the bones of the tangent's point, then made unit length. (Stock
	// 0x100d056b; the stock's loop over the weights is unrolled by four, in the same order.)
	if( (Eval.mTangents.mFlags & 1) && Data->mTangents.mCount )
	{
		GlmUnsignedLong First = Eval.mTangents.mFirst;
		GlmUnsignedLong Last = Eval.mTangents.mCount-1+First;
		float* Out = (float*)Eval.mTangents.mData + First*6;
		if( First<=Last )
		{
			RGemBonePointsData::STangent* Tangent = &Data->mTangents.mData[First];
			GlmUnsignedLong Left = Last-First+1;
			do
			{
				Out[0] = 0.f; Out[1] = 0.f; Out[2] = 0.f;
				Out[3] = 0.f; Out[4] = 0.f; Out[5] = 0.f;
				SEntModelSkinPoint& Point = Data->mPoints.mData[Tangent->mPoint];
				GlmUnsignedLong Count = Point.mWeights.mCount;
				for( GlmUnsignedLong j=0; j<Count; j++ )
				{
					VAxes3& R = Frames[Point.mWeights.mData[j].mBone].r;
					const float* V = (const float*)&Tangent->mLocal.mData[j];
					float Weight = Point.mWeights.mData[j].mWeight;
					float Z = R.vZ.z*V[2] + R.vX.z*V[0] + R.vY.z*V[1];
					float WX = (R.vZ.x*V[2] + R.vY.x*V[1] + V[0]*R.vX.x)*Weight;
					Out[0] = WX + Out[0];
					Out[1] = (R.vZ.y*V[2] + R.vX.y*V[0] + R.vY.y*V[1])*Weight + Out[1];
					Out[2] = Z*Weight + Out[2];
					Z = R.vZ.z*V[5] + R.vX.z*V[3] + R.vY.z*V[4];
					WX = (R.vZ.x*V[5] + R.vY.x*V[4] + R.vX.x*V[3])*Weight;
					Out[3] = WX + Out[3];
					Out[4] = (R.vZ.y*V[5] + R.vX.y*V[3] + R.vY.y*V[4])*Weight + Out[4];
					Out[5] = Z*Weight + Out[5];
				}
				if( Count )
				{
					float Scale = 1.f/GemSkinSqrt( Out[2]*Out[2] + Out[1]*Out[1] + Out[0]*Out[0] );
					Out[0] = Scale*Out[0];
					Out[1] = Scale*Out[1];
					Out[2] = Scale*Out[2];
					Scale = 1.f/GemSkinSqrt( Out[4]*Out[4] + Out[5]*Out[5] + Out[3]*Out[3] );
					Out[3] = Scale*Out[3];
					Out[4] = Scale*Out[4];
					Out[5] = Scale*Out[5];
				}
				Tangent++;
				Out += 6;
			}
			while( --Left );
		}
	}
	return true;
}
GLM_HOOK_SYM( 0x100cf7a0, "?BonePointsEval@RGemBonePoints@GLM@@QAE_NPAVREntEntity@2@AAVCEntVertexEval@2@@Z" )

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
bool RGemBoneFrames::GemObjAttributeGet( GlmUnsignedLong Attr )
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
bool RGemBoneFrames::GemObjAttributeSet( GlmUnsignedLong Attr )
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
bool RGemBoneFramesData::GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version )
{
	if( !File || Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	GlmUnsignedLong BoneCount = GemModelAttrInt( Attrs, "UsedBoneCount" );
	GlmUnsignedLong FrameCount = GemModelAttrInt( Attrs, "FrameCount" );
	GlmUnsignedLong TranslateCount = GemModelAttrInt( Attrs, "TranslateCount" );
	GlmUnsignedLong RotateCount = GemModelAttrInt( Attrs, "RotateCount" );
	GlmUnsignedLong ScaleCount = GemModelAttrInt( Attrs, "ScaleCount" );
	if( BoneCount )
	{
		GlmUnsignedLong First = mBones.AddUninitialized( BoneCount );
		for( GlmUnsignedLong i=First; i<First+BoneCount; i++ )
			::new( &mBones.mData[i], GlmPlacement ) CGemRefString;
		for( GlmUnsignedLong i=0; i<BoneCount; i++ )
			mBones.mData[i] = GemModelReadDword( File );
	}
	if( FrameCount && BoneCount )
	{
		GlmUnsignedLong Bytes = (((BoneCount-1) >> 3) + 1) * FrameCount;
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
	GlmUnsignedLong BoneCount = GemModelAttrInt( Attrs, "UsedBoneCount" );
	GlmUnsignedLong FrameCount = GemModelAttrInt( Attrs, "FrameCount" );
	GlmUnsignedLong TranslateCount = GemModelAttrInt( Attrs, "TranslateCount" );
	GlmUnsignedLong RotateCount = GemModelAttrInt( Attrs, "RotateCount" );
	GlmUnsignedLong ScaleCount = GemModelAttrInt( Attrs, "ScaleCount" );
	if( !Fixups )
		return false;
	Fixups->FixupClear();
	if( BoneCount )
	{
		Fixups->FixupAddNames( File->FileTell(), BoneCount );
		for( GlmUnsignedLong i=0; i<BoneCount; i++ )
		{
			GlmUnsignedLong Name = mBones.mData[i].mIndex;
			File->FileWrite( &Name, 4 );
		}
	}
	if( FrameCount && BoneCount )
	{
		GlmUnsignedLong Bytes = (((BoneCount-1) >> 3) + 1) * FrameCount;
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
