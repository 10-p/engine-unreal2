/*=============================================================================
	UnSkeletalMesh.cpp: the retail Unreal II's skeletal mesh (build 829's).

	Legacy in the retail game: it ships no skeletal meshes (its characters,
	creatures and weapons are Golem meshes, UnLegendMesh.cpp), so nothing of
	this file runs in it. The classes have the stock layout, table and exports,
	and every function is written from the stock code (each with its stock
	address): the animation channels, the bone controllers, the pose, the
	software skinning and the rendering of build 829 - older than UT2003's
	(Epic's source of that is the closest guide): linked animation objects
	with bone links of their own, notifies as script functions, no LOD models,
	no skin stream, no mesh-space blending, no animation that follows its owner's pose.
	XMP's implementation (Epic's later skeletal system) is not the retail one
	and is gone; it is in the repository's history.
=============================================================================*/

#include "EnginePrivate.h"

IMPLEMENT_CLASS(USkeletalMesh);
IMPLEMENT_CLASS(USkeletalMeshInstance);

// Local functions of the stock code (not exported), written further down.
static void ComputeSkinVerts( FLevelSceneNode* SceneNode, USkeletalMesh* Mesh, USkeletalMeshInstance* MInst, void* Destination, INT Size, INT& LODRequest, DWORD TaskFlag );	// 0x104332c0
static void DrawStat( UCanvas* Canvas, FColor Color, INT X, const TCHAR* Format, ... );	// 0x1042d340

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
		Ar << NormalPoints;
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
	guard(USkeletalMeshInstance::Serialize);
	Super::Serialize( Ar );
	if( !Ar.IsPersistent() )
	{
		Ar << Blends << Scalers << Directors;
		Ar << CurrentLODVerts;
		Ar << SectionLODs;
		Ar << CachedOrientations << CachedPositions << CachedLinks;
		Ar << DebugPivots << DebugParents << DebugInfluences;
		Ar << SpaceBases << CachedSpaceBases;
	}
	unguard;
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
	Local helpers of the stock code.
-----------------------------------------------------------------------------*/

// The statistics the stock code counts into: it reaches them through the scene node's viewport each time.
#define SKEL_RENDER_STATS (SceneNode->Viewport->Actor->XLevel->Engine->Stats)

// One bone's rotation and position from one channel, blended in GetFrame (the stock's 0x28-byte items).
struct Twitch
{
	FQuat   Rot;
	FVector Pos;
	INT     Bone;
	INT     Channel;
	DWORD   Flags;		// (never set by the retail code)
};

// Bone states during GetFrame.
enum EBoneBlendFlags
{
	BBONE_RefPose    = 0,	// Bone wants to be initialized from the reference skeletal pose.
	BBONE_Normal     = 1,	// Properly assigned with rotation/translation.
	BBONE_CachedPose = 2,	// Bone wants to be initialized from the cached previous pose.
};

// The retail Core's SlerpQuat, of which the stock Engine has an out-of-line copy (0x1042d510): no alignment, and the
// first quaternion itself when the two are (nearly) equal. (Our UnMath.h has XMP's, which aligns the quaternions and
// blends linearly near 1.)
static FQuat RetailSlerpQuat( const FQuat& quat1, const FQuat& quat2, FLOAT slerp )
{
	FQuat result;
	FLOAT cosom = quat1.X*quat2.X + quat1.Y*quat2.Y + quat1.Z*quat2.Z + quat1.W*quat2.W;
	if( cosom < 0.99999999f )
	{
		FLOAT omega  = appAcos(cosom);
		FLOAT sininv = 1.f/appSin(omega);
		FLOAT scale0 = appSin((1.f - slerp) * omega) * sininv;
		FLOAT scale1 = appSin(slerp * omega) * sininv;
		result.X = scale0 * quat1.X + scale1 * quat2.X;
		result.Y = scale0 * quat1.Y + scale1 * quat2.Y;
		result.Z = scale0 * quat1.Z + scale1 * quat2.Z;
		result.W = scale0 * quat1.W + scale1 * quat2.W;
		return result;
	}
	return quat1;
}

// A bone's coordinate system from its rotation and position the way the stock code builds it: through a matrix
// (FQuaternionMatrix, out of line at 0x1042d640, with the position as its last row; then FMatrix::Coords).
static FCoords QuatPosCoords( const FQuat& Q, const FVector& P )
{
	FMatrix M = FQuaternionMatrix( Q );
	M.M[3][0] = P.X;
	M.M[3][1] = P.Y;
	M.M[3][2] = P.Z;
	M.M[3][3] = 0.f;
	return M.Coords();
}

// (Stock 0x1042d340.) One line of animation statistics on the canvas.
static void DrawStat( UCanvas* Canvas, FColor Color, INT X, const TCHAR* Format, ... )
{
	guard(USkeletalMesh.cpp DrawStat);
	TCHAR TempStr[4096];
	GET_VARARGS( TempStr, ARRAY_COUNT(TempStr), Format, Format );
	Canvas->CurX  = X;
	Canvas->Color = Color;
	Canvas->WrappedPrintf( Canvas->SmallFont, 0, TempStr );
	Canvas->CurY -= 4;
	unguard;
}

// (Stock 0x10430e10.) Links the mesh's bones by name to an animation's tracks.
static INT LinkAnimBonesToMesh( USkeletalMesh* Mesh, const UMeshAnimation* MeshAnim, TArray<INT>& CachedLinks )
{
	INT LinksFound = 0;
	CachedLinks.Empty();
	CachedLinks.Add( Mesh->RefSkeleton.Num() );

	for( INT p=0; p<Mesh->RefSkeleton.Num(); p++ )
	{
		CachedLinks(p) = -1;
		for( INT b=0; b<MeshAnim->RefBones.Num(); b++ )
		{
			if( Mesh->RefSkeleton(p).Name == MeshAnim->RefBones(b).Name )
			{
				CachedLinks(p) = b;
				LinksFound++;
				break;
			}
		}
	}
	if( LinksFound == 0 )
	{
		debugf( TEXT("Warning: Unable to match any animation tracks from [%s] to skeletal mesh [%s]."), MeshAnim->GetName(), Mesh->GetName() );
	}
	return LinksFound;
}

// (Stock 0x10430f70.) A track's interpolated rotation and position at a time. Build 829's: a linear key search only,
// no early out, and wrap handling for the root track when only the root is evaluated.
static void GetTrackRotPos( const MotionChunk* ThisMove, INT Bone, FLOAT Time, FQuat& OutRot, FVector& OutPos, USkeletalMeshInstance* Inst, INT bRootTrafoOnly )
{
	AnalogTrack& Track = (AnalogTrack&) ThisMove->AnimTracks( Bone );

	INT KeyA = -1, KeyB;
	UBOOL WrapTime = 0;
	for( INT t=1; t<Track.KeyTime.Num(); t++ )
	{
		if( Time < Track.KeyTime(t) )
		{
			KeyA = t-1;
			break;
		}
	}
	if( KeyA == -1 && Time < ThisMove->TrackTime )
		KeyA = Track.KeyTime.Num()-1;

	// KeyB.
	UBOOL Wrap;
	if( KeyA < Track.KeyTime.Num()-1 )
	{
		KeyB = KeyA+1;
		Wrap = 0;
	}
	else
	{
		KeyB = 0;
		Wrap = 1;
	}
	if( Track.KeyTime.Num() == 1 )
	{
		KeyA = 0;
		KeyB = 0;
	}

	if( bRootTrafoOnly )
	{
		WrapTime = ( Time < Inst->PrevFrame );
		Inst->PrevFrame = Time;
	}

	FLOAT IntervalSize = Wrap ? ThisMove->TrackTime - Track.KeyTime(KeyA) : Abs( Track.KeyTime(KeyB) - Track.KeyTime(KeyA) );
	FLOAT KeyAlpha = (IntervalSize > 0.0001f) ? (Time - Track.KeyTime(KeyA)) / IntervalSize : 1.0f;

	FQuat Quat1 = Track.KeyQuat(KeyA);
	FQuat Quat2 = Track.KeyQuat(KeyB);

	// Schedule re-locking to help append root translations over loop.
	if( bRootTrafoOnly && WrapTime )
		Inst->bRelockRoot = 1;

	if( Wrap )
		AlignFQuatWith( Quat2, Quat1 );

	if( bRootTrafoOnly )
	{
		if( Wrap )
		{
			Quat2 = Track.KeyQuat(Track.KeyQuat.Num()-1);
			AlignFQuatWith( Quat2, Quat1 );
		}
		else if( WrapTime ) // Both keys must have wrapped.
		{
			Quat1 = Track.KeyQuat(Track.KeyQuat.Num()-1);
			Quat2 = Track.KeyQuat(Track.KeyQuat.Num()-1);
			AlignFQuatWith( Quat2, Quat1 );
		}
	}

	OutRot = RetailSlerpQuat( Quat1, Quat2, KeyAlpha );
	OutRot.Normalize();

	// Lerp the positions - default case: single position.
	if( Track.KeyPos.Num() < 2 )
	{
		OutPos = Track.KeyPos(0);
		return;
	}
	FVector ThisPos1 = Track.KeyPos(KeyA);
	FVector ThisPos2 = Track.KeyPos(KeyB);
	if( bRootTrafoOnly )
	{
		if( Wrap )
		{
			ThisPos2 += Track.KeyPos(Track.KeyPos.Num()-1) - Track.KeyPos(0);	// Don't jump back; keep the start-end position delta.
		}
		else if( WrapTime ) // Both keys must have wrapped.
		{
			ThisPos1 += Track.KeyPos(Track.KeyPos.Num()-1) - Track.KeyPos(0);
			ThisPos2 += Track.KeyPos(Track.KeyPos.Num()-1) - Track.KeyPos(0);
		}
	}
	OutPos = ThisPos1 + (ThisPos2 - ThisPos1)*KeyAlpha;
}

/*-----------------------------------------------------------------------------
	USkeletalMeshInstance: animation.
-----------------------------------------------------------------------------*/

// (Stock 0x1042ec40.) Moves all channels forward and calls the notifies of their sequences. Build 829's: no
// bAnimByOwner hand-off; notifies are script functions called by name; channel 0 is replicated.
UBOOL USkeletalMeshInstance::UpdateAnimation( FLOAT DeltaSeconds )
{
	guard(UpdateAnimation);

	SetStatus( MINST_InUse );
	bRootTrafoStale = 1;

	// Verify instance validity.
	if( !( GetStatus() & MINST_DeleteMe ) )
	{
		// Ticking of all channels.
		for( INT channel=0; channel<Blends.Num(); channel++ )
		{
			MeshAnimChannel* Blend = &Blends( channel );
			FLOAT WorkSeconds = DeltaSeconds;
			INT Iterations = 0;

			// Update blend-to-target alpha.
			if( Blend->bTimedBlend && (Blend->MeshAnimIndex > -1) && (DeltaSeconds > 0.0f) )
			{
				// Timed blend: proceed from current alpha to Blend->BlendTargetAlpha over Blend->BlendTargetInterval.
				FLOAT TimeDelta = Min( 1.0f, DeltaSeconds / Blend->BlendTargetInterval );
				Blend->BlendAlpha += (Blend->BlendTargetAlpha - Blend->BlendAlpha) * TimeDelta;
				Blend->BlendTargetInterval = Max( Blend->BlendTargetInterval - DeltaSeconds, 0.f );
				// Done with target-alpha blending?
				if( Blend->BlendTargetInterval == 0.f )
					Blend->bTimedBlend = false;
			}

			while
			(	(Blend->MeshAnimIndex > -1)
			&&	OurActor->IsAnimating(channel)
			&&	(WorkSeconds > 0.0f)
			&&	(++Iterations <= 4) )
			{
				// Remember the old frame.
				FLOAT OldAnimFrame = Blend->AnimFrame;

				// Update animation, and possibly overflow it.
				if( Blend->AnimFrame >= 0.0f )
				{
					// Update regular or velocity-scaled animation.
					if( Blend->AnimRate >= 0.0f )
						Blend->AnimFrame += Blend->AnimRate * WorkSeconds;
					else
						Blend->AnimFrame += ::Max( 0.3f, OurActor->Velocity.Size() * -Blend->AnimRate ) * WorkSeconds;

					// Handle all animation sequence notifys.
					if( Blend->bAnimNotify && OurActor->Mesh && !Blend->bNotifyIgnore )
					{
						HMeshAnim Seq = GetAnimNamed( Blend->AnimSequence );
						if( Seq )
						{
							FLOAT BestElapsedFrames = 100000.0f;
							INT BestNotifyIdx = -1;
							for( INT i=0; i<AnimGetNotifyCount(Seq); i++ )
							{
								FLOAT NotifyTime = AnimGetNotifyTime( Seq, i );
								if( OldAnimFrame < NotifyTime && Blend->AnimFrame >= NotifyTime )
								{
									FLOAT ElapsedFrames = NotifyTime - OldAnimFrame;
									if( BestNotifyIdx == -1 || ElapsedFrames < BestElapsedFrames )
									{
										BestElapsedFrames = ElapsedFrames;
										BestNotifyIdx     = i;
									}
								}
							}
							if( BestNotifyIdx >= 0 )
							{
								// Update workseconds: remaining stretch of seconds we're still evaluating.
								WorkSeconds = WorkSeconds * ( Blend->AnimFrame - AnimGetNotifyTime( Seq, BestNotifyIdx ) ) / (Blend->AnimFrame - OldAnimFrame);

								// Enter script with an intermediate animframe - the actual notify time.
								Blend->AnimFrame = AnimGetNotifyTime( Seq, BestNotifyIdx );

								UFunction* Function = OurActor->FindFunction( AnimGetNotifyFunction( Seq, BestNotifyIdx ) );
								if( Function )
								{
									LastNotifyStage = channel;
									OurActor->ProcessEvent( Function, NULL );
								}
								continue;
							}
						}
					}

					// Handle end of animation sequence.
					if( Blend->AnimFrame < Blend->AnimLast )
					{
						// We have finished the animation updating for this tick.
						break;
					}
					else if( Blend->bAnimLoop )
					{
						if( Blend->AnimFrame < 1.0f )
						{
							// Still looping.
							WorkSeconds = 0.0f;
						}
						else
						{
							// Just passed end, so loop it.
							WorkSeconds = WorkSeconds * (Blend->AnimFrame - 1.0f) / (Blend->AnimFrame - OldAnimFrame);
							Blend->AnimFrame = 0.0f;
						}
						if( OldAnimFrame < Blend->AnimLast )
						{
							LastAnimEndStage = channel;
							if( !Blend->bNotifyIgnore )
								OurActor->NotifyAnimEnd( channel );
						}
					}
					else
					{
						// Just passed end-minus-one frame, not-looping.
						WorkSeconds = WorkSeconds * (Blend->AnimFrame - Blend->AnimLast) / (Blend->AnimFrame - OldAnimFrame);
						Blend->AnimFrame = Blend->AnimLast;
						LastAnimEndStage = channel;
						if( !Blend->bNotifyIgnore && (Blend->AnimRate > 0.0f) ) // No notifies for zero animrate either.
						{
							Blend->AnimRate = 0.0f;
							OurActor->NotifyAnimEnd( LastAnimEndStage );
						}
						else
						{
							Blend->AnimRate = 0.0f;
						}
					}
				}
				else
				{
					// Update tweening.
					Blend->AnimFrame += Blend->TweenRate * WorkSeconds;
					if( Blend->AnimFrame >= 0.0f )
					{
						// Finished tweening.
						WorkSeconds = WorkSeconds * (Blend->AnimFrame - 0.0f) / (Blend->AnimFrame - OldAnimFrame);
						Blend->AnimFrame = 0.0f;
						if( Blend->AnimRate == 0.0f )
						{
							LastAnimEndStage = channel;
							if( !Blend->bNotifyIgnore )
								OurActor->NotifyAnimEnd( channel );
						}
					}
					else
					{
						// Still tweening. Done with this channel's update.
						break;
					}
				}
			}

			if( channel == 0 )
			{
				OurActor->ReplicateAnim( 0, Blend->AnimSequence, Blend->AnimRate, Blend->AnimFrame, Blend->TweenRate, Blend->AnimLast, Blend->bAnimLoop );
			}
		}
	}

	// Check deletion status.
	if( GetStatus() & MINST_DeleteMe )
		delete this;
	else
		SetStatus( 0 );
	return 1;
	unguard;
}

