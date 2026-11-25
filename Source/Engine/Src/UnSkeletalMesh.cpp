/*=============================================================================
	UnSkeletalMesh.cpp: the retail Unreal II's skeletal mesh (build 829's).

	Legacy in the retail game: it ships no skeletal meshes (its characters,
	creatures and weapons are Golem meshes, UnLegendMesh.cpp), so nothing of
	this file runs in it. The classes have the stock layout, table and exports,
	USkeletalMesh::Serialize and the animation handle queries are written from
	the stock code, and the rest of the stock functions - the animation
	channels, the bone controllers and the software skinning and rendering of
	build 829, about 34 KB of stock code - are here as functions that only
	report, once, that they are not ported (RETAIL_NOT_PORTED), each with the
	address and size of its stock twin. XMP's implementation (Epic's later
	skeletal system: LOD models, notify objects, ragdolls) is not the retail
	one and is gone; it is in the repository's history.
=============================================================================*/

#include "EnginePrivate.h"

IMPLEMENT_CLASS(USkeletalMesh);
IMPLEMENT_CLASS(USkeletalMeshInstance);

/*-----------------------------------------------------------------------------
	UMeshAnimation object implementation (as in the stock DLL: Serialize
	0x10439610, PostLoad 0x1042ce00, MemFootprint 0x10319df0).
-----------------------------------------------------------------------------*/

INT MotionChunk::CalculateMemFootprint( UBOOL RenderDataOnly )
{
	guard(MotionChunk::CalculateMemFootprint);
	INT TotalMem = 0;

	for(INT j=0;j< AnimTracks.Num(); j++)
	{
		TotalMem += sizeof(DWORD); // Flags
		TotalMem += sizeof(FQuat)* AnimTracks(j).KeyQuat.Num();
		TotalMem += sizeof(FVector)* AnimTracks(j).KeyPos.Num();
		TotalMem += sizeof(FLOAT)* AnimTracks(j).KeyTime.Num();				
	}
	TotalMem += sizeof(FQuat)* RootTrack.KeyQuat.Num();
	TotalMem += sizeof(FVector)* RootTrack.KeyPos.Num();
	TotalMem += sizeof(FLOAT)* RootTrack.KeyTime.Num();

	TotalMem += sizeof(AnalogTrack)* AnimTracks.Num();

	return TotalMem;
	unguard;
}

UMeshAnimation::UMeshAnimation()
{
	guard(UMeshAnimation::UMeshAnimation);
	
	unguardobj;
}

void UMeshAnimation::PostLoad()
{
	guard(UMeshAnimation::PostLoad);
	Super::PostLoad();
	unguard;
}

// Memory footprint 
INT UMeshAnimation::MemFootprint()
{
	guard(UMeshAnimation::MemFootprint);

	INT TotalMem = 0;
	for(INT i=0;i<Moves.Num();i++)
	{
		TotalMem += Moves(i).CalculateMemFootprint();
	}
	return TotalMem;
	unguard;
}

void UMeshAnimation::Serialize( FArchive& Ar )
{
	guard(UMeshAnimation::Serialize);
	Super::Serialize(Ar);
	Ar << InternalVersion;
	Ar << RefBones;	
	Ar << Moves;
	Ar << AnimSeqs;
	if( !Ar.IsPersistent())
	{
	}
	unguardobj;
}
IMPLEMENT_CLASS(UMeshAnimation);

// Stub legacy object
void UAnimation::Serialize( FArchive& Ar )
{
	guard(UAnimation::Serialize);
	//Super::Serialize(Ar);
	unguardobj;
}
IMPLEMENT_CLASS(UAnimation);

/*-----------------------------------------------------------------------------
	USkeletalMesh.
-----------------------------------------------------------------------------*/

// (Stock 0x104396e0.)
void USkeletalMesh::Serialize( FArchive& Ar )
{
	guard(USkeletalMesh::Serialize);
	Super::Serialize(Ar);

	if( Ar.IsSaving() )
		InternalVersion = 1;

	Ar << Points;
	Ar << RefSkeleton;
	Ar << DefaultAnim;
	Ar << SkeletalDepth;
	Ar << MultiBlends;
	Ar << Weights;
	Ar << TagAliases;
	Ar << TagNames;
	Ar << TagCoords;
	Ar << SmoothSections;
	Ar << StaticSections;
	Ar << CollapseRemap;

	// Serialize - only for garbage collection.
	if( !Ar.IsPersistent() )
	{
		Ar << InfluenceIndex;
		Ar << RetailUnknown114;
		Ar << LODChunks[0]; // FMeshLODChunk fixed-size array.
		Ar << LODChunks[1];
		Ar << LODChunks[2];
		Ar << LODChunks[3];
		Ar << RefBasesInverse;
		Ar << InfluenceIndex;
	}
	unguardobj;
}

