/*=============================================================================
	UnScript.cpp: UnrealScript engine support code.
	Copyright 1997-1999 Epic Games, Inc. All Rights Reserved.

Description:
	UnrealScript execution and support code.

Revision history:
	* Created by Tim Sweeney
=============================================================================*/

#include "EnginePrivate.h"
#include "UnRender.h"
#include "UnNet.h"
#if !U2_RETAIL	// (the stock Engine.dll has no movie code; only this include pulled FMovie/FRoQMovie in)
#include "UnMovie.h" // Added by Demiurge Studios (Movie)
#endif

#include "xForceFeedback.h" 

#if 1 //NEW (mdf) line rendering
#include "FLineManager.h"
#define DEFAULTSCRIPTLINECOLOR FColor(255,0,0)
#endif

// 
// Generalize animation retrieval to work for both skeletal meshes (animation sits in Actor->SkelAnim->AnimSeqs) and
// classic meshes (Mesh->AnimSeqs) For backwards compatibility....
//


/*-----------------------------------------------------------------------------
	Tim's physics modes.
-----------------------------------------------------------------------------*/

/* unused - vogel
static FLOAT Splerp( FLOAT F )
{
	FLOAT S = Square(F);
	return (1.0f/16.0f)*S*S - (1.0f/2.0f)*S + 1;
}
*/
//
// Moving brush.
//
void AMover::physMovingBrush( FLOAT DeltaTime )
{
	guard(AMover::physMovingBrush);
	// Stock 0x1041f040 (no anti-portals attached to movers in the retail game).

	FVector OldLocation = Location;

	INT NewKeyNum     = Clamp( (INT)KeyNum, (INT)0, (INT)ARRAY_COUNT(KeyPos) );
	FLOAT TotalTime = DeltaTime;

	while( bInterpolating && DeltaTime>0.0f )
	{
		// We are moving.
		FLOAT NewAlpha = PhysAlpha + DeltaTime * PhysRate;
		if( NewAlpha > 1.0f )
		{
			DeltaTime *= (NewAlpha - 1.0f) / (NewAlpha - PhysAlpha);
			NewAlpha   = 1.0f;
		}
		else DeltaTime = 0.0f;

		// Compute alpha.
		FLOAT RenderAlpha;
		if( MoverGlideType == MV_GlideByTime )
		{
			// Make alpha time-smooth and time-continuous.
			// f(0)=0, f(1)=1, f'(0)=f'(1)=0.
			RenderAlpha = 3.0f*NewAlpha*NewAlpha - 2.0f*NewAlpha*NewAlpha*NewAlpha;
		}
		else RenderAlpha = NewAlpha;

		// Move.
		FCheckResult Hit(1.0f);
		if( GetLevel()->MoveActor
		(
			this,
			OldPos + ((BasePos + KeyPos[NewKeyNum]) - OldPos) * RenderAlpha - Location,
			OldRot + ((BaseRot + KeyRot[NewKeyNum]) - OldRot) * RenderAlpha,
			Hit
		) )
		{
			// Successfully moved.
			PhysAlpha = NewAlpha;
			if( NewAlpha == 1.0f )
			{
				// Just finished moving.
				bInterpolating = 0;
				eventKeyFrameReached();
			}
		}
	}
	Velocity = (Location - OldLocation)/TotalTime;
	unguard;
}

//
// Initialize execution.
//
void AActor::InitExecution()
{
	guard(AActor::InitExecution);

	UObject::InitExecution();

	check(GetStateFrame());
	check(GetStateFrame()->Object==this);
	check(GetLevel()!=NULL);
	check(GetLevel()->Actors(0)!=NULL);
	check(GetLevel()->Actors(0)==Level);
	check(Level!=NULL);

	unguardobj;
}

/*-----------------------------------------------------------------------------
	Natives.
-----------------------------------------------------------------------------*/

//////////////////////
// Console Commands //
//////////////////////

void AActor::execConsoleCommand( FFrame& Stack, RESULT_DECL )
{
	guard(UObject::execConsoleCommand);

	P_GET_STR(Command);
	P_FINISH;

	FStringOutputDevice StrOut;
	GetLevel()->Engine->Exec( *Command, StrOut );
	*(FString*)Result = *StrOut;

	unguard;
}

/////////////////////////////
// Log and error functions //
/////////////////////////////

void AActor::execError( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execError);

	P_GET_STR(S);
	P_FINISH;

	Stack.Log( *S );
	GetLevel()->DestroyActor( this );

	unguardexecSlow;
}

//////////////////////////
// Clientside functions //
//////////////////////////

void APlayerController::execClientTravel( FFrame& Stack, RESULT_DECL )
{
	guardSlow(APlayerController::execClientTravel);

	P_GET_STR(URL);
	P_GET_BYTE(TravelType);
	P_GET_UBOOL(bItems);
	P_FINISH;

	if( Player )
	{
		// Warn the client.
		eventPreClientTravel();

		// Do the travel.
		GetLevel()->Engine->SetClientTravel( Player, *URL, bItems, (ETravelType)TravelType );
	}

	unguardexecSlow;
}

void APlayerController::execGetPlayerNetworkAddress( FFrame& Stack, RESULT_DECL )
{
	guard(APlayerController::execGetPlayerNetworkAddress);
	P_FINISH;

	if( Player && Player->IsA(UNetConnection::StaticClass()) )
		*(FString*)Result = Cast<UNetConnection>(Player)->LowLevelGetRemoteAddress();
	else
		*(FString*)Result = TEXT("");
	unguard;
}

void APlayerController::execCopyToClipboard( FFrame& Stack, RESULT_DECL )
{
	guard(APlayerController::execCopyToClipboard);
	P_GET_STR(Text);
	P_FINISH;
	appClipboardCopy(*Text);
	unguard;
}

void APlayerController::execPasteFromClipboard( FFrame& Stack, RESULT_DECL )
{
	guard(APlayerController::execCopyToClipboard);
	P_GET_STR(Text);
	P_FINISH;
	*(FString*)Result = appClipboardPaste();
	unguard;
}

void ALevelInfo::execGetLocalURL( FFrame& Stack, RESULT_DECL )
{
	guardSlow(ALevelInfo::execGetLocalURL);

	P_FINISH;

	*(FString*)Result = GetLevel()->URL.String();

	unguardexecSlow;
}

void ALevelInfo::execGetAddressURL( FFrame& Stack, RESULT_DECL )
{
	guardSlow(ALevelInfo::execGetAddressURL);

	P_FINISH;

	*(FString*)Result = FString::Printf( TEXT("%s:%i"), *GetLevel()->URL.Host, GetLevel()->URL.Port );

	unguardexecSlow;
}

///////////////////////////
// Client-side functions //
///////////////////////////

// Stock 0x10420100.
void APlayerController::execClientHearSound( FFrame& Stack, RESULT_DECL )
{
	guard(APlayerController::execClientHearSound);

	P_GET_OBJECT(AActor,Actor);
	P_GET_INT(Id);
	P_GET_OBJECT(USound,Sound);
	P_GET_VECTOR(SoundLocation);
	P_GET_VECTOR(Parameters);
	P_GET_UBOOL(Attenuate);
	P_FINISH;

	FLOAT Volume = Parameters.X;
	FLOAT Radius = Parameters.Y;
	FLOAT Pitch  = Parameters.Z;
	if(	Player && Player->IsA(UViewport::StaticClass()) && GetLevel()->Engine->Audio )
	{
		if( Actor && Actor->bDeleteMe )
			Actor = NULL;

		INT Flags = Attenuate ? 0 : SF_No3D;
		GetLevel()->Engine->Audio->PlaySound( Actor, Id, Sound, SoundLocation, Volume, Radius ? Radius : GAudioDefaultRadius, Pitch, Flags, 0.f, 0.f );
	}
	unguardexec;
}

////////////////////////////////
// Latent function initiators //
////////////////////////////////

void AActor::execSleep( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execSleep);

	P_GET_FLOAT(Seconds);
	P_FINISH;

	GetStateFrame()->LatentAction = EPOLL_Sleep;
	LatentFloat  = Seconds;

	unguardexecSlow;
}

// Stock 0x10419280: FinishAnim( optional int Channel, optional bool bKillLoop ).
void AActor::execFinishAnim( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execFinishAnim);

	P_GET_INT_OPTX(Channel, 0);
	P_GET_UBOOL_OPTX(bKillLoop, 0);
	P_FINISH;

	LatentFloat = Channel;
	StartAnimPoll( bKillLoop );
	unguardexecSlow;
}

// Stock 0x10419370.
void AActor::StartAnimPoll( INT bKillLoop )
{
	// Part of ending the zero-channel main animation.
	if( Mesh )
	{				
		Mesh->MeshGetInstance(this);
		if( MeshInstance->IsAnimLooping((INT)LatentFloat) ) 
			MeshInstance->AnimStopLooping((INT)LatentFloat);

		// If animation is (re)playing, wait for it to finish.
		if( (bKillLoop && bAnimNoExist)
		||	(IsAnimating((INT)LatentFloat) && !MeshInstance->IsAnimPastLastFrame((INT)LatentFloat)) )
			GetStateFrame()->LatentAction = EPOLL_FinishAnim;
	}	
}

// Stock 0x10419430.
void AController::StartAnimPoll( INT bKillLoop )
{
	if ( !Pawn )
		return;

	if( Pawn->Mesh )
	{				
		Pawn->Mesh->MeshGetInstance(this);
		if( Pawn->MeshInstance->IsAnimLooping((INT)LatentFloat) ) 
			Pawn->MeshInstance->AnimStopLooping((INT)LatentFloat);

		// If animation is (re)playing, wait for it to finish.
		if( (bKillLoop && bAnimNoExist)
		||	(Pawn->IsAnimating((INT)LatentFloat) && !Pawn->MeshInstance->IsAnimPastLastFrame((INT)LatentFloat)) )
			GetStateFrame()->LatentAction = EPOLL_FinishAnim;
	}	
}


// Stock 0x10419510.
UBOOL AActor::CheckAnimFinished()
{
	return bAnimFinished;
}

// Stock 0x10419520.
UBOOL AController::CheckAnimFinished()
{
	return !Pawn || Pawn->bAnimFinished;
}

void AActor::execFinishInterpolation( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execFinishInterpolation);

	P_FINISH;

	GetStateFrame()->LatentAction = EPOLL_FinishInterpolation;

	unguardexecSlow;
}

///////////////////////////
// Slow function pollers //
///////////////////////////

void AActor::execPollSleep( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execPollSleep);

	FLOAT DeltaSeconds = *(FLOAT*)Result;
	if( (LatentFloat-=DeltaSeconds) < 0.5 * DeltaSeconds )
	{
		// Awaken.
		GetStateFrame()->LatentAction = 0;
	}
	unguardexecSlow;
}
IMPLEMENT_FUNCTION( AActor, EPOLL_Sleep, execPollSleep );

// Stock 0x104195e0.
void AActor::execPollFinishAnim( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execPollFinishAnim);

	if( CheckAnimFinished() )
		GetStateFrame()->LatentAction = 0;

	unguardexecSlow;
}
IMPLEMENT_FUNCTION( AActor, EPOLL_FinishAnim, execPollFinishAnim );

#if U2_RETAIL
// Stock 0x1041e2b0 (native 386; nothing in the stock Engine.dll waits on it): the end of the animation or of a
// loop of it.
void AActor::execPollFinishAnimLoop( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execPollFinishAnimLoop);
	if( bAnimFinished || bAnimLoopFinished )
		GetStateFrame()->LatentAction = 0;
	unguardexecSlow;
}
IMPLEMENT_FUNCTION( AActor, EPOLL_FinishAnimLoop, execPollFinishAnimLoop );
#endif

void AActor::execPollFinishInterpolation( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execPollFinishInterpolation);

	if( !bInterpolating )
		GetStateFrame()->LatentAction = 0;

	unguardexecSlow;
}
IMPLEMENT_FUNCTION( AActor, EPOLL_FinishInterpolation, execPollFinishInterpolation );

// Stock 0x10419630.
void AActor::PlayAnim(INT Channel,FName SequenceName, FLOAT PlayAnimRate, FLOAT TweenTime, INT Loop)
{
	guard(AActor::PlayAnim);

	if( !Mesh )
	{
		debugf( NAME_Warning, TEXT("%s playanim with no mesh!"), GetName() );
		return;
	}
	if( bStasis )
		return;
	Mesh->MeshGetInstance(this);
	bAnimLoopFinished = 0;
	MeshInstance->PlayAnim( Channel, SequenceName, PlayAnimRate, TweenTime, Loop );
	unguard;
}

// Stock 0x10419720.
void AActor::execPlayAnim( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execPlayAnim);

	P_GET_NAME(SequenceName);
	P_GET_FLOAT_OPTX(PlayAnimRate,1.f);
	P_GET_FLOAT_OPTX(TweenTime,0.f);
	P_GET_INT_OPTX(Channel, 0);
	P_FINISH;

	PlayAnim(Channel,SequenceName, PlayAnimRate, TweenTime,0);
	unguardexecSlow;
}


// Stock 0x10419880.
void AActor::execLoopAnim( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execLoopAnim);

	P_GET_NAME(SequenceName);
	P_GET_FLOAT_OPTX(PlayAnimRate,1.f);
	P_GET_FLOAT_OPTX(TweenTime,0.f);
	P_GET_INT_OPTX(Channel, 0);
	P_FINISH;

	PlayAnim(Channel,SequenceName,PlayAnimRate,TweenTime,1);
	unguardexecSlow;
}

// Stock 0x104199e0.
void AActor::execTweenAnim( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execTweenAnim);

	P_GET_NAME(SequenceName);
	P_GET_FLOAT(TweenTime);
	P_GET_INT_OPTX(Channel, 0);
	P_FINISH;

	PlayAnim(Channel,SequenceName,0.f,TweenTime,0);
	unguardexecSlow;
}

void AActor::execIsAnimating( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execIsAnimating);

	P_GET_INT_OPTX(Channel, 0);
	P_FINISH;

	*(DWORD*)Result = IsAnimating(Channel);

	unguardexecSlow;
}

// Stock 0x10419bc0.
void AActor::execStopAnimating( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execStopAnimating);

	P_FINISH;

	// make all channels freeze in current pose
	if( Mesh )
		Mesh->MeshGetInstance(this)->StopAnimating();
	unguardexecSlow;
}

// return true if than channel is animating, and animframe < 0
void AActor::execIsTweening( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execIsTweening);

	P_GET_INT(Channel);
	P_FINISH;

	*(DWORD*)Result = 0;

	if( Mesh )
	{
		// (Stock 0x10419c30: the instance MeshGetInstance returns, which for an inventory item drawn with its third
		// person mesh is not the actor's MeshInstance.)
		UMeshInstance* Inst = Mesh->MeshGetInstance(this);
		if( Inst )
			*(DWORD*)Result = ( Inst->IsAnimTweening( Channel ) ) ? 1 : 0;
	}
	
	unguardexecSlow;
}

void AActor::execHasAnim( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execHasAnim);

	P_GET_NAME(SequenceName);
	P_FINISH;

	// Check for a certain anim sequence.
	if( Mesh )
	{
		// (Stock 0x10419d00: the instance MeshGetInstance returns.)
		HMeshAnim HSeq = Mesh->MeshGetInstance(this)->GetAnimNamed( SequenceName );
		if( HSeq )
		{
			*(DWORD*)Result = 1;
		} else
			*(DWORD*)Result = 0;
	} else Stack.Logf( TEXT("HasAnim: No mesh") );
	unguardexecSlow;
}

// Stock 0x104203f0.
void AActor::execLinkSkelAnim( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execLinkSkelAnim);	

	P_GET_OBJECT(UMeshAnimation, NewAnim);
	P_FINISH;	

	// Set main skel anim for this instance.
	if( Mesh && Mesh->IsA(USkeletalMesh::StaticClass()) )
	{
		if(! ((USkeletalMeshInstance*)Mesh->MeshGetInstance(this))->SetSkelAnim( NewAnim ) ) 
			debugf(TEXT("Trying to assign invalid animation object or into a bad channel for MeshInstance [%s]"), Mesh->MeshGetInstance(this)->GetName());
	}
	unguardexecSlow;
}