// (Stock 0x10438680.) Starts a sequence on a channel: played once (rate > 0), looped, or tweened to (rate 0).
UBOOL USkeletalMeshInstance::PlayAnim( INT Channel,FName SequenceName, FLOAT InRate, FLOAT InTweenTime, UBOOL InLooping )
{
	guard(USkeletalMeshInstance::PlayAnim);

	if( (Channel < 0) || !ValidateAnimChannel( Channel ) )
	{
		debugf( TEXT("Invalid active channel: [%i] for MeshInstance [%s]"), Channel, GetName() );
		return 0;
	}

	HMeshAnim InAnim = GetAnimNamed( SequenceName );
	if( !InAnim )
	{
		debugf( TEXT("PlayAnim: Sequence '%s' not found for mesh '%s'"), *SequenceName, OurMesh->GetName() );
		return 0;
	}

	if( !GetActor() )
		return 0;

	MeshAnimChannel* Blend = &Blends( Channel );
	UMeshAnimation* OurAnimObj = FindAnimObjectForSequence( SequenceName );
	if( !OurAnimObj )
	{
		debugf( TEXT("No animation object found which contains sequence [%s]"), *SequenceName );
		return 0;
	}
	Blend->MeshAnimIndex = AnimObjects.FindItemIndex( OurAnimObj );

	// Regular LoopAnim.
	if( InLooping )
	{
		FLOAT SeqFrameCount = AnimGetFrameCount( InAnim );
		if( SeqFrameCount <= 0.f ) // Valid frame count ?
			return 0;

		FLOAT SeqRate = AnimGetRate( InAnim );
		if( (Blend->AnimSequence == SequenceName) && Blend->bAnimLoop && OurActor->IsAnimating(Channel) )
		{
			Blend->bAnimFinished = 0;
			Blend->OrigRate      = SeqRate / SeqFrameCount;
			Blend->AnimRate      = InRate * Blend->OrigRate;
			Blend->OldAnimRate   = Blend->AnimRate;
			return 1;
		}

		Blend->AnimSequence  = SequenceName;
		Blend->OrigRate      = SeqRate / SeqFrameCount;
		Blend->AnimRate      = InRate * Blend->OrigRate;
		Blend->AnimLast      = 1.0f - 1.0f / SeqFrameCount;
		Blend->bAnimNotify   = AnimGetNotifyCount( InAnim ) != 0;
		Blend->bAnimFinished = 0;
		Blend->bAnimLoop     = 1;
		if( Blend->AnimLast == 0.0f )
		{
			Blend->bAnimNotify = 0;
			Blend->OldAnimRate = 0;
			if( InTweenTime > 0.0f )
				Blend->TweenRate = 1.0f / InTweenTime;
			else
				Blend->TweenRate = 10.0f; //tween in 0.1 sec
			Blend->AnimFrame = -1.0f/SeqFrameCount;
			Blend->AnimRate  = 0;
		}
		else if( InTweenTime > 0.0f )
		{
			Blend->TweenRate = 1.0f / (InTweenTime * SeqFrameCount);
			Blend->AnimFrame = -1.0f/SeqFrameCount;
		}
		else if( InTweenTime == -1.0f )
		{
			Blend->AnimFrame = -1.0f/SeqFrameCount;
			if( Blend->OldAnimRate > 0 )
				Blend->TweenRate = Blend->OldAnimRate;
			else if( Blend->OldAnimRate < 0 ) //was velocity based looping
				Blend->TweenRate = ::Max( 0.5f * Blend->AnimRate, -1 * OurActor->Velocity.Size() * Blend->OldAnimRate );
			else
				Blend->TweenRate = 1.0f/(0.025f * SeqFrameCount);
		}
		else
		{
			Blend->TweenRate = 0.0f;
			Blend->AnimFrame = 0.0001f;
		}
		Blend->OldAnimRate = Blend->AnimRate;
		return 1;
	}

	// Regular PlayAnim.
	if( InRate > 0.f )
	{
		if( Blend->AnimSequence == NAME_None )
			InTweenTime = 0.0f;

		FLOAT SeqFrameCount = AnimGetFrameCount( InAnim );
		if( SeqFrameCount <= 0.f ) // Valid frame count ?
			return 0;
		Blend->AnimSequence  = SequenceName;
		Blend->OrigRate      = AnimGetRate( InAnim ) / SeqFrameCount;
		Blend->AnimRate      = InRate * Blend->OrigRate;
		Blend->AnimLast      = 1.0f - 1.0f / SeqFrameCount; // AnimFrame at the last frame.
		Blend->bAnimNotify   = AnimGetNotifyCount( InAnim ) != 0;
		Blend->bAnimFinished = 0;
		Blend->bAnimLoop     = 0;
		if( Blend->AnimLast == 0.0f )
		{
			Blend->bAnimNotify = 0;
			Blend->OldAnimRate = 0.0f;
			if( InTweenTime > 0.0f )
				Blend->TweenRate = 1.0f / InTweenTime;
			else
				Blend->TweenRate = 10.0f; //tween in 0.1 sec
			Blend->AnimFrame = -1.0f/SeqFrameCount;
			Blend->AnimRate  = 0.f;
		}
		else if( InTweenTime > 0.0f )
		{
			Blend->TweenRate = 1.0f / (InTweenTime * SeqFrameCount);
			Blend->AnimFrame = -1.0f/SeqFrameCount;
		}
		else if( InTweenTime == -1.0f )
		{
			Blend->AnimFrame = -1.0f/SeqFrameCount;
			if( Blend->OldAnimRate > 0.0f )
				Blend->TweenRate = Blend->OldAnimRate;
			else if( Blend->OldAnimRate < 0.0f ) //was velocity based looping
				Blend->TweenRate = ::Max( 0.5f * Blend->AnimRate, -1 * OurActor->Velocity.Size() * Blend->OldAnimRate );
			else
				Blend->TweenRate = 1.0f/(0.025f * SeqFrameCount);
		}
		else
		{
			Blend->TweenRate = 0.0f;
			Blend->AnimFrame = 0.001f;
		}
		Blend->OldAnimRate = Blend->AnimRate;
		return 1;
	}

	// Regular TweenAnim.
	if( InRate == 0.0f )
	{
		FLOAT SeqFrameCount = AnimGetFrameCount( InAnim );
		FLOAT SeqRate = AnimGetRate( InAnim );
		if( SeqFrameCount <= 0.f ) // Valid frame count ?
			return 0;
		Blend->AnimSequence  = SequenceName;
		Blend->AnimLast      = 0.0f;
		Blend->bAnimNotify   = 0;
		Blend->bAnimFinished = 0;
		Blend->bAnimLoop     = 0;
		Blend->AnimRate      = 0.f;
		Blend->OldAnimRate   = 0.f;
		Blend->OrigRate      = SeqRate / SeqFrameCount;
		if( InTweenTime > 0.0f )
		{
			Blend->TweenRate = 1.0f/(InTweenTime * SeqFrameCount);
			Blend->AnimFrame = -1.0f/SeqFrameCount;
		}
		else
		{
			Blend->TweenRate = 0.0f;
			Blend->AnimFrame = 0.0f;
		}
		return 1;
	}

	// Unknown combination of rates and flags.
	return 0;
	unguard;
}

// (Stock 0x1042e7d0.) Retail: no bGlobalPose, and a timed blend in progress is left alone.
UBOOL USkeletalMeshInstance::SetBlendParams( INT Channel, FLOAT BlendAlpha, FLOAT InTime, FLOAT OutTime, FName StartBoneName )
{
	// Ensure the channel is allocated.
	if( !ValidateAnimChannel(Channel) )
		return 0;

	if( Channel == 0 )
	{
		debugf( TEXT("Warning: attempt to set blending parameters for base stage in meshinstance [%s]"), GetName() );
		return 0;
	}

	INT StartBone = MatchRefBone( StartBoneName );
	if( StartBone < 0 ) // Default to the rootbone.
		StartBone = 0;

	MeshAnimChannel& Blend = Blends( Channel );
	Blend.BlendAlpha   = BlendAlpha;
	Blend.BlendInTime  = Min( InTime, 1.0f );
	Blend.BlendOutTime = Min( OutTime, 1.0f );
	Blend.StartBone    = StartBone;
	return 1;
}

// (Stock 0x10432480.) Links an animation object to the instance (once); its bone links follow in GetFrame.
UBOOL USkeletalMeshInstance::SetSkelAnim( UMeshAnimation* NewAnimation )
{
	if( NewAnimation )
	{
		AnimObjects.AddUniqueItem( NewAnimation );
		if( AnimLinkups.Num() < AnimObjects.Num() )
			AnimLinkups.AddZeroed();
	}
	return 1;
}

// (Stock 0x10438e00.)
void USkeletalMeshInstance::ClearSkelAnims()
{
	AnimObjects.Empty();
	AnimLinkups.Empty();
}

// (Stock 0x104324d0.) The sequences of all linked animation objects; the mesh's default animation is linked when
// none is.
INT USkeletalMeshInstance::GetAnimCount()
{
	if( AnimObjects.Num() == 0 && ((USkeletalMesh*)GetMesh())->DefaultAnim )
		SetSkelAnim( ((USkeletalMesh*)GetMesh())->DefaultAnim );

	INT TotalSequences = 0;
	for( INT i=0; i<AnimObjects.Num(); i++ )
		TotalSequences += AnimObjects(i)->AnimSeqs.Num();
	return TotalSequences;
}

// (Stock 0x1042e920.) Only the first channel's animation object.
HMeshAnim USkeletalMeshInstance::GetAnimIndexed( INT InIndex )
{
	if( CurrentSkelAnim(0) && InIndex < CurrentSkelAnim(0)->AnimSeqs.Num() )
		return &CurrentSkelAnim(0)->AnimSeqs(InIndex);
	return NULL;
}

// (Stock 0x10432550.)
HMeshAnim USkeletalMeshInstance::GetAnimNamed( FName InName )
{
	if( AnimObjects.Num() == 0 && ((USkeletalMesh*)GetMesh())->DefaultAnim )
		SetSkelAnim( ((USkeletalMesh*)GetMesh())->DefaultAnim );

	for( INT a=0; a<AnimObjects.Num(); a++ )
	{
		if( AnimObjects(a) )
		{
			for( INT i=0; i<AnimObjects(a)->AnimSeqs.Num(); i++ )
			{
				if( InName == AnimObjects(a)->AnimSeqs(i).Name )
					return &AnimObjects(a)->AnimSeqs(i);
			}
		}
	}
	return NULL;
}

// (Stock 0x10432620.)
UMeshAnimation* USkeletalMeshInstance::FindAnimObjectForSequence( FName SeqName )
{
	if( AnimObjects.Num() == 0 && ((USkeletalMesh*)GetMesh())->DefaultAnim )
		SetSkelAnim( ((USkeletalMesh*)GetMesh())->DefaultAnim );

	// Go over all linked animations to find one containing SeqName.
	for( INT a=0; a<AnimObjects.Num(); a++ )
	{
		if( AnimObjects(a)->GetAnimSeq( SeqName ) )
			return AnimObjects(a);
	}
	return NULL;
}

// (Stock 0x104326b0.) Typically called from the editor. Retail: no delta, no notifies.
UBOOL USkeletalMeshInstance::AnimForcePose( FName SeqName, FLOAT AnimFrame, INT Channel )
{
	if( !ValidateAnimChannel( Channel ) )
		return 0;

	if( (Blends.Num() > Channel) && (Channel >= 0) )
	{
		UMeshAnimation* FoundAnimObject = FindAnimObjectForSequence( SeqName );
		if( FoundAnimObject )
		{
			Blends(Channel).MeshAnimIndex = AnimObjects.FindItemIndex( FoundAnimObject );
			Blends(Channel).AnimFrame     = AnimFrame;
			Blends(Channel).AnimSequence  = SeqName;
			return 1;
		}
	}
	else
	{
		debugf( TEXT("Invalid active channel: [%i] for MeshInstance [%s]"), Channel, GetName() );
	}
	return 0;
}

// (Stock 0x1042e890.) The animation object active on a channel; the mesh's default one otherwise.
UMeshAnimation* USkeletalMeshInstance::CurrentSkelAnim( INT Channel )
{
	if( (Channel >= 0) && (Channel < Blends.Num()) )
	{
		if( ( Blends(Channel).MeshAnimIndex > -1 ) &&
			( AnimObjects.Num() > Blends(Channel).MeshAnimIndex ) &&
			  AnimObjects( Blends(Channel).MeshAnimIndex ) )
			return AnimObjects( Blends(Channel).MeshAnimIndex );
		return ((USkeletalMesh*)GetMesh())->DefaultAnim;
	}
	return ((USkeletalMesh*)GetMesh())->DefaultAnim;
}

// (Stock 0x1042dd60.)
UBOOL USkeletalMeshInstance::IsAnimating( INT Channel )
{
	if( (Blends.Num() > Channel) && (Channel >= 0) )
	{
		return ( Blends(Channel).AnimSequence != NAME_None )
			&& ( Blends(Channel).AnimFrame >= 0 ? Blends(Channel).AnimRate != 0.f : Blends(Channel).TweenRate != 0.f );
	}
	return 0;
}

// (Stock 0x1042ddf0.) Freezes all channels (no animend notifies).
UBOOL USkeletalMeshInstance::StopAnimating()
{
	for( INT BlendIdx=0; BlendIdx<Blends.Num(); BlendIdx++ )
	{
		Blends(BlendIdx).AnimRate  = 0.0f;
		Blends(BlendIdx).TweenRate = 0.0f;
	}
	return 1;
}

