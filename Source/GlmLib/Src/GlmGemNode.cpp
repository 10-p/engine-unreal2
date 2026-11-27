/*=============================================================================
	GlmGemNode.cpp: Golem's entity nodes and materials as the library makes
	them (part 2 of the rewrite): REntNode, RGemBoneHierarchyNode,
	RGemMaterialsMat with its records and texture stages. Written from the
	stock GlmLib.dll; each function names the stock function it is. (Their
	class registrations are in GlmGemClasses.cpp.)

	Not written: RGemMaterialsMat's copy constructor and operator= (0x100a3740,
	0x100a07f0, with the record array's copy helpers 0x100a0390, 0x100a0450):
	nothing the game runs calls them; the stock DLL's in the hybrid build.
=============================================================================*/

#include "GlmGemPrivate.h"

// A value rounded to float as the stock's x87 code rounds it where it stores it (a cast alone does not round a value
// the compiler keeps in an x87 register).
static inline float GlmStoredFloat( double Value )
{
	volatile float Stored = (float)Value;
	return Stored;
}

namespace GLM
{

/*-----------------------------------------------------------------------------
	REntNode.
-----------------------------------------------------------------------------*/

REntNode::REntNode()
:	TDatTreeItem<REntNode>( 0 )
{
}

// (Stock 0x100997a0.)
REntNode::~REntNode()
{
}
GLM_HOOK_SYM( 0x100997a0, "??1REntNode@GLM@@UAE@XZ" )

// (Stock 0x100a2ff0.)
RClass* REntNode::GetClass()
{
	return StaticGetClass();
}

REntMaterial::REntMaterial()
{
}

REntMaterial::~REntMaterial()
{
}

RClass* REntMaterial::GetClass()
{
	return StaticGetClass();
}

/*-----------------------------------------------------------------------------
	RGemBoneHierarchyNode.
-----------------------------------------------------------------------------*/

// (Stock 0x1009d590: the identity frame, the unit box, blend 1.)
RGemBoneHierarchyNode::RGemBoneHierarchyNode()
:	mEntity( (RObject*)0 ), mIndex( 0 ), mBlend( 1.f )
{
	mBox.r.vX.x = 1.f; mBox.r.vX.y = 0.f; mBox.r.vX.z = 0.f;
	mBox.r.vY.x = 0.f; mBox.r.vY.y = 1.f; mBox.r.vY.z = 0.f;
	mBox.r.vZ.x = 0.f; mBox.r.vZ.y = 0.f; mBox.r.vZ.z = 1.f;
	mBox.t.x = 0.f; mBox.t.y = 0.f; mBox.t.z = 0.f;
	mBox.s.x = 1.f; mBox.s.y = 1.f; mBox.s.z = 1.f;
}
GLM_HOOK_SYM( 0x1009d590, "??0RGemBoneHierarchyNode@GLM@@QAE@XZ" )

// (Stock 0x1009d970.)
RGemBoneHierarchyNode::~RGemBoneHierarchyNode()
{
}
GLM_HOOK_SYM( 0x1009d970, "??1RGemBoneHierarchyNode@GLM@@UAE@XZ" )
GLM_HOOK_SYM( 0x1009dda0, "??_GRGemBoneHierarchyNode@GLM@@UAEPAXI@Z" )

// (Stock 0x10094ac0: always the size of a node, zeroed.)
void* RGemBoneHierarchyNode::operator new( size_t Size )
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemBoneHierarchyNode) );
	memset( Memory, 0, sizeof(RGemBoneHierarchyNode) );
	return Memory;
}
GLM_HOOK_SYM( 0x10094ac0, "??2RGemBoneHierarchyNode@GLM@@SAPAXI@Z" )

// (Stock 0x10094af0.)
void RGemBoneHierarchyNode::operator delete( void* Memory )
{
	MEM_GetAlloc()->MemFree( Memory );
}
GLM_HOOK_SYM( 0x10094af0, "??3RGemBoneHierarchyNode@GLM@@SAXPAX@Z" )