#ifdef WITH_KARMA

static UBOOL MeshIsCompatible(UMesh* Mesh, UMesh* newMesh)
{
	guard(MeshIsCompatible);

	// Check we have two skeletal meshes - otherwise deemed 'incompatible'
	if(!newMesh || !Mesh)
		return 0;

	USkeletalMesh* skelMesh = Cast<USkeletalMesh>(Mesh);
	USkeletalMesh* newSkelMesh = Cast<USkeletalMesh>(newMesh);
	if(!skelMesh || !newSkelMesh)
		return 0;

	// Must have same number of bones
	if( newSkelMesh->RefSkeleton.Num() != skelMesh->RefSkeleton.Num() )
		return 0;

	// Check heirarchy
	for(INT i=0; i<skelMesh->RefSkeleton.Num(); i++)
	{
		if( skelMesh->RefSkeleton(i).ParentIndex != newSkelMesh->RefSkeleton(i).ParentIndex )
			return 0;
	}

	return 1;

	unguard;
}

#endif // WITH_KARMA

void AActor::execGetBoneCoords( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execGetBoneCoords);
	P_GET_NAME(BoneName);
	P_FINISH;
	if( Mesh && Mesh->IsA(USkeletalMesh::StaticClass()) )
	{				
		Mesh->MeshGetInstance(this);
		INT BoneIdx = ((USkeletalMeshInstance*)MeshInstance)->MatchRefBone( BoneName );
		if( BoneIdx >= 0)
		{
			*(FCoords*)Result = ((USkeletalMeshInstance*)MeshInstance)->GetBoneCoords(BoneIdx);
		}
		else
		{
			*(FCoords*)Result = ((USkeletalMeshInstance*)MeshInstance)->GetBoneCoords(0);
			//debugf(TEXT("Warning: Invalid bone index (%i) for GetBoneRotation."),BoneIdx);
			//*(FCoords*)Result = GMath.UnitCoords;
		}
	}	
	unguardexecSlow;
}

void AActor::execGetBoneRotation( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execGetBoneRotation);
	P_GET_NAME(BoneName);
	P_GET_INT_OPTX( Space, 0 ); // 0 local, 1 global, 2 relative reference pose (?) 
	P_FINISH;
	if( Mesh && Mesh->IsA(USkeletalMesh::StaticClass()) )
	{				
		Mesh->MeshGetInstance(this);
		INT BoneIdx = ((USkeletalMeshInstance*)MeshInstance)->MatchRefBone( BoneName );
		if( BoneIdx >= 0)
		{
			*(FRotator*)Result = ((USkeletalMeshInstance*)MeshInstance)->GetBoneRotation(BoneIdx,Space);
		}
		else
		{
			debugf(TEXT("Warning: Invalid bone index (%i) for GetBoneRotation."),BoneIdx);
			*(FRotator*)Result = FRotator(0,0,0);
		}
	}	
	unguardexecSlow;
}


void AActor::execGetRootLocation( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execGetRootLocation);
	P_FINISH;
	if( Mesh && Mesh->IsA(USkeletalMesh::StaticClass()) )
	{				
		Mesh->MeshGetInstance(this);
		*(FVector*)Result = ((USkeletalMeshInstance*)MeshInstance)->GetRootLocation();
	}
	unguardexecSlow;
}

void AActor::execGetRootRotation( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execGetRootRotation);
	P_FINISH;
	if( Mesh && Mesh->IsA(USkeletalMesh::StaticClass()) )
	{				
		Mesh->MeshGetInstance(this);
		*(FRotator*)Result = ((USkeletalMeshInstance*)MeshInstance)->GetRootRotation();
	}
	unguardexecSlow;
}

void AActor::execGetRootLocationDelta( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execGetRootLocationDelta);
	P_FINISH;
	if( Mesh && Mesh->IsA(USkeletalMesh::StaticClass()) )
	{				
		Mesh->MeshGetInstance(this);
		*(FVector*)Result = ((USkeletalMeshInstance*)MeshInstance)->GetRootLocationDelta();
	}
	unguardexecSlow;
}

void AActor::execGetRootRotationDelta( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execGetRootRotationDelta);
	P_FINISH;
	if( Mesh && Mesh->IsA(USkeletalMesh::StaticClass()) )
	{				
		Mesh->MeshGetInstance(this);
		*(FRotator*)Result = ((USkeletalMeshInstance*)MeshInstance)->GetRootRotationDelta();
	}
	unguardexecSlow;
}


// Stock 0x10420a40.
void AActor::execLockRootMotion( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execLockRootMotion);

	P_GET_INT(Lock);
	P_FINISH;

	if( Mesh && Mesh->IsA(USkeletalMesh::StaticClass()) )
	{				
		Mesh->MeshGetInstance(this);
		((USkeletalMeshInstance*)MeshInstance)->LockRootMotion( Lock );
	}
	unguardexecSlow;
}

void AActor::execAnimBlendParams( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execAnimBlendParams);
	P_GET_INT(Channel);
	P_GET_FLOAT_OPTX(BlendAlpha,0.0f); 
	P_GET_FLOAT_OPTX(InRate,0.0f);
	P_GET_FLOAT_OPTX(OutRate,0.0f);
	P_GET_NAME_OPTX(StartBoneName, NAME_None);	
	P_FINISH;

	if( Mesh && Mesh->IsA(USkeletalMesh::StaticClass()) )
	{				
		Mesh->MeshGetInstance(this);
		// Assign the blend parameters to the current AnimStage channel.
		((USkeletalMeshInstance*)MeshInstance)->SetBlendParams( Channel, BlendAlpha, InRate, OutRate, StartBoneName );	// (stock 0x10420b10)
	}
	unguardexecSlow;
}

void AActor::execAnimBlendToAlpha( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execAnimBlendToAlpha);
	P_GET_INT(Channel);
	P_GET_FLOAT(TargetAlpha); 
	P_GET_FLOAT(TimeInterval);	
	P_FINISH;

	if( Mesh && Mesh->IsA(USkeletalMesh::StaticClass()) )
	{				
		Mesh->MeshGetInstance(this);
		// Assign the blend parameters to the current AnimStage channel.
		((USkeletalMeshInstance*)MeshInstance)->BlendToAlpha( Channel, TargetAlpha, TimeInterval);		
	}
	unguardexecSlow;
}

void AActor::execGetNotifyChannel( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execGetNotifyChannel);
	P_FINISH;

	if( Mesh && Mesh->IsA(USkeletalMesh::StaticClass()) )
	{				
		*(DWORD*)Result = (DWORD)((USkeletalMeshInstance*)Mesh->MeshGetInstance(this))->LastNotifyStage;
	}
	else
	*(DWORD*)Result = 0; //Default stage.

	unguardexecSlow;	
}

// Stock 0x10420ec0.
void AActor::execEnableChannelNotify( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execEnableChannelNotify);

	P_GET_INT(Channel);
	P_GET_INT(Switch);
	P_FINISH;

	if( Mesh && Mesh->IsA(USkeletalMesh::StaticClass()) )
		((USkeletalMeshInstance*)Mesh->MeshGetInstance(this))->EnableChannelNotify( Channel, Switch );
	unguardexecSlow;
}

void AActor::execSetBoneScale( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execSetBoneScale);
	P_GET_INT(Slot);
	P_GET_FLOAT_OPTX(BoneScale, 1.0f);
	P_GET_NAME_OPTX(BoneName,NAME_None);	
	P_FINISH;
	// Set or clear bone scaler.
	if( Mesh && Mesh->IsA(USkeletalMesh::StaticClass())) 
	{
		((USkeletalMeshInstance*)Mesh->MeshGetInstance(this))->SetBoneScale( Slot, BoneScale, BoneName);
	}
	unguardexecSlow;
}

void AActor::execSetBoneLocation( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execSetBoneLocation);
	//P_GET_INT(Slot);
	P_GET_NAME( BoneName );	
	P_GET_VECTOR_OPTX( BoneTrans, FVector(0.0f,0.0f,0.0f) );
	P_GET_FLOAT_OPTX( Alpha, 1.0f ); 
	P_FINISH;

	// Set or clear bone locator.
	if( Mesh && Mesh->IsA(USkeletalMesh::StaticClass())) 
	{
		((USkeletalMeshInstance*)Mesh->MeshGetInstance(this))->SetBoneLocation( BoneName, BoneTrans, Alpha );
	}
	unguardexecSlow;
}

void AActor::execSetBoneRotation( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execSetBoneRotation);
	P_GET_NAME( BoneName );	
	P_GET_ROTATOR_OPTX( BoneTurn, FRotator(0,0,0) );
	P_GET_INT_OPTX( Space, 0 );   // 0 local, 1 global
	P_GET_FLOAT_OPTX( Alpha, 1.0f ); 
	P_FINISH;

	// Set or clear bone rotator.
	if( Mesh && Mesh->IsA(USkeletalMesh::StaticClass())) 
	{
		((USkeletalMeshInstance*)Mesh->MeshGetInstance(this))->SetBoneRotation( BoneName, BoneTurn, Space, Alpha );
	}
	unguardexecSlow;	
}


// native final function bool SetBoneDirection( name BoneName, rotator BoneTurn,  optional vector BoneTrans, optional float Alpha );

// 'Bend' bone direction (axis-angle style?) in world coordinates...
void AActor::execSetBoneDirection( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execSetBoneDirection);
	//P_GET_INT(Slot);
	P_GET_NAME( BoneName );	
	P_GET_ROTATOR( BoneTurn );
	P_GET_VECTOR_OPTX( BoneTrans, FVector(0.0f,0.0f,0.0f) );
	P_GET_FLOAT_OPTX( Alpha, 1.0f ); 
	P_FINISH;	

	// Set or clear bone direction controller.
	if( Mesh && Mesh->IsA(USkeletalMesh::StaticClass())) 
	{
		((USkeletalMeshInstance*)Mesh->MeshGetInstance(this))->SetBoneDirection( BoneName, BoneTurn, BoneTrans, Alpha );	// (stock 0x10421430)
	}
	unguardexecSlow;	
}

// native final function GetAnimParams( int Channel, out name Sequence, out float AnimFrame, out float AnimRate );

// Stock 0x10419df0: with bDeprecated, the values Legend's Golem instance keeps for the old animation interface.
void AActor::execGetAnimParams( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execGetAnimParams);

	P_GET_INT(Channel);
	P_GET_NAME_REF( OutSeqName );
	P_GET_FLOAT_REF( OutAnimFrame );
	P_GET_FLOAT_REF( OutAnimRate );
	P_GET_FLOAT_REF( OutAnimBlend );
	P_GET_UBOOL_OPTX( bDeprecated, 0 );
	P_FINISH;	

	*OutSeqName = NAME_None;
	*OutAnimFrame = 0.0f;
	*OutAnimRate = 0.0f;
	*OutAnimBlend = 0.0f;
	
	if( Mesh )		
	{	
		UMeshInstance* Inst = Mesh->MeshGetInstance(this);
		if( bDeprecated )
		{
			*OutSeqName = Inst->GetDeprecatedAnimSequence( Channel );
			*OutAnimFrame = Inst->GetDeprecatedAnimFrame( Channel );
			*OutAnimRate = Inst->GetDeprecatedAnimRate( Channel );
			*OutAnimBlend = Inst->GetDeprecatedAnimBlend( Channel );
		}
		else
		{
			*OutSeqName = Inst->GetActiveAnimSequence( Channel );
			*OutAnimFrame = Inst->GetActiveAnimFrame( Channel );
			*OutAnimRate = Inst->GetActiveAnimRate( Channel );
			*OutAnimBlend = Inst->GetActiveAnimBlend( Channel );
		}
	}
	unguardexecSlow;	
}


// native final function bool AnimIsInGroup( int Channel, name GroupName ); 
// Determine if currently playing animation of channel (default 0) is member of given group 

void AActor::execAnimIsInGroup( FFrame& Stack, RESULT_DECL )
{
	guardSlow( AActor::execAnimIsInGroup );
	P_GET_INT( Channel );
	P_GET_NAME( GroupName )
	P_FINISH;	

	*(DWORD*)Result = 0;
	if( Mesh )
	{		
		// (Stock 0x1041a180: the instance MeshGetInstance returns.)
		UMeshInstance* Inst = Mesh->MeshGetInstance(this);
		FName ThisAnimSeq = NAME_None;
		if( Inst )
			ThisAnimSeq = Inst->GetActiveAnimSequence( Channel );
		if( ThisAnimSeq != NAME_None )
		{
			HMeshAnim HSeq = Inst->GetAnimNamed( ThisAnimSeq );
			if( HSeq )
			{
				*(DWORD*)Result = Inst->AnimIsInGroup(HSeq, GroupName)? 1 : 0 ;
			}
		}
	}
	unguardexecSlow;	
}

///////////////
// Collision //
///////////////

void AActor::execSetCollision( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execSetCollision);

	P_GET_UBOOL_OPTX(NewCollideActors,bCollideActors);
	P_GET_UBOOL_OPTX(NewBlockActors,  bBlockActors  );
	P_GET_UBOOL_OPTX(NewBlockPlayers, bBlockPlayers );
	P_FINISH;

	SetCollision( NewCollideActors, NewBlockActors, NewBlockPlayers );

	unguardexecSlow;
}

void AActor::execSetCollisionSize( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execSetCollisionSize);

	P_GET_FLOAT(NewRadius);
	P_GET_FLOAT(NewHeight);
	P_FINISH;

	SetCollisionSize( NewRadius, NewHeight );

	// Return boolean success or failure.
	*(DWORD*)Result = 1;

	unguardexecSlow;
}

void AActor::execSetBase( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execSetFloor);

	P_GET_OBJECT(AActor,NewBase);
	P_GET_VECTOR_OPTX(NewFloor, FVector(0,0,1) );
	P_FINISH;

	SetBase( NewBase,NewFloor );

	unguardexecSlow;
}

void AActor::execSetDrawScale( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execSetDrawScale);

	P_GET_FLOAT(NewScale);
	P_FINISH;

	SetDrawScale(NewScale);

	unguardexecSlow;
}

void AActor::execSetDrawType( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execSetDrawType);

	P_GET_BYTE(NewDrawType);
	P_FINISH;

	SetDrawType(EDrawType(NewDrawType));

	unguardexecSlow;
}

void AActor::execSetDrawScale3D( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execSetCollisionSize3D);

	P_GET_VECTOR(NewScale3D);
	P_FINISH;

	SetDrawScale3D(NewScale3D);

	unguardexecSlow;
}

#if 1 //NEW (mdf)
#endif

// Stock 0x10425d70.
void AActor::execGetClient( FFrame& Stack, RESULT_DECL )
{
	guard(AActor::execGetClient);
	P_FINISH;
	*(UClient**)Result = GetLevel()->Engine->Client;
	unguardexec;
}

// Stock 0x104264d0.
void AController::CheckHearSound(AActor* SoundMaker, INT Id, USound* Sound, FVector Parameters, FLOAT Radius, UBOOL Attenuate)
{
	guardSlow(AController::CheckHearSound);
	if ( Pawn && IsProbing(NAME_AIHearSound) && CanHearSound(Pawn->Location, SoundMaker, Radius, Parameters) )
		eventAIHearSound( SoundMaker, Id, Sound, Pawn->Location, Parameters, Attenuate );
	unguardSlow;
}

// Can hear audio sound being played
// Stock 0x104215f0 (the last parameter is not used there).
UBOOL AController::CanHearSound(FVector HearSource, AActor* SoundMaker, FLOAT Radius, FVector& Parameters)
{
	guardSlow(AController::CanHearSound);

	if( !GetLevel()->IsAudibleAt( SoundMaker->Location, HearSource, SoundMaker, (ESoundOcclusion) SoundMaker->SoundOcclusion ) )
	{
		FPointRegion Region1 = GetLevel()->Model->PointRegion( Level, HearSource );
		FPointRegion Region2 = GetLevel()->Model->PointRegion( Level, SoundMaker->Location );
		Radius *= GetLevel()->CalculateRadiusMultiplier( Region1.ZoneNumber, Region2.ZoneNumber );
	}

	if(	(HearSource - SoundMaker->Location).SizeSquared() < Square( Radius * GAudioMaxRadiusMultiplier ) )
		return true;
	else 
		return false;
	unguardSlow;
}