// (Stock 0x1042de40.)
UBOOL USkeletalMeshInstance::IsAnimTweening( INT Channel )
{
	guard(USkeletalMeshInstance::IsAnimTweening);
	if( (Blends.Num() > Channel) && (Channel >= 0) )
	{
		if( (Blends(Channel).AnimFrame < 0.0) && IsAnimating(Channel) )
			return 1;
	}
	return 0;
	unguard;
}

// (Stock 0x1042df10.)
UBOOL USkeletalMeshInstance::IsAnimLooping( INT Channel )
{
	guard(USkeletalMeshInstance::IsAnimLooping);
	if( (Blends.Num() > Channel) && (Channel >= 0) )
		return Blends(Channel).bAnimLoop;
	return 0;
	unguard;
}

// (Stock 0x1042dfc0.)
UBOOL USkeletalMeshInstance::IsAnimPastLastFrame( INT Channel )
{
	guard(USkeletalMeshInstance::IsAnimPastLastFrame);
	if( (Blends.Num() > Channel) && (Channel >= 0) )
		return ( Blends(Channel).AnimFrame >= Blends(Channel).AnimLast );
	return 0;
	unguard;
}

// (Stock 0x1042e080.)
UBOOL USkeletalMeshInstance::AnimStopLooping( INT Channel )
{
	guard(USkeletalMeshInstance::AnimStopLooping);
	if( (Blends.Num() > Channel) && (Channel >= 0) )
	{
		Blends(Channel).bAnimLoop = 0;
		Blends(Channel).bAnimFinished = 0;
		return 1;
	}
	return 0;
	unguard;
}

// (Stock 0x1042e130.)
FName USkeletalMeshInstance::GetActiveAnimSequence( INT Channel )
{
	guard(USkeletalMeshInstance::GetActiveAnimSequence);
	if( (Blends.Num() > Channel) && (Channel >= 0) )
		return Blends(Channel).AnimSequence;
	return NAME_None;
	unguard;
}

// (Stock 0x1042e1f0.)
FLOAT USkeletalMeshInstance::GetActiveAnimRate( INT Channel )
{
	guard(USkeletalMeshInstance::GetActiveAnimRate);
	if( (Blends.Num() > Channel) && (Channel >= 0) )
		return Blends(Channel).AnimRate;
	return 0.f;
	unguard;
}

// (Stock 0x1042e2a0.)
FLOAT USkeletalMeshInstance::GetActiveAnimFrame( INT Channel )
{
	guard(USkeletalMeshInstance::GetActiveAnimFrame);
	if( (Blends.Num() > Channel) && (Channel >= 0) )
		return Blends(Channel).AnimFrame;
	return 0.f;
	unguard;
}

// (Stock 0x10319f50: one function with UVertMeshInstance::GetMaterial.)
UMaterial* USkeletalMeshInstance::GetTexture( INT Count, AActor* Owner )
{
	if( Owner && Owner->GetSkin( Count ) )
		return Owner->GetSkin( Count );
	else if( Count!=0 && ((ULodMesh*)GetMesh())->Materials.Num() > Count )
		return ((ULodMesh*)GetMesh())->Materials(Count);
	else if( Owner && Owner->Skins.Num() )
		return Owner->Skins(0);
	else if( Count>=0 &&((ULodMesh*)GetMesh())->Materials.Num() > Count )
		return ((ULodMesh*)GetMesh())->Materials(Count);
	else if( Count >= ((ULodMesh*)GetMesh())->Materials.Num() && ((ULodMesh*)GetMesh())->Materials.Num()>0 )
		return ((ULodMesh*)GetMesh())->Materials(0);
	else
		return NULL;
}

/*-----------------------------------------------------------------------------
	USkeletalMeshInstance: the pose and the skin.
-----------------------------------------------------------------------------*/

// (Stock 0x104328f0.) The SSE variant of the skinning below: 16-byte aligned 4x4 matrices and four-wide points
// and normals. The stock ComputeSkinVerts reaches it only from a branch that is never taken (written below as
// it is there); its maths is written here lane by lane.
static void SSESkeletalSkinning( FLevelSceneNode* SceneNode, USkeletalMesh* Mesh, TArray<FCoords>& SpaceBases, INT VertexNum, void* ResultVerts, INT Size, DWORD TaskFlag )
{
	guard(SSESkeletalSkinning);
	DWORD Cycles=0; clock(Cycles);

	// The final transforms as matrices: each one's columns are the axes, its last row the origin.
	TArray<FMatrix> MatrixBuffer;
	MatrixBuffer.Add( SpaceBases.Num()+1 );
	FLOAT* Matrices = (FLOAT*)(((PTRINT)MatrixBuffer.GetData() + 0x40) & ~0xf);
	for( INT s=0; s<SpaceBases.Num(); s++ )
	{
		FCoords& SpaceBaseRef = SpaceBases(s);
		FCoords& SpaceCopy    = Mesh->RefBasesInverse(s);
		FLOAT*   M            = Matrices + s*16;
		M[ 0] = SpaceBaseRef.XAxis.Y*SpaceCopy.YAxis.X + SpaceBaseRef.XAxis.X*SpaceCopy.XAxis.X + SpaceBaseRef.XAxis.Z*SpaceCopy.ZAxis.X;
		M[ 4] = SpaceBaseRef.XAxis.X*SpaceCopy.XAxis.Y + SpaceBaseRef.XAxis.Y*SpaceCopy.YAxis.Y + SpaceBaseRef.XAxis.Z*SpaceCopy.ZAxis.Y;
		M[ 8] = SpaceBaseRef.XAxis.X*SpaceCopy.XAxis.Z + SpaceBaseRef.XAxis.Y*SpaceCopy.YAxis.Z + SpaceBaseRef.XAxis.Z*SpaceCopy.ZAxis.Z;
		M[ 1] = SpaceBaseRef.YAxis.Y*SpaceCopy.YAxis.X + SpaceBaseRef.YAxis.X*SpaceCopy.XAxis.X + SpaceBaseRef.YAxis.Z*SpaceCopy.ZAxis.X;
		M[ 5] = SpaceBaseRef.YAxis.X*SpaceCopy.XAxis.Y + SpaceBaseRef.YAxis.Y*SpaceCopy.YAxis.Y + SpaceBaseRef.YAxis.Z*SpaceCopy.ZAxis.Y;
		M[ 9] = SpaceBaseRef.YAxis.X*SpaceCopy.XAxis.Z + SpaceBaseRef.YAxis.Y*SpaceCopy.YAxis.Z + SpaceBaseRef.YAxis.Z*SpaceCopy.ZAxis.Z;
		M[ 2] = SpaceBaseRef.ZAxis.Y*SpaceCopy.YAxis.X + SpaceBaseRef.ZAxis.X*SpaceCopy.XAxis.X + SpaceBaseRef.ZAxis.Z*SpaceCopy.ZAxis.X;
		M[ 6] = SpaceBaseRef.ZAxis.X*SpaceCopy.XAxis.Y + SpaceBaseRef.ZAxis.Y*SpaceCopy.YAxis.Y + SpaceBaseRef.ZAxis.Z*SpaceCopy.ZAxis.Y;
		M[10] = SpaceBaseRef.ZAxis.X*SpaceCopy.XAxis.Z + SpaceBaseRef.ZAxis.Y*SpaceCopy.YAxis.Z + SpaceBaseRef.ZAxis.Z*SpaceCopy.ZAxis.Z;
		M[12] = SpaceCopy.Origin.X*SpaceBaseRef.XAxis.X + SpaceBaseRef.XAxis.Z*SpaceCopy.Origin.Z + SpaceBaseRef.XAxis.Y*SpaceCopy.Origin.Y + SpaceBaseRef.Origin.X;
		M[13] = SpaceBaseRef.YAxis.X*SpaceCopy.Origin.X + SpaceBaseRef.YAxis.Z*SpaceCopy.Origin.Z + SpaceBaseRef.YAxis.Y*SpaceCopy.Origin.Y + SpaceBaseRef.Origin.Y;
		M[14] = SpaceCopy.Origin.X*SpaceBaseRef.ZAxis.X + SpaceBaseRef.ZAxis.Z*SpaceCopy.Origin.Z + SpaceBaseRef.ZAxis.Y*SpaceCopy.Origin.Y + SpaceBaseRef.Origin.Z;
		M[15] = 0.0f;
		// (M[3], M[7] and M[11] are not set; only the fourth lanes of the results read them.)
	}

	// Per point: its position and its normal endpoint minus it, four floats each.
	TArray<FPlane> DupBuffer;
	DupBuffer.Add( VertexNum*2+1 );
	FLOAT* Dups = (FLOAT*)(((PTRINT)DupBuffer.GetData() + 0x20) & ~0xf);

	for( INT Group=0; Group<Mesh->MultiBlends.Num(); Group++ )
	{
		VWeightIndex& WIndex = Mesh->MultiBlends(Group);
		_WORD* PointIndex = &WIndex.PointIndices(0);
		INT    NumPoints  = WIndex.PointIndices.Num();
		_WORD* Weight     = (_WORD*)&Mesh->Weights(0) + WIndex.WeightBase*2;
		if( Group == 0 )
		{
			// One influence.
			for( INT i=0; i<NumPoints; i++ )
			{
				INT Point = *PointIndex++;
				if( Point >= VertexNum )
					break;
				FLOAT*   M  = Matrices + Weight[1]*16;
				FVector& P  = Mesh->Points(Point);
				FVector& NP = Mesh->NormalPoints(Point);
				FLOAT    T[4];
				for( INT l=0; l<4; l++ )
					T[l] = P.X*M[l] + P.Y*M[4+l] + P.Z*M[8+l] + M[12+l];
				FLOAT* D = Dups + Point*8;
				for( INT l=0; l<4; l++ )
				{
					D[l]   = T[l];
					D[4+l] = (NP.X*M[l] + NP.Y*M[4+l] + NP.Z*M[8+l] + M[12+l]) - T[l];
				}
				Weight += 2;
			}
		}
		else
		{
			// Group+1 influences.
			for( INT i=0; i<NumPoints; i++ )
			{
				INT Point = *PointIndex++;
				if( Point >= VertexNum )
					break;
				FVector& P  = Mesh->Points(Point);
				FVector& NP = Mesh->NormalPoints(Point);
				FLOAT    Pos[3] = { 0.f, 0.f, 0.f };
				FLOAT    Nrm[3] = { 0.f, 0.f, 0.f };
				for( INT k=0; k<=Group; k++ )
				{
					FLOAT  W = Weight[0] * (1.f/65535.f);
					FLOAT* M = Matrices + Weight[1]*16;
					for( INT l=0; l<3; l++ )
					{
						FLOAT T = (P.X*M[l] + P.Y*M[4+l] + P.Z*M[8+l] + M[12+l]) * W;
						Pos[l] = T + Pos[l];
						Nrm[l] = ((NP.X*M[l] + NP.Y*M[4+l] + NP.Z*M[8+l] + M[12+l]) * W - T) + Nrm[l];
					}
					Weight += 2;
				}
				FLOAT* D = Dups + Point*8;
				D[0] = Pos[0]; D[1] = Pos[1]; D[2] = Pos[2]; D[3] = 0.f;
				D[4] = Nrm[0]; D[5] = Nrm[1]; D[6] = Nrm[2]; D[7] = 0.f;
			}
		}
	}
	unclock(Cycles);
	SKEL_RENDER_STATS->Mesh_SkinCycles += Cycles;

	Cycles=0; clock(Cycles);
	if( TaskFlag == GF_RawVerts )
	{
		// The points alone.
		for( INT i=0; i<DupBuffer.Num(); i++ )
		{
			*(FVector*)ResultVerts = *(FVector*)(Dups + i*8);
			*(BYTE**)&ResultVerts += Size;
		}
	}
	else if( VertexNum == Mesh->Points.Num() )
	{
		// Into each smooth section's vertex stream, wedge by wedge.
		for( INT s=0; s<Mesh->SmoothSections.Num(); s++ )
		{
			FLODMeshSection& Section = Mesh->SmoothSections(s);
			FAnimMeshVertex* Vert    = &Section.VertexStream.Vertices(0);
			INT              NumVerts= Section.VertexStream.Vertices.Num();
			FMeshWedge*      Wedge   = &Mesh->Wedges(Section.MinIndex);
			for( INT v=0; v<NumVerts; v++, Wedge++, Vert++ )
			{
				FLOAT* D = Dups + Wedge->iVertex*8;
				Vert->Position = FVector( D[0], D[1], D[2] );
				Vert->Normal   = FVector( D[4], D[5], D[6] );
			}
		}
	}
	else
	{
		for( INT s=0; s<Mesh->SmoothSections.Num(); s++ )
		{
			FLODMeshSection& Section = Mesh->SmoothSections(s);
			FAnimMeshVertex* Vert    = &Section.VertexStream.Vertices(0);
			INT              NumVerts= Section.VertexStream.Vertices.Num();
			FMeshWedge*      Wedge   = &Mesh->Wedges(Section.MinIndex);
			for( INT v=0; v<NumVerts && Wedge->iVertex<VertexNum; v++, Wedge++, Vert++ )
			{
				FLOAT* D = Dups + Wedge->iVertex*8;
				Vert->Position = FVector( D[0], D[1], D[2] );
				Vert->Normal   = FVector( D[4], D[5], D[6] );
			}
		}
	}
	unclock(Cycles);
	SKEL_RENDER_STATS->Mesh_ResultCycles += Cycles;
	unguard;
}