// (Stock 0x1009a350.)
bool RGemBoneHierarchyNode::NodeSetEntity( REntEntity* Entity )
{
	mEntity.Set( (RObject*)Entity );
	return true;
}
GLM_HOOK_SYM( 0x1009a350, "?NodeSetEntity@RGemBoneHierarchyNode@GLM@@UAE_NPAVREntEntity@2@@Z" )

// (Stock 0x100a3260.)
REntEntity* RGemBoneHierarchyNode::NodeGetEntity()
{
	return GlmCast<REntEntity>( mEntity.mLink->mObject );
}
GLM_HOOK_SYM( 0x100a3260, "?NodeGetEntity@RGemBoneHierarchyNode@GLM@@UAEPAVREntEntity@2@XZ" )

// (Stock 0x10094b30.)
bool RGemBoneHierarchyNode::NodeSetIndex( GlmUnsignedLong Index )
{
	mIndex = Index;
	return true;
}
GLM_HOOK_SYM( 0x10094b30, "?NodeSetIndex@RGemBoneHierarchyNode@GLM@@UAE_NK@Z" )

// (Stock 0x10094b40.)
GlmUnsignedLong RGemBoneHierarchyNode::NodeGetIndex()
{
	return mIndex;
}
GLM_HOOK_SYM( 0x10094b40, "?NodeGetIndex@RGemBoneHierarchyNode@GLM@@UAEKXZ" )

// (Stock 0x1009d6f0.)
bool RGemBoneHierarchyNode::NodeSetName( const char* Name )
{
	mName = Name;
	return true;
}
GLM_HOOK_SYM( 0x1009d6f0, "?NodeSetName@RGemBoneHierarchyNode@GLM@@UAE_NPBD@Z" )

// (Stock 0x1009d710.)
const char* RGemBoneHierarchyNode::NodeGetName()
{
	return *mName;
}
GLM_HOOK_SYM( 0x1009d710, "?NodeGetName@RGemBoneHierarchyNode@GLM@@UAEPBDXZ" )

//
// The node's frame; InEntity: Coords are in the entity's frame, and are made relative to the parent's (the
// parent's frame in the entity taken out: axes into the parent's axes, the origin into the parent's axes and
// scale, the scale divided by the parent's). (Stock 0x10097ad0.)
//
bool RGemBoneHierarchyNode::NodeSetCoords( const VCoords3& Coords, bool InEntity )
{
	mCoords = Coords;
	if( InEntity && mParent )
	{
		VCoords3 P = mParent->NodeGetCoords( true );
		const float* p = &P.r.vX.x;
		float dx = mCoords.t.x - p[9], dy = mCoords.t.y - p[10], dz = mCoords.t.z - p[11];
		VVec3 X = mCoords.r.vX, Y = mCoords.r.vY, Z = mCoords.r.vZ;
		mCoords.r.vX.x = X.x*p[0] + p[1]*X.y + p[2]*X.z;
		mCoords.r.vX.y = X.x*p[3] + p[4]*X.y + p[5]*X.z;
		mCoords.r.vX.z = X.x*p[6] + p[7]*X.y + p[8]*X.z;
		mCoords.r.vY.x = p[0]*Y.x + Y.y*p[1] + Y.z*p[2];
		mCoords.r.vY.y = p[3]*Y.x + p[4]*Y.y + p[5]*Y.z;
		mCoords.r.vY.z = p[6]*Y.x + p[7]*Y.y + p[8]*Y.z;
		mCoords.r.vZ.x = Z.y*p[1] + Z.z*p[2] + Z.x*p[0];
		mCoords.r.vZ.y = p[3]*Z.x + p[4]*Z.y + p[5]*Z.z;
		mCoords.r.vZ.z = p[6]*Z.x + p[7]*Z.y + p[8]*Z.z;
		mCoords.t.z = (dx*p[6] + dy*p[7] + dz*p[8]) / p[14];
		mCoords.t.x = (dy*p[1] + dz*p[2] + dx*p[0]) / p[12];
		mCoords.t.y = (dx*p[3] + dy*p[4] + dz*p[5]) / p[13];
		mCoords.s.z = mCoords.s.z / p[14];
		mCoords.s.x = mCoords.s.x / p[12];
		mCoords.s.y = mCoords.s.y / p[13];
	}
	return true;
}
GLM_HOOK_SYM( 0x10097ad0, "?NodeSetCoords@RGemBoneHierarchyNode@GLM@@UAE_NABVVCoords3@2@_N@Z" )