// Stock 0x104265b0.
void APlayerController::CheckHearSound(AActor* SoundMaker, INT Id, USound* Sound, FVector Parameters, FLOAT Radius, UBOOL Attenuate )
{
	guardSlow(APlayerController::CheckHearSound);

	if( !ViewTarget )
		ViewTarget = this;
	if ( CanHearSound(ViewTarget->Location, SoundMaker, Radius, Parameters) || !Attenuate )
		eventClientHearSound( SoundMaker, Id, Sound, SoundMaker->Location, Parameters, Attenuate );
	unguardSlow;
}

#if U2_RETAIL
// Stock 0x105c93d4 (an exec variable, its FExecVar at 0x10760f80): the sound natives (DemoPlaySound, PlaySound,
// PlayOwnedSound, PlayVoice) play nothing when it is off.
EXECVAR(UBOOL, EnableSounds, 1);
#endif

// Stock 0x10760f60: what the sound natives log (1 all, 2 creatures, 3 the player, 4 not pawns); nothing sets it.
static INT GRetailSoundLog = 0;
static void RetailLogSound( AActor* Actor, const TCHAR* SoundName, BYTE Slot, FLOAT Volume, FLOAT Radius, FLOAT Pitch, UBOOL bNoOverride, const TCHAR* What );

// Stock 0x10421900, compared: with EnableSounds off nothing; no test of the sound (it is logged by its full name);
// no guard.
void AActor::execDemoPlaySound( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execDemoPlaySound);

	// Get parameters.
	P_GET_OBJECT(USound,Sound);
	P_GET_BYTE_OPTX(Slot,SLOT_Misc);
	P_GET_FLOAT_OPTX(Volume,TransientSoundVolume);
	P_GET_UBOOL_OPTX(bNoOverride, 0);
	P_GET_FLOAT_OPTX(Radius,TransientSoundRadius);
	P_GET_FLOAT_OPTX(Pitch,1.0f);
	P_GET_UBOOL_OPTX(Attenuate,1);
	P_FINISH;
#if U2_RETAIL
	if( !EnableSounds )
		return;
	if( GRetailSoundLog )
		RetailLogSound( this, Sound->GetFullName(), Slot, Volume, Radius, Pitch, bNoOverride, TEXT("execDemoPlaySound") );
#else
	if( !Sound )
		return;
#endif

	if ( Instigator && ((Instigator == this) || (Instigator == Owner)) )
		Volume *= Instigator->SoundDampening;

	// Play the sound locally
	INT Id = GetIndex()*16 + Slot*2 + bNoOverride;
	FVector Parameters = FVector(Volume, Radius, Pitch);

	UClient* Client = GetLevel()->Engine->Client;
	if( Client )
	{
		for( INT i=0; i<Client->Viewports.Num(); i++ )
		{
			AController* Hearer = Client->Viewports(i)->Actor;
			if( Hearer && Hearer->GetLevel()==GetLevel() )
				Hearer->CheckHearSound(this, Id, Sound, Parameters, Radius ? Radius : GAudioDefaultRadius, Attenuate );
		}
	}
	unguardexecSlow;
}

void AActor::execPlayMusic( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execPlayMusic);
	P_GET_STR(Song);
	P_GET_FLOAT(FadeInTime);
	P_FINISH;

#if U2_RETAIL
	// (Stock 0x10426670, compared: no -nomusic test; the level info keeps the song's name.)
	INT SongHandle = 0;
	if( GetLevel()->Engine->Audio )
		SongHandle = GetLevel()->Engine->Audio->PlayMusic( Song, FadeInTime );
	GetLevel()->GetLevelInfo()->Song = Song;
	*(INT*)Result  = SongHandle;
#else
	if( ParseParam( appCmdLine(), TEXT("nomusic") ) )
    {
    	*(INT*)Result = 0;
        return;
    }

	INT SongHandle = 0;

	if( GetLevel()->Engine->Audio )
		SongHandle = GetLevel()->Engine->Audio->PlayMusic( Song, FadeInTime );

	*(INT*)Result  = SongHandle;
#endif

	unguardexecSlow;
}

void AActor::execStopMusic( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execStopMusic);
	P_GET_INT( SongHandle );
	P_GET_FLOAT( FadeOutTime );
	P_FINISH;	

	if( GetLevel()->Engine->Audio )
		GetLevel()->Engine->Audio->StopMusic( SongHandle, FadeOutTime );
#if U2_RETAIL	// (stock 0x104267e0, compared: the level info's song is cleared)
	GetLevel()->GetLevelInfo()->Song = TEXT("");
#endif

	unguardexecSlow;
}

void AActor::execStopAllMusic( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execStopAllMusic);
	P_GET_FLOAT( FadeOutTime );
	P_FINISH;	

	if( GetLevel()->Engine->Audio )
		GetLevel()->Engine->Audio->StopAllMusic( FadeOutTime );
#if U2_RETAIL	// (stock, compared: the level info's song is cleared)
	GetLevel()->GetLevelInfo()->Song = TEXT("");
#endif

	unguardexecSlow;
}

void AActor::execPlaySound( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execPlaySound);

	// Get parameters.
	P_GET_OBJECT(USound,Sound);
	P_GET_BYTE_OPTX(Slot,SLOT_Misc);
	P_GET_FLOAT_OPTX(Volume,TransientSoundVolume);
	P_GET_UBOOL_OPTX(bNoOverride, 0);
	P_GET_FLOAT_OPTX(Radius,TransientSoundRadius);
	P_GET_FLOAT_OPTX(Pitch,1.0f);
	P_GET_UBOOL_OPTX(Attenuate,1);
	P_FINISH;
#if U2_RETAIL
	// (Stock 0x104269d0, compared: with EnableSounds on, AActor::PlaySound, locally only on a client or when
	// called from a simulated function or state (STATE_Simulated, 4); no guard.)
	if( EnableSounds )
	{
		UFunction* Function = Cast<UFunction>( Stack.Node );
		UState* State = Cast<UState>( Stack.Node );
		UBOOL bLocalOnly = GetLevel()->GetLevelInfo()->NetMode == NM_Client
			|| (Function && (Function->FunctionFlags & FUNC_Simulated))
			|| (State && (State->StateFlags & 4));
		PlaySound( Sound, (ESoundSlot)Slot, Volume, bNoOverride, Radius, Pitch, bLocalOnly, Attenuate );
	}
#else
	if( !Sound )
		return;

	if ( Instigator && ((Instigator == this) || (Instigator == Owner)) )
		Volume *= Instigator->SoundDampening;

	// Server-side demo needs a call to execDemoPlaySound for the DemoRecSpectator
	if(		GetLevel() && GetLevel()->DemoRecDriver
		&&	!GetLevel()->DemoRecDriver->ServerConnection
		&&	Level->NetMode != NM_Client )
		eventDemoPlaySound(Sound, Slot, Volume, bNoOverride, Radius, Pitch, Attenuate);

	INT Id = GetIndex()*16 + Slot*2 + bNoOverride;
	FVector Parameters = FVector(Volume, Radius, Pitch);

	// See if the function is simulated.
	UFunction* Caller = Cast<UFunction>( Stack.Node,CLASS_IsAUFunction );
	if( (Level->NetMode == NM_Client) || (Caller && (Caller->FunctionFlags & FUNC_Simulated)) )
	{
		// Called from a simulated function, so propagate locally only.
		UClient* Client = GetLevel()->Engine->Client;
		if( Client )
		{
			for( INT i=0; i<Client->Viewports.Num(); i++ )
			{
				AController* Hearer = Client->Viewports(i)->Actor;
				if( Hearer && Hearer->GetLevel()==GetLevel() )
					Hearer->CheckHearSound(this, Id, Sound, Parameters,Radius,Attenuate);
			}
		}
	}
	else
	{
		// Propagate to all player actors.
		for( AController* Hearer=Level->ControllerList; Hearer; Hearer=Hearer->nextController )
		{
			if( Hearer->bIsPlayer )
				Hearer->CheckHearSound(this, Id, Sound, Parameters, Radius ? Radius : GAudioDefaultRadius, Attenuate );
		}
	}
#endif
	unguardexecSlow;
}

void AActor::execPlayOwnedSound( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execPlayOwnedSound);

	// Get parameters.
	P_GET_OBJECT(USound,Sound);
	P_GET_BYTE_OPTX(Slot,SLOT_Misc);
	P_GET_FLOAT_OPTX(Volume,TransientSoundVolume);
	P_GET_UBOOL_OPTX(bNoOverride, 0);
	P_GET_FLOAT_OPTX(Radius,TransientSoundRadius);
	P_GET_FLOAT_OPTX(Pitch,1.0f);
#if U2_RETAIL
	// (Stock 0x10422300, compared: Attenuate is 1 when not given; with EnableSounds off nothing; no test of the
	// sound (it is logged by its full name); the demo gets the radius as it is; no guard.)
	P_GET_UBOOL_OPTX(Attenuate,1);
	P_FINISH;
	if( !EnableSounds )
		return;
	if( GRetailSoundLog )
		RetailLogSound( this, Sound->GetFullName(), Slot, Volume, Radius, Pitch, bNoOverride, TEXT("PlayOwnedSound") );
#else
	P_GET_UBOOL_OPTX(Attenuate,0);
	P_FINISH;

	if( !Sound )
		return;
#endif

	if ( Instigator && ((Instigator == this) || (Instigator == Owner)) )
		Volume *= Instigator->SoundDampening;

	// if we're recording a demo, make a call to execDemoPlaySound()
	if( (GetLevel() && GetLevel()->DemoRecDriver && !GetLevel()->DemoRecDriver->ServerConnection) )
#if U2_RETAIL
		eventDemoPlaySound(Sound, Slot, Volume, bNoOverride, Radius, Pitch, Attenuate);
#else
		eventDemoPlaySound(Sound, Slot, Volume, bNoOverride, Radius ? Radius : GAudioDefaultRadius, Pitch, Attenuate);
#endif

	INT Id = GetIndex()*16 + Slot*2 + bNoOverride;
	FVector Parameters = FVector(Volume, Radius, Pitch);

	if( Level->NetMode == NM_Client )
	{
		UClient* Client = GetLevel()->Engine->Client;
		if( Client )
		{
			for( INT i=0; i<Client->Viewports.Num(); i++ )
			{
				APlayerController* Hearer = Client->Viewports(i)->Actor;
				if( Hearer && Hearer->GetLevel()==GetLevel() )
					Hearer->CheckHearSound(this, Id, Sound, Parameters, Radius ? Radius : GAudioDefaultRadius, Attenuate );
			}
		}
	}
	else
	{
		AActor *RemoteOwner = NULL;
		if( Level->NetMode != NM_Standalone )
		{
			APawn* NoisePawn = NULL;
			if ( IsAPawn() )
				NoisePawn = Cast<APawn>(this);
			else if ( Owner && Owner->IsAPawn() )
				NoisePawn = Cast<APawn>(Owner);

			// (The stock code asks IsLocallyControlled of a missing pawn too, reading through NULL: tested here.)
			if ( NoisePawn && !NoisePawn->IsLocallyControlled() )
					RemoteOwner = NoisePawn;
		}

		for( AController* Hearer=Level->ControllerList; Hearer; Hearer=Hearer->nextController )
		{
#if U2_RETAIL	// (stock: a player without a pawn does not hear it when no remote owner is found either)
			if( Hearer->bIsPlayer && Hearer->Pawn != RemoteOwner )
#else
			if( Hearer->bIsPlayer && ((Hearer->Pawn != RemoteOwner) || (Hearer->Pawn == NULL)) )
#endif
				Hearer->CheckHearSound(this, Id, Sound, Parameters, Radius ? Radius : GAudioDefaultRadius, Attenuate );
		}
	}
	unguardexecSlow;
}

void AActor::execGetSoundDuration( FFrame& Stack, RESULT_DECL )
{
	guard(AActor::execGetSoundDuration);

	// Get parameters.
	P_GET_OBJECT(USound,Sound);
	P_FINISH;

	if ( Sound )
		*(FLOAT*)Result = Sound->GetDuration();
	else
		*(FLOAT*)Result = 0.f;
	unguardexec;
}


//////////////
// Movement //
//////////////

void AActor::execMove( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMove);

	P_GET_VECTOR(Delta);
	P_GET_UBOOL_OPTX(bTest,0);
	P_FINISH;

	*(DWORD*)Result = Move( Delta, bTest );

	unguardexecSlow;
}

void AActor::execSetLocation( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execSetLocation);

	P_GET_VECTOR(NewLocation);
	P_FINISH;

	*(DWORD*)Result = SetLocation( NewLocation );
	unguardexecSlow;
}

// Stock 0x10423000.
void AActor::execSetRelativeLocation( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execSetLocation);

	P_GET_VECTOR(NewLocation);
	P_FINISH;

	if ( AttachmentBone != NAME_None )
	{
		RelativeLocation = NewLocation;
		*(DWORD*)Result = 1;
	}
	else
	{
		if ( Base )
		{
			FCoords Coords = GMath.UnitCoords / Base->Rotation;
			NewLocation = Base->Location + NewLocation.X * Coords.XAxis + NewLocation.Y * Coords.YAxis + NewLocation.Z * Coords.ZAxis;
		}
		*(DWORD*)Result = GetLevel()->FarMoveActor( this, NewLocation,false,false,true );
	}
	unguardexecSlow;
}

void AActor::execSetRotation( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execSetRotation);

	P_GET_ROTATOR(NewRotation);
	P_FINISH;

	*(DWORD*)Result = SetRotation( NewRotation );

	unguardexecSlow;
}

// Stock 0x10423210.
void AActor::execSetRelativeRotation( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execSetRelativeRotation);

	P_GET_ROTATOR(NewRotation);
	P_FINISH;

	if ( AttachmentBone != NAME_None )
	{
		RelativeRotation = NewRotation;
		*(DWORD*)Result = 1;
	}
	else
	{
		if ( Base )
		{
			FCoords Coords = GMath.UnitCoords / Base->Rotation;
			FCoords PartCoords = GMath.UnitCoords / NewRotation;
			PartCoords = PartCoords * Coords.Transpose();
			NewRotation = PartCoords.OrthoRotation();
		}
		FCheckResult Hit(1.0f);
		*(DWORD*)Result = GetLevel()->MoveActor( this, FVector(0,0,0), NewRotation, Hit );
	}

	unguardexecSlow;
}


// Stock 0x10423460.
void AActor::execAttachToBone( FFrame& Stack, RESULT_DECL )
{
	//native final function bool AttachToBone( actor Attachment, name BoneName );
	guardSlow(AActor::execAttachToActorBone);	

	P_GET_OBJECT(AActor,Attachment);
	P_GET_NAME(BoneName);
	P_FINISH;

	*(DWORD*)Result = 0;
	if( Mesh && Mesh->IsA(USkeletalMesh::StaticClass()) )
	{
		INT BoneIdx = ((USkeletalMeshInstance*)Mesh->MeshGetInstance(this))->MatchRefBone( BoneName );
		if( BoneIdx >= 0 && Attachment && Attachment->IsValid() )
		{
			Attachment->AttachmentBone = BoneName;
			Attachment->SetBase( this, FVector(0,0,1), 1 );
			*(DWORD*)Result = 1;
			return;
		}
		debugf( NAME_Warning, TEXT("AttachToBone: No bone named [%s] found in actor %s's skeleton."), *BoneName, GetName() );
	}
	unguardexecSlow;
}

// Stock 0x10423620.
void AActor::execDetachFromBone( FFrame& Stack, RESULT_DECL )
{
	//native final function bool DetachFromBone( actor Attachment );
	guardSlow(AActor::execDetachFromBone);

	P_GET_OBJECT(AActor,Attachment);
	P_FINISH;

	*(DWORD*)Result = 0;
	if( Mesh && Mesh->IsA(USkeletalMesh::StaticClass()) )
	{
		Attachment->SetBase( NULL, FVector(0,0,1), 1 );
		Attachment->AttachmentBone = NAME_None;
		*(DWORD*)Result = 1;
	}
	unguardexecSlow;
}