// (Stock 0x104332c0.) Software skinning of the reference-pose points (and of the points moved along their normals,
// whose difference is the normal) by the bones GetFrame set up: per number of influences (MultiBlends), into a
// buffer, then either the points alone (GF_RawVerts) or each smooth section's vertex stream, wedge by wedge.
static void ComputeSkinVerts( FLevelSceneNode* SceneNode, USkeletalMesh* Mesh, USkeletalMeshInstance* MInst, void* Destination, INT Size, INT& LODRequest, DWORD TaskFlag )
{
	guard(ComputeSkinVerts);
	DWORD Cycles=0; clock(Cycles);

	INT VertexNum = Min( LODRequest, Mesh->Points.Num() );

	// Prepare transforms to deform skin vertices directly from reference pose.
	TArray<FCoords> FinalTrafos;
	FinalTrafos.Add( MInst->SpaceBases.Num() );
	for( INT s=0; s<MInst->SpaceBases.Num(); s++ )
	{
		// Perform the transform recombine that effectively accomplishes: NewCopy = MInst->SpaceBases(s).ApplyPivot(Mesh->RefBases(s).PivotInverse());
		FCoords& SpaceBaseRef = MInst->SpaceBases(s);
		FCoords& SpaceCopy    = Mesh->RefBasesInverse(s);
		FCoords& FinalCopy    = FinalTrafos(s);
		FinalCopy.Origin = SpaceBaseRef.Origin;
		FinalCopy.Origin.X += ( SpaceBaseRef.XAxis | SpaceCopy.Origin );
		FinalCopy.Origin.Y += ( SpaceBaseRef.YAxis | SpaceCopy.Origin );
		FinalCopy.Origin.Z += ( SpaceBaseRef.ZAxis | SpaceCopy.Origin );
		FinalCopy.XAxis = SpaceCopy.XAxis * SpaceBaseRef.XAxis.X + SpaceCopy.YAxis * SpaceBaseRef.XAxis.Y + SpaceCopy.ZAxis * SpaceBaseRef.XAxis.Z;
		FinalCopy.YAxis = SpaceCopy.XAxis * SpaceBaseRef.YAxis.X + SpaceCopy.YAxis * SpaceBaseRef.YAxis.Y + SpaceCopy.ZAxis * SpaceBaseRef.YAxis.Z;
		FinalCopy.ZAxis = SpaceCopy.XAxis * SpaceBaseRef.ZAxis.X + SpaceCopy.YAxis * SpaceBaseRef.ZAxis.Y + SpaceCopy.ZAxis * SpaceBaseRef.ZAxis.Z;
	}

	// Per point: its position and its normal.
	TArray<FVector> Duplicates;
	Duplicates.Add( VertexNum*2 );

	for( INT Group=0; Group<Mesh->MultiBlends.Num(); Group++ )
	{
		if( Group == 0 )
		{
			// One influence.
			_WORD* PointIndex  = &Mesh->MultiBlends(0).PointIndices(0);
			INT    NumPoints   = Mesh->MultiBlends(0).PointIndices.Num();
			INT    WeightIndex = Mesh->MultiBlends(0).WeightBase;
			for( INT i=0; i<NumPoints; i++ )
			{
				INT Point = *PointIndex++;
				if( Point >= VertexNum )
					break;
				FCoords& Bone   = FinalTrafos( Mesh->Weights(WeightIndex).BoneIndex );
				FVector  NewPos = Mesh->Points(Point).PivotTransform( Bone );
				FVector  NewEnd = Mesh->NormalPoints(Point).PivotTransform( Bone );
				Duplicates(Point*2)   = NewPos;
				Duplicates(Point*2+1) = NewEnd - NewPos;
				WeightIndex++;
			}
		}
		else if( Group == 1 )
		{
			// Two influences.
			_WORD*          PointIndex = &Mesh->MultiBlends(1).PointIndices(0);
			INT             NumPoints  = Mesh->MultiBlends(1).PointIndices.Num();
			VBoneInfluence* Weight     = &Mesh->Weights( Mesh->MultiBlends(1).WeightBase );
			for( INT i=0; i<NumPoints; i++ )
			{
				INT Point = *PointIndex++;
				if( Point >= VertexNum )
					break;
				FLOAT    Weight1 = Weight[0].BoneWeight * (1.f/65535.f);
				FVector& Pos     = Duplicates(Point*2);
				FVector& Normal  = Duplicates(Point*2+1);
				Pos    = Mesh->Points(Point).PivotTransform( FinalTrafos(Weight[0].BoneIndex) ) * Weight1;
				Normal = Mesh->NormalPoints(Point).PivotTransform( FinalTrafos(Weight[0].BoneIndex) ) * Weight1;
				FLOAT Weight2 = Weight[1].BoneWeight * (1.f/65535.f);
				Weight += 2;
				Pos    += Mesh->Points(Point).PivotTransform( FinalTrafos(Weight[-1].BoneIndex) ) * Weight2;
				FVector End2 = Mesh->NormalPoints(Point).PivotTransform( FinalTrafos(Weight[-1].BoneIndex) );
				Normal.X += Weight2 * End2.X - Pos.X;
				Normal.Y += Weight2 * End2.Y - Pos.Y;
				Normal.Z += Weight2 * End2.Z - Pos.Z;
			}
		}
		else
		{
			// Group+1 influences.
			_WORD*          PointIndex = &Mesh->MultiBlends(Group).PointIndices(0);
			INT             NumPoints  = Mesh->MultiBlends(Group).PointIndices.Num();
			VBoneInfluence* Weight     = &Mesh->Weights( Mesh->MultiBlends(Group).WeightBase );
			for( INT i=0; i<NumPoints; i++ )
			{
				INT Point = *PointIndex++;
				if( Point >= VertexNum )
					break;
				FVector NewPos(0.f,0.f,0.f), NewEnd(0.f,0.f,0.f);
				for( INT k=0; k<=Group; k++ )
				{
					FLOAT W = Weight->BoneWeight * (1.f/65535.f);
					NewPos += Mesh->Points(Point).PivotTransform( FinalTrafos(Weight->BoneIndex) ) * W;
					NewEnd += Mesh->NormalPoints(Point).PivotTransform( FinalTrafos(Weight->BoneIndex) ) * W;
					Weight++;
				}
				Duplicates(Point*2)   = NewPos;
				Duplicates(Point*2+1) = NewEnd - NewPos;
			}
		}
	}
	unclock(Cycles);
	SKEL_RENDER_STATS->Mesh_SkinCycles += Cycles;

	Cycles=0; clock(Cycles);
	if( TaskFlag == GF_RawVerts )
	{
		// The points alone. (The stock loop runs over the whole buffer's count, twice the points, stepping a point
		// and its normal at a time.)
		FVector* Dup = (FVector*)Duplicates.GetData();
		for( INT i=0; i<Duplicates.Num(); i++ )
		{
			*(FVector*)Destination = Dup[i*2];
			*(BYTE**)&Destination += Size;
		}
	}
	else
	{
		// Into each smooth section's vertex stream, wedge by wedge.
		for( INT s=0; s<Mesh->SmoothSections.Num(); s++ )
		{
			FLODMeshSection& Section = Mesh->SmoothSections(s);
			FAnimMeshVertex* Vert    = (FAnimMeshVertex*)Section.VertexStream.Vertices.GetData();
			FMeshWedge*      Wedge   = &Mesh->Wedges(Section.MinIndex);
			for( INT v=0; v<Section.VertexStream.Vertices.Num() && Wedge->iVertex<VertexNum; v++, Wedge++, Vert++ )
			{
				Vert->Position = Duplicates(Wedge->iVertex*2);
				Vert->Normal   = Duplicates(Wedge->iVertex*2+1);
			}
		}
	}
	LODRequest = VertexNum;
	unclock(Cycles);
	SKEL_RENDER_STATS->Mesh_ResultCycles += Cycles;

	// (The stock keeps the SSE variant behind a test that is always false.)
	UBOOL bSSESkinning = 0;
	if( bSSESkinning )
	{
		SSESkeletalSkinning( SceneNode, Mesh, MInst->SpaceBases, VertexNum, Destination, Size, TaskFlag );
		LODRequest = VertexNum;
	}
	unguard;
}

