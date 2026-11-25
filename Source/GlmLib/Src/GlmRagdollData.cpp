/*=============================================================================
	GlmRagdollData.cpp: the ragdoll's data (part 4 of the rewrite):
	RGemRagdoll, its solids and joints as the model files have them (the
	Karma side, which makes bodies and joints of them, is part 5's,
	GlmRagdoll.cpp). Written from the stock GlmLib.dll; each function names
	the stock function it is.

	The data in the files (data version 1; checked against the 11 ragdolls of
	the game's model files): SolidCount solids of 128 bytes, then
	JointCount joints of 160 bytes (RGemRagdollData::SSolid, SJoint).

	Not written: the editor's dialog classes (0x100d5750, 0x100d6830,
	0x100d68a0; tool side, stubs in the standalone build).
=============================================================================*/

#include "GlmModelPrivate.h"

namespace GLM
{

typedef RGemRagdollData::SSolid SRagdollSolid;
typedef RGemRagdollData::SJoint SRagdollJoint;

/*-----------------------------------------------------------------------------
	Solids and joints.
-----------------------------------------------------------------------------*/

RGemRagdollData::SSolid::SSolid()
:	mRetailUnknown00( 0 ), mRetailUnknown04( 0 ), mRetailUnknown48( 1.f )
{
	mRetailUnknown4c.x = 1.f;
	mRetailUnknown4c.y = 1.f;
	mRetailUnknown4c.z = 1.f;
}

// (Stock 0x100d5af0.)
RGemRagdollData::SJoint::SJoint()
:	mRetailUnknown00( 0 ), mRetailUnknown04( 0 )
{
	mRetailUnknown58[0] = 0.f;
	mRetailUnknown58[1] = 0.f;
	mRetailUnknown58[2] = 0.f;
	mRetailUnknown58[3] = 0.f;
	mLimits[0] = -180.f;
	mLimits[1] = 180.f;
	mRetailUnknown50[1] = 3.402823466e+38f;
	mRetailUnknown50[0] = 3.402823466e+38f;
	mAxes[0].x = 1.f;
	mAxes[0].y = 0.f;
	mAxes[0].z = 0.f;
	mAxes[1].x = 0.f;
	mAxes[1].z = 0.f;
	mAxes[1].y = 1.f;
}

GLM_HOOK( 0x100d5af0, FModelRecord<SRagdollJoint>::Construct )
GLM_HOOK( 0x100d59b0, FModelRecord<SRagdollSolid>::Destroy )
GLM_HOOK( 0x100d59e0, FModelRecord<SRagdollJoint>::Destroy )
GLM_HOOK( 0x100d5bc0, FModelArrayOf<SRagdollSolid>::Construct )
GLM_HOOK( 0x100d6010, FModelArrayOf<SRagdollJoint>::Construct )
GLM_HOOK( 0x100d64e0, FModelArrayOf<SRagdollSolid>::Destroy )
GLM_HOOK( 0x100d6550, FModelArrayOf<SRagdollJoint>::Destroy )
GLM_HOOK( 0x100d5f90, TDatArray<SRagdollSolid>::Add )
GLM_HOOK( 0x100d6270, TDatArray<SRagdollJoint>::Add )
GLM_HOOK( 0x100d6370, TDatArray<SRagdollSolid>::Remove )
GLM_HOOK( 0x100d63f0, TDatArray<SRagdollJoint>::Remove )
GLM_HOOK( 0x100d4ef0, FModelArray<0x58>::Fit )
GLM_HOOK( 0x100d4f60, FModelArray<0x58>::Add )
GLM_HOOK( 0x100d5010, FModelArray<0x88>::Fit )
GLM_HOOK( 0x100d5080, FModelArray<0x88>::Add )
GLM_HOOK( 0x100d69b0, GlmCast<RGemRagdollData> )
GLM_HOOK( 0x100d7b00, GlmCast<RGemRagdoll> )

/*-----------------------------------------------------------------------------
	RGemRagdoll.
-----------------------------------------------------------------------------*/

RGemRagdoll::RGemRagdoll()
{
}

// (Stock 0x100d5190.)
RGemRagdoll::~RGemRagdoll()
{
}
GLM_HOOK_SYM( 0x100d5190, "??1RGemRagdoll@GLM@@UAE@XZ" )
GLM_HOOK( 0x100d51d0, FModelDeleter<RGemRagdoll>::Delete )

// (Stock 0x100d69d0.)
RGemObjectClass* RGemRagdoll::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RGemObjectClass::StaticNew();
		sClass->ClassInit( "RGemRagdoll", RGemObject::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemObject::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x100d69d0, RGemRagdoll::StaticGetClass )

// (Stock 0x100d7b20.)
RClass* RGemRagdoll::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100d7b20, "?GetClass@RGemRagdoll@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100d5540.)
RGemRagdoll* RGemRagdoll::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemRagdoll) );
	memset( Memory, 0, sizeof(RGemRagdoll) );
	return Memory ? GlmConstruct<RGemRagdoll>( Memory ) : 0;
}
GLM_HOOK( 0x100d5540, RGemRagdoll::StaticNew )