///////////////
// Relations //
///////////////

void AActor::execSetOwner( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execSetOwner);

	P_GET_ACTOR(NewOwner);
	P_FINISH;

	SetOwner( NewOwner );

	unguardexecSlow;
}

//////////////////
// Line tracing //
//////////////////

// Stock 0x10423740.
void AActor::execTrace( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execTrace);

	P_GET_VECTOR_REF(HitLocation);
	P_GET_VECTOR_REF(HitNormal);
	P_GET_VECTOR(TraceEnd);
	P_GET_VECTOR_OPTX(TraceStart,Location);
	P_GET_UBOOL_OPTX(bTraceActors,bCollideActors);
	P_GET_VECTOR_OPTX(TraceExtent,FVector(0,0,0));
	P_GET_OBJECT_REF(UMaterial, Material);
	P_GET_INT_OPTX(TraceFlags,0);
	P_FINISH;

	// Trace the line.
	FCheckResult Hit(1.0f);
	if( !TraceFlags )
		TraceFlags = bTraceActors ? TRACE_ProjTargets : TRACE_World;
	if( Material )
		TraceFlags |= TRACE_Material;

	GetLevel()->SingleLineCheck( Hit, this, TraceEnd, TraceStart, TraceFlags, TraceExtent );

	*(AActor**)Result = Hit.Actor;
	*HitLocation      = Hit.Location;
	*HitNormal        = Hit.Normal;
	if( Material )
		*Material = Hit.Material;

	unguardexecSlow;
}

void AActor::execFastTrace( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execFastTrace);

	P_GET_VECTOR(TraceEnd);
	P_GET_VECTOR_OPTX(TraceStart,Location);
	P_FINISH;

	// Trace the line.
	FCheckResult Hit(1.f);
	GetLevel()->SingleLineCheck( Hit, this, TraceEnd, TraceStart, TRACE_World|TRACE_StopAtFirstHit );

	*(DWORD*)Result = !Hit.Actor;

	unguardexecSlow;
}

///////////////////////
// Spawn and Destroy //
///////////////////////

// Stock 0x10423cd0. The order of the arguments the stock code gives ULevel::SpawnActor could not be read off the
// decompile: Spawner as the defaults modifier and bSkipCollisionCheck as bNoCollisionFail is what their names say.
void AActor::execSpawn( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execSpawn);

	P_GET_OBJECT(UClass,SpawnClass);
	P_GET_OBJECT_OPTX(AActor,SpawnOwner,NULL); 
	P_GET_NAME_OPTX(SpawnName,NAME_None);
	P_GET_VECTOR_OPTX(SpawnLocation,Location);
	P_GET_ROTATOR_OPTX(SpawnRotation,Rotation);
	P_GET_ACTOR_OPTX(SpawnTemplate,NULL);
	P_GET_ACTOR_OPTX(Spawner,NULL);
	P_GET_UBOOL_OPTX(bSkipCollisionCheck,0);
	P_FINISH;

	// Spawn and return actor.
	AActor* Spawned = SpawnClass ? GetLevel()->SpawnActor
	(
		SpawnClass,
		NAME_None,
		SpawnLocation,
		SpawnRotation,
		SpawnTemplate,
		bSkipCollisionCheck,
		0,
		SpawnOwner,
		Instigator,
		Spawner
	) : NULL;
#if U2_RETAIL
	// (Stock 0x10423f88: the tag is set whatever it is - an actor spawned without one has Tag None, not the class
	// name SpawnActor gave it; the stock's saves leave such tags out, as they equal the default None.)
	if( Spawned )
		Spawned->Tag = SpawnName;
#else
	if( Spawned && (SpawnName != NAME_None) )
		Spawned->Tag = SpawnName;
#endif
	*(AActor**)Result = Spawned;

	unguardexecSlow;
}

void AActor::execDestroy( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execDestroy);

	P_FINISH;

#if U2_RETAIL
	// (Stock 0x104242e0: a bStatic or bNoDelete actor goes to DestroyStaticActor, which removes it while the level
	// starts up: the mission, difficulty and detail filtering of Actor.PreBeginPlay. Ours kept them: on the Atlantis
	// after PD_Acheron 23 actors of other missions stayed, an artefact among them in the cutscene.)
	if( bStatic || bNoDelete )
		*(DWORD*)Result = GetLevel()->DestroyStaticActor( this );
	else
#endif
	*(DWORD*)Result = GetLevel()->DestroyActor( this );

	unguardexecSlow;
}

////////////
// Timing //
////////////

void AActor::execSetTimer( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execSetTimer);

	P_GET_FLOAT(NewTimerRate);
	P_GET_UBOOL(bLoop);
	P_FINISH;

	TimerCounter = 0.0f;
	TimerRate    = NewTimerRate;
	bTimerLoop   = bLoop;

	unguardexecSlow;
}

////////////////
// Warp zones //
////////////////

void AWarpZoneInfo::execWarp( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AWarpZoneInfo::execWarp);

	P_GET_VECTOR_REF(WarpLocation);
	P_GET_VECTOR_REF(WarpVelocity);
	P_GET_ROTATOR_REF(WarpRotation);
	P_FINISH;

	// Perform warping.
	*WarpLocation = (*WarpLocation).TransformPointBy ( WarpCoords.Transpose() );
	*WarpVelocity = (*WarpVelocity).TransformVectorBy( WarpCoords.Transpose() );
	*WarpRotation = (GMath.UnitCoords / *WarpRotation * WarpCoords.Transpose()).OrthoRotation();

	unguardexecSlow;
}

void AWarpZoneInfo::execUnWarp( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AWarpZoneInfo::execUnWarp);

	P_GET_VECTOR_REF(WarpLocation);
	P_GET_VECTOR_REF(WarpVelocity);
	P_GET_ROTATOR_REF(WarpRotation);
	P_FINISH;

	// Perform unwarping.
	*WarpLocation = (*WarpLocation).TransformPointBy ( WarpCoords );
	*WarpVelocity = (*WarpVelocity).TransformVectorBy( WarpCoords );
	*WarpRotation = (GMath.UnitCoords / *WarpRotation * WarpCoords).OrthoRotation();

	unguardexecSlow;
}

/*-----------------------------------------------------------------------------
	Native iterator functions.
-----------------------------------------------------------------------------*/

// The retail iterators first look for the level info's actor list of the class, "Actor" + the class name
// (ALevelInfo::GetList): its actors are of the class already.
static TArray<AActor*>* RetailActorList( ULevel* Level, UClass* BaseClass )
{
	TCHAR ListName[256];
	appStrcpy( ListName, TEXT("Actor") );
	appStrcat( ListName, BaseClass->GetName() );
	FName List( ListName, FNAME_Find );
	return (List!=NAME_None) ? Level->GetLevelInfo()->GetList( List ) : NULL;
}

// Stock 0x10426da0: through the level info's list of the class when there is one (see RetailActorList).
void AActor::execAllActors( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execAllActors);

	P_GET_OBJECT(UClass,BaseClass);
	P_GET_ACTOR_REF(OutActor);
	P_GET_NAME_OPTX(TagName,NAME_None);
	P_FINISH;

	BaseClass = BaseClass ? BaseClass : AActor::StaticClass();
	INT iActor=0;

	TArray<AActor*>* List = RetailActorList( GetLevel(), BaseClass );
	if( List )
	{
		PRE_ITERATOR;
			// Fetch next actor in the iteration.
			*OutActor = NULL;
			while( iActor<List->Num() && *OutActor==NULL )
			{
				AActor* TestActor = (*List)(iActor++);
				if( (TagName==NAME_None || TestActor->Tag==TagName) )
					*OutActor = TestActor;
			}
			if( *OutActor == NULL )
			{
				Stack.Code = &Stack.Node->Script(wEndOffset + 1);
				break;
			}
		POST_ITERATOR;
		return;
	}

	PRE_ITERATOR;
		// Fetch next actor in the iteration.
		*OutActor = NULL;
		while( iActor<GetLevel()->Actors.Num() && *OutActor==NULL )
		{
			AActor* TestActor = GetLevel()->Actors(iActor++);
			if(	TestActor && TestActor->IsA(BaseClass) && (TagName==NAME_None || TestActor->Tag==TagName) )
				*OutActor = TestActor;
		}
		if( *OutActor == NULL )
		{
			Stack.Code = &Stack.Node->Script(wEndOffset + 1);
			break;
		}
	POST_ITERATOR;

	unguardexecSlow;
}

// Stock 0x104271d0: goes through the level info's list of the class ("Actor" + the class name) when there is one.
void AActor::execDynamicActors( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execDynamicActors);

	// Get the parms.
	P_GET_OBJECT(UClass,BaseClass);
	P_GET_ACTOR_REF(OutActor);
	P_GET_NAME_OPTX(TagName,NAME_None);
	P_GET_FLOAT_OPTX(Radius,0.f);
	P_GET_VECTOR_OPTX(Loc,Location);
	P_FINISH;

	BaseClass = BaseClass ? BaseClass : AActor::StaticClass();
	INT iActor = GetLevel()->iFirstDynamicActor;

	TCHAR ListName[256];
	appStrcpy( ListName, TEXT("Actor") );
	appStrcat( ListName, BaseClass->GetName() );
	FName List( ListName, FNAME_Find );
	TArray<AActor*>* Actors = (List!=NAME_None) ? GetLevel()->GetLevelInfo()->GetList( List ) : NULL;
	if( Actors )
	{
		iActor = 0;
		PRE_ITERATOR;
			// Fetch next actor in the iteration.
			*OutActor = NULL;
			while( iActor<Actors->Num() && *OutActor==NULL )
			{
				AActor* TestActor = (*Actors)(iActor++);
				if(	(Radius==0.f || (TestActor->Location - Loc).SizeSquared() < Radius*Radius)
				&&	(TagName==NAME_None || TestActor->Tag==TagName) )
					*OutActor = TestActor;
			}
			if( *OutActor == NULL )
			{
				Stack.Code = &Stack.Node->Script(wEndOffset + 1);
				break;
			}
		POST_ITERATOR;
		return;
	}

	PRE_ITERATOR;
		// Fetch next actor in the iteration.
		*OutActor = NULL;
		while( iActor<GetLevel()->Actors.Num() && *OutActor==NULL )
		{
			AActor* TestActor = GetLevel()->Actors(iActor++);
			if(	TestActor && TestActor->IsA(BaseClass)
			&&	(Radius==0.f || (TestActor->Location - Loc).SizeSquared() < Radius*Radius)
			&&	(TagName==NAME_None || TestActor->Tag==TagName) )
				*OutActor = TestActor;
		}
		if( *OutActor == NULL )
		{
			Stack.Code = &Stack.Node->Script(wEndOffset + 1);
			break;
		}
	POST_ITERATOR;

	unguardexecSlow;
}

// Stock 0x10427770: through the level info's list of the class when there is one (see RetailActorList).
void AActor::execChildActors( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execChildActors);

	P_GET_OBJECT(UClass,BaseClass);
	P_GET_ACTOR_REF(OutActor);
	P_FINISH;

	BaseClass = BaseClass ? BaseClass : AActor::StaticClass();
	INT iActor=0;

	TArray<AActor*>* List = RetailActorList( GetLevel(), BaseClass );
	if( List )
	{
		PRE_ITERATOR;
			// Fetch next actor in the iteration.
			*OutActor = NULL;
			while( iActor<List->Num() && *OutActor==NULL )
			{
				AActor* TestActor = (*List)(iActor++);
				if( TestActor->IsOwnedBy( this ) )
					*OutActor = TestActor;
			}
			if( *OutActor == NULL )
			{
				Stack.Code = &Stack.Node->Script(wEndOffset + 1);
				break;
			}
		POST_ITERATOR;
		return;
	}

	PRE_ITERATOR;
		// Fetch next actor in the iteration.
		*OutActor = NULL;
		while( iActor<GetLevel()->Actors.Num() && *OutActor==NULL )
		{
			AActor* TestActor = GetLevel()->Actors(iActor++);
			if(	TestActor && TestActor->IsA(BaseClass) && TestActor->IsOwnedBy( this ) )
				*OutActor = TestActor;
		}
		if( *OutActor == NULL )
		{
			Stack.Code = &Stack.Node->Script(wEndOffset + 1);
			break;
		}
	POST_ITERATOR;

	unguardexecSlow;
}

// Stock 0x10427b20: through the level info's list of the class when there is one (see RetailActorList).
void AActor::execBasedActors( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execBasedActors);

	P_GET_OBJECT(UClass,BaseClass);
	P_GET_ACTOR_REF(OutActor);
	P_FINISH;

	BaseClass = BaseClass ? BaseClass : AActor::StaticClass();
	INT iActor=0;

	TArray<AActor*>* List = RetailActorList( GetLevel(), BaseClass );
	if( List )
	{
		PRE_ITERATOR;
			// Fetch next actor in the iteration.
			*OutActor = NULL;
			while( iActor<List->Num() && *OutActor==NULL )
			{
				AActor* TestActor = (*List)(iActor++);
				if( TestActor->Base==this )
					*OutActor = TestActor;
			}
			if( *OutActor == NULL )
			{
				Stack.Code = &Stack.Node->Script(wEndOffset + 1);
				break;
			}
		POST_ITERATOR;
		return;
	}

	PRE_ITERATOR;
		// Fetch next actor in the iteration.
		*OutActor = NULL;
		while( iActor<GetLevel()->Actors.Num() && *OutActor==NULL )
		{
			AActor* TestActor = GetLevel()->Actors(iActor++);
			if(	TestActor && TestActor->IsA(BaseClass) && TestActor->Base==this )
				*OutActor = TestActor;
		}
		if( *OutActor == NULL )
		{
			Stack.Code = &Stack.Node->Script(wEndOffset + 1);
			break;
		}
	POST_ITERATOR;

	unguardexecSlow;
}

void AActor::execTouchingActors( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execTouchingActors);

	P_GET_OBJECT(UClass,BaseClass);
	P_GET_ACTOR_REF(OutActor);
	P_FINISH;

	BaseClass = BaseClass ? BaseClass : AActor::StaticClass();
	INT iTouching=0;

	PRE_ITERATOR;
		// Fetch next actor in the iteration.
		*OutActor = NULL;
		for( iTouching; iTouching<Touching.Num() && *OutActor==NULL; iTouching++ )
		{
			AActor* TestActor = Touching(iTouching);
			if(	TestActor && TestActor->IsA(BaseClass) )
				*OutActor = TestActor;
		}
		if( *OutActor == NULL )
		{
			Stack.Code = &Stack.Node->Script(wEndOffset + 1);
			break;
		}
	POST_ITERATOR;

	unguardexecSlow;
}

void AActor::execTraceActors( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execTraceActors);

	P_GET_OBJECT(UClass,BaseClass);
	P_GET_ACTOR_REF(OutActor);
	P_GET_VECTOR_REF(HitLocation);
	P_GET_VECTOR_REF(HitNormal);
	P_GET_VECTOR(End);
	P_GET_VECTOR_OPTX(Start,Location);
	P_GET_VECTOR_OPTX(TraceExtent,FVector(0,0,0));
	P_FINISH;

	FMemMark Mark(GMem);
	BaseClass         = BaseClass ? BaseClass : AActor::StaticClass();
	FCheckResult* Hit = GetLevel()->MultiLineCheck( GMem, End, Start, TraceExtent, Level, TRACE_AllColliding, this );

	PRE_ITERATOR;
		if( Hit )
		{
			if ( Hit->Actor && Hit->Actor->IsA(BaseClass) )
			{
				*OutActor    = Hit->Actor;
				*HitLocation = Hit->Location;
				*HitNormal   = Hit->Normal;
			}
			Hit = Hit->GetNext();
		}
		else
		{
			Stack.Code = &Stack.Node->Script(wEndOffset + 1);
			*OutActor = NULL;
			break;
		}
	POST_ITERATOR;
	Mark.Pop();

	unguardexecSlow;
}