//
// The node's frame; InEntity: in the entity's frame, through every parent's (scale, then the parent's axes and
// origin). (Stock 0x10097d20.)
//
VCoords3 RGemBoneHierarchyNode::NodeGetCoords( bool InEntity )
{
	if( !InEntity )
		return mCoords;
	float x0 = mCoords.r.vX.x, x1 = mCoords.r.vX.y, x2 = mCoords.r.vX.z;
	float y0 = mCoords.r.vY.x, y1 = mCoords.r.vY.y, y2 = mCoords.r.vY.z;
	float z0 = mCoords.r.vZ.x, z1 = mCoords.r.vZ.y, z2 = mCoords.r.vZ.z;
	float tx = mCoords.t.x, ty = mCoords.t.y, tz = mCoords.t.z;
	float sx = mCoords.s.x, sy = mCoords.s.y, sz = mCoords.s.z;
	// (At the game's 53-bit x87, every new part rounded once where the stock stores it: the offset scaled by the
	// parent's scale unrounded, its turned sums stored before the parent's origin is added; the rows summed in the
	// stock's orders.)
	for( REntNode* Node = mParent; Node; Node = Node->mParent )
	{
		VCoords3 P = Node->NodeGetCoords( false );
		const float* p = &P.r.vX.x;
		double ux = (double)tx*p[12], uy = (double)ty*p[13], uz = (double)tz*p[14];
		tx = GlmStoredFloat( (double)GlmStoredFloat( (ux*p[0] + uz*p[6]) + uy*p[3] ) + p[9] );
		ty = GlmStoredFloat( (double)GlmStoredFloat( (uz*p[7] + uy*p[4]) + ux*p[1] ) + p[10] );
		tz = GlmStoredFloat( (double)GlmStoredFloat( (uz*p[8] + uy*p[5]) + ux*p[2] ) + p[11] );
		sx = GlmStoredFloat( (double)sx*p[12] );
		sy = GlmStoredFloat( (double)sy*p[13] );
		sz = GlmStoredFloat( (double)sz*p[14] );
		float nz0 = GlmStoredFloat( ((double)z2*p[6] + (double)z1*p[3]) + (double)z0*p[0] );
		float nz1 = GlmStoredFloat( ((double)z2*p[7] + (double)z1*p[4]) + (double)z0*p[1] );
		float nz2 = GlmStoredFloat( ((double)z2*p[8] + (double)z1*p[5]) + (double)z0*p[2] );
		float ny0 = GlmStoredFloat( ((double)y2*p[6] + (double)y1*p[3]) + (double)y0*p[0] );
		float ny1 = GlmStoredFloat( ((double)y2*p[7] + (double)y1*p[4]) + (double)y0*p[1] );
		float ny2 = GlmStoredFloat( ((double)y2*p[8] + (double)y1*p[5]) + (double)y0*p[2] );
		float nx0 = GlmStoredFloat( ((double)x1*p[3] + (double)x0*p[0]) + (double)x2*p[6] );
		float nx1 = GlmStoredFloat( ((double)x2*p[7] + (double)x0*p[1]) + (double)x1*p[4] );
		float nx2 = GlmStoredFloat( ((double)x2*p[8] + (double)x0*p[2]) + (double)x1*p[5] );
		x0 = nx0; x1 = nx1; x2 = nx2;
		y0 = ny0; y1 = ny1; y2 = ny2;
		z0 = nz0; z1 = nz1; z2 = nz2;
	}
	VCoords3 Result;
	Result.r.vX.x = x0; Result.r.vX.y = x1; Result.r.vX.z = x2;
	Result.r.vY.x = y0; Result.r.vY.y = y1; Result.r.vY.z = y2;
	Result.r.vZ.x = z0; Result.r.vZ.y = z1; Result.r.vZ.z = z2;
	Result.t.x = tx; Result.t.y = ty; Result.t.z = tz;
	Result.s.x = sx; Result.s.y = sy; Result.s.z = sz;
	return Result;
}
GLM_HOOK_SYM( 0x10097d20, "?NodeGetCoords@RGemBoneHierarchyNode@GLM@@UAE?AVVCoords3@2@_N@Z" )