// (Stock 0x100d6910.)
void RGemRagdoll::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemRagdoll";
	StaticGetClass()->mDataClass = RGemRagdollData::StaticGetClass();
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x89;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Physical Ragdoll";
	StaticGetClass()->mDescription = "These objects define a physical \"ragdoll\" composed of primitive\nsolids and constrained joints.  The volumes are associated with\nhierarchy bones, allowing physics-related abilities to operate on\nthe hierarchy.\n";
}
GLM_HOOK( 0x100d6910, RGemRagdoll::StaticClassInit )

// (Stock 0x100d5460.)
void RGemRagdoll::GemObjInitAttributes()
{
	IGemAttrTable* Attrs = mAttributes;
	GemModelAttrInit( Attrs, "SolidCount", IGemAttrTable::ATTR_Int, 0x14 );
	GemModelAttrInit( Attrs, "JointCount", IGemAttrTable::ATTR_Int, 0x14 );
}
GLM_HOOK_SYM( 0x100d5460, "?GemObjInitAttributes@RGemRagdoll@GLM@@UAEXXZ" )

// The counts are the data's. (Stock 0x100d6a50.)
bool RGemRagdoll::GemObjAttributeGet( GlmUnsignedLong Attr )
{
	if( RGemRagdollData* Data = GlmCast<RGemRagdollData>( GemObjGetData( true ) ) )
	{
		IGemAttrTable* Attrs = mAttributes;
		if( Attr==Attrs->AttrFind( "SolidCount", 0 ) )
			Attrs->AttrSetInt( Attr, Data->mSolids.mCount );
		else if( Attr==Attrs->AttrFind( "JointCount", 0 ) )
			Attrs->AttrSetInt( Attr, Data->mJoints.mCount );
	}
	return true;
}
GLM_HOOK_SYM( 0x100d6a50, "?GemObjAttributeGet@RGemRagdoll@GLM@@UAE_NK@Z" )

// (Stock 0x100d4e20.)
bool RGemRagdoll::GemObjAttributeSet( GlmUnsignedLong Attr )
{
	return true;
}
GLM_HOOK_SYM( 0x100d4e20, "?GemObjAttributeSet@RGemRagdoll@GLM@@UAE_NK@Z" )

// (Stock 0x100d4e30; the editor's, not reached.)
GlmUnsignedLong RGemRagdoll::GemObjGetEditDialogClassCount()
{
	return 2;
}

// (Stock 0x100d4e40.)
const char* RGemRagdoll::GemObjGetEditDialogName( GlmUnsignedLong Index )
{
	if( !Index )
		return "Solids";
	if( Index!=1 )
		return 0;
	return "Joints";
}
GLM_HOOK_SYM( 0x100d4e40, "?GemObjGetEditDialogName@RGemRagdoll@GLM@@UAEPBDK@Z" )

/*-----------------------------------------------------------------------------
	RGemRagdollData.
-----------------------------------------------------------------------------*/