// Stock 0x10427ed0: through the level info's list of the class when there is one (see RetailActorList).
void AActor::execRadiusActors( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execRadiusActors);

	P_GET_OBJECT(UClass,BaseClass);
	P_GET_ACTOR_REF(OutActor);
	P_GET_FLOAT(Radius);
	P_GET_VECTOR_OPTX(TraceLocation,Location);
	P_FINISH;

	BaseClass = BaseClass ? BaseClass : AActor::StaticClass();
	INT iActor=0;

	TArray<AActor*>* List = RetailActorList( GetLevel(), BaseClass );
	if( List )
	{
		PRE_ITERATOR;
			// Fetch next actor in the iteration.
			*OutActor = NULL;
			while( iActor<List->Num() && *OutActor==NULL )
			{
				AActor* TestActor = (*List)(iActor++);
				if( (TestActor->Location - TraceLocation).SizeSquared() < Square(Radius + TestActor->CollisionRadius) )
					*OutActor = TestActor;
			}
			if( *OutActor == NULL )
			{
				Stack.Code = &Stack.Node->Script(wEndOffset + 1);
				break;
			}
		POST_ITERATOR;
		return;
	}

	PRE_ITERATOR;
		// Fetch next actor in the iteration.
		*OutActor = NULL;
		while( iActor<GetLevel()->Actors.Num() && *OutActor==NULL )
		{
			AActor* TestActor = GetLevel()->Actors(iActor++);
			if(	TestActor && TestActor->IsA(BaseClass) && (TestActor->Location - TraceLocation).SizeSquared() < Square(Radius + TestActor->CollisionRadius) )
				*OutActor = TestActor;
		}
		if( *OutActor == NULL )
		{
			Stack.Code = &Stack.Node->Script(wEndOffset + 1);
			break;
		}
	POST_ITERATOR;

	unguardexecSlow;
}

// Stock 0x10428380: the actors of a level info list are not checked for a clear line (only the plain search is).
void AActor::execVisibleActors( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execVisibleActors);

	P_GET_OBJECT(UClass,BaseClass);
	P_GET_ACTOR_REF(OutActor);
	P_GET_FLOAT_OPTX(Radius,0.0f);
	P_GET_VECTOR_OPTX(TraceLocation,Location);
	P_FINISH;

	BaseClass = BaseClass ? BaseClass : AActor::StaticClass();
	INT iActor=0;
	FCheckResult Hit(1.f);

	TArray<AActor*>* List = RetailActorList( GetLevel(), BaseClass );
	if( List )
	{
		PRE_ITERATOR;
			// Fetch next actor in the iteration.
			*OutActor = NULL;
			while( iActor<List->Num() && *OutActor==NULL )
			{
				AActor* TestActor = (*List)(iActor++);
				if( !TestActor->bHidden && (Radius==0.0f || (TestActor->Location-TraceLocation).SizeSquared() < Square(Radius)) )
					*OutActor = TestActor;
			}
			if( *OutActor == NULL )
			{
				Stack.Code = &Stack.Node->Script(wEndOffset + 1);
				break;
			}
		POST_ITERATOR;
		return;
	}

	PRE_ITERATOR;
		// Fetch next actor in the iteration.
		*OutActor = NULL;
		while( iActor<GetLevel()->Actors.Num() && *OutActor==NULL )
		{
			AActor* TestActor = GetLevel()->Actors(iActor++);
			if
			(	TestActor
			&& !TestActor->bHidden
			&&	TestActor->IsA(BaseClass)
			&&	(Radius==0.0f || (TestActor->Location-TraceLocation).SizeSquared() < Square(Radius)) )
			{
				GetLevel()->SingleLineCheck( Hit, this, TestActor->Location, TraceLocation, TRACE_World|TRACE_StopAtFirstHit );
				if ( !Hit.Actor || (Hit.Actor == TestActor) )
					*OutActor = TestActor;
			}
		}
		if( *OutActor == NULL )
		{
			Stack.Code = &Stack.Node->Script(wEndOffset + 1);
			break;
		}
	POST_ITERATOR;

	unguardexecSlow;
}

void AActor::execVisibleCollidingActors( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execVisibleCollidingActors);

	P_GET_OBJECT(UClass,BaseClass);
	P_GET_ACTOR_REF(OutActor);
	P_GET_FLOAT(Radius);
	P_GET_VECTOR_OPTX(TraceLocation,Location);
	P_GET_UBOOL_OPTX(bIgnoreHidden, 0); 
	P_FINISH;

	BaseClass = BaseClass ? BaseClass : AActor::StaticClass();
	FMemMark Mark(GMem);
	FCheckResult* Link=GetLevel()->Hash->ActorRadiusCheck( GMem, TraceLocation, Radius, 0 );
	
	PRE_ITERATOR;
		// Fetch next actor in the iteration.
		*OutActor = NULL;
		FCheckResult Hit(1.f);
		if ( Link )
		{
			while ( Link )
			{
				if( !Link->Actor
					||	!Link->Actor->IsA(BaseClass) 
					||  (bIgnoreHidden && Link->Actor->bHidden) )
				{
					Link=Link->GetNext();
				}
				else
				{
					GetLevel()->SingleLineCheck( Hit, this, Link->Actor->Location, TraceLocation, TRACE_World );
					if ( Hit.Actor && (Hit.Actor != Link->Actor) )
						Link=Link->GetNext();
					else
						break;
				}
			}

			if ( Link )
			{
				*OutActor = Link->Actor;
				Link=Link->GetNext();
			}
		}
		if ( *OutActor == NULL ) 
		{
			Stack.Code = &Stack.Node->Script(wEndOffset + 1);
			break;
		}
	POST_ITERATOR;

	Mark.Pop();
	unguardexecSlow;
}

void AActor::execCollidingActors( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execCollidingActors);

	P_GET_OBJECT(UClass,BaseClass);
	P_GET_ACTOR_REF(OutActor);
	P_GET_FLOAT(Radius);
	P_GET_VECTOR_OPTX(TraceLocation,Location);
	P_FINISH;

	BaseClass = BaseClass ? BaseClass : AActor::StaticClass();
	FMemMark Mark(GMem);
	FCheckResult* Link=GetLevel()->Hash->ActorRadiusCheck( GMem, TraceLocation, Radius, 0 );
	
	PRE_ITERATOR;
		// Fetch next actor in the iteration.
		*OutActor = NULL;
		FCheckResult Hit(1.f);
		if ( Link )
		{
			while ( Link )
			{
				if( !Link->Actor
					||	!Link->Actor->IsA(BaseClass) )
				{
					Link=Link->GetNext();
				}
				else
					break;
			}

			if ( Link )
			{
				*OutActor = Link->Actor;
				Link=Link->GetNext();
			}
		}
		if ( *OutActor == NULL ) 
		{
			Stack.Code = &Stack.Node->Script(wEndOffset + 1);
			break;
		}
	POST_ITERATOR;

	Mark.Pop();
	unguardexecSlow;
}

// Stock 0x10428970: through the level info's list of the class when there is one (see RetailActorList).
void AZoneInfo::execZoneActors( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AZoneInfo::execZoneActors);

	P_GET_OBJECT(UClass,BaseClass);
	P_GET_ACTOR_REF(OutActor);
	P_FINISH;

	BaseClass = BaseClass ? BaseClass : AActor::StaticClass();
	INT iActor=0;

	TArray<AActor*>* List = RetailActorList( GetLevel(), BaseClass );
	if( List )
	{
		PRE_ITERATOR;
			// Fetch next actor in the iteration.
			*OutActor = NULL;
			while( iActor<List->Num() && *OutActor==NULL )
			{
				AActor* TestActor = (*List)(iActor++);
				if( TestActor->IsInZone(this) )
					*OutActor = TestActor;
			}
			if( *OutActor == NULL )
			{
				Stack.Code = &Stack.Node->Script(wEndOffset + 1);
				break;
			}
		POST_ITERATOR;
		return;
	}

	PRE_ITERATOR;
		// Fetch next actor in the iteration.
		*OutActor = NULL;
		while( iActor<GetLevel()->Actors.Num() && *OutActor==NULL )
		{
			AActor* TestActor = GetLevel()->Actors(iActor++);
			if(	TestActor && TestActor->IsA(BaseClass) && TestActor->IsInZone(this) )
				*OutActor = TestActor;
		}
		if( *OutActor == NULL )
		{
			Stack.Code = &Stack.Node->Script(wEndOffset + 1);
			break;
		}
	POST_ITERATOR;

	unguardexecSlow;
}

/*-----------------------------------------------------------------------------
	Script processing function.
-----------------------------------------------------------------------------*/

//
// Execute the state code of the actor.
//
void AActor::ProcessState( FLOAT DeltaSeconds )
{
	if
	(	GetStateFrame()
	&&	GetStateFrame()->Code
	&&	(Role>=ROLE_Authority || (GetStateFrame()->StateNode->StateFlags & STATE_Simulated))
	&&	!IsPendingKill() )
	{
		UState* OldStateNode = GetStateFrame()->StateNode;
		guard(AActor::ProcessState);
		// SCRIPTTIME FLOAT StartTime = GScriptCycles;
		if( ++GScriptEntryTag==1 )
			clock(GScriptCycles);

		// If a latent action is in progress, update it.
		if( GetStateFrame()->LatentAction )
			(this->*GNatives[GetStateFrame()->LatentAction])( *GetStateFrame(), (BYTE*)&DeltaSeconds );

		// Execute code.
		INT NumStates=0;
		while( !bDeleteMe && GetStateFrame()->Code && !GetStateFrame()->LatentAction )
		{
			BYTE Buffer[MAX_CONST_SIZE];
			GetStateFrame()->Step( this, Buffer );
			if( GetStateFrame()->StateNode!=OldStateNode )
			{
				OldStateNode = GetStateFrame()->StateNode;
				if( ++NumStates > 4 )
				{
					//GetStateFrame().Logf( "Pause going from %s to %s", xx, yy );
					break;
				}
			}
		}
		if( --GScriptEntryTag==0 )
		{
			unclock(GScriptCycles);
			/* SCRIPTTIME
			FLOAT PT = (GScriptCycles - StartTime) * GSecondsPerCycle * 1000.0f;
			if ( PT > 0.01f )
			{
				debugf(TEXT("%s processSTATE"),GetName());
				if ( PT > 0.1f )
					debugf(TEXT("***STATE processing time %f"),PT);
				else
					debugf(TEXT("   STATE processing time %f"),PT);
			}
			*/
		}
		unguardf(( TEXT("Object %s, Old State %s, New State %s"), GetFullName(), OldStateNode->GetFullName(), GetStateFrame()->StateNode->GetFullName() ));
	}
}

//
// Internal RPC calling.
//
static inline void InternalProcessRemoteFunction
(
	AActor*			Actor,
	UNetConnection*	Connection,
	UFunction*		Function,
	void*			Parms,
	FFrame*			Stack,
	UBOOL			IsServer
)
{
	guardSlow(InternalProcessRemoteFunction);
	
	Actor->XLevel->NumRPC++;
	
	// Make sure this function exists for both parties.
	FClassNetCache* ClassCache = Connection->PackageMap->GetClassNetCache( Actor->GetClass() );
	if( !ClassCache )
		return;
	FFieldNetCache* FieldCache = ClassCache->GetFromField( Function );
	if( !FieldCache )
		return;

	// Get the actor channel.
	UActorChannel* Ch = Connection->ActorChannels.FindRef(Actor);
	if( !Ch )
	{
		if( IsServer )
			Ch = (UActorChannel *)Connection->CreateChannel( CHTYPE_Actor, 1 );
		if( !Ch )
			return;
		if( IsServer )
			Ch->SetChannelActor( Actor );
	}

	// Make sure initial channel-opening replication has taken place.
	if( Ch->OpenPacketId==INDEX_NONE )
	{
		if( !IsServer )
			return;
		Ch->ReplicateActor();
	}

	// Form the RPC preamble.
	FOutBunch Bunch( Ch, 0 );
	//debugf(TEXT("   Call %s"),Function->GetFullName());
	Bunch.WriteInt( FieldCache->FieldNetIndex, ClassCache->GetMaxIndex() );

	// Form the RPC parameters.
	if( Stack )
	{
		appMemzero( Parms, Function->ParmsSize );
        for( TFieldIterator<UProperty,CLASS_IsAUProperty> It(Function); It && (It->PropertyFlags & (CPF_Parm|CPF_ReturnParm))==CPF_Parm; ++It )
			Stack->Step( Stack->Object, (BYTE*)Parms + It->Offset );
		checkSlow(*Stack->Code==EX_EndFunctionParms);
	}
	for( TFieldIterator<UProperty,CLASS_IsAUProperty> It(Function); It && (It->PropertyFlags & (CPF_Parm|CPF_ReturnParm))==CPF_Parm; ++It )
	{
		if( Connection->PackageMap->ObjectToIndex(*It)!=INDEX_NONE )
		{
			UBOOL Send = 1;
			if( !Cast<UBoolProperty>(*It,CLASS_IsAUBoolProperty) )
			{
				Send = !It->Matches(Parms,NULL,0);
				Bunch.WriteBit( Send );
			}
			if( Send )
				It->NetSerializeItem( Bunch, Connection->PackageMap, (BYTE*)Parms + It->Offset );
		}
	}

	// Reliability.
	//warning: RPC's might overflow, preventing reliable functions from getting thorough.
	if( Function->FunctionFlags & FUNC_NetReliable )
		Bunch.bReliable = 1;

	// Send the bunch.
	if( !Bunch.IsError() )
	{
		Ch->SendBunch( &Bunch, 1 );
	}
	else
		debugf( NAME_DevNet, TEXT("RPC bunch overflowed") );

	unguardSlow;
}

// Stock 0x10429ce0. A function with the flag 0x00100000 (its retail name is not known; FUNC_Delegate in later
// engines) goes from the server to every client that has the actor's channel.
UBOOL AActor::ProcessRemoteFunction( UFunction* Function, void* Parms, FFrame* Stack )
{
	guard(AActor::ProcessRemoteFunction);
	const DWORD FUNC_RetailUnknown100000 = 0x00100000;

	// Quick reject.
	if( (Function->FunctionFlags & FUNC_Static) || bDeleteMe )
		return 0;
	UBOOL Absorb = (Role<=ROLE_SimulatedProxy) && !(Function->FunctionFlags & (FUNC_Simulated | FUNC_Native));
	if( GetLevel()->DemoRecDriver )
	{
		if( GetLevel()->DemoRecDriver->ServerConnection )
			return Absorb;
		ProcessDemoRecFunction( Function, Parms, Stack );
	}
	if( Level->NetMode==NM_Standalone )
		return 0;
	if( !(Function->FunctionFlags & FUNC_Net) )
		return Absorb;

	// Check if the actor can potentially call remote functions.
	APlayerController* Top = Cast<APlayerController>(GetTopOwner());
	UNetConnection* ClientConnection = NULL;
	if
	(	(Role==ROLE_Authority)
	&&	!(Function->FunctionFlags & FUNC_RetailUnknown100000)
	&&	(Top==NULL || (ClientConnection=Cast<UNetConnection>(Top->Player))==NULL) )
		return Absorb;

	// See if UnrealScript replication condition is met.
	while( Function->GetSuperFunction() )
		Function = Function->GetSuperFunction();
	UBOOL Val=0;
	FFrame( this, Function->GetOwnerClass(), Function->RepOffset, NULL ).Step( this, &Val );
	if( !Val )
		return Absorb;

	// Get the connections.
	UBOOL           IsServer   = Level->NetMode==NM_DedicatedServer || Level->NetMode==NM_ListenServer;
	UNetConnection* Connection = IsServer ? ClientConnection : GetLevel()->NetDriver->ServerConnection;
	TArray<UNetConnection*> Connections;
	if( !(Function->FunctionFlags & FUNC_RetailUnknown100000) )
		Connections.AddItem( Connection );
	else
		Connections = GetLevel()->NetDriver->ClientConnections;

	for( INT i=0; i<Connections.Num(); i++ )
	{
		UNetConnection* C = Connections(i);

		// If saturated and function is unimportant, skip it.
		if( !(Function->FunctionFlags & FUNC_NetReliable) && !C->IsNetReady(0) )
			continue;
		if( (Function->FunctionFlags & FUNC_RetailUnknown100000) && !C->ActorChannels.FindRef(this) )
			continue;

		// Send function data to remote.
		InternalProcessRemoteFunction( this, C, Function, Parms, Stack, IsServer );
	}

	// On a listen server the function sent to all runs here as well.
	if( (Function->FunctionFlags & FUNC_RetailUnknown100000) && Level->NetMode==NM_ListenServer )
		return 0;
	return 1;
	unguardf(( TEXT("(%s)"), Function->GetFullName() ));
}