UClass* USkeletalMesh::MeshGetInstanceClass()
{
	return USkeletalMeshInstance::StaticClass();
}

/*-----------------------------------------------------------------------------
	USkeletalMeshInstance: the animation handle queries (a handle is a
	FMeshAnimSeq).
-----------------------------------------------------------------------------*/

// (Stock 0x1042cec0 on.)
FName USkeletalMeshInstance::AnimGetName( HMeshAnim InAnim )
{
	return InAnim ? ((FMeshAnimSeq*)InAnim)->Name : FName(NAME_None);
}
FLOAT USkeletalMeshInstance::AnimGetFrameCount( HMeshAnim InAnim )
{
	return InAnim ? ((FMeshAnimSeq*)InAnim)->NumFrames : 0.f;
}
FLOAT USkeletalMeshInstance::AnimGetRate( HMeshAnim InAnim )
{
	return InAnim ? ((FMeshAnimSeq*)InAnim)->Rate : 0.f;
}
INT USkeletalMeshInstance::AnimGetNotifyCount( HMeshAnim InAnim )
{
	return InAnim ? ((FMeshAnimSeq*)InAnim)->Notifys.Num() : 0;
}
// (Stock 0x1042e970, 0x1042e990, 0x1042e9c0.)
FLOAT USkeletalMeshInstance::AnimGetNotifyTime( HMeshAnim InAnim, INT InNotifyIndex )
{
	return InAnim ? ((FMeshAnimSeq*)InAnim)->Notifys(InNotifyIndex).Time : 0.f;
}
const TCHAR* USkeletalMeshInstance::AnimGetNotifyText( HMeshAnim InAnim, INT InNotifyIndex )
{
	return InAnim ? *((FMeshAnimSeq*)InAnim)->Notifys(InNotifyIndex).Function : NULL;
}
FName USkeletalMeshInstance::AnimGetNotifyFunction( HMeshAnim InAnim, INT InNotifyIndex )
{
	return InAnim ? ((FMeshAnimSeq*)InAnim)->Notifys(InNotifyIndex).Function : FName(NAME_None);
}
// (Stock 0x10470bf0, 0x10430f40: the first group, and membership of any.)
FName USkeletalMeshInstance::AnimGetGroup( HMeshAnim InAnim )
{
	FMeshAnimSeq* Seq = (FMeshAnimSeq*)InAnim;
	return (Seq && Seq->Groups.Num()) ? Seq->Groups(0) : FName(NAME_None);
}
UBOOL USkeletalMeshInstance::AnimIsInGroup( HMeshAnim InAnim, FName Group )
{
	FMeshAnimSeq* Seq = (FMeshAnimSeq*)InAnim;
	return Seq && Seq->Groups.FindItemIndex(Group)!=INDEX_NONE;
}
// (Stock 0x1042d0f0-ish, 12 bytes.)
INT USkeletalMeshInstance::GetAnimChannelCount()
{
	return Blends.Num();
}
// The mesh's own box and sphere (UPrimitive's members). (Stock 0x1042cf50, 0x1042cf80. The mesh's functions of
// the same name ask the instance, so these must not ask the mesh's functions back.)
FBox USkeletalMeshInstance::GetRenderBoundingBox( const AActor* Owner )
{
	return GetMesh()->BoundingBox;
}
FSphere USkeletalMeshInstance::GetRenderBoundingSphere( const AActor* Owner )
{
	return GetMesh()->BoundingSphere;
}

// (Stock 0x10438520.)
void USkeletalMeshInstance::Serialize( FArchive& Ar )
{
	Super::Serialize( Ar );
	if( !Ar.IsPersistent() )
	{
		Ar << Blends << Scalers << Directors;
		Ar << LastLodFactor;
		Ar << AnimLinkups;
		Ar << CachedOrientations << CachedPositions << CachedLinks;
		Ar << DebugPivots << DebugParents << RetailUnknown25c;
		Ar << SpaceBases << RetailUnknown27c;
	}
}