// (Stock 0x10094b50.)
bool RGemBoneHierarchyNode::NodeSetBoundingBox( const VBox3& Box )
{
	mBox = Box;
	return true;
}
GLM_HOOK_SYM( 0x10094b50, "?NodeSetBoundingBox@RGemBoneHierarchyNode@GLM@@UAE_NABVVBox3@2@@Z" )

// (Stock 0x10094be0.)
VBox3 RGemBoneHierarchyNode::NodeGetBoundingBox()
{
	return mBox;
}
GLM_HOOK_SYM( 0x10094be0, "?NodeGetBoundingBox@RGemBoneHierarchyNode@GLM@@UAE?AVVBox3@2@XZ" )

// (Stock 0x10094c70.)
bool RGemBoneHierarchyNode::NodeSetBlend( float Blend )
{
	mBlend = Blend;
	return true;
}
GLM_HOOK_SYM( 0x10094c70, "?NodeSetBlend@RGemBoneHierarchyNode@GLM@@UAE_NM@Z" )

// (Stock 0x10094c80.)
float RGemBoneHierarchyNode::NodeGetBlend()
{
	return mBlend;
}
GLM_HOOK_SYM( 0x10094c80, "?NodeGetBlend@RGemBoneHierarchyNode@GLM@@UAEMXZ" )

// A copy, first among the same parent's children. (Stock 0x1009d740.)
REntNode* RGemBoneHierarchyNode::NodeClone()
{
	RGemBoneHierarchyNode* Clone = StaticNew();
	Clone->mEntity.Set( mEntity.mLink->mObject );
	Clone->mName = mName;
	Clone->mIndex = mIndex;
	Clone->mCoords = mCoords;
	Clone->mBox = mBox;
	Clone->mBlend = mBlend;
	Clone->TreeSetParent( mParent, false );
	return Clone;
}
GLM_HOOK_SYM( 0x1009d740, "?NodeClone@RGemBoneHierarchyNode@GLM@@UAEPAVREntNode@2@XZ" )

/*-----------------------------------------------------------------------------
	RGemMaterialsMat (all but its constructor, destructor and clone).
-----------------------------------------------------------------------------*/

// (Stock 0x10094fb0: always the size of a material, zeroed.)
void* RGemMaterialsMat::operator new( size_t Size )
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemMaterialsMat) );
	memset( Memory, 0, sizeof(RGemMaterialsMat) );
	return Memory;
}
GLM_HOOK_SYM( 0x10094fb0, "??2RGemMaterialsMat@GLM@@SAPAXI@Z" )

// (Stock 0x10094fd0.)
void RGemMaterialsMat::operator delete( void* Memory )
{
	MEM_GetAlloc()->MemFree( Memory );
}
GLM_HOOK_SYM( 0x10094fd0, "??3RGemMaterialsMat@GLM@@SAXPAX@Z" )

// (Stock 0x1009a660.)
bool RGemMaterialsMat::MaterialSetEntity( REntEntity* Entity )
{
	mEntity.Set( (RObject*)Entity );
	return true;
}
GLM_HOOK_SYM( 0x1009a660, "?MaterialSetEntity@RGemMaterialsMat@GLM@@UAE_NPAVREntEntity@2@@Z" )

// (Stock 0x100a3390.)
REntEntity* RGemMaterialsMat::MaterialGetEntity()
{
	return GlmCast<REntEntity>( mEntity.mLink->mObject );
}
GLM_HOOK_SYM( 0x100a3390, "?MaterialGetEntity@RGemMaterialsMat@GLM@@UAEPAVREntEntity@2@XZ" )