// The tree item, then the two arrays empty (count constructors with 0: 0x100d5bc0, 0x100d6010). (Stock 0x100d65c0.)
RGemRagdollData::RGemRagdollData()
{
}
GLM_HOOK_SYM( 0x100d65c0, "??0RGemRagdollData@GLM@@QAE@XZ" )

// (Stock 0x100d6620.)
RGemRagdollData::~RGemRagdollData()
{
}
GLM_HOOK_SYM( 0x100d6620, "??1RGemRagdollData@GLM@@UAE@XZ" )
GLM_HOOK( 0x100d6720, FModelDeleter<RGemRagdollData>::Delete )

// (Stock 0x100d5510.)
void RGemRagdollData::StaticClassInit()
{
	StaticGetClass()->mVersion = 1;
}
GLM_HOOK( 0x100d5510, RGemRagdollData::StaticClassInit )

// (Stock 0x100d67e0.)
RGemObjectDataClass* RGemRagdollData::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RGemObjectDataClass::StaticNew();
		sClass->ClassInit( "RGemRagdollData", RGemObjectData::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemObjectData::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x100d67e0, RGemRagdollData::StaticGetClass )

// (Stock 0x100d6a20.)
RClass* RGemRagdollData::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100d6a20, "?GetClass@RGemRagdollData@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100d6780.)
RGemRagdollData* RGemRagdollData::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemRagdollData) );
	memset( Memory, 0, sizeof(RGemRagdollData) );
	return Memory ? GlmConstruct<RGemRagdollData>( Memory ) : 0;
}
GLM_HOOK( 0x100d6780, RGemRagdollData::StaticNew )

// A frame as the file has it: translation, rotation (a quaternion), scale.
static void GemModelReadCoords( IFileRead* File, VCoords3& Coords )
{
	float Q[4];
	File->FileRead( &Coords.t, 12 );
	File->FileRead( Q, 16 );
	GemModelQuatAxes( Q, Coords.r );
	File->FileRead( &Coords.s, 12 );
}