// (Stock 0x10433d70.) Poses the skeleton: per channel the bone keys (or a tween towards the sequence's first key)
// into a heap, blended into the cached rotations and positions, then the bone coordinate systems (SpaceBases, and
// a copy in CachedSpaceBases) with the scalers and controllers. Build 829's: no animation that follows its owner's pose, no
// mesh-space (bGlobalPose) blending; a channel flag (MeshAnimChannel 0x38) plays the sequence backwards.
void USkeletalMeshInstance::GetFrame( AActor* Owner, FLevelSceneNode* SceneNode, FVector* ResultVerts, INT Size, INT& LODRequest, DWORD TaskFlag )
{
	guard(USkeletalMeshInstance::GetFrame);

	// Ensure that always at least the base channel is allocated.
	ValidateAnimChannel(0);

	USkeletalMesh& Mesh = *(USkeletalMesh*)GetMesh();

	// Evaluate bones or root motion ?
	UBOOL bRootTrafoOnly = ( TaskFlag == GF_RootOnly );
	UBOOL SamePose = ( LastGTicks == GTicks );
	LastGTicks = GTicks;

	// (The owner whose animation is shown in the statistics.)
	AActor* AnimOwner = ( Owner->bAnimByOwner && Owner->Owner ) ? Owner->Owner : Owner;

	if( !CachedOrientations.Num() )
	{
		CachedOrientations.Empty();
		CachedPositions.Empty();
		CachedOrientations.Add( Mesh.RefSkeleton.Num() );
		CachedPositions.Add( Mesh.RefSkeleton.Num() );
		for( INT Channel=0; Channel<Blends.Num(); Channel++ )
			Blends(Channel).CachedFrame = 0.0f;
	}

	// Refresh the bone links of the linked animations when necessary.
	while( AnimLinkups.Num() <= AnimObjects.Num() )
		AnimLinkups.AddZeroed();
	for( INT a=0; a<AnimObjects.Num(); a++ )
	{
		if( AnimObjects(a) )
		{
			if( AnimLinkups(a).Mesh != &Mesh || AnimLinkups(a).Anim != AnimObjects(a) )
			{
				LinkAnimBonesToMesh( &Mesh, AnimObjects(a), AnimLinkups(a).CachedLinks );
				AnimLinkups(a).Mesh = &Mesh;
				AnimLinkups(a).Anim = AnimObjects(a);
			}
		}
	}

	// Mesh->World space trafo, for bone-position retrieval functions.
	FScale SkeletalScale = FScale( Mesh.Scale * Owner->DrawScale * Owner->DrawScale3D, 0.0f, SHEER_None );
	CachedMeshTrafo = GMath.UnitCoords * (Owner->Location + Owner->PrePivot) * Owner->Rotation * Mesh.RotOrigin * SkeletalScale;
	CachedMeshTrafo.Origin += Mesh.Origin;

	// Check whether spacebases are allocated yet.
	if( SpaceBases.Num() == 0 )
	{
		SamePose = 0;
		SpaceBases.Add( Mesh.RefSkeleton.Num() );
		CachedSpaceBases.Add( Mesh.RefSkeleton.Num() );
	}

	// Check whether Mesh.RefBasesInverse have been allocated and precomputed yet.
	if( Mesh.RefBasesInverse.Num() == 0 )
	{
		SamePose = 0;
		TArray<FCoords> RefBases;
		RefBases.Add( Mesh.RefSkeleton.Num() );
		Mesh.RefBasesInverse.Add( Mesh.RefSkeleton.Num() );
		for( INT b=0; b<Mesh.RefSkeleton.Num(); b++ )
			RefBases(b) = QuatPosCoords( Mesh.RefSkeleton(b).BonePos.Orientation, Mesh.RefSkeleton(b).BonePos.Position );
		// Construct mesh-space skeletal hierarchy.
		for( INT b=1; b<SpaceBases.Num(); b++ )
			RefBases(b) = RefBases(b).ApplyPivot( RefBases(Mesh.RefSkeleton(b).ParentIndex) );
		// Precompute inverse so we can use from-refpose-skin vertices.
		for( INT b=0; b<SpaceBases.Num(); b++ )
			Mesh.RefBasesInverse(b) = RefBases(b).PivotInverse();
	}

	if( !SamePose || GIsEditor )
	{
		// If there is no dynamically assigned animation, the mesh's default one is used.
		CurrentSkelAnim(0);

		// Orientation/position setters for arbitrary bones on the entire skeleton.
		TArray<Twitch> TrafoHeap;
		TArray<BYTE>   BoneFlags;
		BoneFlags.AddZeroed( SpaceBases.Num() );

		//
		// Blended- and main channels.
		//
		if( Blends.Num() && !bRootTrafoOnly )
		{
			// Partial-hierarchy marker assistance.
			TArray<INT> BoneGraph;
			BoneGraph.Add( Mesh.RefSkeleton.Num() );

			for( INT Channel=0; Channel<Blends.Num(); Channel++ )
			{
				MeshAnimChannel& Blend = Blends( Channel );

				// Channel 0 is the non-blending base layer.
				FLOAT Alpha = (Channel==0) ? 1.0f : Blend.BlendAlpha;

				// Channel considered inactive if no animation object linked in or alpha == 0.
				if( (Blend.MeshAnimIndex > -1) && AnimLinkups(Blend.MeshAnimIndex).CachedLinks.Num() && (Alpha > 0.0f) )
				{
					MeshAnimLinkup* BlendLinkup = &AnimLinkups( Blend.MeshAnimIndex );
					UBOOL blendTweening = ( (Blend.AnimFrame < 0.0f) && CacheActive ); // Tween ?
					UMeshAnimation* SkelAnim = AnimObjects( Blend.MeshAnimIndex );
					MotionChunk* BlendMove = SkelAnim->GetMovement( Blend.AnimSequence );
					FMeshAnimSeq* BlendSeq = SkelAnim->GetAnimSeq( Blend.AnimSequence );

					FLOAT BlendFrameTime = 0.0f;
					if( BlendSeq )
					{
						FLOAT Frame = Blend.RetailUnknown38 ? 1.0f - Blend.AnimFrame : Blend.AnimFrame;
						BlendFrameTime = Min( 1.f, Max( Frame, 0.0f ) ) * BlendMove->TrackTime;
					}

					// See if there is anything to blend.
					if( Blend.MeshAnimIndex == -1 || (BlendMove == NULL && !blendTweening) )
					{
						// Nothing to animate.
					}
					else if( !blendTweening ) // We have animation keys to slerp between, no tweening needed.
					{
						if( BlendMove->AnimTracks.Num() )
						{
							for( INT b=0; b<Mesh.RefSkeleton.Num(); b++ )
							{
								// These need to be applied from a startbone up, only - even if some bones aren't present in the animation.
								if( Blend.StartBone == b )
									BoneGraph(b) = 1;
								else
									BoneGraph(b) = ( (b != 0) && (BoneGraph( Mesh.RefSkeleton(b).ParentIndex ) == 1) ) ? 1 : 0;

								if( BoneGraph(b) && BlendLinkup->CachedLinks(b) >= 0 )
								{
									// Get lerped rot/pos for this move, bone, time.
									INT Idx = TrafoHeap.Add();
									GetTrackRotPos( BlendMove, BlendLinkup->CachedLinks(b), BlendFrameTime, TrafoHeap(Idx).Rot, TrafoHeap(Idx).Pos, this, bRootTrafoOnly );
									TrafoHeap(Idx).Channel = Channel;
									TrafoHeap(Idx).Bone    = b;
								}
							}
						}
					}
					else // Tweening.
					{
						if( BlendSeq == NULL )
						{
							// No sequence - render cached pose.
							if( CacheActive )
							{
								for( INT b=0; b<Mesh.RefSkeleton.Num(); b++ )
									BoneFlags(b) = BBONE_CachedPose;
							}
						}
						else
						{
							// Calculate overall tweening alpha.
							FLOAT TweenAlpha = 1.0f - ( Blend.AnimFrame / Blend.CachedFrame );
							FLOAT StartFrame = -1.0f / BlendSeq->NumFrames;

							// Detect start of a tween...
							if( Blend.CachedSeq != Blend.AnimSequence || TweenAlpha < 0.0f || TweenAlpha > 1.0f )
							{
								Blend.CachedFrame = StartFrame;
								TweenAlpha = 0.0f;
								Blend.CachedSeq = Blend.AnimSequence;
							}
							else
							{
								Blend.CachedFrame = Blend.AnimFrame;
							}

							// Sequence available, tween into it.
							for( INT b=0; b<Mesh.RefSkeleton.Num(); b++ )
							{
								// These need to be applied from the startbone up, only.
								if( Blend.StartBone == b )
									BoneGraph(b) = 1;
								else
									BoneGraph(b) = ( (b != 0) && (BoneGraph( Mesh.RefSkeleton(b).ParentIndex ) == 1) ) ? 1 : 0;

								if( BoneGraph(b) )
								{
									FQuat ThisQuat, PrevQuat;
									// Does this bone link up at all - if not, assumes cached position.
									if( BlendLinkup->CachedLinks(b) >= 0 )
									{
										// We'll just tween to the start of the track (its end when played backwards).
										const AnalogTrack& Track = BlendMove->AnimTracks( BlendLinkup->CachedLinks(b) );
										FVector ThisPos;
										if( !Blend.RetailUnknown38 )
										{
											ThisQuat = Track.KeyQuat(0);
											ThisPos  = Track.KeyPos(0);
										}
										else
										{
											ThisQuat = Track.KeyQuat(Track.KeyQuat.Num()-1);
											ThisPos  = Track.KeyPos(Track.KeyPos.Num()-1);
										}
										FVector PrevPos = CachedPositions(b);
										PrevQuat = CachedOrientations(b);

										AlignFQuatWith( ThisQuat, PrevQuat );
										FQuat NewQuat = RetailSlerpQuat( PrevQuat, ThisQuat, TweenAlpha );
										NewQuat.Normalize();

										FVector NewPos = PrevPos + (ThisPos - PrevPos)*TweenAlpha;

										INT Idx = TrafoHeap.Add();
										TrafoHeap(Idx).Rot     = NewQuat;
										TrafoHeap(Idx).Pos     = NewPos;
										TrafoHeap(Idx).Channel = Channel;
										TrafoHeap(Idx).Bone    = b;
									}
								}
							}
						}
					}
				}
				// If no animation at all for any bone: will snap into base pose by default.
			}
			BoneGraph.Empty();
		}

		//
		//  Pull everything together; including blending and retrieving the non-updated
		//  default trafos from the cached state. The TrafoHeap entries _are_ order-sensitive.
		//
		for( INT a=0; a<TrafoHeap.Num(); a++ )
		{
			guard(FinalBlending);
			Twitch* Trafo = &TrafoHeap(a);
			INT bone    = Trafo->Bone;
			INT channel = Trafo->Channel;
			if( channel == 0 ) // Simply copy if it's the base channel.
			{
				CachedOrientations(bone) = Trafo->Rot;
				CachedPositions(bone)    = Trafo->Pos;
				BoneFlags(bone) = BBONE_Normal;
			}
			else
			{
				// Blending - or replacing. Any tween action has already taken place between the cached trafos and the animations.
				FLOAT KeyAlpha = Blends(channel).BlendAlpha;
				// Lead-in alpha ramping?
				if( Blends(channel).BlendInTime > 0.f )
				{
					if( Blends(channel).AnimFrame < 0.0f )
						KeyAlpha = 0.0f;
					else if( Blends(channel).AnimFrame < Blends(channel).BlendInTime )
						KeyAlpha *= ( Blends(channel).AnimFrame / Blends(channel).BlendInTime );
				}

				// May need to be initialized with reference pose before starting any blending;
				// unless the animation is being totally replaced.
				if( ((KeyAlpha < 1.0f) && (BoneFlags(bone) == BBONE_RefPose)) || bForceRefpose )
				{
					CachedOrientations(bone) = Mesh.RefSkeleton(bone).BonePos.Orientation;
					CachedPositions(bone)    = Mesh.RefSkeleton(bone).BonePos.Position;
					BoneFlags(bone) = BBONE_Normal;
				}

				if( KeyAlpha != 0.0f ) // Skip inactive blend.
				{
					if( KeyAlpha >= 1.0f )
					{
						// Take over entire pose.
						CachedOrientations(bone) = Trafo->Rot;
						CachedPositions(bone)    = Trafo->Pos;
						BoneFlags(bone) = BBONE_Normal;
					}
					else
					{
						// Blend partial animation with the main one.
						FQuat Quat1 = CachedOrientations(bone);
						FQuat Quat2 = Trafo->Rot;
						AlignFQuatWith( Quat2, Quat1 );
						FQuat ThisQuat = RetailSlerpQuat( Quat1, Quat2, KeyAlpha );
						ThisQuat.Normalize();
						CachedOrientations(bone) = ThisQuat;

						FVector Pos1 = CachedPositions(bone);
						FVector Pos2 = Trafo->Pos;
						CachedPositions(bone) = Pos1 + (Pos2 - Pos1)*KeyAlpha;
					}
				}
			}
			unguard;
		}
		TrafoHeap.Empty();

		// Only retrieve the root.
		if( bRootTrafoOnly )
		{
			FCoords TempSpaceBase = QuatPosCoords( CachedOrientations(0), CachedPositions(0) );
			FCoords NewRoot = TempSpaceBase * LockedLocalTrafo;

			NewRootRaw   = TempSpaceBase;
			NewRootTrafo = NewRoot;

			RootLocation = NewRoot.Origin;
			RootRotation = NewRoot.OrthoRotation();
			bRootTrafoStale = 0;
			return; // Skip the rest of the skin & skeleton setup.
		}

		// Digest bones into the spacebases.
		for( INT bone=0; bone<Mesh.RefSkeleton.Num(); bone++ )
		{
			if( BoneFlags(bone) == BBONE_RefPose || bForceRefpose )
			{
				if( NoRefPose.Num() && NoRefPose(bone) )
				{
					CachedOrientations(bone) = FQuat(0, 0, 0, 1);
					CachedPositions(bone)    = FVector(0, 0, 0);
				}
				else
				{
					CachedOrientations(bone) = Mesh.RefSkeleton(bone).BonePos.Orientation;
					CachedPositions(bone)    = Mesh.RefSkeleton(bone).BonePos.Position;
				}
			}

			// Final transformation of quaternion/position to FCoords representation.
			SpaceBases(bone) = QuatPosCoords( CachedOrientations(bone), CachedPositions(bone) );

			// Locked root-motion implies total take-over, so clamp it to what it was at lock-time.
			if( bone==0 && RootMotionMode )
				SpaceBases(0).Origin = LockedRootTrafo.Origin;
		}

		CacheActive = true;

		// Apply any active (uniform) scalers before applying the hierarchical transformation chaining.
		for( INT s=0; s<Scalers.Num(); s++ )
		{
			if( Scalers(s).Bone >= 0 )
			{
				INT Bone = Scalers(s).Bone;
				FLOAT Scale = Scalers(s).ScaleUniform;
				if( SpaceBases.Num() > Bone )
				{
					SpaceBases(Bone).XAxis *= Scale;
					SpaceBases(Bone).YAxis *= Scale;
					SpaceBases(Bone).ZAxis *= Scale;
				}
			}
		}

		// Apply any active (non-worldspace) controllers.
		for( INT t=0; t<Directors.Num(); t++ )
		{
			INT Bone = Directors(t).Bone;
			if( Bone >= 0 && SpaceBases.Num() > Bone )
			{
				// Apply local rotation.
				if( Directors(t).TurnAlpha > 0.0f )
				{
					FCoords NewRotCoords = GMath.UnitCoords / ( Directors(t).Turn * Directors(t).TurnAlpha );
					NewRotCoords = GMath.UnitCoords * NewRotCoords;

					FVector OldOrigin = SpaceBases(Bone).Origin;
					SpaceBases(Bone) = NewRotCoords * SpaceBases(Bone).Transpose();
					SpaceBases(Bone).Origin = OldOrigin;  // Saved original translation.
				}
				// Apply local translation.
				if( Directors(t).TransAlpha > 0.0f )
				{
					SpaceBases(Bone).Origin += Directors(t).TransAlpha * Directors(t).Trans;
				}
			}
		}

		//
		// Run down all transformations through the hierarchy, with the 'worldspace' direction controllers applied
		// during the chaining; each finished bone is copied to CachedSpaceBases.
		//
		CachedSpaceBases(0) = SpaceBases(0);
		for( INT s=1; s<SpaceBases.Num(); s++ )
		{
			SpaceBases(s) = SpaceBases(s).ApplyPivot( SpaceBases(Mesh.RefSkeleton(s).ParentIndex) );

			for( INT c=0; c<WorldSpacers.Num(); c++ )
			{
				if( WorldSpacers(c).Bone == s )
				{
					if( WorldSpacers(c).TurnAlpha > 0.0f )
					{
						FRotator Turn = WorldSpacers(c).Turn;
						FCoords NewRotCoords = GMath.UnitCoords / ( Turn * WorldSpacers(c).TurnAlpha );
						// Inverse-transform with world-to-local before application.
						NewRotCoords = CachedMeshTrafo.Transpose() * NewRotCoords;
						NewRotCoords.XAxis.Normalize();
						NewRotCoords.YAxis.Normalize();
						NewRotCoords.ZAxis.Normalize();
						NewRotCoords.Origin = SpaceBases(s).Origin;
						SpaceBases(s) = NewRotCoords;
					}
					// Apply global translation.
					if( WorldSpacers(c).TransAlpha > 0.0f )
					{
						FVector TransVect = WorldSpacers(c).Trans;
						TransVect = TransVect.TransformVectorBy( CachedMeshTrafo.Inverse() );
						SpaceBases(s).Origin += TransVect * WorldSpacers(c).TransAlpha;
					}
				}
			}
			CachedSpaceBases(s) = SpaceBases(s);
		}
	}
	// End of pose determination.

	// For debugging mode: prepare the wireframe bone line drawing data.
	if( SceneNode && SceneNode->Viewport->bShowBones )
	{
		DebugPivots.Empty();
		DebugPivots.Add( SpaceBases.Num() );
		DebugParents.Empty();
		DebugParents.Add( SpaceBases.Num() );
		for( INT s=0; s<SpaceBases.Num(); s++ )
		{
			DebugParents(s) = Mesh.RefSkeleton(s).ParentIndex;
			DebugPivots(s)  = SpaceBases(s).Origin;
		}
	}

	// For the normals display: the number of influences of each point, once.
	if( SceneNode && SceneNode->Viewport->bShowNormals )
	{
		if( !DebugInfluences.Num() )
		{
			DebugInfluences.Add( Mesh.Points.Num() );
			for( INT g=0; g<Mesh.MultiBlends.Num(); g++ )
			{
				INT NumPoints = Mesh.MultiBlends(g).PointIndices.Num();
				for( INT i=0; i<NumPoints; i++ )
					DebugInfluences( Mesh.MultiBlends(g).PointIndices(i) ) = g+1;
			}
		}
	}

	// ">stat anim": a line for every channel of any animated mesh.
	if( SceneNode && SceneNode->Viewport && SceneNode->Viewport->Actor->XLevel->Engine->bShowAnimStats )
	{
		if( Blends.Num() && SceneNode->Viewport->Canvas )
		{
			UCanvas* Canvas = SceneNode->Viewport->Canvas;
			FString AnimString;
			AnimString = FString::Printf( TEXT(" Animation - mesh:%s actor:%s  instance:%s channels:"), Mesh.GetName(), AnimOwner->GetName(), GetName() );
			Canvas->CurY += 6;
			for( INT c=0; c<Blends.Num(); c++ )
			{
				if( Blends(c).AnimSequence != NAME_None )
				{
					HMeshAnim Seq = GetAnimNamed( Blends(c).AnimSequence );
					FLOAT NumFrames = Seq ? AnimGetFrameCount(Seq) : 1.0;
					AnimString = FString::Printf( TEXT("[%i] (%s) Seq:{%s} animframe: %4.2f frames: %i tweening %i alpha %f rate %f"), c, AnimOwner->GetName(), *Blends(c).AnimSequence, Blends(c).AnimFrame, (INT)NumFrames, IsAnimTweening(c), Blends(c).BlendAlpha, Blends(c).AnimRate );
					// (The stock passes the FString itself through the "..."; its first member is the text.)
					DrawStat( Canvas, FColor(255,255,0), 4, TEXT(" Anim: [%s]"), *AnimString );
				}
			}
		}
	}
	unguard;
}

// (Stock 0x10438e20.) The skinned points for conversion to other primitives. As in the stock code, the skinning is
// asked with no scene node and no destination: it counts its statistics through the scene node and writes the
// points to the destination, so this fails the same way the stock one does; the points copied out are the ones
// GetFrame left in the buffer.
void USkeletalMeshInstance::GetMeshVerts( AActor* Owner, FVector* ResultVerts, INT Size, INT& LODRequest )
{
	guard(USkeletalMeshInstance::GetMeshVerts);
	TArray<FVector> Verts;
	USkeletalMesh* Mesh = (USkeletalMesh*)GetMesh();
	Verts.AddZeroed( Mesh->Points.Num() );
	GetFrame( Owner, NULL, (FVector*)Verts.GetData(), sizeof(FVector), LODRequest, GF_RawVerts );
	ComputeSkinVerts( NULL, Mesh, this, NULL, 0, LODRequest, GF_RawVerts );
	for( INT i=0; i<LODRequest; i++ )
	{
		*ResultVerts = ((FVector*)Verts.GetData())[i];
		*(BYTE**)&ResultVerts += Size;
	}
	unguard;
}

// (Stock 0x1042fb50.) Mesh-to-world matrix, for rendering and visibility bounding boxes.
FMatrix USkeletalMeshInstance::MeshToWorld()
{
	FMatrix NewMatrix =
		FScaleMatrix( OurActor->DrawScale3D * OurActor->DrawScale * OurMesh->Scale ) *
		FRotationMatrix( OurMesh->RotOrigin ) *
		FRotationMatrix( OurActor->Rotation ) *
		FTranslationMatrix( OurActor->Location + OurActor->PrePivot );

	FVector XAxis( NewMatrix.M[0][0], NewMatrix.M[1][0], NewMatrix.M[2][0] );
	FVector YAxis( NewMatrix.M[0][1], NewMatrix.M[1][1], NewMatrix.M[2][1] );
	FVector ZAxis( NewMatrix.M[0][2], NewMatrix.M[1][2], NewMatrix.M[2][2] );

	if( !bForceRawOffset )
	{
		NewMatrix.M[3][0] += - OurMesh->Origin | XAxis;
		NewMatrix.M[3][1] += - OurMesh->Origin | YAxis;
		NewMatrix.M[3][2] += - OurMesh->Origin | ZAxis;
	}
	return NewMatrix;
}