// (Stock 0x10095010.)
bool RGemMaterialsMat::MaterialSetIndex( GlmUnsignedLong Index )
{
	mIndex = Index;
	return true;
}
GLM_HOOK_SYM( 0x10095010, "?MaterialSetIndex@RGemMaterialsMat@GLM@@UAE_NK@Z" )

// (Stock 0x10095020.)
GlmUnsignedLong RGemMaterialsMat::MaterialGetIndex()
{
	return mIndex;
}
GLM_HOOK_SYM( 0x10095020, "?MaterialGetIndex@RGemMaterialsMat@GLM@@UAEKXZ" )

// (Stock 0x1009e0b0.)
bool RGemMaterialsMat::MaterialSetName( const char* Name )
{
	mName = Name;
	return true;
}
GLM_HOOK_SYM( 0x1009e0b0, "?MaterialSetName@RGemMaterialsMat@GLM@@UAE_NPBD@Z" )

// (Stock 0x1009e0d0.)
const char* RGemMaterialsMat::MaterialGetName()
{
	return *mName;
}
GLM_HOOK_SYM( 0x1009e0d0, "?MaterialGetName@RGemMaterialsMat@GLM@@UAEPBDXZ" )

// (Stock 0x10095030.)
bool RGemMaterialsMat::MaterialSetFlags( GlmUnsignedLong Flags )
{
	mRecords.mData->mFlags = Flags;
	return true;
}
GLM_HOOK_SYM( 0x10095030, "?MaterialSetFlags@RGemMaterialsMat@GLM@@UAE_NK@Z" )

// (Stock 0x10095040.)
GlmUnsignedLong RGemMaterialsMat::MaterialGetFlags()
{
	return mRecords.mData->mFlags;
}
GLM_HOOK_SYM( 0x10095040, "?MaterialGetFlags@RGemMaterialsMat@GLM@@UAEKXZ" )

// (Stock 0x10095050.)
bool RGemMaterialsMat::MaterialSetPriority( unsigned char Priority )
{
	mPriority = Priority;
	return true;
}
GLM_HOOK_SYM( 0x10095050, "?MaterialSetPriority@RGemMaterialsMat@GLM@@UAE_NE@Z" )

// (Stock 0x10095060.)
unsigned char RGemMaterialsMat::MaterialGetPriority()
{
	return (unsigned char)mPriority;
}
GLM_HOOK_SYM( 0x10095060, "?MaterialGetPriority@RGemMaterialsMat@GLM@@UAEEXZ" )

// (Stock 0x10095070.)
bool RGemMaterialsMat::MaterialSetBlend( EEntMaterialBlend Src, EEntMaterialBlend Dst )
{
	mRecords.mData->mSrcBlend = (unsigned short)Src;
	mRecords.mData->mDstBlend = (unsigned short)Dst;
	return true;
}
GLM_HOOK_SYM( 0x10095070, "?MaterialSetBlend@RGemMaterialsMat@GLM@@UAE_NW4EEntMaterialBlend@2@0@Z" )

// (Stock 0x10095090.)
EEntMaterialBlend RGemMaterialsMat::MaterialGetSrcBlend()
{
	return (EEntMaterialBlend)mRecords.mData->mSrcBlend;
}
GLM_HOOK_SYM( 0x10095090, "?MaterialGetSrcBlend@RGemMaterialsMat@GLM@@UAE?AW4EEntMaterialBlend@2@XZ" )

// (Stock 0x100950a0.)
EEntMaterialBlend RGemMaterialsMat::MaterialGetDstBlend()
{
	return (EEntMaterialBlend)mRecords.mData->mDstBlend;
}
GLM_HOOK_SYM( 0x100950a0, "?MaterialGetDstBlend@RGemMaterialsMat@GLM@@UAE?AW4EEntMaterialBlend@2@XZ" )

// (Stock 0x100950b0: five colours.)
bool RGemMaterialsMat::MaterialSetColor( EEntMaterialColor Which, GlmUnsignedLong Color )
{
	if( (GlmUnsignedLong)Which > 4 )
		return false;
	mRecords.mData->mColors[Which] = Color;
	return true;
}
GLM_HOOK_SYM( 0x100950b0, "?MaterialSetColor@RGemMaterialsMat@GLM@@UAE_NW4EEntMaterialColor@2@K@Z" )