// (Stock 0x1042ce90. The call it makes first - Epic's KTermSkeletonKarma - is an empty function in the retail
// game: Karma ragdolls of skeletal meshes are gone, Golem has its own.)
void USkeletalMeshInstance::Destroy()
{
	Super::Destroy();
}

// (Stock 0x1042ce70: for an actor in PHYS_KarmaRagDoll it calls the same kind of empty function - Epic's
// KInitSkeletonKarma - first.)
void USkeletalMeshInstance::PostLoad()
{
	Super::PostLoad();
}

/*-----------------------------------------------------------------------------
	Not ported yet.
-----------------------------------------------------------------------------*/

// !!NOT PORTED: stock 0x1042ec40, 1187 bytes.
UBOOL USkeletalMeshInstance::UpdateAnimation( FLOAT DeltaSeconds )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::UpdateAnimation") );
	return 0;
}

// !!NOT PORTED: stock 0x10438680, 1859 bytes.
UBOOL USkeletalMeshInstance::PlayAnim( INT Channel,FName SequenceName, FLOAT InRate, FLOAT InTweenTime, UBOOL InLooping )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::PlayAnim") );
	return 0;
}

// !!NOT PORTED: stock 0x1042e7d0, 190 bytes.
UBOOL USkeletalMeshInstance::SetBlendParams( INT Channel, FLOAT BlendAlpha, FLOAT InTime, FLOAT OutTime, FName StartBoneName )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::SetBlendParams") );
	return 0;
}

// !!NOT PORTED: stock 0x10432480, 79 bytes.
UBOOL USkeletalMeshInstance::SetSkelAnim( UMeshAnimation* NewAnimation )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::SetSkelAnim") );
	return 0;
}

// !!NOT PORTED: stock 0x10438e00, 31 bytes.
void USkeletalMeshInstance::ClearSkelAnims()
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::ClearSkelAnims") );
}

// !!NOT PORTED: stock 0x104324d0, 115 bytes.
INT USkeletalMeshInstance::GetAnimCount()
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::GetAnimCount") );
	return 0;
}

// !!NOT PORTED: stock 0x1042e920, 79 bytes.
HMeshAnim USkeletalMeshInstance::GetAnimIndexed( INT InIndex )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::GetAnimIndexed") );
	return NULL;
}

// !!NOT PORTED: stock 0x10432550, 203 bytes.
HMeshAnim USkeletalMeshInstance::GetAnimNamed( FName InName )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::GetAnimNamed") );
	return NULL;
}

// !!NOT PORTED: stock 0x10432620, 129 bytes.
UMeshAnimation* USkeletalMeshInstance::FindAnimObjectForSequence( FName SeqName )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::FindAnimObjectForSequence") );
	return NULL;
}

// !!NOT PORTED: stock 0x104326b0, 163 bytes.
UBOOL USkeletalMeshInstance::AnimForcePose( FName SeqName, FLOAT AnimFrame, INT Channel )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::AnimForcePose") );
	return 0;
}

// !!NOT PORTED: stock 0x1042e890, 137 bytes.
UMeshAnimation* USkeletalMeshInstance::CurrentSkelAnim( INT Channel )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::CurrentSkelAnim") );
	return NULL;
}

// !!NOT PORTED: stock 0x1042dd60, 138 bytes.
UBOOL USkeletalMeshInstance::IsAnimating( INT Channel )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::IsAnimating") );
	return 0;
}

// !!NOT PORTED: stock 0x1042ddf0, 70 bytes.
UBOOL USkeletalMeshInstance::StopAnimating()
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::StopAnimating") );
	return 0;
}

// !!NOT PORTED: stock 0x1042de40, 152 bytes.
UBOOL USkeletalMeshInstance::IsAnimTweening( INT Channel )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::IsAnimTweening") );
	return 0;
}

// !!NOT PORTED: stock 0x1042df10, 117 bytes.
UBOOL USkeletalMeshInstance::IsAnimLooping( INT Channel )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::IsAnimLooping") );
	return 0;
}

// !!NOT PORTED: stock 0x1042dfc0, 134 bytes.
UBOOL USkeletalMeshInstance::IsAnimPastLastFrame( INT Channel )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::IsAnimPastLastFrame") );
	return 0;
}

// !!NOT PORTED: stock 0x1042e080, 126 bytes.
UBOOL USkeletalMeshInstance::AnimStopLooping( INT Channel )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::AnimStopLooping") );
	return 0;
}

// !!NOT PORTED: stock 0x1042e130, 135 bytes.
FName USkeletalMeshInstance::GetActiveAnimSequence( INT Channel )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::GetActiveAnimSequence") );
	return NAME_None;
}