// (Stock 0x10435dc0.) Build 829's: software skinning into each smooth section's own dynamic vertex stream, a
// per-section index list for the LOD level (SectionLODs, rebuilt only when the vertex count moves by more than
// 12% / 11%), no impostors, overlays or LOD models, and projectors drawn through a TexMatrix and FinalBlend of
// its own rather than FProjectorRenderInfo::GetMaterial.
void USkeletalMeshInstance::Render( FDynamicActor* Owner,FLevelSceneNode* SceneNode,TList<FDynamicLight*>* Lights,FRenderInterface* RI )
{
	guard(USkeletalMeshInstance::Render);

	DWORD RenderCycles=0; clock(RenderCycles);

	AActor*			Actor	= Owner->Actor;
	USkeletalMesh*	Mesh	= (USkeletalMesh*)Actor->Mesh;

	// Normals (as displaced points) and the sections' vertex streams.
	Mesh->RenderPreProcess();

	if( SectionLODs.Num() == 0 )
	{
		SectionLODs.AddZeroed( Mesh->SmoothSections.Num() );
		CurrentLODVerts = -1000;
	}

	// Vertex count for the level of detail.
	FLOAT FovBias			= appTan( SceneNode->Viewport->Actor->FovAngle*(PI/360.0) );
	FLOAT CpxBias			= Mesh->Points.Num() * 0.003f + 0.25f;	// (0.25 + 0.75*Points/250)
	FLOAT ResolutionBias	= SceneNode->Viewport->SizeX * 0.00109375f + 0.3f;	// (0.3 + 0.7*SizeX/640)
	FLOAT Z					= Max( SceneNode->Project(Actor->Location).W - Mesh->LODZDisplace, 1.0f );
	FLOAT DetailDiv			= Z * Mesh->LODStrength * CpxBias * FovBias;
	FLOAT MeshVertLOD		= Actor->DrawScale / DetailDiv * Mesh->MeshScaleMax * Actor->LODBias * Actor->DrawScale3D.GetMax() * ResolutionBias * 420.f;
	FLOAT TargetSubset		= Max( Mesh->Points.Num() * MeshVertLOD, (FLOAT)Mesh->LODMinVerts );
	INT   LODRequest		= Min( appRound(TargetSubset), Mesh->Points.Num() );

	// Wireframe shading?
	UBOOL bWire = SceneNode->Viewport->IsWire() || bForceWireframe;
	DWORD ExtraFlags = 0;
	if( bWire )
		ExtraFlags = PF_Wireframe | PF_FlatShaded;
	if( SceneNode->Viewport->Actor->RendMap == REN_LightingOnly )
		ExtraFlags |= PF_FlatShaded;

	// Rebuild the sections' index lists when the vertex count moved enough (or reached the full mesh).
	DWORD LODCycles=0; clock(LODCycles);
	if( LODRequest >= (INT)(CurrentLODVerts * 1.12f) || LODRequest <= (INT)(CurrentLODVerts * 0.89f)
	||	(LODRequest == Mesh->Points.Num() && CurrentLODVerts < LODRequest) )
	{
		CurrentLODVerts = LODRequest;
		if( LODRequest < Mesh->Points.Num() )
		{
			// The faces of this level, their wedges collapsed down to it.
			for( INT s=0; s<Mesh->SmoothSections.Num(); s++ )
			{
				FLODMeshSection& Section	= Mesh->SmoothSections(s);
				INT MinIndex				= Section.MinIndex;
				INT FirstFace				= Section.FirstFace;
				INT LodFaces				= 0;
				INT MaxIndex				= 0;
				SectionLODs(s).IndexBuffer.Indices.Empty( 0x80 );
				for( INT f=0; f<Mesh->SmoothSections(s).TotalFaces; f++ )
				{
					INT FaceIndex = f + FirstFace;
					if( Mesh->FaceLevel(FaceIndex) <= LODRequest )
					{
						FMeshFace Face = Mesh->Faces(FaceIndex);
						for( INT v=0; v<3; v++ )
						{
							_WORD WedgeIndex = Face.iWedge[v];
							while( Mesh->Wedges(WedgeIndex).iVertex >= LODRequest && WedgeIndex != 0 )
								WedgeIndex = Mesh->CollapseWedgeThus(WedgeIndex);
							INT Index = WedgeIndex - MinIndex;
							if( Index < 0 )
								Index = 0;
							if( MaxIndex < Index )
								MaxIndex = Index;
							_WORD SectionIndex = Index;
							SectionLODs(s).IndexBuffer.Indices.AddItem( SectionIndex );
						}
						LodFaces++;
					}
				}
				SectionLODs(s).NumFaces = LodFaces;
				SectionLODs(s).NumVerts = MaxIndex + 1;
			}
		}
		else
		{
			// All faces.
			for( INT s=0; s<Mesh->SmoothSections.Num(); s++ )
			{
				INT MinIndex	= Mesh->SmoothSections(s).MinIndex;
				INT FirstFace	= Mesh->SmoothSections(s).FirstFace;
				INT i			= 0;
				SectionLODs(s).IndexBuffer.Indices.Empty( 0 );
				SectionLODs(s).IndexBuffer.Indices.Add( Mesh->SmoothSections(s).TotalFaces * 3 );
				for( INT f=0; f<Mesh->SmoothSections(s).TotalFaces; f++ )
				{
					FMeshFace Face = Mesh->Faces(f + FirstFace);
					SectionLODs(s).IndexBuffer.Indices(i  ) = Face.iWedge[0] - MinIndex;
					SectionLODs(s).IndexBuffer.Indices(i+1) = Face.iWedge[1] - MinIndex;
					SectionLODs(s).IndexBuffer.Indices(i+2) = Face.iWedge[2] - MinIndex;
					i += 3;
				}
				SectionLODs(s).NumFaces = Mesh->SmoothSections(s).TotalFaces;
				SectionLODs(s).NumVerts = Mesh->SmoothSections(s).TotalVerts;
			}
		}
	}
	LODRequest = CurrentLODVerts;
	unclock(LODCycles);
	SKEL_RENDER_STATS->Mesh_LODCycles += LODCycles;

	// The pose, and the skin from it.
	INT LODVerts = LODRequest;
	DWORD FrCycles=0; clock(FrCycles);
	GetFrame( Actor, SceneNode, NULL, 0, LODVerts, GF_FullSkin );
	unclock(FrCycles);
	SKEL_RENDER_STATS->Mesh_FrCycles += FrCycles;
	ComputeSkinVerts( SceneNode, Mesh, this, NULL, 0, LODVerts, GF_FullSkin );

	UBOOL bShowBones = SceneNode && SceneNode->Viewport->bShowBones && DebugPivots.Num();
	UBOOL bDrawSkin  = SceneNode && !SceneNode->Viewport->bHideSkin;

	FMatrix LocalToWorld = MeshToWorld();
	RI->SetTransform( TT_LocalToWorld, LocalToWorld );

	if( bDrawSkin )
	{
		INT NumWedges = 0, NumTriangles = 0, NumSections = 0, NumLights = 0;
		FSphere LitSphere( FVector(0,0,0), 0 );

		// Lighting.
		if( bWire )
		{
			FColor WireColor = SceneNode->Viewport->GetOuterUClient()->Engine->C_AnimMesh;
			FColor Color;
			if( Actor->bSelected && (SceneNode->Viewport->Actor->ShowFlags & SHOW_SelectionHighlight) )
				Color = FColor(120,255,75,255);
			else
				Color = FColor( WireColor.Plane() );
			RI->SetAmbientLight( Color );
			RI->EnableLighting( 1, 1, 0, NULL, 0, FSphere(FVector(0,0,0),0) );
		}
		else if( Actor->bSelected && (SceneNode->Viewport->Actor->ShowFlags & SHOW_SelectionHighlight) )
		{
			// Green selection highlight.
			RI->SetAmbientLight( FColor(128,255,128,255) );
			RI->EnableLighting( 1, 1, 0, NULL, 0, FSphere(FVector(0,0,0),0) );
		}
		else if( !Actor->bUnlit && SceneNode->Viewport->IsLit() )
		{
			// Lit around the root bone: the actor's bounding sphere, moved by where the root is from the actor.
			FVector RootLocation = LocalToWorld.TransformFPlane( FPlane(SpaceBases(0).Origin,1.f) );
			FVector RootDelta = RootLocation - Actor->Location;
			LitSphere = FSphere( Owner->BoundingSphere + FPlane(RootDelta,0.f), Owner->BoundingSphere.W );
			RI->EnableLighting( 1, 0, 1, NULL, SceneNode->Viewport->Actor->RendMap == REN_LightingOnly, LitSphere );
			INT LightsLimit = 8;
			for( TList<FDynamicLight*>* LightList = Lights; LightList && NumLights < LightsLimit; LightList = LightList->Next )
				RI->SetLight( NumLights++, LightList->Element, 1.f );
			RI->SetAmbientLight( Owner->AmbientColor );
		}
		else RI->SetAmbientLight( FColor(255,255,255,255) );

		// Draw the sections.
		DWORD DrawCycles=0; clock(DrawCycles);
		for( INT s=0; s<Mesh->SmoothSections.Num(); s++ )
		{
			FLODMeshSection& Section = Mesh->SmoothSections(s);
			Section.VertexStream.SetPartialSize( SectionLODs(s).NumVerts );
			if( SectionLODs(s).NumFaces && Section.VertexStream.GetPartialSize() )
			{
				DWORD MountingCycles=0; clock(MountingCycles);
				INT BaseVertexIndex = RI->SetDynamicStream( VS_FixedFunction, &Section.VertexStream );
				unclock(MountingCycles);
				SKEL_RENDER_STATS->Mesh_MountingCycles += MountingCycles;

				DWORD IbCycles=0; clock(IbCycles);
				INT BaseIndex;
				{
					FRawIndexBuffer IndexBuffer = SectionLODs(s).IndexBuffer;	// (a copy: the array's own items have no table)
					BaseIndex = RI->SetDynamicIndexBuffer( &IndexBuffer, BaseVertexIndex );
				}
				unclock(IbCycles);
				SKEL_RENDER_STATS->Mesh_IbCycles += IbCycles;

				if( !SceneNode->Viewport->IsWire() && !bForceWireframe )
				{
					if( SceneNode->Viewport->Actor->RendMap == REN_LightingOnly )
					{
						DECLARE_STATIC_UOBJECT( UShader, MeshFlatShader, {} );
						RI->SetMaterial( MeshFlatShader );
					}
					else
						RI->SetMaterial( ((USkeletalMeshInstance*)Mesh->MeshGetInstance(Actor))->GetTexture( Mesh->MeshMaterials(Section.MaterialIndex).MaterialIndex, Actor ) );
				}
				else
				{
					DECLARE_STATIC_UOBJECT( UShader, MeshWireframeShader, { MeshWireframeShader->Wireframe = 1; } );
					RI->SetMaterial( MeshWireframeShader );
				}

				RI->DrawPrimitive( PT_TriangleList, BaseIndex, SectionLODs(s).NumFaces, 0, SectionLODs(s).NumVerts - 1 );

				// Projectors on the actor.
				if( Actor->Projectors.Num() )
				{
					RI->PushState();
					RI->SetZBias( 1 );
					for( INT p=0; p<Actor->Projectors.Num(); p++ )
					{
						FProjectorRenderInfo* ProjectorInfo = Actor->Projectors(p);
						if( !ProjectorInfo->Render( Actor->Level->TimeSeconds ) )
						{
							Actor->Projectors.Remove( p-- );
							continue;
						}
						if( (ExtraFlags & PF_Unlit) && !(ProjectorInfo->ProjectorFlags & PRF_ProjectOnUnlit) )
							continue;

						UFinalBlend* FinalBlend = Cast<UFinalBlend>( ProjectorInfo->Material );
						DECLARE_STATIC_UOBJECT( UTexMatrix, ProjectorTexMatrix,
						{
							ProjectorTexMatrix->TexCoordSource = TCS_WorldCoords;
							ProjectorTexMatrix->TexCoordCount = TCN_3DCoords;
						} );
						DECLARE_STATIC_UOBJECT( UFinalBlend, ProjectorFinalBlend,
						{
							ProjectorFinalBlend->Material = ProjectorTexMatrix;
							ProjectorFinalBlend->ZWrite = 0;
						} );
						ProjectorTexMatrix->Material = FinalBlend ? FinalBlend->Material : ProjectorInfo->Material;
						ProjectorTexMatrix->Matrix = ProjectorInfo->Matrix;
						ProjectorTexMatrix->TexCoordProjected = (ProjectorInfo->ProjectorFlags & PRF_Projected) != 0;
						ProjectorFinalBlend->FrameBufferBlending = FinalBlend ? FinalBlend->FrameBufferBlending : (BYTE)FB_Modulate;

						RI->EnableLighting( 0, 0, 0, NULL, 0, FSphere(FVector(0,0,0),0) );
						RI->SetMaterial( ProjectorFinalBlend );
						RI->DrawPrimitive( PT_TriangleList, BaseIndex, SectionLODs(s).NumFaces, 0, SectionLODs(s).NumVerts - 1 );
					}
					RI->PopState();
				}

				NumTriangles += SectionLODs(s).NumFaces;
				NumSections++;
				NumWedges += SectionLODs(s).NumVerts;
			}
		}
		unclock(DrawCycles);
		RETAIL_STAT(SKEL_RENDER_STATS,0x12c) += DrawCycles;
		SKEL_RENDER_STATS->Mesh_Wedges += NumWedges;
		SKEL_RENDER_STATS->Mesh_Sections += NumSections;
		SKEL_RENDER_STATS->Mesh_Triangles += NumTriangles;

		// Lights off again.
		for( INT l=0; l<NumLights; l++ )
			RI->SetLight( l, NULL, 1.f );
		RI->EnableLighting( 0, 1, 0, NULL, 0, FSphere(FVector(0,0,0),0) );
	}

	// The skeleton (debugging).
	if( bShowBones )
	{
		FLineBatcher LineBatcher( RI, 1 );
		FVector*	Pivots		= (FVector*)DebugPivots.GetData();
		INT*		Parents		= (INT*)DebugParents.GetData();
		FColor		BoneColor	= FColor( Actor->bSelected ? FPlane(0.3f,1.2f,0.3f,0.f) : FPlane(2.f,2.f,2.f,0.f) );
		for( INT i=0; i<DebugPivots.Num(); i++ )
		{
			if( Parents[i] != i )
				LineBatcher.DrawLine( Pivots[i], Pivots[Parents[i]], BoneColor );
		}
		if( DebugPivots.Num() )
			LineBatcher.DrawLine( FVector(0,0,0), Pivots[0], FColor(220,0,245,0) );
		LineBatcher.Flush( 0 );

		// Each bone's axes, in world space.
		RI->SetTransform( TT_LocalToWorld, FMatrix::Identity );
		FColor XColor = FColor( FPlane(1.f,0.f,0.f,0.f) );
		FColor YColor = FColor( FPlane(0.f,1.f,0.f,0.f) );
		FColor ZColor = FColor( FPlane(0.f,0.f,1.f,0.f) );
		for( INT i=0; i<DebugPivots.Num(); i++ )
		{
			if( Parents[i] != i && CachedSpaceBases.Num() >= DebugPivots.Num() )
			{
				FVector Pivot		= Pivots[i];
				FMatrix BoneMatrix	= CachedSpaceBases(i).Matrix() * LocalToWorld;
				FVector Origin		= LocalToWorld.TransformFPlane( FPlane(Pivot,1.f) );

				FVector Axis = BoneMatrix.TransformFPlane( FPlane(1.f,0.f,0.f,0.f) );
				Axis.Normalize();
				LineBatcher.DrawLine( Origin, Origin + Axis*7.f, XColor );

				Axis = BoneMatrix.TransformFPlane( FPlane(0.f,1.f,0.f,0.f) );
				Axis.Normalize();
				LineBatcher.DrawLine( Origin, Origin + Axis*7.f, YColor );

				Axis = BoneMatrix.TransformFPlane( FPlane(0.f,0.f,1.f,0.f) );
				Axis.Normalize();
				LineBatcher.DrawLine( Origin, Origin + Axis*7.f, ZColor );
			}
		}
		LineBatcher.Flush( 0 );
		RI->SetTransform( TT_LocalToWorld, LocalToWorld );
	}

	if( SceneNode )
	{
		// The visibility bounding box.
		if( SceneNode->Viewport->bShowBounds )
		{
			FLineBatcher LineBatcher( RI, 1 );
			FBox Box = Owner->BoundingBox;
			RI->SetTransform( TT_LocalToWorld, FMatrix::Identity );
			LineBatcher.DrawBox( Box, FColor(72,90,255,255) );
		}

		// The skin's normals (points in wireframe), coloured by the number of influences of their vertex.
		if( SceneNode && SceneNode->Viewport->bShowNormals )
		{
			FLineBatcher LineBatcher( RI, 1 );
			RI->SetTransform( TT_LocalToWorld, FMatrix::Identity );
			if( DebugInfluences.Num() )
			{
				for( INT s=0; s<Mesh->SmoothSections.Num(); s++ )
				{
					INT SectionVerts = Mesh->SmoothSections(s).VertexStream.GetPartialSize();
					for( INT v=0; v<SectionVerts; v++ )
					{
						FLODMeshSection& Section = Mesh->SmoothSections(s);
						FVector Position = Section.VertexStream.Vertices(v).Position;
						INT     Point    = Mesh->Wedges(Section.MinIndex + v).iVertex;
						BYTE    Influences;
						FColor  Color;
						if( Point < DebugInfluences.Num() && Point < LODRequest )
						{
							Influences = DebugInfluences(Point);
							if( Influences == 1 )
								Color = FColor( FPlane(0.f,0.8f,0.f,0.f) );
							else if( Influences == 2 )
								Color = FColor( FPlane(0.8f,0.2f,0.f,0.f) );
							else if( Influences == 3 )
								Color = FColor( FPlane(0.8f,0.f,1.f,0.f) );
							else if( Influences == 4 )
								Color = FColor( FPlane(0.15f,0.75f,1.f,0.f) );
							else if( Influences >= 5 )
								Color = FColor( FPlane(0.9f,0.9f,0.9f,0.f) );
						}
						else Influences = 0;

						APlayerController* ViewActor = SceneNode->Viewport->Actor;
						if( (!ViewActor || (ViewActor->RendMap!=REN_OrthXY && ViewActor->RendMap!=REN_OrthXZ && ViewActor->RendMap!=REN_OrthYZ)) && Influences )
						{
							if( bWire )
							{
								FVector WorldPosition = LocalToWorld.TransformFPlane( FPlane(Position,1.f) );
								LineBatcher.DrawPoint( SceneNode, WorldPosition, Color );
							}
							else
							{
								FVector Normal = LocalToWorld.TransformFPlane( FPlane(Section.VertexStream.Vertices(v).Normal,0.f) );
								Normal.Normalize();
								FVector WorldPosition = LocalToWorld.TransformFPlane( FPlane(Position,1.f) );
								LineBatcher.DrawLine( WorldPosition, WorldPosition + Normal*3.f, Color );
							}
						}
					}
				}
			}
		}
	}

	unclock(RenderCycles);
	SKEL_RENDER_STATS->Mesh_RenderCycles += RenderCycles;

	unguard;
}
#undef SKEL_RENDER_STATS