// (Stock 0x10095130.)
GlmUnsignedLong RGemMaterialsMat::MaterialGetColor( EEntMaterialColor Which )
{
	if( (GlmUnsignedLong)Which > 4 )
		return 0;
	return mRecords.mData->mColors[Which];
}
GLM_HOOK_SYM( 0x10095130, "?MaterialGetColor@RGemMaterialsMat@GLM@@UAEKW4EEntMaterialColor@2@@Z" )

// (Stock 0x1009e100.)
bool RGemMaterialsMat::MaterialSetVertexShaderName( const char* Name )
{
	mRecords.mData->mVertexShader = Name;
	return true;
}
GLM_HOOK_SYM( 0x1009e100, "?MaterialSetVertexShaderName@RGemMaterialsMat@GLM@@UAE_NPBD@Z" )

// (Stock 0x1009e120.)
const char* RGemMaterialsMat::MaterialGetVertexShaderName()
{
	return *mRecords.mData->mVertexShader;
}
GLM_HOOK_SYM( 0x1009e120, "?MaterialGetVertexShaderName@RGemMaterialsMat@GLM@@UAEPBDXZ" )

// (Stock 0x1009e150.)
bool RGemMaterialsMat::MaterialSetPixelShaderName( const char* Name )
{
	mRecords.mData->mPixelShader = Name;
	return true;
}
GLM_HOOK_SYM( 0x1009e150, "?MaterialSetPixelShaderName@RGemMaterialsMat@GLM@@UAE_NPBD@Z" )

// (Stock 0x1009e170.)
const char* RGemMaterialsMat::MaterialGetPixelShaderName()
{
	return *mRecords.mData->mPixelShader;
}
GLM_HOOK_SYM( 0x1009e170, "?MaterialGetPixelShaderName@RGemMaterialsMat@GLM@@UAEPBDXZ" )

// (Stock 0x10095190.)
GlmUnsignedLong RGemMaterialsMat::MaterialGetStageCount()
{
	return 8;
}
GLM_HOOK_SYM( 0x10095190, "?MaterialGetStageCount@RGemMaterialsMat@GLM@@UAEKXZ" )

// (Stock 0x100951a0.)
IEntMaterialStage* RGemMaterialsMat::MaterialGetStage( GlmUnsignedLong Index )
{
	if( Index > 7 )
		return 0;
	return &mRecords.mData->mStages[Index];
}
GLM_HOOK_SYM( 0x100951a0, "?MaterialGetStage@RGemMaterialsMat@GLM@@UAEPAVIEntMaterialStage@2@K@Z" )

// One record. (Stock 0x100a32c0: the record array made empty, 0x1009f730, then given one, 0x1009f7d0.)
RGemMaterialsMat::RGemMaterialsMat()
:	mEntity( (RObject*)0 )
,	mIndex( 0 )
,	mRetailUnknown20( 0 )
,	mPriority( 0 )
{
	mRecords.Add( 1 );
}
GLM_HOOK_SYM( 0x100a32c0, "??0RGemMaterialsMat@GLM@@QAE@XZ" )

// (Stock 0x100a36b0: the records, 0x100a2e90, the name, the entity.)
RGemMaterialsMat::~RGemMaterialsMat()
{
}
GLM_HOOK_SYM( 0x100a36b0, "??1RGemMaterialsMat@GLM@@UAE@XZ" )

// A new material with this one's entity, index, name, settings and records. As in the stock code, the copy has
// one record and this one's records are copied into it whatever their number. (Stock 0x100a33a0.)
REntMaterial* RGemMaterialsMat::MaterialClone()
{
	RGemMaterialsMat* Clone = new RGemMaterialsMat;
	Clone->mEntity.Set( mEntity.mLink->mObject );
	Clone->mIndex = mIndex;
	Clone->mName = mName;
	Clone->mRetailUnknown20 = mRetailUnknown20;
	Clone->mPriority = mPriority;
	for( GlmUnsignedLong i=0; i<mRecords.mCount; i++ )
		Clone->mRecords.mData[i] = mRecords.mData[i];
	return Clone;
}
GLM_HOOK_SYM( 0x100a33a0, "?MaterialClone@RGemMaterialsMat@GLM@@UAEPAVREntMaterial@2@XZ" )