// The solids, then the joints (see the top). (Stock 0x100d6ac0.)
bool RGemRagdollData::GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version )
{
	if( !File || Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	GlmUnsignedLong SolidCount = GemModelAttrInt( Attrs, "SolidCount" );
	GlmUnsignedLong JointCount = GemModelAttrInt( Attrs, "JointCount" );
	if( SolidCount )
	{
		mSolids.Add( SolidCount );
		for( GlmUnsignedLong i=0; i<SolidCount; i++ )
		{
			SSolid& Solid = mSolids.mData[i];
			Solid.mRetailUnknown00 = GemModelReadDword( File );
			Solid.mRetailUnknown04 = GemModelReadDword( File );
			Solid.mName = GemModelReadDword( File );
			GemModelReadCoords( File, Solid.mCoords );
			Solid.mRetailUnknown48 = GemModelReadFloat( File, 0.f );
			File->FileRead( &Solid.mRetailUnknown4c, 12 );
			for( GlmUnsignedLong n=15; n; n-- )
				File->FileRead( &GGemModelReadDword(), 4 );
		}
	}
	if( JointCount )
	{
		mJoints.Add( JointCount );
		for( GlmUnsignedLong i=0; i<JointCount; i++ )
		{
			SJoint& Joint = mJoints.mData[i];
			Joint.mRetailUnknown00 = GemModelReadDword( File );
			Joint.mRetailUnknown04 = GemModelReadDword( File );
			Joint.mName = GemModelReadDword( File );
			GemModelReadCoords( File, Joint.mCoords );
			float* Floats = Joint.mLimits;
			for( GlmUnsignedLong k=0; k<8; k++ )
				Floats[k] = GemModelReadFloat( File, 0.f );
			File->FileRead( &Joint.mAxes[0], 12 );
			File->FileRead( &Joint.mAxes[1], 12 );
			Joint.mSolids[0] = GemModelReadDword( File );
			Joint.mSolids[1] = GemModelReadDword( File );
			for( GlmUnsignedLong n=11; n; n-- )
				File->FileRead( &GGemModelReadDword(), 4 );
		}
	}
	return true;
}
GLM_HOOK_SYM( 0x100d6ac0, "?GemObjDataLoad@RGemRagdollData@GLM@@UAE_NPAVIFileRead@2@K@Z" )

// A value written from a temporary, as the stock code writes them.
template<class T> static inline void RagdollWrite( IFileWrite* File, T Value )
{
	File->FileWrite( &Value, sizeof(T) );
}

// A frame as the file has it, the rotation made a quaternion again (rows made unit; ZYXRows: GemModelAxesQuat's).
static void GemModelWriteCoords( IFileWrite* File, const VCoords3& Coords, GlmUnsignedLong ZYXRows )
{
	float Q[4];
	GemModelAxesQuat( Coords.r, Q, ZYXRows );
	File->FileWrite( &Coords.t, 12 );
	File->FileWrite( Q, 16 );
	File->FileWrite( &Coords.s, 12 );
}

//
// As GemObjDataLoad reads it (see the top): the solids, then the joints, the bytes the load skips written as
// zeros; the names noted in the fixups (a joint's two solids together). The solids' rows are summed
// (x x + z z) + y y, the joints' first row so and the others (z z + y y) + x x. The fixups are cleared and ended
// even when there is nothing. (Stock 0x100d71a0, the editor's.)
//
bool RGemRagdollData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	if( !File )
		return false;
	IGemAttrTable* Attrs = GemModelDataObject( this )->mAttributes;
	GlmUnsignedLong SolidCount = GemModelAttrInt( Attrs, "SolidCount" );
	GlmUnsignedLong JointCount = GemModelAttrInt( Attrs, "JointCount" );
	if( !Fixups )
		return false;
	Fixups->FixupClear();
	for( GlmUnsignedLong i=0; i<SolidCount; i++ )
	{
		SSolid& Solid = mSolids.mData[i];
		RagdollWrite<GlmUnsignedLong>( File, Solid.mRetailUnknown00 );
		RagdollWrite<GlmUnsignedLong>( File, Solid.mRetailUnknown04 );
		Fixups->FixupAddNames( File->FileTell(), 1 );
		RagdollWrite<GlmUnsignedLong>( File, Solid.mName.mIndex );
		GemModelWriteCoords( File, Solid.mCoords, 0 );
		File->FileWrite( &Solid.mRetailUnknown48, 4 );
		File->FileWrite( &Solid.mRetailUnknown4c, 12 );
		for( GlmUnsignedLong n=15; n; n-- )
			RagdollWrite<GlmUnsignedLong>( File, 0 );
	}
	for( GlmUnsignedLong i=0; i<JointCount; i++ )
	{
		SJoint& Joint = mJoints.mData[i];
		RagdollWrite<GlmUnsignedLong>( File, Joint.mRetailUnknown00 );
		RagdollWrite<GlmUnsignedLong>( File, Joint.mRetailUnknown04 );
		Fixups->FixupAddNames( File->FileTell(), 1 );
		RagdollWrite<GlmUnsignedLong>( File, Joint.mName.mIndex );
		GemModelWriteCoords( File, Joint.mCoords, 6 );
		const GlmUnsignedLong* Floats = (const GlmUnsignedLong*)Joint.mLimits;	// (copied as dwords, as the stock)
		for( GlmUnsignedLong k=0; k<8; k++ )
			RagdollWrite<GlmUnsignedLong>( File, Floats[k] );
		File->FileWrite( &Joint.mAxes[0], 12 );
		File->FileWrite( &Joint.mAxes[1], 12 );
		Fixups->FixupAddNames( File->FileTell(), 2 );
		RagdollWrite<GlmUnsignedLong>( File, Joint.mSolids[0].mIndex );
		RagdollWrite<GlmUnsignedLong>( File, Joint.mSolids[1].mIndex );
		for( GlmUnsignedLong n=11; n; n-- )
			RagdollWrite<GlmUnsignedLong>( File, 0 );
	}
	Fixups->FixupEnd();
	return true;
}
GLM_HOOK_SYM( 0x100d71a0, "?GemObjDataSave@RGemRagdollData@GLM@@UAE_NPAVIFileWrite@2@PAVIGemFixupTable@2@@Z" )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