// Replicate a function call to a demo recording file
void AActor::ProcessDemoRecFunction( UFunction* Function, void* Parms, FFrame* Stack )
{
	guard(AActor::ProcessDemoRecFunction);

	// Check if the function is replicatable
	if( (Function->FunctionFlags & (FUNC_Static|FUNC_Net))!=FUNC_Net || bNetTemporary )
		return;

	UBOOL IsNetClient = (Level->NetMode == NM_Client);

	// Check if actor was spawned locally in a client-side demo 
	if(IsNetClient && Role == ROLE_Authority)
		return;

	// See if UnrealScript replication condition is met.
	while( Function->GetSuperFunction() )
		Function = Function->GetSuperFunction();

	UBOOL Val=0;
	if(IsNetClient)
		Exchange(RemoteRole, Role);
	bDemoRecording = 1;
	bClientDemoRecording = IsNetClient;
	FFrame( this, Function->GetOwnerClass(), Function->RepOffset, NULL ).Step( this, &Val );
	bDemoRecording = 0;
	bClientDemoRecording = 0;
	if(IsNetClient)
		Exchange(RemoteRole, Role);
	bClientDemoNetFunc = 0;
	if( !Val )
		return;

	// Get the connection.
	UNetConnection* Connection = GetLevel()->DemoRecDriver->ClientConnections(0);
	check(Connection);

	// Send function data to remote.
	BYTE* SavedCode = Stack ? Stack->Code : NULL;
	InternalProcessRemoteFunction( this, Connection, Function, Parms, Stack, 1 );
	if( Stack )
		Stack->Code = SavedCode;

	unguardf(( TEXT("(%s/%s)"), GetName(), Function->GetFullName() ));
}

/*-----------------------------------------------------------------------------
	GameInfo
-----------------------------------------------------------------------------*/

//
// Network
//
void AGameInfo::execGetNetworkNumber( FFrame& Stack, RESULT_DECL )
{
	guard(AGameInfo::execNetworkNumber);
	P_FINISH;

	*(FString*)Result = XLevel->NetDriver ? XLevel->NetDriver->LowLevelGetNetworkNumber() : FString(TEXT(""));

	unguardexec;
}

//
// Deathmessage parsing.
//
void AGameInfo::execParseKillMessage( FFrame& Stack, RESULT_DECL )
{
	guard(AGameInfo::execParseKillMessage);
	P_GET_STR(KillerName);
	P_GET_STR(VictimName);
	P_GET_STR(KillMessage);
	P_FINISH;

	FString Message, Temp;
	INT Offset;

	Temp = KillMessage;

	Offset = Temp.InStr(TEXT("%k"));
	if (Offset != -1)
	{
		Message = Temp.Left(Offset);
		Message += KillerName;
		Message += Temp.Right(Temp.Len() - Offset - 2);
		Temp = Message;
	}

	Offset = Temp.InStr(TEXT("%o"));
	if (Offset != -1)
	{
		Message = Temp.Left(Offset);
		Message += VictimName;
		Message += Temp.Right(Temp.Len() - Offset - 2);
	}

	*(FString*)Result = Message;

	unguardexec;
}

// Color functions
#define P_GET_COLOR(var)            P_GET_STRUCT(FColor,var)

void AActor::execMultiply_ColorFloat( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMultiply_ColorFloat);

	P_GET_COLOR(A);
	P_GET_FLOAT(B);
	P_FINISH;

	A.R = (BYTE) (A.R * B);
	A.G = (BYTE) (A.G * B);
	A.B = (BYTE) (A.B * B);
	*(FColor*)Result = A;

	unguardexecSlow;
}	

void AActor::execMultiply_FloatColor( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMultiply_FloatColor);

	P_GET_FLOAT (A);
	P_GET_COLOR(B);
	P_FINISH;

	B.R = (BYTE) (B.R * A);
	B.G = (BYTE) (B.G * A);
	B.B = (BYTE) (B.B * A);
	*(FColor*)Result = B;

	unguardexecSlow;
}	

void AActor::execAdd_ColorColor( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execAdd_ColorColor);

	P_GET_COLOR(A);
	P_GET_COLOR(B);
	P_FINISH;

	A.R = A.R + B.R;
	A.G = A.G + B.G;
	A.B = A.B + B.B;
	*(FColor*)Result = A;

	unguardexecSlow;
}

void AActor::execSubtract_ColorColor( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execSubtract_ColorColor);

	P_GET_COLOR(A);
	P_GET_COLOR(B);
	P_FINISH;

	A.R = A.R - B.R;
	A.G = A.G - B.G;
	A.B = A.B - B.B;
	*(FColor*)Result = A;

	unguardexecSlow;
}

void AVolume::execEncompasses( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execEncompasses);

	P_GET_ACTOR(InActor);
	P_FINISH;

	*(DWORD*)Result = Encompasses(InActor->Location);
	unguardexecSlow;
}

/*---------------------------------------------------------------------------------------
	Projectors
---------------------------------------------------------------------------------------*/

// Stock 0x1042a160 (the reference is counted even when the actor has the projector already).
void AActor::AttachProjector( AProjector* Projector )
{
	Projectors.AddUniqueItem( Projector->RenderInfo->AddReference() );
}

// Stock 0x1042a1b0.
void AActor::DetachProjector( AProjector* Projector )
{
	Projector->RenderInfo->RemoveReference();
	Projectors.RemoveItem( Projector->RenderInfo );
}

//
// AActor::GetProjectorBase - who's projector list to use.
//
AActor* AActor::GetProjectorBase()
{
	if( bCollideActors || !bAcceptsProjectors )
		return this;

	if( Base )
		return Base->GetProjectorBase();

	return this;
}


// Stock 0x103605a0: the primitive's box for the given owner, untransformed.
void AActor::execGetCollisionBoundingBox( FFrame& Stack, RESULT_DECL )
{
	guard(AActor::execGetCollisionBoundingBox);
	P_GET_ACTOR_OPTX(BoxOwner,NULL);
	P_FINISH;
	*(FBox*)Result = GetPrimitive()->GetCollisionBoundingBox( BoxOwner );
	unguardexec;
}


//
//	AActor::execGetRenderBoundingSphere
//

void AActor::execGetRenderBoundingSphere(FFrame& Stack,RESULT_DECL)
{
	guard(AActor::execGetRenderBoundingSphere);

	P_FINISH;

	FMatrix	_LocalToWorld;

	if(DrawType == DT_Mesh && Mesh)
		_LocalToWorld = Mesh->MeshGetInstance(this)->MeshToWorld();
	else
		_LocalToWorld = LocalToWorld();

	*(FSphere*)Result = GetPrimitive()->GetRenderBoundingSphere(this).TransformBy(_LocalToWorld);

	unguardexec;
}

//
//	AActor::execDrawDebugLine
//

// jdf ---

// --- jdf

/*---------------------------------------------------------------------------------------
	CD Key Validation: MasterServer -> GameServer -> Client -> GameServer -> MasterServer
---------------------------------------------------------------------------------------*/

#if 1 //NEW: (mdf) make it possible to toggle bStatic for summoninng
void AActor::execSetClassStatic( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execSetClassStatic);

	P_GET_OBJECT(UClass,TargetClass);
	P_GET_UBOOL(bVal);
	P_FINISH;

	TargetClass->GetDefaultActor()->bStatic = bVal;

	unguardexecSlow;
}
#endif

//------------------------------------------------------------------------------
void ALevelInfo::execRegisterExternalForce( FFrame& Stack, RESULT_DECL )
{
	guard(ALevelInfo::execRegisterExternalForce);

	P_GET_OBJECT(UObject,Force);
	P_FINISH;

	RegisterExternalForce( Force );

	unguardexec;
}

//------------------------------------------------------------------------------
void ALevelInfo::execUnRegisterExternalForce( FFrame& Stack, RESULT_DECL )
{
	guard(ALevelInfo::execUnRegisterExternalForce);

	P_GET_OBJECT(UObject,Force);
	P_FINISH;

	UnRegisterExternalForce( Force );

	unguardexec;
}

//------------------------------------------------------------------------------
void ALevelInfo::execRegisterAffectedTemplate( FFrame& Stack, RESULT_DECL )
{
	guard(ALevelInfo::execRegisterAffectedTemplate);

	P_GET_OBJECT(UObject,ParticleTemplate);
	P_FINISH;

	RegisterAffectedTemplate( ParticleTemplate );

	unguardexec;
}

//------------------------------------------------------------------------------
void ALevelInfo::execUnRegisterAffectedTemplate( FFrame& Stack, RESULT_DECL )
{
	guard(ALevelInfo::execUnRegisterAffectedTemplate);

	P_GET_OBJECT(UObject,ParticleTemplate);
	P_FINISH;

	UnRegisterAffectedTemplate( ParticleTemplate );

	unguardexec;
}

//------------------------------------------------------------------------------
struct FuncParms{ class UObject* A; };
//------------------------------------------------------------------------------
void ALevelInfo::RegisterExternalForce( UObject* Force )
{
	guard(ALevelInfo::RegisterExternalForce);
	//debugf(TEXT("ALevelInfo::RegisterExternalForce( %s )"), Force ? Force->GetFullName() : TEXT("None") );

	if( !Force ) return;	// error checking.

	if( !Force->IsIn(GetOuter()) )
		//appErrorf(TEXT("Attempt to register external force!  '%s'"),Force->GetFullName());
		return;

	ExternalForces.AddItem( Force );

#if U2_RETAIL
	// Stock 0x10429880: the retail forces' script function is AddTemplate, and an affector only takes the
	// templates of the systems whose Tag is its Event.
	{
		AActor* System = CastChecked<AActor>(Force->GetOuter());
		UBOOL bParticleAffector = System->IsA(TEXT("ParticleAffector"));
		FName AffectorTag = System->Event;
		for( INT i=0; i<AffectedTemplates.Num(); i++ )
		{
			FuncParms Parms;
			Parms.A = AffectedTemplates(i);
			if( !bParticleAffector || AffectorTag==CastChecked<AActor>(Parms.A->GetOuter())->Tag )
				Force->ProcessEvent(Force->FindFunctionChecked(FName(TEXT("AddTemplate"),FNAME_Intrinsic)),&Parms);
		}
	}
#else

//	AActor* System = CastChecked<AActor>(Force->GetOuter());
//	UBOOL bParticleAffector = System->IsA(TEXT("ParticleAffector"));
//	FName AffectorTag = System->Event;

	// Add [to] all AffectedTemplates.
	for( INT i=0; i<AffectedTemplates.Num(); i++ )
	{
		UObject* Template = AffectedTemplates(i);
		FuncParms Parms;
		Parms.A = Template;
//		if( !bParticleAffector || AffectorTag==CastChecked<AActor>(Template->GetOuter())->Tag )
			Force->ProcessEvent(Force->FindFunctionChecked(FName(TEXT("AddExternalTemplate"),FNAME_Intrinsic)),&Parms);
	}
#endif

	unguard;
}

//------------------------------------------------------------------------------
void ALevelInfo::UnRegisterExternalForce( UObject* Force )
{
	guard(ALevelInfo::UnRegisterExternalForce);
	//debugf(TEXT("ALevelInfo::UnRegisterExternalForce( %s )"), Force ? Force->GetFullName() : TEXT("None") );

	if( !Force ) return;	// error checking.

	ExternalForces.RemoveItem( Force );

	// Note[aleiby]: Make sure you remove the Force from its System so the affected templates also get removed correctly.

  unguard;
}

//------------------------------------------------------------------------------
void ALevelInfo::RegisterAffectedTemplate( UObject* ParticleTemplate )
{
	guard(ALevelInfo::RegisterAffectedTemplate);
	//debugf(TEXT("ALevelInfo::RegisterAffectedTemplate( %s )"), ParticleTemplate ? ParticleTemplate->GetFullName() : TEXT("None") );

	if( !ParticleTemplate ) return;	// error checking.

	// Fix ARL: Should never happen, but it does -- see comments in ParticleGenerator.uc
	if( !ParticleTemplate->IsIn(GetOuter()) )
		//appErrorf(TEXT("Attempt to register external template!  '%s'"),ParticleTemplate->GetFullName());
		return;

	AffectedTemplates.AddItem( ParticleTemplate );

#if U2_RETAIL
	// Stock 0x10429a60: the forces' function is AddTemplate; an affector only takes a system whose Tag is its Event.
	{
		FName AffectedTag = CastChecked<AActor>(ParticleTemplate->GetOuter())->Tag;
		for( INT i=0; i<ExternalForces.Num(); i++ )
		{
			UObject* Force = ExternalForces(i);
			FuncParms Parms;
			Parms.A = ParticleTemplate;
			AActor* System = CastChecked<AActor>(Force->GetOuter());
			if( !System->IsA(TEXT("ParticleAffector")) || AffectedTag==System->Event )
				Force->ProcessEvent(Force->FindFunctionChecked(FName(TEXT("AddTemplate"),FNAME_Intrinsic)),&Parms);
		}
	}
#else

//	AActor* AffectedSystem = CastChecked<AActor>(ParticleTemplate->GetOuter());
//	FName AffectedTag = AffectedSystem->Tag;

	// Add [to] all external forces.
	for( INT i=0; i<ExternalForces.Num(); i++ )
	{
		UObject* Force = ExternalForces(i);
		FuncParms Parms;
		Parms.A = ParticleTemplate;

//		AActor* System = CastChecked<AActor>(Force->GetOuter());
//		UBOOL bParticleAffector = System->IsA(TEXT("ParticleAffector"));

//		if( !bParticleAffector || AffectedTag==System->Event )
			Force->ProcessEvent(Force->FindFunctionChecked(FName(TEXT("AddExternalTemplate"),FNAME_Intrinsic)),&Parms);
	}
#endif

	unguard;
}

//------------------------------------------------------------------------------
void ALevelInfo::UnRegisterAffectedTemplate( UObject* ParticleTemplate )
{
	guard(ALevelInfo::UnRegisterAffectedTemplate);
	//debugf(TEXT("ALevelInfo::UnRegisterAffectedTemplate( %s )"), ParticleTemplate ? ParticleTemplate->GetFullName() : TEXT("None") );

	if( !ParticleTemplate ) return;	// error checking.

	AffectedTemplates.RemoveItem( ParticleTemplate );

	// Remove [from] all external forces.
	for( INT i=0; i<ExternalForces.Num(); i++ )
	{
		UObject* Force = ExternalForces(i);
		FuncParms Parms;
		Parms.A = ParticleTemplate;
#if U2_RETAIL
		// Stock 0x10429bb0: the retail forces' function is RemoveTemplate.
		Force->ProcessEvent(Force->FindFunctionChecked(FName(TEXT("RemoveTemplate"),FNAME_Intrinsic)),&Parms);
#else
		Force->ProcessEvent(Force->FindFunctionChecked(FName(TEXT("RemoveExternalTemplate"),FNAME_Intrinsic)),&Parms);
#endif
	}

	unguard;
}

#if 1 //NEW (mdf) line rendering
static INT ScriptLinesKey = -1;

void AActor::execAddLine( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execAddLine);

	P_GET_VECTOR(Start);
	P_GET_VECTOR(End);
	P_GET_STRUCT_OPTX(FColor,Color,DEFAULTSCRIPTLINECOLOR);
	P_FINISH;

	if( ScriptLinesKey == -1 )
		 ScriptLinesKey = FLineManager::GetInstance()->AllocateLineList( true );
	FLineManager::GetInstance()->AddLine( ScriptLinesKey, Start, End, Color.Plane() );

	unguardexecSlow;
}

void AActor::execAddArrow( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execAddArrow);

	P_GET_VECTOR(Start);
	P_GET_VECTOR(End);
	P_GET_STRUCT_OPTX(FColor,Color,DEFAULTSCRIPTLINECOLOR);
	P_FINISH;

	if( ScriptLinesKey == -1 )
		 ScriptLinesKey = FLineManager::GetInstance()->AllocateLineList( true );
	FLineManager::GetInstance()->AddArrow( ScriptLinesKey, Start, End, Color.Plane(), Color.Plane() );

	unguardexecSlow;
}