/*-----------------------------------------------------------------------------
	A material's record and its texture stages.
-----------------------------------------------------------------------------*/

// The first stage is on, with its operations 0. (Stock 0x1009f4e0.)
RGemMaterialsMat::SRecord::SRecord()
:	mFlags( 0 )
,	mSrcBlend( 1 )
,	mDstBlend( 0 )
{
	mColors[0] = 0xffffffff;
	mColors[1] = 0xff000000;
	mColors[2] = 0xff000000;
	mColors[3] = 0xff000000;
	mColors[4] = 0xff000000;
	mStages[0].mFlags = 0;
	mStages[0].mColorOp = 0;
	mStages[0].mAlphaOp = 0;
}
GLM_HOOK_SYM( 0x1009f4e0, "??0SRecord@RGemMaterialsMat@GLM@@QAE@XZ" )

// (Stock 0x1009f8d0.)
RGemMaterialsMat::SRecord::SRecord( const SRecord& Other )
:	mFlags( Other.mFlags )
,	mSrcBlend( Other.mSrcBlend )
,	mDstBlend( Other.mDstBlend )
,	mVertexShader( Other.mVertexShader )
,	mPixelShader( Other.mPixelShader )
,	mStages{ Other.mStages[0], Other.mStages[1], Other.mStages[2], Other.mStages[3], Other.mStages[4], Other.mStages[5], Other.mStages[6], Other.mStages[7] }
{
	for( int i=0; i<5; i++ )
		mColors[i] = Other.mColors[i];
}
GLM_HOOK_SYM( 0x1009f8d0, "??0SRecord@RGemMaterialsMat@GLM@@QAE@ABU012@@Z" )

// (Stock 0x1009f240: the stages, the shader names.)
RGemMaterialsMat::SRecord::~SRecord()
{
}
GLM_HOOK_SYM( 0x1009f240, "??1SRecord@RGemMaterialsMat@GLM@@QAE@XZ" )

// The array of records, with the stock's out-of-line pieces of it as members (thiscall).
class FMaterialRecords : public TDatArray<RGemMaterialsMat::SRecord>
{
public:
	// The constructor with a count of records, made (stock 0x1009f730).
	FMaterialRecords* Construct( GlmUnsignedLong Num )
	{
		::new( (void*)this, GlmPlacement ) TDatArray<RGemMaterialsMat::SRecord>( Num );
		return this;
	}
	// Num records more, made; the index of the first (stock 0x1009f7d0).
	GlmUnsignedLong AddRecords( GlmUnsignedLong Num )
	{
		return Add( Num );
	}
	// Num records from Index on destroyed and taken out (stock 0x100a06a0).
	void RemoveRecords( GlmUnsignedLong Index, GlmUnsignedLong Num )
	{
		Remove( Index, Num );
	}
	// The destructor (stock 0x100a2e90).
	void Destroy()
	{
		this->TDatArray<RGemMaterialsMat::SRecord>::~TDatArray();
	}
};
GLM_HOOK( 0x1009f730, FMaterialRecords::Construct )
GLM_HOOK( 0x1009f7d0, FMaterialRecords::AddRecords )
GLM_HOOK( 0x100a06a0, FMaterialRecords::RemoveRecords )
GLM_HOOK( 0x100a2e90, FMaterialRecords::Destroy )

// Off, no texture, operations 0x10101. (Stock 0x1009df90.)
CGemMaterialStage::CGemMaterialStage()
:	mFlags( 1 )
,	mColorOp( 0x10101 )
,	mAlphaOp( 0x10101 )
,	mTexCoordIndex( 0 )
,	mTexCoordAutoGen( 0 )
{
}
GLM_HOOK_SYM( 0x1009df90, "??0CGemMaterialStage@GLM@@QAE@XZ" )