/*-----------------------------------------------------------------------------
	USkeletalMeshInstance: bounds, bones and root motion.
-----------------------------------------------------------------------------*/

// (Stock 0x1042ea00.) Bounds from the reference pose's points, extended (the animations are only linked at run time).
void USkeletalMeshInstance::MeshBuildBounds()
{
	guard(USkeletalMeshInstance::MeshBuildBounds);

	USkeletalMesh* Mesh = (USkeletalMesh*)GetMesh();

	GWarn->StatusUpdatef( 0, 0, TEXT("Bounding skeletal mesh") );

	Mesh->BoundingBox    = FBox   ( (FVector*)Mesh->Points.GetData(), Mesh->Points.Num() );
	Mesh->BoundingSphere = FSphere( (FVector*)Mesh->Points.GetData(), Mesh->Points.Num() );

	FBox Temp = Mesh->BoundingBox;

	// Tighter: scale up by + S x the distance from the midpoint; conservative bounds for players/models.
	FVector MidMesh = 0.5f*(Temp.Min + Temp.Max);
	Mesh->BoundingBox.Min = Temp.Min + 1.0f*(Temp.Min - MidMesh);
	Mesh->BoundingBox.Max = Temp.Max + 1.0f*(Temp.Max - MidMesh);

	// Tuck up the bottom. - this rarely extends lower than a reference pose's ( having its feet on the floor.)
	Mesh->BoundingBox.Min.Z = Temp.Min.Z + 0.1f*(Temp.Min.Z - MidMesh.Z);

	Mesh->BoundingSphere.W *= 1.4f;

	debugf( NAME_Log, TEXT("BoundingBox (mesh) (%f,%f,%f)-(%f,%f,%f) BoundingSphere (%f,%f,%f) %f"),
		Mesh->BoundingBox.Min.X, Mesh->BoundingBox.Min.Y, Mesh->BoundingBox.Min.Z,
		Mesh->BoundingBox.Max.X, Mesh->BoundingBox.Max.Y, Mesh->BoundingBox.Max.Z,
		Mesh->BoundingSphere.X, Mesh->BoundingSphere.Y, Mesh->BoundingSphere.Z, Mesh->BoundingSphere.W );

	unguard;
}

// (Stock 0x1042dbe0.)
void USkeletalMeshInstance::SetScale( FVector NewScale )
{
	guard(USkeletalMeshInstance::SetScale);
	USkeletalMesh* Mesh = (USkeletalMesh*)GetMesh();

	Mesh->Scale = NewScale;
	// Maximum mesh scaling dimension for LOD gauging. Somewhat arbitrary.
	Mesh->MeshScaleMax = Max( Abs(Mesh->Scale.X), Max( Abs(Mesh->Scale.Y), Abs(Mesh->Scale.Z) ) ) * Mesh->BoundingSphere.W * ( 5.0f * 1.0f / 128.0f );
	unguard;
}

// (Stock 0x1042f1e0.) A bone's coordinates in world space; the pose is brought up to date first. (The rotation
// from CachedSpaceBases, the origin from SpaceBases.)
FCoords USkeletalMeshInstance::GetBoneCoords( DWORD BoneIdx )
{
	// Evaluate skeleton if not already present / updated.
	if( !CachedSpaceBases.Num() || (LastGTicks < GTicks) )
	{
		AActor* Owner = GetActor();
		if( Owner )
		{
			INT DummyVerts;
			GetFrame( Owner, NULL, NULL, 0, DummyVerts, GF_BonesOnly );
		}
	}

	if( CachedSpaceBases.Num() && BoneIdx < (DWORD)CachedSpaceBases.Num() )
	{
		FMatrix MeshToWorldMatrix = MeshToWorld();
		FMatrix JointMatrix = CachedSpaceBases(BoneIdx).Matrix();
		JointMatrix = JointMatrix * MeshToWorldMatrix;

		FVector Origin, XAxis, YAxis, ZAxis, Axis = FVector(1.0f,0.0f,0.0f);
		XAxis = JointMatrix.TransformNormal( Axis );
		XAxis.Normalize();

		Axis = FVector(0.0f,1.0f,0.0f);
		YAxis = JointMatrix.TransformNormal( Axis );
		YAxis.Normalize();

		Axis = FVector(0.0f,0.0f,1.0f);
		ZAxis = JointMatrix.TransformNormal( Axis );
		ZAxis.Normalize();

		Origin = MeshToWorldMatrix.TransformFVector( SpaceBases(BoneIdx).Origin );

		return FCoords( Origin, XAxis, YAxis, ZAxis );
	}
	else
		return GMath.UnitCoords;
}

// (Stock 0x1042f8a0.) The coordinates of a tag's bone (as of the last pose; not brought up to date).
FCoords USkeletalMeshInstance::GetTagCoords( FName TagAlias )
{
	USkeletalMesh& Mesh = *(USkeletalMesh*)GetMesh();

	FName BoneName = NAME_None;
	for( INT i=0; i<Mesh.TagAliases.Num(); i++ )
	{
		if( Mesh.TagAliases(i) == TagAlias )
		{
			BoneName = Mesh.TagNames(i);
			break;
		}
	}
	INT BoneIdx = MatchRefBone( BoneName );

	if( (BoneIdx > -1) && CachedSpaceBases.Num() && BoneIdx < CachedSpaceBases.Num() )
		return CachedSpaceBases(BoneIdx) * CachedMeshTrafo;
	else
		return GMath.UnitCoords;
}

// (Stock 0x1042f830.)
FRotator USkeletalMeshInstance::GetBoneRotation( FName BoneName, INT Space )
{
	INT BoneIdx = MatchRefBone( BoneName );
	if( BoneIdx < 0 )
	{
		debugf( TEXT("GetBoneRotation: Bone [%s] not found in skeleton."), *BoneName );
		return FRotator(0,0,0);
	}
	return GetBoneRotation( (DWORD)BoneIdx, Space );
}

// (Stock 0x1042f740.) Rotation: separate since it needs special handling that's cumbersome in script.
FRotator USkeletalMeshInstance::GetBoneRotation( DWORD BoneIdx, INT Space )
{
	// Evaluate skeleton if not already present / updated.
	if( !CachedSpaceBases.Num() || (LastGTicks < GTicks) )
	{
		AActor* Owner = GetActor();
		if( Owner )
		{
			INT DummyVerts;
			GetFrame( Owner, NULL, NULL, 0, DummyVerts, GF_BonesOnly );
		}
	}
	if( CachedSpaceBases.Num() && BoneIdx < (DWORD)CachedSpaceBases.Num() )
	{
		// Construct global.
		FCoords Cached = CachedSpaceBases(BoneIdx).Transpose();
		FCoords LocalSpace = Cached * CachedMeshTrafo;
		return LocalSpace.OrthoRotation();
	}
	else
	{
		return FRotator(0,0,0);
	}
}

// (Stock 0x1042d000.) Retrieve the rotation since the last lock directly from the root bone animation.
FRotator USkeletalMeshInstance::GetRootRotation()
{
	// Update RootRotation directly from root track via calling GetFrame.
	if( bRootTrafoStale )
	{
		AActor* Owner = GetActor();
		if( Owner )
		{
			INT DummyVerts;
			GetFrame( Owner, NULL, NULL, 0, DummyVerts, GF_RootOnly );
		}
	}
	return RootRotation;
}

// (Stock 0x1042cfa0.) Retrieve the location since the last lock directly from the root bone animation.
FVector USkeletalMeshInstance::GetRootLocation()
{
	// Update RootLocation directly from root track via calling GetFrame.
	if( bRootTrafoStale )
	{
		AActor* Owner = GetActor();
		if( Owner )
		{
			INT DummyVerts;
			GetFrame( Owner, NULL, NULL, 0, DummyVerts, GF_RootOnly );
		}
	}
	return RootLocation;
}

// (Stock 0x1042d060.) The root track is brought up to date; the rotation delta itself is not implemented (zero).
FRotator USkeletalMeshInstance::GetRootRotationDelta()
{
	guard(USkeletalMeshInstance::GetRootRotationDelta);
	if( bRootTrafoStale )
	{
		AActor* Owner = GetActor();
		if( Owner )
		{
			INT DummyVerts;
			GetFrame( Owner, NULL, NULL, 0, DummyVerts, GF_RootOnly );
		}
	}
	FRotator OutRot = FRotator(0,0,0);
	return OutRot;
	unguard;
}

// (Stock 0x1042f980.) Retrieve location since last retrieval OR lock.
FVector USkeletalMeshInstance::GetRootLocationDelta()
{
	guard(USkeletalMeshInstance::GetRootLocationDelta);
	if( bRootTrafoStale )
	{
		AActor* Owner = GetActor();
		if( Owner )
		{
			INT DummyVerts;
			GetFrame( Owner, NULL, NULL, 0, DummyVerts, GF_RootOnly );
		}
	}

	FVector OutLoc = RootLocation - LastRootLocation;
	LastRootLocation = RootLocation;

	if( bRelockRoot )
		LockRootMotion(1);

	return OutLoc;
	unguard;
}

// (Stock 0x1042d120.) Locks the current setup of turning raw root motion into world motion. Retail: one mode only
// (no separate cinematic lock).
UBOOL USkeletalMeshInstance::LockRootMotion( INT Lock )
{
	guard(USkeletalMeshInstance::LockRootMotion);

	RootMotionMode = Lock;
	bRootTrafoStale = 1;
	PrevFrame = 0.0f;

	USkeletalMesh& Mesh = *(USkeletalMesh*)GetMesh();
	AActor* Owner = GetActor();
	if( !Owner )
		return 0;

	FScale SkeletalScale = FScale( Mesh.Scale * Owner->DrawScale * Owner->DrawScale3D, 0.0f, SHEER_None );
	LockedLocalTrafo = GMath.UnitCoords * ( Owner->Location + Owner->PrePivot ) * Owner->Rotation * Mesh.RotOrigin * SkeletalScale;

	// Get and lock current location.
	GetRootLocation();
	LastRootLocation = RootLocation;	// Current actor pos is 'relative 0' again.
	LockedRootTrafo  = NewRootRaw;		// Raw root bone FCoords.
	PrevRootTrafo    = NewRootTrafo;	// Cooked root trafo.
	LastRootRotation = RootRotation;	// Rotation update.

	bRelockRoot = 0;
	return 1;
	unguard;
}