void AActor::execAddBox( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execAddBox);

	P_GET_VECTOR(Location);
	P_GET_VECTOR(Extent);
	P_GET_STRUCT_OPTX(FColor,Color,DEFAULTSCRIPTLINECOLOR);
	P_FINISH;

	if( ScriptLinesKey == -1 )
		 ScriptLinesKey = FLineManager::GetInstance()->AllocateLineList( true );
	FLineManager::GetInstance()->AddBox( ScriptLinesKey, Location, Extent, Color.Plane() );


	unguardexecSlow;
}

void AActor::execAddCylinder( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execAddCylinder);

	P_GET_VECTOR(Location);
	P_GET_FLOAT(Radius);
	P_GET_FLOAT(Height);
	P_GET_STRUCT_OPTX(FColor,Color,DEFAULTSCRIPTLINECOLOR);
	P_FINISH;

	if( ScriptLinesKey == -1 )
		 ScriptLinesKey = FLineManager::GetInstance()->AllocateLineList( true );
	FLineManager::GetInstance()->AddCylinder( ScriptLinesKey, Location, Radius, Height, Color.Plane() );

	unguardexecSlow;
}

void AActor::execAddActor( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execAddActor);

	P_GET_ACTOR(Actor);
	P_GET_STRUCT_OPTX(FColor,Color,DEFAULTSCRIPTLINECOLOR);
	P_FINISH;

	if( ScriptLinesKey == -1 )
		 ScriptLinesKey = FLineManager::GetInstance()->AllocateLineList( true );
	FLineManager::GetInstance()->AddActor( ScriptLinesKey, *Actor, Color.Plane() );

	unguardexecSlow;
}
#endif


// Stock 0x103606b0.
void AActor::execGetRenderBoundingBox( FFrame& Stack, RESULT_DECL )
{
	guard(AActor::execGetRenderBoundingBox);
	P_GET_ACTOR_OPTX(BoxOwner,NULL);
	P_FINISH;
	*(FBox*)Result = GetPrimitive()->GetRenderBoundingBox( BoxOwner );
	unguardexec;
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/


/*-----------------------------------------------------------------------------
	Retail: sounds and static mesh attachments.
-----------------------------------------------------------------------------*/

// (GRetailSoundLog, stock 0x10760f60, is defined above with EnableSounds: the sound natives log too.)

// Stock 0x10421750.
static void RetailLogSound( AActor* Actor, const TCHAR* SoundName, BYTE Slot, FLOAT Volume, FLOAT Radius, FLOAT Pitch, UBOOL bNoOverride, const TCHAR* What )
{
	UBOOL bIsPawn = Actor->IsA(APawn::StaticClass());
	if( !( GRetailSoundLog == 1
		|| (GRetailSoundLog == 2 && bIsPawn && !((APawn*)Actor)->bIsRealPlayer)
		|| (GRetailSoundLog == 3 && bIsPawn && ((APawn*)Actor)->bIsRealPlayer)
		|| (GRetailSoundLog == 4 && !bIsPawn) ) )
		return;
	static const TCHAR* SlotNames[] = { TEXT("Slot_None"), TEXT("SLOT_Misc"), TEXT("SLOT_Pain"), TEXT("SLOT_Interact"), TEXT("SLOT_Ambient"), TEXT("SLOT_Talk"), TEXT("SLOT_Interface"), TEXT("SLOT_Dialog"), TEXT("SLOT_Weapon") };
	GLog->Logf( TEXT("%0.3f (%s) %s: %s  %s  Volume: %0.3f  Radius: %0.3f  Pitch: %0.3f  bNoOverride: %d"),
		Actor->GetLevel()->TimeSeconds, Actor->GetName(), What, SoundName, Slot < 9 ? SlotNames[Slot] : TEXT("NA"), Volume, Radius, Pitch, bNoOverride );	// (the double, as the stock code passes it; compared rev2)
}

// Stock 0x10421ff0: the sound goes to the players (all controllers that are players, or with bLocalOnly the
// viewports' controllers in this level).
void AActor::PlaySound( USound* Sound, ESoundSlot Slot, FLOAT Volume, UBOOL bNoOverride, FLOAT Radius, FLOAT Pitch, UBOOL bLocalOnly, UBOOL Attenuate )
{
	guard(AActor::PlaySound);
	if( !Sound )
		return;
	if( GRetailSoundLog )
		RetailLogSound( this, Sound->GetFullName(), Slot, Volume, Radius, Pitch, bNoOverride, TEXT("PlaySound") );
	if ( Instigator && ((Instigator == this) || (Instigator == Owner)) )
		Volume *= Instigator->SoundDampening;

	// Server-side demo needs a call to execDemoPlaySound for the DemoRecSpectator
	if(		GetLevel() && GetLevel()->DemoRecDriver
		&&	!GetLevel()->DemoRecDriver->ServerConnection
		&&	Level->NetMode != NM_Client )
		eventDemoPlaySound(Sound, Slot, Volume, bNoOverride, Radius, Pitch, Attenuate);

	INT Id = GetIndex()*16 + Slot*2 + bNoOverride;
	if( !bLocalOnly )
	{
		for( AController* Hearer=Level->ControllerList; Hearer; Hearer=Hearer->nextController )
			if( Hearer->bIsPlayer )
				Hearer->CheckHearSound( this, Id, Sound, FVector(Volume, Radius, Pitch), Radius ? Radius : GAudioDefaultRadius, Attenuate );
	}
	else
	{
		UClient* Client = GetLevel()->Engine->Client;
		if( Client )
			for( INT i=0; i<Client->Viewports.Num(); i++ )
			{
				AController* Hearer = Client->Viewports(i)->Actor;
				if( Hearer && Hearer->GetLevel()==GetLevel() )
					Hearer->CheckHearSound( this, Id, Sound, FVector(Volume, Radius, Pitch), Radius, Attenuate );
			}
	}
	unguard;
}

// Stock 0x10429600: one skin for all the static meshes attached to the Golem mesh (or, with none, their own).
void AActor::MeshSetStaticMeshAttachmentSkinsAll( UMaterial* Skin )
{
	guard(AActor::MeshSetStaticMeshAttachmentSkinsAll);
	if( !Mesh || !Mesh->IsA(ULegendMesh::StaticClass()) )
		return;
	ULegendMeshInstance* Instance = CastChecked<ULegendMeshInstance>( Mesh->MeshGetInstance(this) );
	if( !Instance->GetEntity(0) )
		return;
	TArray< TArray<UMaterial*> >& States = Instance->StaticMeshStates(0);
	for( INT i=0; i<States.Num(); i++ )
	{
		if( !Skin )
			States(i).Empty();
		else
		{
			if( States(i).Num() < 4 )
				States(i).Add( 4 - States(i).Num() );
			for( INT j=0; j<States(i).Num(); j++ )
				States(i)(j) = Skin;
		}
	}
	unguard;
}

// Stock 0x1042a1e0.
void AActor::execMeshSetStaticMeshAttachmentSkinsAll( FFrame& Stack, RESULT_DECL )
{
	guard(AActor::execMeshSetStaticMeshAttachmentSkinsAll);
	P_GET_OBJECT(UMaterial,Skin);
	P_FINISH;
	MeshSetStaticMeshAttachmentSkinsAll( Skin );
	unguardexec;
}

/*-----------------------------------------------------------------------------
	Retail natives of the actor (Legend's): render data, base, detail levels,
	the animations and nodes of the mesh. Written from the stock Engine.dll.
-----------------------------------------------------------------------------*/

// Stock 0x1041a890.
void AActor::execClearRenderData( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execClearRenderData);
	P_FINISH;
	ClearRenderData();
	unguardexecSlow;
}

// Stock 0x1041a630.
void AActor::execFindBase( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execFindBase);
	P_FINISH;
	FindBase();
	unguardexecSlow;
}

// Stock 0x10425c90.
void AActor::execGetMaxDetailLevel( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execGetMaxDetailLevel);
	P_FINISH;
	*(INT*)Result = XLevel->Engine->Client->MaxDetailLevel;
	unguardexecSlow;
}

// Stock 0x10425d00.
void AActor::execGetGoreDetailLevel( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execGetGoreDetailLevel);
	P_FINISH;
	*(INT*)Result = XLevel->Engine->Client->GoreDetailLevel;
	unguardexecSlow;
}

// Stock 0x1041b900.
void AActor::execGetAnimFrames( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execGetAnimFrames);
	P_GET_NAME(Sequence);
	P_FINISH;
	*(INT*)Result = 0;
	UMeshInstance* Instance;
	if( Mesh && (Instance = Mesh->MeshGetInstance(this)) != NULL )
	{
		HMeshAnim Anim = Instance->GetAnimNamed( Sequence );
		if( Anim )
			*(INT*)Result = (INT)Instance->AnimGetFrameCount( Anim );
		return;
	}
	Stack.Logf( TEXT("GetAnimFrames: No mesh") );
	unguardexecSlow;
}

// Stock 0x1041ba00.
void AActor::execGetAnimSlot( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execGetAnimSlot);
	P_GET_NAME(Sequence);
	P_FINISH;
	*(FName*)Result = NAME_None;
	UMeshInstance* Instance;
	if( Mesh && (Instance = Mesh->MeshGetInstance(this)) != NULL )
	{
		HMeshAnim Anim = Instance->GetAnimNamed( Sequence );
		if( Anim )
			*(FName*)Result = Instance->AnimGetSlotName( Anim );
		else
			Stack.Logf( TEXT("GetAnimSlot: Sequence '%s' not found in Mesh '%s'"), *Sequence, Mesh->GetName() );
		return;
	}
	Stack.Logf( TEXT("GetAnimSlot: No mesh") );
	unguardexecSlow;
}

// Stock 0x1041bb30.
void AActor::execGetAnimBaseName( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execGetAnimBaseName);
	P_GET_NAME(Sequence);
	P_FINISH;
	*(FName*)Result = NAME_None;
	UMeshInstance* Instance;
	if( Mesh && (Instance = Mesh->MeshGetInstance(this)) != NULL )
	{
		HMeshAnim Anim = Instance->GetAnimNamed( Sequence );
		if( Anim )
			*(FName*)Result = Instance->AnimGetBaseName( Anim );
		else
			Stack.Logf( TEXT("GetAnimBaseName: Sequence '%s' not found in Mesh '%s'"), *Sequence, Mesh->GetName() );
		return;
	}
	Stack.Logf( TEXT("GetAnimBaseName: No mesh") );
	unguardexecSlow;
}

// Stock 0x1041bc60: the version (the trailing number) as a string, "" for none.
void AActor::execGetAnimVersion( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execGetAnimVersion);
	P_GET_NAME(Sequence);
	P_FINISH;
	*(FString*)Result = TEXT("");
	UMeshInstance* Instance;
	if( !Mesh || (Instance = Mesh->MeshGetInstance(this)) == NULL )
	{
		Stack.Logf( TEXT("GetAnimVersion: No mesh") );
		return;
	}
	HMeshAnim Anim = Instance->GetAnimNamed( Sequence );
	if( !Anim )
	{
		Stack.Logf( TEXT("GetAnimVersion: Sequence '%s' not found in Mesh '%s'"), *Sequence, Mesh->GetName() );
		return;
	}
	FName Version = Instance->AnimGetVersionName( Anim );
	if( Version != NAME_None )
		*(FString*)Result = *Version;
	unguardexecSlow;
}

// Stock 0x1041bdc0.
void AActor::execGetAnimExtInfo1( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execGetAnimExtInfo1);
	P_GET_NAME(Sequence);
	P_FINISH;
	*(FName*)Result = NAME_None;
	UMeshInstance* Instance;
	if( Mesh && (Instance = Mesh->MeshGetInstance(this)) != NULL )
	{
		HMeshAnim Anim = Instance->GetAnimNamed( Sequence );
		if( Anim )
			*(FName*)Result = Instance->AnimGetExtInfoName( Anim, 0 );
		else
			Stack.Logf( TEXT("GetAnimExtInfo1: Sequence '%s' not found in Mesh '%s'"), *Sequence, Mesh->GetName() );
		return;
	}
	Stack.Logf( TEXT("GetAnimExtInfo1: No mesh") );
	unguardexecSlow;
}

// Stock 0x1041bf00.
void AActor::execGetAnimExtInfo2( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execGetAnimExtInfo2);
	P_GET_NAME(Sequence);
	P_FINISH;
	*(FName*)Result = NAME_None;
	UMeshInstance* Instance;
	if( Mesh && (Instance = Mesh->MeshGetInstance(this)) != NULL )
	{
		HMeshAnim Anim = Instance->GetAnimNamed( Sequence );
		if( Anim )
			*(FName*)Result = Instance->AnimGetExtInfoName( Anim, 1 );
		else
			Stack.Logf( TEXT("GetAnimExtInfo2: Sequence '%s' not found in Mesh '%s'"), *Sequence, Mesh->GetName() );
		return;
	}
	Stack.Logf( TEXT("GetAnimExtInfo2: No mesh") );
	unguardexecSlow;
}

// Stock 0x1041c040.
void AActor::execGetAnimCount( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execGetAnimCount);
	P_FINISH;
	*(INT*)Result = GetAnimCount();
	unguardexecSlow;
}

// Stock 0x1041c0b0.
void AActor::execGetAnim( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execGetAnim);
	P_GET_INT(Index);
	P_FINISH;
	*(FName*)Result = NAME_None;
	UMeshInstance* Instance;
	if( Mesh && (Instance = Mesh->MeshGetInstance(this)) != NULL && Index >= 0 && Index < Instance->GetAnimCount() )
	{
		HMeshAnim Anim = Instance->GetAnimIndexed( Index );
		if( Anim )
		{
			*(FName*)Result = Instance->AnimGetName( Anim );
			return;
		}
	}
	Stack.Logf( TEXT("execGetAnim: Invalid Index") );
	unguardexecSlow;
}

// Stock 0x1041c1d0: -1 when the mesh has no animation of the name.
void AActor::execGetAnimIndex( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execGetAnimIndex);
	P_GET_NAME(Sequence);
	P_FINISH;
	*(INT*)Result = -1;
	UMeshInstance* Instance;
	if( Mesh && (Instance = Mesh->MeshGetInstance(this)) != NULL )
	{
		for( INT i=0; i<Instance->GetAnimCount(); i++ )
		{
			HMeshAnim Anim = Instance->GetAnimIndexed( i );
			if( Anim && Instance->AnimGetName( Anim ) == Sequence )
			{
				*(INT*)Result = i;
				return;
			}
		}
	}
	unguardexecSlow;
}

// Stock 0x1041c2f0 (the mesh instance is not checked here).
void AActor::execGetAnimGroup( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execGetAnimGroup);
	P_GET_NAME(Sequence);
	P_FINISH;
	*(FName*)Result = NAME_None;
	if( Mesh )
	{
		UMeshInstance* Instance = Mesh->MeshGetInstance(this);
		HMeshAnim Anim = Instance->GetAnimNamed( Sequence );
		if( Anim )
			*(FName*)Result = Instance->AnimGetGroup( Anim );
		else
			Stack.Logf( TEXT("GetAnimGroup: Sequence '%s' not found in Mesh '%s'"), *Sequence, Mesh->GetName() );
		return;
	}
	Stack.Logf( TEXT("GetAnimGroup: No mesh for this actor.") );
	unguardexecSlow;
}

// Stock 0x1041c420.
void AActor::execMeshGetNodeCount( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshGetNodeCount);
	P_GET_UBOOL_OPTX(InDefault,0);
	P_FINISH;
	if( Mesh )
		*(INT*)Result = Mesh->MeshGetInstance(this)->GetNodeCount( InDefault );
	else
		*(INT*)Result = 0;
	unguardexecSlow;
}

// Stock 0x1041c4f0 (no result without a mesh).
void AActor::execMeshGetNodeIndexed( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshGetNodeIndexed);
	P_GET_INT(InIndex);
	P_GET_UBOOL_OPTX(InDefault,0);
	P_FINISH;
	if( Mesh )
		*(INT*)Result = ScriptIntFromPointer( Mesh->MeshGetInstance(this)->GetNodeIndexed( InIndex, InDefault ) );
	unguardexecSlow;
}