// !!NOT PORTED: stock 0x1042e1f0, 121 bytes.
FLOAT USkeletalMeshInstance::GetActiveAnimRate( INT Channel )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::GetActiveAnimRate") );
	return 0.f;
}

// !!NOT PORTED: stock 0x1042e2a0, 121 bytes.
FLOAT USkeletalMeshInstance::GetActiveAnimFrame( INT Channel )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::GetActiveAnimFrame") );
	return 0.f;
}

// !!NOT PORTED: stock address not found by name.
UMaterial* USkeletalMeshInstance::GetTexture( INT Count, AActor* Owner )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::GetTexture") );
	return NULL;
}

// !!NOT PORTED: stock 0x10433d70, 7073 bytes.
void USkeletalMeshInstance::GetFrame( AActor* Owner, FLevelSceneNode* SceneNode, FVector* ResultVerts, INT Size, INT& LODRequest, DWORD TaskFlag )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::GetFrame") );
}

// !!NOT PORTED: stock 0x10438e20, 212 bytes.
void USkeletalMeshInstance::GetMeshVerts( AActor* Owner, FVector* ResultVerts, INT Size, INT& LODRequest )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::GetMeshVerts") );
}

// !!NOT PORTED: stock 0x1042fb50, 1295 bytes.
FMatrix USkeletalMeshInstance::MeshToWorld()
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::MeshToWorld") );
	return FMatrix::Identity;
}

// !!NOT PORTED: stock 0x10435dc0, 8599 bytes.
void USkeletalMeshInstance::Render( FDynamicActor* Owner,FLevelSceneNode* SceneNode,TList<FDynamicLight*>* Lights,FRenderInterface* RI )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::Render") );
}

// !!NOT PORTED: stock 0x1042ea00, 512 bytes.
void USkeletalMeshInstance::MeshBuildBounds()
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::MeshBuildBounds") );
}

// !!NOT PORTED: stock 0x1042dbe0, 209 bytes.
void USkeletalMeshInstance::SetScale( FVector NewScale )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::SetScale") );
}

// !!NOT PORTED: stock 0x1042f1e0, 1374 bytes.
FCoords USkeletalMeshInstance::GetBoneCoords( DWORD BoneIdx )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::GetBoneCoords") );
	return GMath.UnitCoords;
}

// !!NOT PORTED: stock 0x1042f8a0, 214 bytes.
FCoords USkeletalMeshInstance::GetTagCoords( FName TagAlias )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::GetTagCoords") );
	return GMath.UnitCoords;
}

// !!NOT PORTED: stock 0x1042f740, 236 bytes.
FRotator USkeletalMeshInstance::GetBoneRotation( FName BoneName, INT Space )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::GetBoneRotation") );
	return FRotator(0,0,0);
}

// !!NOT PORTED: stock 0x1042f830, 101 bytes.
FRotator USkeletalMeshInstance::GetBoneRotation( DWORD BoneIdx, INT Space )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::GetBoneRotation") );
	return FRotator(0,0,0);
}

// !!NOT PORTED: stock 0x1042d000, 83 bytes.
FRotator USkeletalMeshInstance::GetRootRotation()
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::GetRootRotation") );
	return FRotator(0,0,0);
}

// !!NOT PORTED: stock 0x1042cfa0, 83 bytes.
FVector USkeletalMeshInstance::GetRootLocation()
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::GetRootLocation") );
	return FVector(0,0,0);
}

// !!NOT PORTED: stock 0x1042d060, 143 bytes.
FRotator USkeletalMeshInstance::GetRootRotationDelta()
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::GetRootRotationDelta") );
	return FRotator(0,0,0);
}

// !!NOT PORTED: stock 0x1042f980, 228 bytes.
FVector USkeletalMeshInstance::GetRootLocationDelta()
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::GetRootLocationDelta") );
	return FVector(0,0,0);
}

// !!NOT PORTED: stock 0x1042d120, 490 bytes.
UBOOL USkeletalMeshInstance::LockRootMotion( INT Lock )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::LockRootMotion") );
	return 0;
}

// !!NOT PORTED: stock 0x1042faa0, 124 bytes.
UBOOL USkeletalMeshInstance::EnableChannelNotify( INT Channel, INT Switch )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::EnableChannelNotify") );
	return 0;
}