// (Stock 0x1042faa0.)
UBOOL USkeletalMeshInstance::EnableChannelNotify( INT Channel, INT Switch )
{
	guard(USkeletalMeshInstance::EnableChannelNotify);
	if( !ValidateAnimChannel(Channel) )
		return 0;
	Blends( Channel ).bNotifyIgnore = !Switch;
	return 1;
	unguard;
}

// (Stock 0x1042dae0.) A bone by name, or by a tag's alias for it.
INT USkeletalMeshInstance::MatchRefBone( FName StartBoneName )
{
	USkeletalMesh& Mesh = *(USkeletalMesh*)GetMesh();
	INT Bone = -1;
	if( StartBoneName != NAME_None )
	{
		// Match possible 'attachtag' bone names first.
		for( INT t=0; t<Mesh.TagAliases.Num(); t++ )
		{
			if( StartBoneName == Mesh.TagAliases(t) )
			{
				StartBoneName = Mesh.TagNames(t);
				break;
			}
		}
		// Search though regular bone names.
		for( INT p=0; p<((USkeletalMesh*)GetMesh())->RefSkeleton.Num(); p++ )
		{
			if( ((USkeletalMesh*)GetMesh())->RefSkeleton(p).Name == StartBoneName )
			{
				Bone = p;
				break;
			}
		}
	}
	return Bone;
}

// (Stock 0x1042dcf0.) Note: channel 0 is the base channel.
UBOOL USkeletalMeshInstance::ValidateAnimChannel( INT TestChannel )
{
	if( TestChannel > MAXSKELANIMCHANNELS || TestChannel < 0 )
		return 0; // Arbitrary limit.

	// Make sure up to TestChannel channels are allocated but no more.
	if( Blends.Num() <= TestChannel )
	{
		while( Blends.Num() <= TestChannel )
			Blends.AddZeroed(1);
		Blends.Shrink();
	}
	return 1;
}

// (Stock 0x1042e350.)
UBOOL USkeletalMeshInstance::SetBoneScale( INT Slot, FLOAT BoneScale, FName BoneName )
{
	guard(USkeletalMeshInstance::SetBoneScale);

	if( (Slot < 0) || (Slot > MAXSKELBONESCALERS) )
		return 0; // Arbitrary limit.

	if( Scalers.Num() <= Slot )
	{
		while( Scalers.Num() <= Slot )
		{
			// Add empty scalers.
			Scalers.AddZeroed(1);
			Scalers(Scalers.Num()-1).Bone = -1;
		}
		Scalers.Shrink();
	}

	// Set or clear the bone scaler.
	if( (BoneScale == 1.0f) || (BoneName == NAME_None) )
	{
		// Erase scaler.
		Scalers(Slot).Bone = -1;
		Scalers(Slot).BoneName = NAME_None;
	}
	else
	{
		INT StartBone = MatchRefBone( BoneName );
		if( StartBone >= 0 )
		{
			// Located bone.
			Scalers(Slot).Bone         = StartBone;
			Scalers(Slot).BoneName     = BoneName;
			Scalers(Slot).ScaleUniform = BoneScale;
		}
	}
	return 1;
	unguard;
}

// (Stock 0x1042e4d0.)
UBOOL USkeletalMeshInstance::SetBoneLocation( FName BoneName, FVector BoneTrans, FLOAT Alpha )
{
	if( Directors.Num() >= MAXSKELBONEMOVERS )
		return 0; // Arbitrary limit.

	INT StartBone = MatchRefBone( BoneName );
	if( StartBone >= 0 )
	{
		INT ThisDir = -1;
		for( INT t=0; t<Directors.Num(); t++ )
		{
			if( Directors(t).BoneName == BoneName )
			{
				ThisDir = t;
				break;
			}
		}
		if( ThisDir < 0 )
		{
			// New bone controller.
			ThisDir = Directors.Num();
			Directors.Add();
			Directors(ThisDir).BoneName  = BoneName;
			Directors(ThisDir).TurnAlpha = 0.0f;
			Directors(ThisDir).Bone      = StartBone;
		}
		Directors(ThisDir).TransAlpha = Alpha;
		Directors(ThisDir).Trans      = BoneTrans;
		return 1;
	}
	return 0;
}

// (Stock 0x1042e5c0.)
UBOOL USkeletalMeshInstance::SetBoneRotation( FName BoneName, FRotator BoneTurn, INT Space, FLOAT Alpha )
{
	if( Directors.Num() >= MAXSKELBONEMOVERS )
		return 0; // Arbitrary limit.

	INT StartBone = MatchRefBone( BoneName );
	if( StartBone >= 0 )
	{
		INT ThisDir = -1;
		for( INT t=0; t<Directors.Num(); t++ )
		{
			if( Directors(t).BoneName == BoneName )
			{
				ThisDir = t;
				break;
			}
		}
		if( ThisDir < 0 )
		{
			// New bone controller.
			ThisDir = Directors.Num();
			Directors.Add();
			Directors(ThisDir).BoneName   = BoneName;
			Directors(ThisDir).TransAlpha = 0.0f;
			Directors(ThisDir).Bone       = StartBone;
		}
		Directors(ThisDir).Flags     = Space; // 0=local 1=global 2=refpose space.
		Directors(ThisDir).TurnAlpha = Alpha;
		Directors(ThisDir).Turn      = BoneTurn;
		return 1;
	}
	return 0;
}

// (Stock 0x1042e6b0.) Set a bone direction in worldspace.
UBOOL USkeletalMeshInstance::SetBoneDirection( FName BoneName, FRotator BoneTurn, FVector BoneTrans, FLOAT Alpha )
{
	if( WorldSpacers.Num() >= MAXSKELBONEMOVERS )
		return 0; // Arbitrary limit.

	INT StartBone = MatchRefBone( BoneName );
	if( StartBone >= 0 )
	{
		INT ThisDir = -1;
		// Existing controller?
		for( INT t=0; t<WorldSpacers.Num(); t++ )
		{
			if( WorldSpacers(t).BoneName == BoneName )
			{
				ThisDir = t;
				break;
			}
		}
		if( ThisDir < 0 )
		{
			// New bone controller.
			ThisDir = WorldSpacers.Num();
			WorldSpacers.Add();
			WorldSpacers(ThisDir).BoneName   = BoneName;
			WorldSpacers(ThisDir).TransAlpha = 0.0f;
			WorldSpacers(ThisDir).Bone       = StartBone;
		}
		WorldSpacers(ThisDir).Flags      = 0;
		WorldSpacers(ThisDir).TurnAlpha  = Alpha;
		WorldSpacers(ThisDir).TransAlpha = Alpha;
		WorldSpacers(ThisDir).Turn       = BoneTurn;
		WorldSpacers(ThisDir).Trans      = BoneTrans;
		return 1;
	}
	return 0;
}

/*-----------------------------------------------------------------------------
	USkeletalMeshInstance: channel accessors.
-----------------------------------------------------------------------------*/

// (Stock 0x10430170.) Multiplies the animator-defined rate.
void USkeletalMeshInstance::SetAnimRate( INT Channel, FLOAT NewRate )
{
	guard(USkeletalMeshInstance::SetAnimRate);
	if( (Channel < 0) || (Channel >= Blends.Num()) )
		return;
	MeshAnimChannel* Blend = &Blends(Channel);
	Blend->AnimRate = NewRate * Blend->OrigRate;
	unguard;
}

// (Stock 0x10430210: its guard is SetAnimRate's name.) Overrides whatever the animation's rate was.
void USkeletalMeshInstance::ForceAnimRate( INT Channel, FLOAT NewRate )
{
	guard(USkeletalMeshInstance::SetAnimRate);
	if( (Channel < 0) || (Channel >= Blends.Num()) )
		return;
	MeshAnimChannel* Blend = &Blends(Channel);
	Blend->AnimRate = NewRate;
	unguard;
}

// (Stock 0x10430380.)
FLOAT USkeletalMeshInstance::GetBlendAlpha( INT Channel )
{
	guard(USkeletalMeshInstance::GetBlendAlpha);
	if( (Channel < 0) || (Channel >= Blends.Num()) )
		return 0.f;
	MeshAnimChannel* Blend = &Blends(Channel);
	return Blend->BlendAlpha;
	unguard;
}

// (Stock 0x104302b0.)
void USkeletalMeshInstance::SetBlendAlpha( INT Channel, FLOAT NewAlpha )
{
	guard(USkeletalMeshInstance::SetBlendAlpha);
	if( (Channel < 0) || (Channel >= Blends.Num()) )
		return;
	MeshAnimChannel* Blend = &Blends(Channel);
	Blend->BlendAlpha = Clamp( NewAlpha, 0.f, 1.f );
	unguard;
}

// (Stock 0x104304d0.)
FLOAT USkeletalMeshInstance::GetAnimFrame( INT Channel )
{
	guard(USkeletalMeshInstance::GetAnimFrame);
	if( (Channel < 0) || (Channel >= Blends.Num()) )
		return 0.f;
	MeshAnimChannel* Blend = &Blends(Channel);
	return Blend->AnimFrame;
	unguard;
}

// (Stock 0x10430430.) NewFrame in the 0-1 range.
void USkeletalMeshInstance::SetAnimFrame( INT Channel, FLOAT NewFrame )
{
	guard(USkeletalMeshInstance::SetAnimFrame);
	if( (Channel < 0) || (Channel >= Blends.Num()) )
		return;
	MeshAnimChannel* Blend = &Blends(Channel);
	Blend->AnimFrame = NewFrame;
	unguard;
}

// (Stock 0x10430060.)
void USkeletalMeshInstance::CopyAnimation( INT SrcChannel, INT DestChannel )
{
	guard(USkeletalMeshInstance::CopyAnimation);

	if( (SrcChannel < 0) || (SrcChannel >= Blends.Num()) || (DestChannel < 0) )
		return;
	if( !ValidateAnimChannel( DestChannel ) )
		return;

	MeshAnimChannel* SrcBlend  = &Blends(SrcChannel);
	MeshAnimChannel* DestBlend = &Blends(DestChannel);

	DestBlend->AnimSequence  = SrcBlend->AnimSequence;
	DestBlend->MeshAnimIndex = SrcBlend->MeshAnimIndex;

	DestBlend->AnimRate      = SrcBlend->AnimRate;
	DestBlend->OrigRate      = SrcBlend->OrigRate;
	DestBlend->AnimFrame     = SrcBlend->AnimFrame;
	DestBlend->BlendAlpha    = SrcBlend->BlendAlpha;
	DestBlend->AnimLast      = SrcBlend->AnimLast;
	DestBlend->bAnimNotify   = SrcBlend->bAnimNotify;
	DestBlend->bAnimFinished = SrcBlend->bAnimFinished;
	DestBlend->bAnimLoop     = SrcBlend->bAnimLoop;
	DestBlend->TweenRate     = SrcBlend->TweenRate;
	DestBlend->OldAnimRate   = SrcBlend->OldAnimRate;

	DestBlend->bTimedBlend         = SrcBlend->bTimedBlend;
	DestBlend->BlendTargetAlpha    = SrcBlend->BlendTargetAlpha;
	DestBlend->BlendTargetInterval = SrcBlend->BlendTargetInterval;

	unguard;
}

// (Stock 0x10430580.) Change the blendalpha in the specified channel by StepSize towards the GoalAlpha.
void USkeletalMeshInstance::UpdateBlendAlpha( INT Channel, FLOAT GoalAlpha, FLOAT StepSize )
{
	guard(USkeletalMeshInstance::UpdateBlendAlpha);
	if( (Channel < 0) || (Channel >= Blends.Num()) )
		return;
	MeshAnimChannel* Blend = &Blends(Channel);

	if( Abs(Blend->BlendAlpha - GoalAlpha) <= StepSize )
	{
		Blend->BlendAlpha = GoalAlpha;
		return;
	}
	if( GoalAlpha > Blend->BlendAlpha )
		Blend->BlendAlpha += StepSize;
	else
		Blend->BlendAlpha -= StepSize;
	unguard;
}

// (Stock 0x10430740.)
FName USkeletalMeshInstance::GetAnimSequence( INT Channel )
{
	guard(USkeletalMeshInstance::GetAnimSequence);
	if( (Channel < 0) || (Channel >= Blends.Num()) )
		return NAME_None;
	MeshAnimChannel* Blend = &Blends(Channel);
	return Blend->AnimSequence;
	unguard;
}

// (Stock 0x10430650.)
void USkeletalMeshInstance::SetAnimSequence( INT Channel, FName NewSeq )
{
	guard(USkeletalMeshInstance::SetAnimSequence);
	if( (Channel < 0) || (Channel >= Blends.Num()) )
		return;
	MeshAnimChannel* Blend = &Blends(Channel);

	Blend->AnimSequence = NewSeq;
	HMeshAnim InAnim = GetAnimNamed( NewSeq );
	// Important to update OrigRate with _any_ change of sequence being played.
	if( InAnim )
		Blend->OrigRate = AnimGetRate( InAnim ) / AnimGetFrameCount( InAnim );
	else
		Blend->OrigRate = 0.0f;
	unguard;
}

// (Stock 0x10430800.)
void USkeletalMeshInstance::BlendToAlpha( INT Channel, FLOAT DestAlpha, FLOAT TimeInterval )
{
	guard(USkeletalMeshInstance::BlendToAlpha);
	if( ((Channel < 0) || (Channel >= Blends.Num())) && (TimeInterval >= 0.f) )
		return;

	MeshAnimChannel* Blend = &Blends(Channel);
	Blend->BlendTargetAlpha    = DestAlpha;
	Blend->BlendTargetInterval = TimeInterval;
	Blend->bTimedBlend         = 1;
	unguard;
}

/*-----------------------------------------------------------------------------
	USkeletalMesh.
-----------------------------------------------------------------------------*/

// (Stock 0x10435c40.) Once per mesh: the normals (as points moved along them, for the skinning) and each smooth
// section's vertex stream with the wedges' texture coordinates (the skinning fills in positions and normals).
#if U2_STOCK_ABI
static_assert( __builtin_offsetof(FLODMeshSection,VertexStream)+__builtin_offsetof(FAnimMeshVertexStream,Revision)==0x30, "the stock RenderPreProcess clears the stream's Revision (section +0x30)" );
#endif
INT USkeletalMesh::RenderPreProcess()
{
	guard(USkeletalMesh::RenderPreProcess);

	if( NormalPoints.Num() )
		return 0;

	NormalPoints.Empty();
	CalculateNormals( NormalPoints, 1 );

	for( INT s=0; s<SmoothSections.Num(); s++ )
	{
		SmoothSections(s).VertexStream.Vertices.Empty();
		SmoothSections(s).VertexStream.Revision = 0;
		for( INT i=SmoothSections(s).MinIndex; i<=SmoothSections(s).MaxIndex; i++ )
		{
			FAnimMeshVertex Vertex;
			Vertex.U = Wedges(i).TexUV.U;
			Vertex.V = Wedges(i).TexUV.V;
			SmoothSections(s).VertexStream.Vertices.AddItem( Vertex );
		}
	}
	return 1;
	unguard;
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