// (Stock 0x1009ec00.)
CGemMaterialStage::CGemMaterialStage( const CGemMaterialStage& Other )
:	mFlags( Other.mFlags )
,	mTextureName( Other.mTextureName )
,	mColorOp( Other.mColorOp )
,	mAlphaOp( Other.mAlphaOp )
,	mTexCoordIndex( Other.mTexCoordIndex )
,	mTexCoordAutoGen( Other.mTexCoordAutoGen )
{
}
GLM_HOOK_SYM( 0x1009ec00, "??0CGemMaterialStage@GLM@@QAE@ABV01@@Z" )

// (Stock 0x1009e1a0: the texture name.)
CGemMaterialStage::~CGemMaterialStage()
{
}
GLM_HOOK_SYM( 0x1009e1a0, "??1CGemMaterialStage@GLM@@QAE@XZ" )

// (Stock 0x1009e060.)
bool CGemMaterialStage::StageSetTextureName( const char* Name )
{
	mTextureName = Name;
	return true;
}
GLM_HOOK_SYM( 0x1009e060, "?StageSetTextureName@CGemMaterialStage@GLM@@UAE_NPBD@Z" )

// (Stock 0x1009e080.)
const char* CGemMaterialStage::StageGetTextureName()
{
	return *mTextureName;
}
GLM_HOOK_SYM( 0x1009e080, "?StageGetTextureName@CGemMaterialStage@GLM@@UAEPBDXZ" )

// (Stock 0x1009dfc0.)
bool CGemMaterialStage::StageSetFlags( GlmUnsignedLong Flags )
{
	mFlags = Flags;
	return true;
}
GLM_HOOK_SYM( 0x1009dfc0, "?StageSetFlags@CGemMaterialStage@GLM@@UAE_NK@Z" )

// (Stock 0x1009dfd0.)
GlmUnsignedLong CGemMaterialStage::StageGetFlags()
{
	return mFlags;
}
GLM_HOOK_SYM( 0x1009dfd0, "?StageGetFlags@CGemMaterialStage@GLM@@UAEKXZ" )

// (Stock 0x1009dfe0.)
bool CGemMaterialStage::StageSetColorOp( GlmUnsignedLong Op )
{
	mColorOp = Op;
	return true;
}
GLM_HOOK_SYM( 0x1009dfe0, "?StageSetColorOp@CGemMaterialStage@GLM@@UAE_NK@Z" )

// (Stock 0x1009dff0.)
GlmUnsignedLong CGemMaterialStage::StageGetColorOp()
{
	return mColorOp;
}
GLM_HOOK_SYM( 0x1009dff0, "?StageGetColorOp@CGemMaterialStage@GLM@@UAEKXZ" )

// (Stock 0x1009e000.)
bool CGemMaterialStage::StageSetAlphaOp( GlmUnsignedLong Op )
{
	mAlphaOp = Op;
	return true;
}
GLM_HOOK_SYM( 0x1009e000, "?StageSetAlphaOp@CGemMaterialStage@GLM@@UAE_NK@Z" )

// (Stock 0x1009e010.)
GlmUnsignedLong CGemMaterialStage::StageGetAlphaOp()
{
	return mAlphaOp;
}
GLM_HOOK_SYM( 0x1009e010, "?StageGetAlphaOp@CGemMaterialStage@GLM@@UAEKXZ" )

// (Stock 0x1009e020.)
bool CGemMaterialStage::StageSetTexCoordSrc( unsigned char Index, unsigned char AutoGen )
{
	mTexCoordIndex = Index;
	mTexCoordAutoGen = AutoGen;
	return true;
}
GLM_HOOK_SYM( 0x1009e020, "?StageSetTexCoordSrc@CGemMaterialStage@GLM@@UAE_NEE@Z" )

// (Stock 0x1009e040.)
bool CGemMaterialStage::StageGetTexCoordSrc( unsigned char* Index, unsigned char* AutoGen )
{
	*Index = mTexCoordIndex;
	*AutoGen = mTexCoordAutoGen;
	return true;
}
GLM_HOOK_SYM( 0x1009e040, "?StageGetTexCoordSrc@CGemMaterialStage@GLM@@UAE_NPAE0@Z" )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