// !!NOT PORTED: stock 0x1042dae0, 244 bytes.
INT USkeletalMeshInstance::MatchRefBone( FName StartBoneName )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::MatchRefBone") );
	return -1;
}

// !!NOT PORTED: stock 0x1042dcf0, 98 bytes.
UBOOL USkeletalMeshInstance::ValidateAnimChannel( INT TestChannel )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::ValidateAnimChannel") );
	return 0;
}

// !!NOT PORTED: stock 0x1042e350, 326 bytes.
UBOOL USkeletalMeshInstance::SetBoneScale( INT Slot, FLOAT BoneScale, FName BoneName )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::SetBoneScale") );
	return 0;
}

// !!NOT PORTED: stock 0x1042e4d0, 226 bytes.
UBOOL USkeletalMeshInstance::SetBoneLocation( FName BoneName, FVector BoneTrans, FLOAT Alpha )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::SetBoneLocation") );
	return 0;
}

// !!NOT PORTED: stock 0x1042e5c0, 238 bytes.
UBOOL USkeletalMeshInstance::SetBoneRotation( FName BoneName, FRotator BoneTurn, INT Space, FLOAT Alpha )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::SetBoneRotation") );
	return 0;
}

// !!NOT PORTED: stock 0x1042e6b0, 274 bytes.
UBOOL USkeletalMeshInstance::SetBoneDirection( FName BoneName, FRotator BoneTurn, FVector BoneTrans, FLOAT Alpha )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::SetBoneDirection") );
	return 0;
}

// !!NOT PORTED: stock 0x10430170, 104 bytes.
void USkeletalMeshInstance::SetAnimRate( INT Channel, FLOAT NewRate )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::SetAnimRate") );
}

// !!NOT PORTED: stock 0x10430210, 99 bytes.
void USkeletalMeshInstance::ForceAnimRate( INT Channel, FLOAT NewRate )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::ForceAnimRate") );
}

// !!NOT PORTED: stock 0x10430380, 121 bytes.
FLOAT USkeletalMeshInstance::GetBlendAlpha( INT Channel )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::GetBlendAlpha") );
	return 0.f;
}

// !!NOT PORTED: stock 0x104302b0, 148 bytes.
void USkeletalMeshInstance::SetBlendAlpha( INT Channel, FLOAT NewAlpha )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::SetBlendAlpha") );
}

// !!NOT PORTED: stock 0x104304d0, 121 bytes.
FLOAT USkeletalMeshInstance::GetAnimFrame( INT Channel )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::GetAnimFrame") );
	return 0.f;
}

// !!NOT PORTED: stock 0x10430430, 99 bytes.
void USkeletalMeshInstance::SetAnimFrame( INT Channel, FLOAT NewFrame )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::SetAnimFrame") );
}

// !!NOT PORTED: stock 0x10430060, 223 bytes.
void USkeletalMeshInstance::CopyAnimation( INT SrcChannel, INT DestChannel )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::CopyAnimation") );
}

// !!NOT PORTED: stock 0x10430580, 155 bytes.
void USkeletalMeshInstance::UpdateBlendAlpha( INT Channel, FLOAT GoalAlpha, FLOAT StepSize )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::UpdateBlendAlpha") );
}

// !!NOT PORTED: stock 0x10430740, 135 bytes.
FName USkeletalMeshInstance::GetAnimSequence( INT Channel )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::GetAnimSequence") );
	return NAME_None;
}

// !!NOT PORTED: stock 0x10430650, 182 bytes.
void USkeletalMeshInstance::SetAnimSequence( INT Channel, FName NewSeq )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::SetAnimSequence") );
}

// !!NOT PORTED: stock 0x10430800, 133 bytes.
void USkeletalMeshInstance::BlendToAlpha( INT Channel, FLOAT DestAlpha, FLOAT TimeInterval )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMeshInstance::BlendToAlpha") );
}

// !!NOT PORTED: stock 0x10435c40, 326 bytes.
INT USkeletalMesh::RenderPreProcess()
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMesh::RenderPreProcess") );
	return 0;
}

// The instance's, as for vertex meshes (one function in the stock DLL: 0x1046fde0).
FBox USkeletalMesh::GetRenderBoundingBox( const AActor* Owner )
{
	return MeshGetInstance(Owner)->GetRenderBoundingBox( Owner );
}

// (Stock 0x1046fe10.)
FSphere USkeletalMesh::GetRenderBoundingSphere( const AActor* Owner )
{
	return MeshGetInstance(Owner)->GetRenderBoundingSphere( Owner );
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