/*-----------------------------------------------------------------------------
	Game events (retail): names a level's scripts register with the game info.
-----------------------------------------------------------------------------*/

// Stock 0x1042a000.
void AGameInfo::execAddLocalGameEvent( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AGameInfo::execAddLocalGameEvent);
	P_GET_NAME(Event);
	P_FINISH;
	LocalGameEvents.AddUniqueItem( Event );
	unguardexecSlow;
}

// Stock 0x1042a0b0.
void AGameInfo::execAddTravelGameEvent( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AGameInfo::execAddTravelGameEvent);
	P_GET_NAME(Event);
	P_FINISH;
	TravelGameEvents.AddUniqueItem( Event );
	unguardexecSlow;
}

// Stock 0x104292b0.
void AGameInfo::execRemoveGameEvent( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AGameInfo::execRemoveGameEvent);
	P_GET_NAME(Event);
	P_FINISH;
	LocalGameEvents.RemoveItem( Event );
	TravelGameEvents.RemoveItem( Event );
	unguardexecSlow;
}

// Stock 0x10429370.
void AGameInfo::execGameEventRegistered( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AGameInfo::execGameEventRegistered);
	P_GET_NAME(Event);
	P_FINISH;
	INT Index;
	UBOOL bFound = LocalGameEvents.FindItem( Event, Index );
	if( !bFound )
		bFound = TravelGameEvents.FindItem( Event, Index );
	*(DWORD*)Result = bFound;
	unguardexecSlow;
}

/*-----------------------------------------------------------------------------
	The level's URL options (retail).
-----------------------------------------------------------------------------*/

// Stock 0x1041fb20.
void ALevelInfo::execHasURLOption( FFrame& Stack, RESULT_DECL )
{
	guard(ALevelInfo::execHasURLOption);
	P_GET_STR(Option);
	P_FINISH;
	*(DWORD*)Result = XLevel->URL.HasOption( *Option );
	unguardexec;
}

// Stock 0x1041fc20: Value is left alone when the URL has no such option.
void ALevelInfo::execGetURLOption( FFrame& Stack, RESULT_DECL )
{
	guard(ALevelInfo::execGetURLOption);
	P_GET_STR(Option);
	P_GET_STR_REF(Value);
	P_FINISH;
	const TCHAR* Found = XLevel->URL.GetOption( *Option, NULL );
	if( Found )
		*Value = Found;
	*(DWORD*)Result = (Found != NULL);
	unguardexec;
}

// Stock 0x1041fdb0.
void ALevelInfo::execAddURLOption( FFrame& Stack, RESULT_DECL )
{
	guard(ALevelInfo::execAddURLOption);
	P_GET_STR(Option);
	P_GET_STR(Value);
	P_FINISH;
	XLevel->URL.AddOption( *FString::Printf( TEXT("%s=%s"), *Option, *Value ) );
	unguardexec;
}

// Stock 0x1041ff40.
void ALevelInfo::execRemoveURLOption( FFrame& Stack, RESULT_DECL )
{
	guard(ALevelInfo::execRemoveURLOption);
	P_GET_STR(Option);
	P_FINISH;
	XLevel->URL.RemoveOption( *Option );
	unguardexec;
}

// Stock 0x10426460.
void ALevelInfo::execGetLevelDesc( FFrame& Stack, RESULT_DECL )
{
	guardSlow(ALevelInfo::execGetLevelDesc);
	P_FINISH;
	*(ULevelDesc**)Result = XLevel->GetLevelDesc();
	unguardexecSlow;
}

/*-----------------------------------------------------------------------------
	Actor lists (retail): the level info keeps lists of the level's actors of
	given classes (ActorLists), kept current as actors come and go.
-----------------------------------------------------------------------------*/

// Stock 0x1042a650 (not exported; a member of the actor in the stock): whether the actor is of one of the types.
static UBOOL ActorFitsIn( AActor* Actor, TArray<FActorType> Types )
{
	guard(ActorFitsIn);
	for( INT i=0; i<Types.Num(); i++ )
	{
		if( Types(i).bExcludeSubclasses )
		{
			if( Actor->GetClass() == Types(i).ClassType )
				return 1;
		}
		else if( Actor->IsA( Types(i).ClassType ) )
			return 1;
	}
	return 0;
	unguard;
}

// Stock 0x10425de0: -1 when there is no list of the name.
INT ALevelInfo::GetListNum( FName ListName )
{
	guard(ALevelInfo::GetListNum);
	for( INT i=0; i<ActorLists.Num(); i++ )
		if( ActorLists(i).ListName == ListName )
			return i;
	return -1;
	unguard;
}

// Stock 0x10425ea0.
TArray<AActor*>* ALevelInfo::GetList( FName ListName )
{
	guard(ALevelInfo::GetList);
	INT i = GetListNum( ListName );
	if( i == -1 )
		return NULL;
	return &ActorLists(i).List;
	unguard;
}

// Stock 0x1042a740.
void ALevelInfo::FilterActor( AActor* Actor, INT ListIndex )
{
	guard(ALevelInfo::FilterActor);
	if( ActorFitsIn( Actor, ActorLists(ListIndex).ActorTypes ) )
		ActorLists(ListIndex).List.AddItem( Actor );
	unguard;
}

// Stock 0x1042a800.
void ALevelInfo::UnFilterActor( AActor* Actor, INT ListIndex )
{
	guard(ALevelInfo::UnfilterActor);
	if( ActorFitsIn( Actor, ActorLists(ListIndex).ActorTypes ) )
		ActorLists(ListIndex).List.RemoveItem( Actor );
	unguard;
}

// Stock 0x1042ad70: a list of the name that exists already is kept as it is.
void ALevelInfo::AddList( FName ListName, TArray<FActorType> ActorTypes )
{
	guard(ALevelInfo::AddList);
	for( INT i=0; i<ActorLists.Num(); i++ )
		if( ActorLists(i).ListName == ListName )
			return;
	FActorList NewList;
	NewList.ListName = ListName;
	NewList.ActorTypes = ActorTypes;
	INT Index = ActorLists.AddZeroed();
	ActorLists(Index).ListName   = NewList.ListName;
	ActorLists(Index).ActorTypes = NewList.ActorTypes;
	ActorLists(Index).List       = NewList.List;
	for( INT i=0; i<XLevel->Actors.Num(); i++ )
		if( XLevel->Actors(i) )
			FilterActor( XLevel->Actors(i), Index );
	unguard;
}

// Stock 0x1042aee0.
void ALevelInfo::FilterActor( AActor* Actor )
{
	guard(ALevelInfo::FilterActor);
	for( INT i=0; i<ActorLists.Num(); i++ )
		FilterActor( Actor, i );
	unguard;
}

// Stock 0x1042af70.
void ALevelInfo::UnFilterActor( AActor* Actor )
{
	guard(ALevelInfo::UnFilterActor);
	for( INT i=0; i<ActorLists.Num(); i++ )
		UnFilterActor( Actor, i );
	unguard;
}

// Stock 0x1042b000 (the index is not checked: a list that is not there fails the array's check).
void ALevelInfo::RemoveList( FName ListName )
{
	guard(ALevelInfo::RemoveList);
	ActorLists.Remove( GetListNum( ListName ) );
	unguard;
}

// Stock 0x1042b090.
void ALevelInfo::execAddList( FFrame& Stack, RESULT_DECL )
{
	guard(ALevelInfo::execAddList);
	P_GET_NAME(ListName);
	TArray<FActorType> ActorTypes;
	Stack.Step( Stack.Object, &ActorTypes );
	P_FINISH;
	AddList( ListName, ActorTypes );
	unguardexec;
}

// Stock 0x1042b1f0.
void ALevelInfo::execRemoveList( FFrame& Stack, RESULT_DECL )
{
	guard(ALevelInfo::execRemoveList);
	P_GET_NAME(ListName);
	P_FINISH;
	RemoveList( ListName );
	unguardexec;
}

// Stock 0x10429770.
void ALevelInfo::execGetListNum( FFrame& Stack, RESULT_DECL )
{
	guard(ALevelInfo::execGetListNum);
	P_GET_NAME(ListName);
	P_FINISH;
	*(INT*)Result = GetListNum( ListName );
	unguardexec;
}

// Stock 0x1042a540: the result is left alone when there is no list of the name.
void ALevelInfo::execGetList( FFrame& Stack, RESULT_DECL )
{
	guard(ALevelInfo::execGetList);
	P_GET_NAME(ListName);
	P_FINISH;
	TArray<AActor*>* List = GetList( ListName );
	if( List )
		*(TArray<AActor*>*)Result = *List;
	unguardexec;
}

// Stock 0x1041e2a0 (a jump to the zone's).
void ALevelInfo::PostEditChange()
{
	AZoneInfo::PostEditChange();
}

// Stock 0x10359cb0.
INT ALevelInfo::AddPathNode( const FVector& Location, INT bUnknown )
{
	return 0;
}

/*-----------------------------------------------------------------------------
	Retail natives of the actor: voices, sounds, the audio's pause, traces.
-----------------------------------------------------------------------------*/


// Stock 0x10421c40: the voice's sound, NULL without an audio subsystem (and the result left alone with
// EnableSounds off). (The stock log line names it "execPlayVoicd".) Compared (rev2): no guard in the stock code.
void AActor::execPlayVoice( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execPlayVoice);
	P_GET_STR(Filename);
	P_GET_FLOAT_OPTX(Volume,TransientSoundVolume);
	P_GET_FLOAT_OPTX(Radius,TransientSoundRadius);
	P_GET_FLOAT_OPTX(Pitch,1.f);
	P_FINISH;
	if( EnableSounds )
	{
		if( GRetailSoundLog )
			RetailLogSound( this, *Filename, 255, Volume, Radius, Pitch, 0, TEXT("execPlayVoicd") );
		UAudioSubsystem* Audio = XLevel->Engine->Audio;
		if( Audio )
			*(USound**)Result = Audio->PlayVoice( Filename, this, Volume, Radius, Pitch );
		else
			*(USound**)Result = NULL;
	}
	unguardexecSlow;
}

// Stock 0x10421e70.
void AActor::execStopVoice( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execStopVoice);
	P_FINISH;
	UAudioSubsystem* Audio = XLevel->Engine->Audio;
	if( Audio )
		Audio->StopVoice( this );
	unguardexecSlow;
}

// Stock 0x10421ee0 (compared, rev2: no guard in the stock code).
void AActor::execStopVoiceFile( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execStopVoiceFile);
	P_GET_STR(Filename);
	P_FINISH;
	if( XLevel->Engine->Audio )
		XLevel->Engine->Audio->StopVoiceFile( Filename );
	unguardexecSlow;
}

// Stock 0x10422780.
void AActor::execPauseAudio( FFrame& Stack, RESULT_DECL )
{
	guard(AActor::execPauseAudio);
	P_GET_UBOOL_OPTX(bPauseMusic,1);
	P_FINISH;
	if( XLevel->Engine->Audio )
		XLevel->Engine->Audio->PauseAudio( bPauseMusic );
	unguardexec;
}

// Stock 0x104228c0.
void AActor::execUnPauseAudio( FFrame& Stack, RESULT_DECL )
{
	guard(AActor::execUnPauseAudio);
	P_FINISH;
	if( XLevel->Engine->Audio )
		XLevel->Engine->Audio->UnPauseAudio();
	unguardexec;
}

// Stock 0x104229c0.
void AActor::execStopSound( FFrame& Stack, RESULT_DECL )
{
	guard(AActor::execStopSound);
	P_GET_OBJECT(USound,Sound);
	P_GET_FLOAT_OPTX(FadeOutDuration,0.f);
	P_FINISH;
	if( GRetailSoundLog )
		RetailLogSound( this, Sound->GetFullName(), 255, FadeOutDuration, -1.f, -1.f, 0, TEXT("execStopSound") );
	if( XLevel->Engine->Audio )
		XLevel->Engine->Audio->StopSound( this, Sound, FadeOutDuration );
	unguardexec;
}

// Stock 0x10422b80.
void AActor::execStopSoundSlot( FFrame& Stack, RESULT_DECL )
{
	guard(AActor::execStopSoundSlot);
	P_GET_BYTE(Slot);
	P_GET_UBOOL_OPTX(bStopNoOverrideSounds,1);
	P_FINISH;
	if( GRetailSoundLog )
		RetailLogSound( this, TEXT("NA"), Slot, -1.f, -1.f, -1.f, bStopNoOverrideSounds, TEXT("execStopSoundSlot") );
	if( XLevel->Engine->Audio )
		XLevel->Engine->Audio->StopSoundSlot( this, Slot, bStopNoOverrideSounds );
	unguardexec;
}

// Stock 0x10422e80: 0 without an audio subsystem.
void AActor::execGetOggDuration( FFrame& Stack, RESULT_DECL )
{
	guard(AActor::execGetOggDuration);
	P_GET_STR(Filename);
	P_FINISH;
	UAudioSubsystem* Audio = XLevel->Engine->Audio;
	*(FLOAT*)Result = Audio ? Audio->GetOggDuration( Filename ) : 0.f;
	unguardexec;
}

// Stock 0x1041eb20: the surface normal for the script, turning as fast as it likes (DeltaSeconds 1).
void AActor::execGetAverageSurfaceNormal( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execGetAverageSurfaceNormal);
	P_GET_VECTOR(TraceVector);
	P_GET_VECTOR(TraceOffset1);
	P_GET_VECTOR(TraceOffset2);
	P_GET_VECTOR(TraceOffset3);
	P_GET_VECTOR_REF(Normal);
	P_FINISH;
	*(DWORD*)Result = GetAverageSurfaceNormal( 1.f, TraceVector, TraceOffset1, TraceOffset2, TraceOffset3, Normal );
	unguardexecSlow;
}

// Stock 0x10423fd0: whether the actor, with the given collision size, fits at TargetLocation: 0 no, 1 there,
// 2 nearby (TargetLocation is moved there). The actor stays where it was.
INT AActor::FitActorAt( FVector& TargetLocation, FLOAT TargetCollisionRadius, FLOAT TargetCollisionHeight )
{
	guard(AActor::FitActorAt);
	FVector OldLocation = Location;
	FLOAT OldRadius = CollisionRadius;
	FLOAT OldHeight = CollisionHeight;
	SetCollisionSize( TargetCollisionRadius, TargetCollisionHeight );
	INT Fit;
	if( !XLevel->FarMoveActor( this, TargetLocation, 1, 0, 0 ) )
		Fit = 0;
	else if( Location == TargetLocation )
		Fit = 1;
	else
	{
		TargetLocation = Location;
		Fit = 2;
	}
	SetCollisionSize( OldRadius, OldHeight );
	XLevel->FarMoveActor( this, OldLocation, 1, 1, 0 );
	return Fit;
	unguard;
}

// Stock 0x10424120: the collision size defaults to the actor's own.
void AActor::execFitActorAt( FFrame& Stack, RESULT_DECL )
{
	guard(AActor::execFitActorAt);
	P_GET_VECTOR_REF(TargetLocation);
	P_GET_FLOAT_OPTX(TargetCollisionRadius,CollisionRadius);
	P_GET_FLOAT_OPTX(TargetCollisionHeight,CollisionHeight);
	P_FINISH;
	*(INT*)Result = FitActorAt( *TargetLocation, TargetCollisionRadius, TargetCollisionHeight );
	unguardexec;
}

// Stock 0x10425f40 (native 1092): the level's line check for the script; true when nothing was hit.
void AActor::execSingleLineCheck( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execSingleLineCheck);
	P_GET_STRUCT_REF(FCheckResult,Hit);
	P_GET_OBJECT(AActor,Source);
	P_GET_VECTOR(End);
	P_GET_VECTOR(Start);
	P_GET_INT(TraceFlags);
	P_GET_VECTOR_OPTX(Extent,FVector(0,0,0));
	P_FINISH;
	*Hit = FCheckResult(1.f);
	*(DWORD*)Result = XLevel->SingleLineCheck( *Hit, Source, End, Start, TraceFlags, Extent );
	unguardexecSlow;
}
