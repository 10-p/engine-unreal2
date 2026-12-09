/*=============================================================================
	UnActor.cpp: AActor implementation
	Copyright 1997-2001 Epic Games, Inc. All Rights Reserved.

	Revision history:
		* Created by Tim Sweeney
=============================================================================*/ 

#include "EnginePrivate.h"
#include "UnNet.h"

/*-----------------------------------------------------------------------------
	AActor object implementations.
-----------------------------------------------------------------------------*/

IMPLEMENT_CLASS(AActor);
IMPLEMENT_CLASS(ALight);
IMPLEMENT_CLASS(AClipMarker);
IMPLEMENT_CLASS(APolyMarker);
IMPLEMENT_CLASS(AWeapon);
IMPLEMENT_CLASS(ANote);
IMPLEMENT_CLASS(ALevelInfo);
IMPLEMENT_CLASS(AGameInfo);
IMPLEMENT_CLASS(ACamera);
IMPLEMENT_CLASS(AZoneInfo);
IMPLEMENT_CLASS(ASkyZoneInfo);
IMPLEMENT_CLASS(UReachSpec);
IMPLEMENT_CLASS(APathNode);
IMPLEMENT_CLASS(ANavigationPoint);
IMPLEMENT_CLASS(AScout);
IMPLEMENT_CLASS(AInterpolationPoint);
IMPLEMENT_CLASS(ADecoration);
IMPLEMENT_CLASS(AProjectile);
IMPLEMENT_CLASS(AWarpZoneInfo);
IMPLEMENT_CLASS(ATeleporter);
IMPLEMENT_CLASS(APlayerStart);
IMPLEMENT_CLASS(AKeypoint);
IMPLEMENT_CLASS(AInventory);
IMPLEMENT_CLASS(AInventorySpot);
IMPLEMENT_CLASS(ATriggers);
IMPLEMENT_CLASS(ATrigger);
IMPLEMENT_CLASS(AWarpZoneMarker);
IMPLEMENT_CLASS(ASavedMove);
IMPLEMENT_CLASS(ALiftCenter);
IMPLEMENT_CLASS(ALiftExit);
IMPLEMENT_CLASS(AInfo);
IMPLEMENT_CLASS(AReplicationInfo);
IMPLEMENT_CLASS(APlayerReplicationInfo);
IMPLEMENT_CLASS(AInternetInfo);
IMPLEMENT_CLASS(AGameReplicationInfo);
IMPLEMENT_CLASS(ULevelSummary);
IMPLEMENT_CLASS(AAmmo);
IMPLEMENT_CLASS(APickup);
IMPLEMENT_CLASS(APowerups);
IMPLEMENT_CLASS(AAmmunition);
IMPLEMENT_CLASS(AController);
IMPLEMENT_CLASS(AAIController);
IMPLEMENT_CLASS(APlayerController);
IMPLEMENT_CLASS(AMutator);
IMPLEMENT_CLASS(AVehicle);
IMPLEMENT_CLASS(AVehiclePart);
IMPLEMENT_CLASS(ALadder);
IMPLEMENT_CLASS(ADoor);
IMPLEMENT_CLASS(ADamageType);
IMPLEMENT_CLASS(ABrush);
IMPLEMENT_CLASS(AAIScript);
IMPLEMENT_CLASS(ALineOfSightTrigger);
IMPLEMENT_CLASS(AVolume);
IMPLEMENT_CLASS(APhysicsVolume);
IMPLEMENT_CLASS(ADefaultPhysicsVolume);
IMPLEMENT_CLASS(ALadderVolume);
IMPLEMENT_CLASS(APotentialClimbWatcher);
IMPLEMENT_CLASS(AAutoLadder);
IMPLEMENT_CLASS(ATeamInfo);
IMPLEMENT_CLASS(AInventoryAttachment);
IMPLEMENT_CLASS(AWeaponAttachment);
IMPLEMENT_CLASS(AAntiPortalActor);

/*-----------------------------------------------------------------------------
	Replication.
-----------------------------------------------------------------------------*/

UBOOL NEQ(BYTE A,BYTE B,UPackageMap* Map,UActorChannel* Channel) {return A!=B;}
UBOOL NEQ(INT A,INT B,UPackageMap* Map,UActorChannel* Channel) {return A!=B;}
UBOOL NEQ(BITFIELD A,BITFIELD B,UPackageMap* Map,UActorChannel* Channel) {return A!=B;}
UBOOL NEQ(FLOAT& A,FLOAT& B,UPackageMap* Map,UActorChannel* Channel) {return *(INT*)&A!=*(INT*)&B;}
UBOOL NEQ(FVector& A,FVector& B,UPackageMap* Map,UActorChannel* Channel) {return ((INT*)&A)[0]!=((INT*)&B)[0] || ((INT*)&A)[1]!=((INT*)&B)[1] || ((INT*)&A)[2]!=((INT*)&B)[2];}
UBOOL NEQ(FRotator& A,FRotator& B,UPackageMap* Map,UActorChannel* Channel) {return A.Pitch!=B.Pitch || A.Yaw!=B.Yaw || A.Roll!=B.Roll;}
UBOOL NEQ(UObject* A,UObject* B,UPackageMap* Map,UActorChannel* Channel) {if( Map->CanSerializeObject(A) )return A!=B; Channel->bActorMustStayDirty = true; 
return (B!=NULL);}
UBOOL NEQ(FName& A,FName B,UPackageMap* Map,UActorChannel* Channel) {return *(INT*)&A!=*(INT*)&B;}
UBOOL NEQ(FColor& A,FColor& B,UPackageMap* Map,UActorChannel* Channel) {return *(INT*)&A!=*(INT*)&B;}
UBOOL NEQ(FPlane& A,FPlane& B,UPackageMap* Map,UActorChannel* Channel) {return
((INT*)&A)[0]!=((INT*)&B)[0] || ((INT*)&A)[1]!=((INT*)&B)[1] ||
((INT*)&A)[2]!=((INT*)&B)[2] || ((INT*)&A)[3]!=((INT*)&B)[3];}
UBOOL NEQ(FString A,FString B,UPackageMap* Map,UActorChannel* Channel) {return A!=B;}

// Stock 0x1035f930.
UBOOL NEQ(FAnimRep A, FAnimRep B,UPackageMap* Map,UActorChannel* Channel)
{
	if ( (A.AnimSequence != B.AnimSequence)
		|| (A.AnimRate != B.AnimRate)
		|| (A.bAnimLoop != B.bAnimLoop) )
	{
		return 1;
	}

	return 0;
}

// The retail replication index of a property is its entry in the class's NetPropertyMap (Legend's net code).
// (The stock macro looks up the name "v" for every property, TEXT(#v) gone wrong; replication never runs in the
// single player game. Here the property's own name is looked up.)
#define DOREP(c,v) \
	if( NEQ(v,((A##c*)Recent)->v,Map,Channel) ) \
	{ \
		static FRepRecord* sp##v = GetClass()->NetPropertyMap->Find(FName(TEXT(#v))); \
		*Ptr++ = sp##v->Index; \
	}

#define DOREPARRAY(c,v) \
	{static FRepRecord* sp##v = GetClass()->NetPropertyMap->Find(FName(TEXT(#v))); \
		for( INT i=0; i<ARRAY_COUNT(v); i++ ) \
			if( NEQ(v[i],((A##c*)Recent)->v[i],Map,Channel) ) \
				*Ptr++ = sp##v->Index+i;}

// Stock 0x10360d80: a change of a replicated property marks the actor dirty (and says so to GNull).
void AActor::NetDirty(UProperty* property) 
{ 
	if( property && GetClass()->NetPropertyMap && GetClass()->NetPropertyMap->Find(property->GetFName()) )
	{
		GNull->Logf( NAME_DevNet, TEXT("%s Net dirtied by property %s!"), GetName(), property->GetName() );
		bNetDirty = true;
	}
}

// The script replication (Legend): the actor's Replication event names the properties to send with DOREP and
// FORCEREP; these hold the parameters of the GetOptimizedRepList call meanwhile.
static UActorChannel*	GRepChannel;	// stock 0x10621858
static UPackageMap*		GRepMap;		// stock 0x1062185c
static INT*				GRepPtr;		// stock 0x10621860
static BYTE*			GRepRecent;		// stock 0x10621864

// Stock 0x10360e00.
INT* AActor::UCReplication( BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel )
{
	guard(AActor::UCReplication);
	GRepPtr = Ptr;
	GRepRecent = Recent;
	GRepMap = Map;
	GRepChannel = Channel;
	ProcessEvent( FindFunctionChecked(ENGINE_Replication), NULL );
	return GRepPtr;
	unguard;
}

// Stock 0x10360ec0: sends every element of the property.
void AActor::NativeFORCEREP( FName VarName )
{
	guard(AActor::NativeFORCEREP);
	check(GetClass()->NetPropertyMap);
	FRepRecord* Rep = GetClass()->NetPropertyMap->Find( VarName );
	UProperty* Prop = Rep->Property;
	UObjectProperty* ObjProp = Cast<UObjectProperty>(Prop);
	for( INT i=0; i<Prop->ArrayDim; i++ )
	{
		if( ObjProp && !GRepMap->CanSerializeObject( *(UObject**)((BYTE*)this + Prop->Offset + i*Prop->ElementSize) ) )
			GRepChannel->bActorMustStayDirty = true;
		*GRepPtr++ = Rep->Index + i;
	}
	unguard;
}

// Stock 0x10360f90: sends the elements of the property that changed.
void AActor::NativeDOREP( FName VarName )
{
	guard(AActor::NativeDOREP);
	check(GetClass()->NetPropertyMap);
	FRepRecord* Rep = GetClass()->NetPropertyMap->Find( VarName );
	UProperty* Prop = Rep->Property;
	UObjectProperty* ObjProp = Cast<UObjectProperty>(Prop);
	for( INT i=0; i<Prop->ArrayDim; i++ )
	{
		INT Offset = Prop->Offset + i*Prop->ElementSize;
		BYTE* Data = (BYTE*)this + Offset;
		if( ObjProp && !GRepMap->CanSerializeObject( *(UObject**)Data ) )
		{
			GRepChannel->bActorMustStayDirty = true;
			Data = NULL;
		}
		if( !Prop->Identical( GRepRecent + Offset, Data ) )
			*GRepPtr++ = Rep->Index + i;
	}
	unguard;
}

// Stock 0x10361090.
void AActor::execFORCEREP( FFrame& Stack, RESULT_DECL )
{
	guard(AActor::execFORCEREP);
	P_GET_NAME(VarName);
	P_FINISH;
	NativeFORCEREP( VarName );
	unguardexec;
}

// Stock 0x103611c0.
void AActor::execDOREP( FFrame& Stack, RESULT_DECL )
{
	guard(AActor::execDOREP);
	P_GET_NAME(VarName);
	P_FINISH;
	NativeDOREP( VarName );
	unguardexec;
}

// Stock 0x103612f0.
INT* AActor::GetOptimizedRepList( BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel )
{
	guard(AActor::GetOptimizedRepList);
	if( !(StaticClass()->ClassFlags & CLASS_NativeReplication) )
		return Ptr;
	if ( bSkipActorPropertyReplication && !bNetInitial )
		return Ptr;
	if( Role!=ROLE_Authority )
		return Ptr;
	if ( bReplicateMovement )
	{
		if ( RemoteRole == ROLE_AutonomousProxy )
		{
			if ( bNetInitial )
			{
				DOREP(Actor,Location);
				if( DrawType==DT_Mesh || DrawType==DT_StaticMesh )
					DOREP(Actor,Rotation);
			}
		}
		else if ( RemoteRole == ROLE_SimulatedProxy )
		{
			DOREP(Actor,Base);
			if ( bNetInitial || bUpdateSimulatedPosition )
				DOREP(Actor,Velocity);
			if( !Base || Base->bWorldGeometry )
			{
				if ( bNetInitial || bUpdateSimulatedPosition )
				{
					DOREP(Actor,Location);
					if( DrawType==DT_Mesh || DrawType==DT_StaticMesh )
						DOREP(Actor,Rotation);
				}
			}
			else
			{
				DOREP(Actor,RelativeLocation);
				DOREP(Actor,RelativeRotation);
				DOREP(Actor,AttachmentBone);
			}
			if( bNetInitial )
				DOREP(Actor,Physics);
			if( Physics==PHYS_Rotating )
			{
				DOREP(Actor,bFixedRotationDir);
				DOREP(Actor,bRotateToDesired);
				DOREP(Actor,RotationRate);
				DOREP(Actor,DesiredRotation);
			}
		}
		else // dumb proxy
		{
			if( !Base || Base->bWorldGeometry )
			{
				DOREP(Actor,Location);
				if( DrawType==DT_Mesh || DrawType==DT_StaticMesh )
					DOREP(Actor,Rotation);
			}
			else
			{
				DOREP(Actor,RelativeLocation);
				DOREP(Actor,RelativeRotation);
				DOREP(Actor,AttachmentBone);
			}
			DOREP(Actor,Base);
			DOREP(Actor,Physics);
			if ( Physics == PHYS_Falling )
			{
				DOREP(Actor,Velocity);
			}
			else if( Physics==PHYS_Rotating )
			{
				DOREP(Actor,bFixedRotationDir);
				DOREP(Actor,bRotateToDesired);
				DOREP(Actor,RotationRate);
				DOREP(Actor,DesiredRotation);
			}
		}
	}
	if  ( !bNetOwner || !bClientAnim )
	{
		DOREP(Actor,AmbientSound);
		if( AmbientSound )
		{
			DOREP(Actor,SoundRadius);
			DOREP(Actor,SoundVolume);
			DOREP(Actor,SoundPitch);
			DOREP(Actor,SoundOcclusion);
		}
	}
	if ( bNetDirty ) 
	{
		DOREP(Actor,Owner);
		DOREP(Actor,DrawScale);
		DOREP(Actor,DrawScale3D);
		DOREP(Actor,DrawType);
		DOREP(Actor,bCollideActors);
		DOREP(Actor,bCollideWorld);
		DOREP(Actor,bOnlyOwnerSee);
		DOREP(Actor,Texture);
		DOREP(Actor,Style);
		if ( (DrawType == DT_Mesh) || (DrawType == DT_StaticMesh) )
			DOREP(Actor,PrePivot);
		if( bCollideActors || bCollideWorld )
		{
			DOREP(Actor,bProjTarget);
			DOREP(Actor,bBlockActors);
			DOREP(Actor,bBlockPlayers);
			DOREP(Actor,CollisionRadius);
			DOREP(Actor,CollisionHeight);
		}
		if( bNetOwner )
			DOREP(Actor,Inventory);
		if( bReplicateInstigator )
			DOREP(Actor,Instigator);
		if( DrawType==DT_Mesh )
		{
			DOREP(Actor,AmbientGlow);
			DOREP(Actor,ScaleGlow);
			DOREP(Actor,bUnlit);
			DOREP(Actor,Mesh);
		}
		else if( DrawType==DT_StaticMesh )
			DOREP(Actor,StaticMesh);
		DOREP(Actor,LightType);
		if( LightType!=LT_None )
		{
			DOREP(Actor,LightEffect);
			DOREP(Actor,LightBrightness);
			DOREP(Actor,LightHue);
			DOREP(Actor,LightSaturation);
			DOREP(Actor,LightRadius);
			DOREP(Actor,LightPeriod);
			DOREP(Actor,LightPhase);
			DOREP(Actor,VolumeBrightness);
			DOREP(Actor,VolumeRadius);
			DOREP(Actor,bSpecialLit);
		}
	}
	if( bReplicateAnimations && DrawType==DT_Mesh )
		DOREP(Actor,SimAnim);
	DOREP(Actor,bHidden);
	DOREP(Actor,Role);
	DOREP(Actor,RemoteRole);
	DOREP(Actor,bNetOwner);
	DOREP(Actor,bTearOff);
	return Ptr;
	unguard;
}

// Stock 0x10363410.
INT* APawn::GetOptimizedRepList( BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel )
{
	guard(APawn::GetOptimizedRepList);
	Ptr = AActor::GetOptimizedRepList(Recent,Retire,Ptr,Map,Channel);
	if( !(StaticClass()->ClassFlags & CLASS_NativeReplication) || Role!=ROLE_Authority || !bNetDirty )
		return Ptr;
	DOREP(Pawn,PlayerReplicationInfo);
	DOREP(Pawn,Controller);
	if( !bNetOwner )
	{
		DOREP(Pawn,bSteadyFiring);
	}
	else
	{
		DOREP(Pawn,Health);
		DOREP(Pawn,SelectedItem);
		DOREP(Pawn,GroundSpeed);
		DOREP(Pawn,WaterSpeed);
		DOREP(Pawn,AirSpeed);
		DOREP(Pawn,AccelRate);
		DOREP(Pawn,JumpZ);
		DOREP(Pawn,AirControl);
	}
	DOREP(Pawn,HitDamageType);
	DOREP(Pawn,TakeHitLocation);
	DOREP(Pawn,AnimStatus);
	DOREP(Pawn,AnimAction);
	DOREP(Pawn,bSimulateGravity);
	DOREP(Pawn,Stance);
	DOREP(Pawn,DesiredStance);
	DOREP(Pawn,bIsWalking);
	if( bTearOff )
		DOREP(Pawn,TearOffMomentum);
	return Ptr;
	unguard;
}

// Stock 0x10363db0.
INT* AController::GetOptimizedRepList( BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel )
{
	guard(AController::GetOptimizedRepList);
	Ptr = AActor::GetOptimizedRepList(Recent,Retire,Ptr,Map,Channel);
	if( (StaticClass()->ClassFlags & CLASS_NativeReplication) && bNetDirty && Role==ROLE_Authority )
	{
		DOREP(Controller,PlayerReplicationInfo);
		DOREP(Controller,Pawn);
		if( bNetOwner )
			DOREP(Controller,PawnClass);
	}
	return Ptr;
	unguard;
}

// Stock 0x10363fe0.
INT* APlayerController::GetOptimizedRepList( BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel )
{
	guard(APlayerController::GetOptimizedRepList);
	Ptr = AController::GetOptimizedRepList(Recent,Retire,Ptr,Map,Channel);
	if( (StaticClass()->ClassFlags & CLASS_NativeReplication) && bNetOwner && Role==ROLE_Authority )
	{
		if( bNetDirty )
		{
			DOREP(PlayerController,ViewTarget);
			DOREP(PlayerController,GameReplicationInfo);
		}
		if( (ViewTarget != Pawn) && ViewTarget->IsA(APawn::StaticClass()) )
		{
			DOREP(PlayerController,TargetViewRotation);
			DOREP(PlayerController,TargetEyeHeight);
			DOREP(PlayerController,TargetWeaponViewOffset);
		}
	}
	return Ptr;
	unguard;
}

// Stock 0x10364330.
INT* AMover::GetOptimizedRepList( BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel )
{
	guard(AMover::GetOptimizedRepList);
	Ptr = AActor::GetOptimizedRepList(Recent,Retire,Ptr,Map,Channel);
	if( StaticClass()->ClassFlags & CLASS_NativeReplication )
	{
		if( Role==ROLE_Authority )
		{
			DOREP(Mover,SimOldPos);
			DOREP(Mover,SimOldRotPitch);
			DOREP(Mover,SimOldRotYaw);
			DOREP(Mover,SimOldRotRoll);
			DOREP(Mover,SimInterpolate);
			DOREP(Mover,RealPosition);
			DOREP(Mover,RealRotation);
		}
		DOREP(Actor,Velocity);
	}
	return Ptr;
	unguard;
}

// Stock 0x103647b0.
INT* APhysicsVolume::GetOptimizedRepList( BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel )
{
	guard(APhysicsVolume::GetOptimizedRepList);
	Ptr = AActor::GetOptimizedRepList(Recent,Retire,Ptr,Map,Channel);
	if( (StaticClass()->ClassFlags & CLASS_NativeReplication) && Role==ROLE_Authority && bSkipActorPropertyReplication && !bNetInitial )
	{
		DOREP(Actor,Location);
		DOREP(Actor,Rotation);
		DOREP(Actor,Base);
		if( Base && !Base->bWorldGeometry )
		{
			DOREP(Actor,RelativeLocation);
			DOREP(Actor,RelativeRotation);
			DOREP(Actor,AttachmentBone);
		}
	}
	return Ptr;
	unguard;
}

// Stock 0x10364b60.
INT* ALevelInfo::GetOptimizedRepList( BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel )
{
	guard(ALevelInfo::GetOptimizedRepList);
	Ptr = AActor::GetOptimizedRepList(Recent,Retire,Ptr,Map,Channel);
	if( (StaticClass()->ClassFlags & CLASS_NativeReplication) && Role==ROLE_Authority && bNetDirty )
	{
		DOREP(LevelInfo,Pauser);
		DOREP(LevelInfo,TimeDilation);
	}
	return Ptr;
	unguard;
}

// Stock 0x10364cf0.
INT* APlayerReplicationInfo::GetOptimizedRepList( BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel )
{
	guard(APlayerReplicationInfo::GetOptimizedRepList);
	Ptr = AActor::GetOptimizedRepList(Recent,Retire,Ptr,Map,Channel);
	if( (StaticClass()->ClassFlags & CLASS_NativeReplication) && Role==ROLE_Authority && bNetDirty )
	{
		DOREP(PlayerReplicationInfo,Score);
		DOREP(PlayerReplicationInfo,Deaths);
		DOREP(PlayerReplicationInfo,HasFlag);
		DOREP(PlayerReplicationInfo,Ping);
		DOREP(PlayerReplicationInfo,PlayerLocation);
		DOREP(PlayerReplicationInfo,PlayerName);
		DOREP(PlayerReplicationInfo,Team);
		DOREP(PlayerReplicationInfo,TeamID);
		DOREP(PlayerReplicationInfo,VoiceType);
		DOREP(PlayerReplicationInfo,bIsFemale);
		DOREP(PlayerReplicationInfo,bFeigningDeath);
		DOREP(PlayerReplicationInfo,bIsSpectator);
		DOREP(PlayerReplicationInfo,bWaitingPlayer);
		DOREP(PlayerReplicationInfo,bReadyToPlay);
		DOREP(PlayerReplicationInfo,TalkTexture);
		DOREP(PlayerReplicationInfo,bOutOfLives);
		if ( bNetInitial )
		{
			DOREP(PlayerReplicationInfo,bBot);
			DOREP(PlayerReplicationInfo,StartTime);
		}
	}
	return Ptr;
	unguard;
}

// Stock 0x103655d0.
INT* AGameReplicationInfo::GetOptimizedRepList( BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel )
{
	guard(AGameReplicationInfo::GetOptimizedRepList);
	Ptr = AActor::GetOptimizedRepList(Recent,Retire,Ptr,Map,Channel);
	if( (StaticClass()->ClassFlags & CLASS_NativeReplication) && Role==ROLE_Authority && bNetDirty )
	{
		DOREP(GameReplicationInfo,RemainingMinute);
		DOREP(GameReplicationInfo,bStopCountDown);
		DOREP(GameReplicationInfo,Winner);
		DOREPARRAY(GameReplicationInfo,Teams);
		if ( bNetInitial )
		{
			DOREP(GameReplicationInfo,GameName);
			DOREP(GameReplicationInfo,GameClass);
			DOREP(GameReplicationInfo,bTeamGame);
			DOREP(GameReplicationInfo,RemainingTime);
			DOREP(GameReplicationInfo,ElapsedTime);
			DOREP(GameReplicationInfo,ServerName);
			DOREP(GameReplicationInfo,ShortName);
			DOREP(GameReplicationInfo,AdminName);
			DOREP(GameReplicationInfo,AdminEmail);
			DOREP(GameReplicationInfo,Region);
			DOREP(GameReplicationInfo,MOTDLine1);
			DOREP(GameReplicationInfo,MOTDLine2);
			DOREP(GameReplicationInfo,MOTDLine3);
			DOREP(GameReplicationInfo,MOTDLine4);
			DOREP(GameReplicationInfo,GoalScore);
			DOREP(GameReplicationInfo,TimeLimit);
		}
	}
	return Ptr;
	unguard;
}

// Stock 0x103661d0.
INT* ATeamInfo::GetOptimizedRepList( BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel )
{
	guard(ATeamInfo::GetOptimizedRepList);
	Ptr = AActor::GetOptimizedRepList(Recent,Retire,Ptr,Map,Channel);
	if( (StaticClass()->ClassFlags & CLASS_NativeReplication) && Role==ROLE_Authority )
	{
		if ( bNetDirty )
		{
			DOREP(TeamInfo,Score);
			DOREP(TeamInfo,Flag);
		}
		if ( bNetInitial )
		{
			DOREP(TeamInfo,TeamName);
			DOREP(TeamInfo,TeamIndex);
			DOREP(TeamInfo,TeamColor);
			DOREP(TeamInfo,AltTeamColor);
			DOREP(TeamInfo,TeamIcon);
		}
	}
	return Ptr;
	unguard;
}

// Stock 0x103665e0.
INT* APickup::GetOptimizedRepList( BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel )
{
	guard(APickup::GetOptimizedRepList);
	if( StaticClass()->ClassFlags & CLASS_NativeReplication )
	{
		if ( !bOnlyReplicateHidden )
			return AActor::GetOptimizedRepList(Recent,Retire,Ptr,Map,Channel);
		DOREP(Actor,bHidden)
	}
	return Ptr;
	unguard;
}

// Stock 0x10366710.
INT* AInventory::GetOptimizedRepList( BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel )
{
	guard(AInventory::GetOptimizedRepList);
	Ptr = AActor::GetOptimizedRepList(Recent,Retire,Ptr,Map,Channel);
	if( (StaticClass()->ClassFlags & CLASS_NativeReplication) && bNetOwner && Role==ROLE_Authority && bNetDirty )
	{
		DOREP(Inventory,ThirdPersonActor);
		DOREP(Inventory,StatusIcon);
		DOREP(Inventory,Charge);
	}
	return Ptr;
	unguard;
}

// Stock 0x10366930.
INT* AWeapon::GetOptimizedRepList( BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel )
{
	guard(AWeapon::GetOptimizedRepList);
	Ptr = AInventory::GetOptimizedRepList(Recent,Retire,Ptr,Map,Channel);
	if( (StaticClass()->ClassFlags & CLASS_NativeReplication) && bNetOwner && Role==ROLE_Authority && bNetDirty )
	{
		DOREP(Weapon,AmmoType);
		DOREP(Weapon,Affector);
		DOREP(Weapon,ReloadCount);
	}
	return Ptr;
	unguard;
}

// Stock 0x10366b50.
INT* AWeaponAttachment::GetOptimizedRepList( BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel )
{
	guard(AWeaponAttachment::GetOptimizedRepList);
	Ptr = AActor::GetOptimizedRepList(Recent,Retire,Ptr,Map,Channel);
	if( (StaticClass()->ClassFlags & CLASS_NativeReplication) && !bNetOwner && Role==ROLE_Authority && bNetDirty )
	{
		DOREP(WeaponAttachment,FlashCount);
		DOREP(WeaponAttachment,FiringMode);
	}
	return Ptr;
	unguard;
}

// Stock 0x10366ce0.
INT* AAmmunition::GetOptimizedRepList( BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel )
{
	guard(AAmmunition::GetOptimizedRepList);
	Ptr = AInventory::GetOptimizedRepList(Recent,Retire,Ptr,Map,Channel);
	if( (StaticClass()->ClassFlags & CLASS_NativeReplication) && bNetOwner && Role==ROLE_Authority && bNetDirty )
		DOREP(Ammunition,AmmoAmount);
	return Ptr;
	unguard;
}

// Stock 0x10366df0.
INT* APowerups::GetOptimizedRepList( BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel )
{
	guard(APowerups::GetOptimizedRepList);
	Ptr = AInventory::GetOptimizedRepList(Recent,Retire,Ptr,Map,Channel);
	if( (StaticClass()->ClassFlags & CLASS_NativeReplication) && bNetOwner && Role==ROLE_Authority && bNetDirty )
	{
		DOREP(Powerups,bActivatable);
		DOREP(Powerups,bActive);
	}
	return Ptr;
	unguard;
}

void AActor::ReplicateAnim(INT channel, FName SequenceName, FLOAT Rate, FLOAT Frame, FLOAT TweenR, FLOAT Last, UBOOL bLoop)
{
	guard(AActor::ReplicateAnim);

	// only replicate animations on channel 0 
	if ( !bReplicateAnimations || (channel != 0) )
		return;

	FLOAT NewRate = (Last == 0.f) ? 124.f : 31 * (4.f + Clamp(Rate,-4.f,4.f));

	if ( (SimAnim.AnimSequence != SequenceName)
		|| (SimAnim.AnimRate != NewRate)
		|| (SimAnim.bAnimLoop != bLoop) )
		bNetDirty = true;

	SimAnim.AnimSequence = SequenceName;
	SimAnim.bAnimLoop = bLoop;
	SimAnim.AnimRate = NewRate;
	SimAnim.AnimFrame = 127 * (1.f + Clamp(Frame,-1.f,1.f));
	SimAnim.TweenRate = 4 * Clamp(TweenR,0.f,63.f);
	unguard;
}

/* PlayReplicatedAnim()
Play the animation represented by the current value of SimAnim
*/
void AActor::PlayReplicatedAnim()
{
	guard(AActor::PlayReplicatedAnim);

	Mesh->MeshGetInstance(this);
	MeshInstance->PlayAnim(	0,
							SimAnim.AnimSequence,
							(FLOAT(SimAnim.AnimRate) - 124.f)/31.f,
							4.f/SimAnim.TweenRate,
							SimAnim.bAnimLoop);
	MeshInstance->SetAnimFrame( 0, (FLOAT(SimAnim.AnimFrame) - 127.f)/127.f );
	unguard;
}

UBOOL AActor::IsAnimating(int Channel) const
{
	if( DrawType == DT_Mesh && Mesh )
	{
		// (Stock 0x1035fa80: the instance MeshGetInstance returns, which for an inventory item drawn with its third
		// person mesh is AInventory::ThirdPersonMeshInstance, not MeshInstance.)
		return Mesh->MeshGetInstance(this)->IsAnimating( Channel );
	}
	return false;
}

void AActor::UpdateAnimation(FLOAT DeltaSeconds)
{
	guardSlow(AActor::UpdateAnimation);

	if( Mesh && DrawType==DT_Mesh )	
		Mesh->MeshGetInstance(this)->UpdateAnimation(DeltaSeconds);

	unguardSlow;
}

void AActor::NotifyAnimEnd( int Channel )
{
	eventAnimEnd(Channel);
}

/*-----------------------------------------------------------------------------
	AActor networking implementation.
-----------------------------------------------------------------------------*/

//
// Static variables for networking (Legend: kept per received variable, PreVarReceive / PostVarReceive).
//
static FVector   SavedLocation;				// stock 0x10638210
static FVector   SavedRelativeLocation;		// stock 0x1063821c
static FRotator  SavedRotation;				// stock 0x10638228
static FRotator  SavedRelativeRotation;		// stock 0x10638234
static AActor*   SavedBase;					// stock 0x10621854
static DWORD     SavedCollision;			// stock 0x10621850
static FLOAT	 SavedRadius;				// stock 0x1062184c
static FLOAT     SavedHeight;				// stock 0x10621848
static FAnimRep  SavedSimAnim;				// stock 0x10638240
static FVector	 SavedSimInterpolate;		// stock 0x1063824c
static FLOAT	 SavedDrawScale;			// stock 0x10621844
static FVector	 SavedDrawScale3D;			// stock 0x10638258
static BYTE		 SavedDrawType;				// stock 0x10621840

//
// Skins.
//
// Stock 0x10367170.
UMaterial* AActor::GetSkin( INT Index )
{
	if( Index < Skins.Num() )
		return Skins(Index);
	return NULL;
}

#if U2_RETAIL
// Stock 0x10302930 (inline in the stock headers): the material a line check that hit the actor hit - its first
// skin, else its texture.
UMaterial* AActor::GetHitTexture( const FCheckResult& Hit )
{
	for( INT i=0; i<Skins.Num(); i++ )
		if( Skins(i) )
			return Skins(i);
	return Texture;
}

// Stock 0x10301e80 (inline in the stock headers).
FPlane AActor::Light( FSceneNode* SceneNode, FTransSample& Sample, DWORD Flags )
{
	return FPlane(0,0,0,0);
}

// Stock 0x103602d0: a world trace straight down from TestLocation; whether it hit world geometry.
UBOOL AActor::GetHitBelowLocation( ULevel* InLevel, FCheckResult& Hit, const FVector& TestLocation, FLOAT TraceDist )
{
	InLevel->SingleLineCheck( Hit, NULL, TestLocation + FVector(0.f,0.f,-1.f) * TraceDist, TestLocation, TRACE_World, FVector(0.f,0.f,0.f) );
	if( !Hit.Actor )
		return 0;
	return Hit.Actor->bWorldGeometry;
}

// Stock 0x10367540: how far a floor of the slope hit rises within the actor's collision radius; -1 (and the
// details logged) for a floor steeper than 85 degrees. (The third parameter is not used.)
FLOAT AActor::GetFloatHeightAtCenter( const AActor* Actor, const FCheckResult& Hit, INT bUnused )
{
	FLOAT CosTheta = Hit.Normal | FVector(0.f,0.f,1.f);
	FLOAT Theta = appAcos( CosTheta );
	FLOAT TanTheta = appTan( Theta );
	if( Abs(Theta) > 1.4835298f )
	{
		GLog->Logf( NAME_Log, TEXT("WARNING: GetFloatHeightAtCenter -- floor is too steep below %s (%f)!"), Actor->GetName(), Theta * 180.f * 0.3183098861837907 );
		GLog->Logf( NAME_Log, TEXT("         costheta: %f  theta: %f  tantheta: %f  Offset: %f"), CosTheta, Theta, TanTheta, -1.0 );
		GLog->Logf( NAME_Log, TEXT("         Location:   %f,%f,%f"), Actor->Location.X, Actor->Location.Y, Actor->Location.Z );
		GLog->Logf( NAME_Log, TEXT("         Hit.Location:  %f,%f,%f"), Hit.Location.X, Hit.Location.Y, Hit.Location.Z );
		GLog->Logf( NAME_Log, TEXT("         Hit.Normal:    %f,%f,%f"), Hit.Normal.X, Hit.Normal.Y, Hit.Normal.Z );
		GLog->Logf( NAME_Log, TEXT("         Hit.Primitive: %s"), Hit.Primitive->GetName() );
		GLog->Logf( NAME_Log, TEXT("         Hit.Actor: %s"), Hit.Actor->GetName() );
		return -1.f;
	}
	return Abs(TanTheta) * Actor->CollisionRadius;
}

// Stock 0x10367740: the height of the actor's location over the world geometry below it (at most MaxDist down,
// 65535 for none), less the floor's rise at the centre with bAtCenter; -10000000 when there is none.
FLOAT AActor::GetHeightAboveFloor( ULevel* InLevel, INT bAtCenter, FLOAT MaxDist, INT bUnused )
{
	guard(AActor::GetHeightAboveFloor);
	if( MaxDist <= 0.f )
		MaxDist = 65535.f;
	FCheckResult Hit(1.f);
	if( !GetHitBelowLocation( InLevel, Hit, Location, MaxDist ) )
		GLog->Logf( NAME_Log, TEXT("WARNING: GetHeightAboveFloor -- failed to hit anything < %0.3f units below %s!"), MaxDist, GetName() );
	else
	{
		if( Hit.Normal.Z < 0.f )
		{
			GLog->Logf( NAME_Log, TEXT("WARNING: GetHeightAboveFloor -- hit normal is facing down below %s!"), GetName() );
			GLog->Logf( NAME_Log, TEXT("  HitNormal: %f,%f,%f  HitLocation: %f,%f,%f"), Hit.Normal.X, Hit.Normal.Y, Hit.Normal.Z, Hit.Location.X, Hit.Location.Y, Hit.Location.Z );
		}
		if( !bAtCenter )
			return (Location - Hit.Location).Size();
		FLOAT Offset = GetFloatHeightAtCenter( this, Hit, bUnused );
		if( Offset >= 0.f )
			return (Location - Hit.Location).Size() - Offset;
	}
	return -10000000.f;
	unguard;
}

// Stock 0x10367990: moves the actor straight up or down to Height over the floor (a static actor too); logs a
// height or an X/Y it did not end up at. Whether it moved.
UBOOL AActor::PlaceAboveFloor( ULevel* InLevel, FLOAT Height, INT bAtCenter, FLOAT MaxDist )
{
	guard(AActor::PlaceAboveFloor);
	UBOOL bMoved = 0;
	if( MaxDist <= 0.f )
		MaxDist = 65535.f;
	FLOAT OldHeight = GetHeightAboveFloor( InLevel, bAtCenter, MaxDist, 0 );
	if( OldHeight != -10000000.f && (bAtCenter || OldHeight != Height) )
	{
		UBOOL bWasStatic = bStatic;
		FLOAT OldX = Location.X;
		FLOAT OldY = Location.Y;
		bStatic = 0;
		FCheckResult Hit(1.f);
		if( !InLevel->MoveActor( this, FVector(0.f,0.f,Height - OldHeight), Rotation, Hit, 1, 1, 0, 0 ) )
			GLog->Logf( NAME_Log, TEXT("WARNING: PlaceAboveFloor -- failed to set location for %s"), GetName() );
		else
			bMoved = 1;
		bStatic = bWasStatic;
		FLOAT NewHeight = GetHeightAboveFloor( InLevel, bAtCenter, MaxDist, 1 );
		if( Abs(NewHeight - Height) > 0.002f )
			GLog->Logf( NAME_Log, TEXT("WARNING: PlaceAboveFloor -- %s ended up %0.3f units above floor instead of %0.3f!"), GetName(), NewHeight, Height );
		if( Location.X != OldX || Location.Y != OldY )
			GLog->Logf( NAME_Log, TEXT("WARNING: PlaceAboveFloor -- %s X/Y position changed: %0.3f,%0.3f --> %0.3f,%0.3f"), GetName(), OldX, OldY, Location.X, Location.Y );
	}
	return bMoved;
	unguard;
}

// Stock 0x10306df0 (inline in the stock headers).
FLOAT AActor::WorldVolumetricRadius() const
{
	return 25.f * ((INT)VolumeRadius + 1);
}

// Stock 0x10309d20 (inline in the stock headers): a weapon's projectors follow its owner.
AActor* AWeapon::GetProjectorBase()
{
	return Owner;
}

// Stock 0x103b2de0.
INT AWeapon::PlayerControlled()
{
	return Owner ? Owner->PlayerControlled() : 0;
}
#endif

//
// Net priority.
//
// Stock 0x103671a0.
FLOAT AActor::GetNetPriority( AActor* Sent, FLOAT Time, FLOAT Lag )
{
	if ( bAlwaysRelevant )
		return NetPriority * Time * ::Min(NetUpdateFrequency * 0.1f, 1.f);
	else
		return NetPriority * Time;
}

//
// The variables whose arrival PreVarReceive / PostVarReceive handle.
//
// Stock 0x1035fbc0.
bool AActor::GoodFName( FName Name )
{
	static FName NAME_RepLocation(TEXT("Location"), FNAME_Add);
	static FName NAME_RepRotation(TEXT("Rotation"), FNAME_Add);
	static FName NAME_RepRelativeLocation(TEXT("RelativeLocation"), FNAME_Add);
	static FName NAME_RepRelativeRotation(TEXT("RelativeRotation"), FNAME_Add);
	static FName NAME_RepBase(TEXT("Base"), FNAME_Add);
	static FName NAME_RepSimAnim(TEXT("SimAnim"), FNAME_Add);
	static FName NAME_RepCollideActors(TEXT("bCollideActors"), FNAME_Add);
	static FName NAME_RepCollisionRadius(TEXT("CollisionRadius"), FNAME_Add);
	static FName NAME_RepCollisionHeight(TEXT("CollisionHeight"), FNAME_Add);
	return Name == NAME_RepLocation || Name == NAME_RepRotation || Name == NAME_RepRelativeLocation
		|| Name == NAME_RepRelativeRotation || Name == NAME_RepBase || Name == NAME_RepSimAnim
		|| Name == NAME_RepCollideActors || Name == NAME_RepCollisionRadius || Name == NAME_RepCollisionHeight;
}

// Stock 0x1035fe60.
bool AMover::GoodFName( FName Name )
{
	static FName NAME_RepSimInterpolate(TEXT("SimInterpolate"), FNAME_Add);
	return Name == NAME_RepSimInterpolate || AActor::GoodFName( Name );
}

//
// Called immediately before a variable is received from the remote.
//
// Stock 0x1035ff00.
void AActor::PreVarReceive( FName VarName )
{
	if( !GoodFName(VarName) )
		return;
	SavedLocation   = Location;
	SavedRotation   = Rotation;
	SavedRelativeLocation   = RelativeLocation;
	SavedRelativeRotation   = RelativeRotation;
	SavedBase       = Base;
	SavedRadius     = CollisionRadius;
	SavedHeight     = CollisionHeight;
	SavedCollision  = bCollideActors;
	SavedSimAnim    = SimAnim;
	SavedDrawScale	= DrawScale;
	SavedDrawScale3D = DrawScale3D;
	SavedDrawType	= DrawType;
}

// Stock 0x10360090.
void AMover::PreVarReceive( FName VarName )
{
	if( !GoodFName(VarName) )
		return;
	SavedSimInterpolate = SimInterpolate;
	AActor::PreVarReceive( VarName );
}

//
// Called immediately after a variable is received from the remote.
//
// Stock 0x1036bf80.
void AActor::PostVarReceive( FName VarName )
{
	guard(AActor::PostVarReceive);
	if( !GoodFName(VarName) )
		return;

	Exchange ( Location,        SavedLocation  );
	Exchange ( Rotation,        SavedRotation  );
	Exchange ( RelativeLocation,        SavedRelativeLocation  );
	Exchange ( RelativeRotation,        SavedRelativeRotation  );
	Exchange ( Base,            SavedBase      );
	ExchangeB( bCollideActors,  SavedCollision );
	Exchange ( CollisionRadius, SavedRadius    );
	Exchange ( CollisionHeight, SavedHeight    );
	Exchange ( DrawScale, SavedDrawScale       );
	Exchange ( DrawScale3D, SavedDrawScale3D   );
	Exchange ( DrawType, SavedDrawType       );

	if( Mesh && NEQ(SimAnim,SavedSimAnim, NULL, NULL) )
		PlayReplicatedAnim();
	if( Location!=SavedLocation )
		PostNetReceiveLocation();
	if( Rotation!=SavedRotation )
	{
		FCheckResult Hit;
		GetLevel()->MoveActor( this, FVector(0,0,0), SavedRotation, Hit, 0, 0, 0, 1 );
	}
	if( CollisionRadius!=SavedRadius || CollisionHeight!=SavedHeight )
		SetCollisionSize( SavedRadius, SavedHeight );
	if( bCollideActors!=SavedCollision )
		SetCollision( SavedCollision, bBlockActors, bBlockPlayers );
	if ( DrawScale!=SavedDrawScale )
		SetDrawScale(SavedDrawScale);
	if ( DrawScale3D!=SavedDrawScale3D )
		SetDrawScale3D(SavedDrawScale3D);
	if ( DrawType != SavedDrawType )
		SetDrawType(EDrawType(SavedDrawType));
	if( Base!=SavedBase )
	{
		// Base changed.
		if( SavedBase )
		{
			AActor::NotifyBump( SavedBase );
			SavedBase->AActor::NotifyBump( this );
		}
		UBOOL bRelativeLocationChanged = (SavedRelativeLocation != RelativeLocation);
		UBOOL bRelativeRotationChanged = (SavedRelativeRotation != RelativeRotation);
		SetBase( SavedBase );
		if ( !bRelativeLocationChanged )
			SavedRelativeLocation = RelativeLocation;
		if ( !bRelativeRotationChanged )
			SavedRelativeRotation = RelativeRotation;
	}
	if ( Base && !Base->bWorldGeometry )
	{
		if ( AttachmentBone == NAME_None )
		{
			if ( RelativeLocation != SavedRelativeLocation )
				GetLevel()->FarMoveActor( this, Base->Location + SavedRelativeLocation, 0, 1, 1 );
			if ( RelativeRotation != SavedRelativeRotation )
			{
				FCheckResult Hit;
				FCoords Coords = GMath.UnitCoords / Base->Rotation;
				FCoords PartCoords = GMath.UnitCoords / SavedRelativeRotation;
				PartCoords = PartCoords * Coords.Transpose();
				FRotator NewRotation = PartCoords.OrthoRotation();
				GetLevel()->MoveActor( this, FVector(0,0,0), NewRotation, Hit, 0, 0, 0, 1 );
			}
		}
		else
		{
			RelativeLocation = SavedRelativeLocation;
			RelativeRotation = SavedRelativeRotation;
		}
	}
	bJustTeleported = 0;
	// (The stock code makes this test twice.)
	if ( bTearOff && (Level->NetMode == NM_Client) )
	{
		Role = ROLE_Authority;
		RemoteRole = ROLE_None;
	}
	unguard;
}

// Stock 0x1036c6d0.
void AMover::PostVarReceive( FName VarName )
{
	guard(AMover::PostVarReceive);
	if( !GoodFName(VarName) )
		return;
	AActor::PostVarReceive( VarName );
	if( SavedSimInterpolate != SimInterpolate )
	{
		FLOAT Alpha = SimInterpolate.X * 0.01f;
		OldPos = SimOldPos;
		PhysAlpha = Alpha;
		PhysRate = SimInterpolate.Y * 0.01f;
		OldRot.Yaw = SimOldRotYaw;
		OldRot.Pitch = SimOldRotPitch;
		OldRot.Roll = SimOldRotRoll;
		INT keynums = (INT) SimInterpolate.Z;
		KeyNum = keynums & 255;
		PrevKeyNum = keynums >> 8;
		setPhysics( PHYS_MovingBrush );
		bInterpolating = true;
	}
	unguard;
}

// Stock 0x103671f0.
void AActor::PostNetReceiveLocation()
{
	GetLevel()->FarMoveActor( this, SavedLocation, 0, 1, 1 );
}

// Stock 0x10367230: a simulated pawn that moves is only partly corrected toward the received place.
void APawn::PostNetReceiveLocation()
{
	guard(APawn::PostNetReceiveLocation);

	if( Role == ROLE_SimulatedProxy && !Velocity.IsNearlyZero() && ((Location - SavedLocation).SizeSquared() < 10000.f) )
	{
		FLOAT StartErrorSq = (Location - SavedLocation).SizeSquared();
		FVector TestLocation = Location;
		if ( StartErrorSq <= 4.f * CollisionRadius * CollisionRadius )
		{
			TestLocation.X += (SavedLocation.X - Location.X) * 0.15f;
			TestLocation.Y += (SavedLocation.Y - Location.Y) * 0.15f;
		}
		else
		{
			moveSmooth( (SavedLocation - Location) * 0.35f );
			if ( (Location - SavedLocation).SizeSquared() > StartErrorSq * 0.75f )
			{
				TestLocation.X += (SavedLocation.X - Location.X) * 0.5f;
				TestLocation.Y += (SavedLocation.Y - Location.Y) * 0.5f;
			}
		}
		TestLocation.Z = SavedLocation.Z;
		FCheckResult Hit(1.f);
		// (stock: SinglePointCheck without actors, slot 0xdc: 1 = the place is free)
		if ( GetLevel()->SinglePointCheck( Hit, TestLocation, FVector(CollisionRadius,CollisionRadius,CollisionHeight), 0, Level, 0 ) == 1 )
		{
			GetLevel()->FarMoveActor( this, TestLocation, 0, 1, 1 );
			return;
		}
	}
	GetLevel()->FarMoveActor( this, SavedLocation, 0, 1, 1 );
	unguard;
}

/*-----------------------------------------------------------------------------
	APlayerPawn implementation.
-----------------------------------------------------------------------------*/

//
// Set the player.
//
// Stock 0x10368f70.
void APlayerController::SetPlayer( UPlayer* InPlayer )
{
	guard(APlayerController::SetPlayer);
	check(InPlayer!=NULL);

	// Detach old player.
	if( InPlayer->Actor )
		InPlayer->Actor->Player = NULL;

	// Set the viewport.
	Player = InPlayer;
	InPlayer->Actor = this;

	// initialize the input system only if local player
	if ( InPlayer->IsA(UViewport::StaticClass()) )
		eventInitInputSystem();

	// Debug message.
	debugf( NAME_Log, TEXT("Possessed PlayerPawn: %s"), GetFullName() );

	unguard;
}

// Stock 0x1036aa60: the exec managers go with the controller.
void APlayerController::Destroy()
{
	guard(APlayerController::Destroy);
	for( INT i=0; i<ExecManagers.Num(); i++ )
		ExecManagers(i)->DeleteUObject();
	ExecManagers.Empty();
	AActor::Destroy();
	unguard;
}

/*-----------------------------------------------------------------------------
	AZoneInfo.
-----------------------------------------------------------------------------*/

void AZoneInfo::PostEditChange()
{
	guard(AZoneInfo::PostEditChange);
	Super::PostEditChange();
	if( GIsEditor )
	{
		XLevel->Engine->Flush(0);
		AmbientVector = FGetHSV(AmbientHue,AmbientSaturation,AmbientBrightness);

		for(INT ActorIndex = 0;ActorIndex < XLevel->Actors.Num();ActorIndex++)
			if(XLevel->Actors(ActorIndex))
				XLevel->Actors(ActorIndex)->ClearRenderData();
	}
	unguard;
}

/*-----------------------------------------------------------------------------
	AActor.
-----------------------------------------------------------------------------*/

// Stock 0x10369070.
void AActor::Destroy()
{
	guard(AActor::Destroy);

	if( RenderInterface )
	{
		RenderInterface->DeleteUObject();
		RenderInterface = NULL;
	}

	INT i;
	while( (i=Projectors.Num()) > 0)
	{
		Projectors(i-1)->RemoveReference();
		Projectors.Remove(i-1);		
	}

	// (The stock code frees what LightingTag and ActorTag point at, a plain block and a block of two matrices;
	// nothing in this tree stores pointers there.)
	if( LightingTag )
	{
		appFree( (void*)(PTRINT)LightingTag );
		LightingTag = 0;
	}
	if( ActorTag )
	{
		appFree( (void*)(PTRINT)ActorTag );
		ActorTag = 0;
	}

	// (Here the stock code calls an empty function with the actor, XMP's KTermActorKarma.)

	if( KParams )
	{
		delete KParams;
		KParams = NULL;
	}
	if( MeshInstance )
	{
		MeshInstance->DeleteUObject();
		MeshInstance = NULL;
	}

	UObject::Destroy();

	unguard;
}

// Stock 0x103691c0.
void AInventory::Destroy()
{
	guard(AInventory::Destroy);
	if( ThirdPersonMeshInstance )
	{
		ThirdPersonMeshInstance->DeleteUObject();
		ThirdPersonMeshInstance = NULL;
	}
	AActor::Destroy();
	unguard;
}

// Stock 0x103601d0.
void AActor::PostLoad()
{
	guard(AActor::PostLoad);
	Super::PostLoad();

	if( GetClass()->ClassFlags & CLASS_Localized )
#if U2_RETAIL
		LoadLocalized( 0 );	// (the retail Core's LoadLocalized(Propagate, Class=NULL); the stock passes 0, NULL)
#else
		LoadLocalized();
#endif
	if( Brush )
		Brush->SetFlags( RF_Transactional );
	if( Brush && Brush->Polys )
		Brush->Polys->SetFlags( RF_Transactional );
	// (Here the stock code calls an empty function with the actor, XMP's KInitActorKarma.)

	unguard;
}

// Stock 0x10360140: actors are destroyed through the level, never deleted as objects.
void AActor::DeleteUObject()
{
	guard(AActor::DeleteUObject);
	check(0);
	unguard;
}

#if 1 //NEW (mdf)
#ifdef WITH_KARMA
#endif
#endif

// Stock 0x103602a0.
void AActor::ProcessEvent( UFunction* Function, void* Parms, void* Result )
{
	guardSlow(AActor::ProcessEvent);
	if( Level->bBegunPlay || (GIsEditor && GIsScriptable) )
		Super::ProcessEvent( Function, Parms, Result );
	unguardSlow;
}

// Stock 0x1036ba10.
void AActor::PostEditChange()
{
	guard(AActor::PostEditChange);
	Super::PostEditChange();
	if( GIsEditor )
		bLightChanged = 1;
	ClearRenderData();
	unguard;
}






// Stock 0x10367c50.
void AActor::SetCollision( UBOOL NewCollideActors, UBOOL NewBlockActors, UBOOL NewBlockPlayers )
{
	guard(AActor::SetCollision);
	if( bCollideActors && GetLevel()->Hash )
		GetLevel()->Hash->RemoveActor( this );
	bCollideActors = NewCollideActors;
	bBlockActors   = NewBlockActors;
	bBlockPlayers  = NewBlockPlayers;
	if( bCollideActors && GetLevel()->Hash )
		GetLevel()->Hash->AddActor( this );
	bNetDirty = true;	// for network replication
	unguard;
}

//
// Set collision size.
//
// Stock 0x1036baa0.
void AActor::SetCollisionSize( FLOAT NewRadius, FLOAT NewHeight )
{
	guard(AActor::SetCollisionSize);
	if( bCollideActors && GetLevel()->Hash )
		GetLevel()->Hash->RemoveActor( this );
	CollisionRadius = NewRadius;
	CollisionHeight = NewHeight;
	if( bCollideActors && GetLevel()->Hash )
		GetLevel()->Hash->AddActor( this );
	bNetDirty = true;	// for network replication
	ClearRenderData();
	unguard;
}


// Stock 0x1036bb80.
void AActor::SetDrawScale( FLOAT NewScale )
{
	guard(AActor::SetDrawScale);
	if( bCollideActors && GetLevel()->Hash )
		GetLevel()->Hash->RemoveActor( this );
	DrawScale = NewScale;
	if( bCollideActors && GetLevel()->Hash )
		GetLevel()->Hash->AddActor( this );
	bNetDirty = true;	// for network replication
	ClearRenderData();
	unguard;
}


// Stock 0x1036bc50.
void AActor::SetDrawType( EDrawType NewDrawType )
{
	guard(AActor::SetDrawType);
	if( bCollideActors && GetLevel()->Hash )
		GetLevel()->Hash->RemoveActor( this );
	DrawType = NewDrawType;
	if( bCollideActors && GetLevel()->Hash )
		GetLevel()->Hash->AddActor( this );
	bNetDirty = true;	// for network replication
	ClearRenderData();
	unguard;
}

// Stock 0x1036bd20.
void AActor::SetDrawScale3D( FVector NewScale3D )
{
	guard(AActor::SetDrawScale3D);
	if( bCollideActors && GetLevel()->Hash )
		GetLevel()->Hash->RemoveActor( this );
	DrawScale3D = NewScale3D;
	if( bCollideActors && GetLevel()->Hash )
		GetLevel()->Hash->AddActor( this );
	bNetDirty = true;	// for network replication
	ClearRenderData();
	unguard;
}

/* Update relative rotation - called by ULevel::MoveActor()
 don't update RelativeRotation if attached to a bone -
 if attached to a bone, only update RelativeRotation directly
*/
void AActor::UpdateRelativeRotation()
{
	guard(AActor::UpdateRelativeRotation);

	if ( !Base || Base->bWorldGeometry || (AttachmentBone != NAME_None) )
		return;

	// update RelativeRotation which is the rotation relative to the base's rotation
	FCoords BaseCoords = GMath.UnitCoords * Base->Rotation;
	FCoords Coords = GMath.UnitCoords / Rotation;

	FCoords RelativeCoords = Coords/BaseCoords.OrthoRotation();
	RelativeRotation = RelativeCoords.OrthoRotation();

	unguard;
}



//
// Return whether this actor overlaps another.
// Called normally from MoveActor, to see if we should 'untouch' things.
// Normally - the only things that can overlap an actor are:
// Volumes, Projectors and FluidSurfaces
// However, we also use this test during ActorEncroachmentCheck, so we support
// Encroachers (ie. Movers and Karma actors) overlapping actors.
//
// Stock 0x10367d30.
UBOOL AActor::IsOverlapping( AActor* Other, FCheckResult* Hit )
{
	guardSlow(AActor::IsOverlapping);
	checkSlow(Other!=NULL);

	if ( (this->IsBrush() && Other->IsBrush()) || (Other == Level) )
	{
		// We cannot detect whether these actors are overlapping so we say they aren't.
		return 0;
	}

	// Things dont overlap themselves
	if(this == Other)
		return 0;

	// Things that do encroaching (movers, karma actors etc.) can't encroach each other!
	if(this->IsEncroacher() && Other->IsEncroacher())
		return 0;

	// If one thing doesn't block non-zero traces, they can't overlap
	if(!this->bBlockNonZeroExtentTraces || !Other->bBlockNonZeroExtentTraces)
		return 0;

	AActor* PrimitiveActor = this;
	AActor* BoxActor = Other;
	
	// Projectors should always use their primitive - fastest option.
	if( this->IsA(AProjector::StaticClass()) )
	{
		PrimitiveActor = this;
		BoxActor = Other;	
	}
	else
	if( Other->IsA(AProjector::StaticClass()) )
	{
		BoxActor = this;
		PrimitiveActor = Other;	
	}
	// If one is a volume or fluid surface- make sure you us its primitive.
	else if( this->IsVolumeBrush() || this->IsA(AFluidSurfaceInfo::StaticClass()) )
	{
		PrimitiveActor = this;
		BoxActor = Other;	
	}
	else 
	if( Other->IsVolumeBrush() || Other->IsA(AFluidSurfaceInfo::StaticClass()) )
	{
		BoxActor = this;
		PrimitiveActor = Other;	
	}
	// If one is an encroacher, use its primitive.
	// This is quite expensive, but should only happen for pushing pawns around,
	// where you need the accuracy.
	else 
	if(this->IsEncroacher())
	{
		PrimitiveActor = this;
		BoxActor = Other;	
	}
	else
	if(Other->IsEncroacher())
	{
		BoxActor = this;
		PrimitiveActor = Other;	
	}
	else
	{
		// See if cylinder actors are overlapping.
		return
			( (Square(Location.Z - Other->Location.Z) < Square(CollisionHeight + Other->CollisionHeight))
			&&	(Square(Location.X - Other->Location.X) + Square(Location.Y - Other->Location.Y)
				< Square(CollisionRadius + Other->CollisionRadius)) );
	}

	// PointCheck primitive with box
	// (The stock code passes *Hit as it is, which a caller's NULL would break.)
	FCheckResult TestHit;
	if(Hit==NULL)
		Hit = &TestHit;
	
#if 1
	return PrimitiveActor->GetPrimitive()->PointCheck( *Hit, PrimitiveActor, 
			BoxActor->GetPrimitive()->GetEncroachCenter(BoxActor), 
			BoxActor->GetPrimitive()->GetEncroachExtent(BoxActor), 0 )==0;
#else
	// DEBUGGING! Print point check if it takes too long.
	DWORD Time=0;
	clock(Time);

	UBOOL pCheck = PrimitiveActor->GetPrimitive()->PointCheck( *Hit, PrimitiveActor, 
			BoxActor->GetPrimitive()->GetEncroachCenter(BoxActor), 
			BoxActor->GetPrimitive()->GetEncroachExtent(BoxActor), 0 )==0;

	unclock(Time);
	FLOAT mSec = Time * GSecondsPerCycle * 1000.f;
	if(mSec > 1.f)
		debugf(TEXT("IOL: Testing: P:%s - B:%s Time: %f"), PrimitiveActor->GetName(), BoxActor->GetName(), mSec );

	return pCheck;
#endif

	unguardSlow;
}

//
// Get the actor's primitive.
//
UPrimitive* AActor::GetPrimitive()
{
	guardSlow(AActor::GetPrimitive);

	if		( Mesh				)	return Mesh;
	else if ( StaticMesh )			return (UPrimitive*) StaticMesh;
	else if	( AntiPortal		)	return AntiPortal;
	else if	( GetLevel()->Engine)	return GetLevel()->Engine->Cylinder;
	else							return NULL;
	unguardSlow;
}

UPrimitive* ABrush::GetPrimitive()
{
	guardSlow(ABrush::GetPrimitive);
	if		( Brush				)	return Brush;
	else if	( GetLevel()->Engine)	return GetLevel()->Engine->Cylinder;
	else							return NULL;
	unguardSlow;
}

/*-----------------------------------------------------------------------------
	Movement
-----------------------------------------------------------------------------*/

UBOOL AActor::Move( FVector Delta, UBOOL bTest )
{
	guardSlow(AActor::Move);
	FCheckResult Hit(1.0);
	return GetLevel()->MoveActor( this, Delta, Rotation, Hit, bTest );
	unguardSlow;
}

UBOOL AActor::SetLocation( FVector NewLocation )
{
	guardSlow(AActor::SetLocation);
	return GetLevel()->FarMoveActor( this, NewLocation );
	unguardSlow;
}

UBOOL AActor::SetRotation( FRotator NewRotation )
{
	guardSlow(AActor::SetRotation);
	FCheckResult Hit(1.0);
	return GetLevel()->MoveActor( this, FVector(0,0,0), NewRotation, Hit );
	unguardSlow;
}

/*-----------------------------------------------------------------------------
	Actor touch minions.
-----------------------------------------------------------------------------*/

static UBOOL TouchTo( AActor* Actor, AActor* Other )
{
	guard(TouchTo);
	check(Actor);
	check(Other);
	check(Actor!=Other);

	for ( INT j=0; j<Actor->Touching.Num(); j++ )
	  if ( Actor->Touching(j) == Other )
		return 1;
 
	// Make Actor touch TouchActor.
	Actor->Touching.AddItem(Other);
	Actor->eventTouch( Other );

	// See if first actor did something that caused an UnTouch.
	INT i = 0;
	return ( Actor->Touching.FindItem(Other,i) );

	unguard;
}

//
// Note that TouchActor has begun touching Actor.
//
// This routine is reflexive.
//
// Handles the case of the first-notified actor changing its touch status.
//
// Stock 0x1036be00: when the other actor's touch undoes this one, the touch ends.
void AActor::BeginTouch( AActor* Other )
{
	guard(AActor::BeginTouch);

	// Perform reflective touch.
	if( TouchTo( this, Other ) && !TouchTo( Other, this ) )
		EndTouch( Other, 0 );

	unguard;
}

//
// Note that TouchActor is no longer touching Actor.
//
// If NoNotifyActor is specified, Actor is not notified but
// TouchActor is (this happens during actor destruction).
//
void AActor::EndTouch( AActor* Other, UBOOL bNoNotifySelf )
{
	guard(AActor::EndTouch);
	check(Other!=this);

	// Notify Actor.
	INT i=0;
	if ( !bNoNotifySelf && Touching.FindItem(Other,i) )
	{
		eventUnTouch( Other );
	}
	Touching.RemoveItem(Other);

	if ( Other->Touching.FindItem(this,i) )
	{
		Other->eventUnTouch( this );
		Other->Touching.RemoveItem(this);
	}
	unguard;
}

/*-----------------------------------------------------------------------------
	AActor member functions.
-----------------------------------------------------------------------------*/

//
// Destroy the actor.
//
// Stock 0x1036ac10: a level that loads moves the loading bar; the state of the mesh instance is saved with
// the actor (Legend, licensee version 19 on).
void AActor::Serialize( FArchive& Ar )
{
	guard(AActor::Serialize);
	Super::Serialize( Ar );
	if( GIsLoadingLevel )
	{
		TObjectIterator<UGameEngine> It;
		if( *It )
			It->UpdateProgress();
	}
	if( Ar.LicenseeVer() > 18 && Ar.IsPersistent() )
	{
		if( Ar.IsSaving() )
		{
			INT SizePos = Ar.Tell();
			INT Size = 0;
			Ar << Size;
			INT Start = Ar.Tell();
			if( !GIsEditor && MeshInstance )
				MeshInstance->SerializeState( Ar );
			INT End = Ar.Tell();
			Size = End - Start;
			Ar.Seek( SizePos );
			Ar << Size;
			Ar.Seek( End );
		}
		else if( Ar.IsLoading() )
		{
			INT Size = 0;
			Ar << Size;
			INT Start = Ar.Tell();
			if( Size > 0 )
			{
				if( !GIsEditor && Mesh )
				{
					Mesh->MeshGetInstance( this );
					if( MeshInstance )
						MeshInstance->SerializeState( Ar );
				}
				Ar.Seek( Start + Size );
			}
		}
	}
	if(!Ar.IsLoading() && !Ar.IsSaving())
		Ar	<< Projectors
			<< StaticMeshProjectors;
	unguard;
}

void AActor::ClearRenderData()
{
	RenderRevision++;

	// Remove antiportals from the old zones they touch.

	if(!GIsEditor && AntiPortal)
	{
		for(INT LeafIndex = 0;LeafIndex < Leaves.Num();LeafIndex++)
		{
			FLeaf&	Leaf = XLevel->Model->Leaves(Leaves(LeafIndex));

			XLevel->ZoneRenderInfo(Leaf.iZone).AntiPortals.RemoveItem(this);
		}
	}
}

static bool ContainsBox( const FBox& a, const FBox& b )
{
    if( !a.IsValid )
        return false;
	if (!FPointBoxIntersection(b.Min,a))
		return false;
	if (!FPointBoxIntersection(b.Max,a))
		return false;
	return true;
}

float const PredictedBoxTweak = 128.0f;
// Stock 0x103696c0: an actor that does not predict its bounds (bRenderNoPredict) has its box taken at a small
// RenderBoundFactor; the actor's own AmbientColor adds to the light of its zones.
void AActor::UpdateRenderData()
{
	guard(AActor::UpdateRenderData);

	clock(GRetailStats->Visibility_UpdateCycles);

	if( bDeleteMe ) // touch events dispatched from moveactor can cause this
		return;		// (the stock code leaves the counter running here)

	check(ActorRenderData);
	FBox OldBox;
	if( !bRenderNoPredict )
	{
		ActorRenderData->Update();
		OldBox = ActorRenderData->BoundingBox;
	}
	else
	{
		FLOAT SavedRenderBoundFactor = RenderBoundFactor;
		RenderBoundFactor = 0.01f;
		ActorRenderData->Update();
		OldBox = ActorRenderData->BoundingBox;
		RenderBoundFactor = SavedRenderBoundFactor;
		ActorRenderData->Update();
	}

	if( !bRenderNoPredict && !GIsEditor && ContainsBox( ActorRenderData->PredictedBox, ActorRenderData->BoundingBox ) )
	{
		FLOAT	Glow;
		if( AmbientGlow == 255 )
			Glow = 0.25f + 0.2f * appSin(8.0f * Level->TimeSeconds);
		else
			Glow = AmbientGlow / 255.0;
		ActorRenderData->AmbientColor = FColor(FPlane(ActorRenderData->AmbientVector.X + Glow,ActorRenderData->AmbientVector.Y + Glow,ActorRenderData->AmbientVector.Z + Glow,0.f));

		// Add antiportals to the zones they touch.
		if( !GIsEditor && DrawType == DT_AntiPortal && AntiPortal )
		{
			for(INT LeafIndex = 0;LeafIndex < Leaves.Num();LeafIndex++)
			{
				FLeaf&	Leaf = XLevel->Model->Leaves(Leaves(LeafIndex));
				XLevel->ZoneRenderInfo(Leaf.iZone).AntiPortals.AddUniqueItem(this);
			}
		}

		unclock(GRetailStats->Visibility_UpdateCycles);
		return;
	}

	if ( Physics == PHYS_Rotating )
	{
		FVector center, extents;
		ActorRenderData->BoundingBox.GetCenterAndExtents(center, extents);
		ActorRenderData->PredictedBox.IsValid = 1;
		ActorRenderData->PredictedBox.Min = ActorRenderData->PredictedBox.Max = center;
		ActorRenderData->PredictedBox = ActorRenderData->PredictedBox.ExpandBy(extents.Size()*1.2f);
	}
	else
	{
		ActorRenderData->PredictedBox = OldBox;
		if ( Physics != PHYS_None && !bRenderNoPredict )
			ActorRenderData->PredictedBox = ActorRenderData->PredictedBox.ExpandBy(32.f);	// (stock 0x105171a0)
	}

	Leaves.Empty(Leaves.Num());
	(TArray<INT>&)Leaves = XLevel->Model->BoxLeaves(ActorRenderData->PredictedBox);

	// Calculate the ambient lighting.
	FVector	AmbientVector(0,0,0);
	for(INT LeafIndex = 0;LeafIndex < Leaves.Num();LeafIndex++)
	{
		FLeaf&		Leaf = XLevel->Model->Leaves(Leaves(LeafIndex));
		AZoneInfo*	ZoneInfo = XLevel->GetZoneActor(Leaf.iZone);
		FVector&	ZoneAmbientVector = ZoneInfo->AmbientVector;

		AmbientVector.X = Max(AmbientVector.X,ZoneAmbientVector.X);
		AmbientVector.Y = Max(AmbientVector.Y,ZoneAmbientVector.Y);
		AmbientVector.Z = Max(AmbientVector.Z,ZoneAmbientVector.Z);
	}
	ActorRenderData->AmbientVector = AmbientVector;

	FLOAT	Glow;
	if( AmbientGlow == 255 )
		Glow = 0.25f + 0.2f * appSin(4.0f * GetLevel()->GetLevelInfo()->TimeSeconds);
	else
		Glow = AmbientGlow / 255.f;
	ActorRenderData->AmbientColor = FColor(FPlane(
		AmbientColor.R / 255.f + AmbientVector.X + Glow,
		AmbientColor.G / 255.f + AmbientVector.Y + Glow,
		AmbientColor.B / 255.f + AmbientVector.Z + Glow,
		0.f));

	// Add antiportals to the zones they touch.
	if( !GIsEditor && DrawType == DT_AntiPortal && AntiPortal )
	{
		for(INT LeafIndex = 0;LeafIndex < Leaves.Num();LeafIndex++)
		{
			FLeaf&	Leaf = XLevel->Model->Leaves(Leaves(LeafIndex));
			XLevel->ZoneRenderInfo(Leaf.iZone).AntiPortals.AddUniqueItem(this);
		}
	}

	unclock(GRetailStats->Visibility_UpdateCycles);

	unguardf((TEXT("%s"),GetFullName()));
}

/*-----------------------------------------------------------------------------
	Relations.
-----------------------------------------------------------------------------*/

//
// Change the actor's owner.
//
void AActor::SetOwner( AActor *NewOwner )
{
	guard(AActor::SetOwner);

	// Sets this actor's parent to the specified actor.
	if( Owner != NULL )
		Owner->eventLostChild( this );

	Owner = NewOwner;

	if( Owner != NULL )
		Owner->eventGainedChild( this );
	bNetDirty = true;
	unguard;
}

//
// Change the actor's base.
//
// Stock 0x1036afa0.
void AActor::SetBase( AActor* NewBase, FVector NewFloor, int bNotifyActor )
{
	guard(AActor::SetBase);

	// Verify no recursion.
	for( AActor* Loop=NewBase; Loop!=NULL; Loop=Loop->Base )
		if ( Loop == this ) 
			return;

	if( NewBase != Base )
	{
		// Notify old base, unless it's the level or terrain (but not movers).
		if( Base && !Base->bWorldGeometry )
		{
			Base->Attached.RemoveItem(this);
			Base->eventDetach( this );
		}

		// Set base.
		Base = NewBase;
		if ( Base && (AttachmentBone == NAME_None) ) 
		{
			RelativeLocation = Location - Base->Location;
			UpdateRelativeRotation();
		}

		// Notify new base, unless it's the level.
		if( Base && !Base->bWorldGeometry )
		{
			Base->Attached.AddItem(this);
			Base->eventAttach( this );
		}

		// Notify this actor of his new floor.
		if ( bNotifyActor )
			eventBaseChange();
	}
	if ( !Base || Base->bWorldGeometry )
		AttachmentBone = NAME_None;

	unguard;
}

//
//	Same as IsBasedOn - except that this function also returns True if Other is connected
//	to something that This is based on by a KConstraint.
//
// (Not in the stock Engine.dll: the retail actor has no JoinedTag, so this is IsBasedOn; UnActCol.cpp and
// UnOctree.cpp ask it.)
UBOOL AActor::IsJoinedTo( const AActor* Other) const
{
	guard(AActor::IsJoinedTo);
	for( const AActor* Test=this; Test!=NULL; Test=Test->Base )
		if( Test == Other )
			return 1;
	return 0;
	unguard;
}

#if U2_RETAIL
//
// Stock 0x1031a060 (not virtual in the retail engine, so AActor's rather than APawn's): the actor itself when it is a
// pawn a player controls (its controller a player controller with a player), else NULL. IsBlockedBy tells players
// from the other actors with it (bBlockPlayers or bBlockActors).
//
APawn* AActor::GetPlayerPawn() const
{
	guardSlow(AActor::GetPlayerPawn);
	if( !IsA(APawn::StaticClass()) )
		return NULL;
	AController* C = ((APawn*)this)->Controller;
	if( C && C->IsA(APlayerController::StaticClass()) && ((APlayerController*)C)->Player )
		return (APawn*)this;
	return NULL;
	unguardSlow;
}
#endif

//
// Determine if BlockingActor should block actors of the given class.
// This routine needs to be reflexive or else it will create funky
// results, i.e. A->IsBlockedBy(B) <-> B->IsBlockedBy(A).
//
inline // Stock 0x1031a110: a pawn that can encroach on players passes through the player and its friends; the
// actors on the CanEncroachList are not blocking.
UBOOL AActor::IsBlockedBy( const AActor* Other ) const
{
	guardSlow(AActor::IsBlockedBy);
	checkSlow(this!=NULL);
	checkSlow(Other!=NULL);

	if( Other->bWorldGeometry )
	{
		if( !bCollideWorld )
			return 0;
		if( !(Other->Brush && Other->IsA(AVolume::StaticClass())) )
			return 1;
		return GetPlayerPawn() ? Other->bBlockPlayers : Other->bBlockActors;
	}
	if( bCanEncroachPlayer && ((AActor*)Other)->IsPlayer() )
	{
		if( ((APawn*)this)->bFriendlyToPlayerTeam )
			return 0;
		if( ((APawn*)this)->CompareTeams( (APawn*)Other, -1, 0 ) )
			return 0;
	}
	if( CanEncroachList.Num() > 0 && CanEncroach( Other ) )
		return 0;
	if( (Other->Brush && Other->IsA(ABrush::StaticClass())) || Other->IsEncroacher() )
	{
		if( !bCollideWorld )
			return 0;
		return GetPlayerPawn() ? Other->bBlockPlayers : Other->bBlockActors;
	}
	else if( IsBrush() || Other->IsEncroacher() )	// (sic: the stock code tests the other actor again)
	{
		if( !Other->bCollideWorld )
			return 0;
		return Other->GetPlayerPawn() ? bBlockPlayers : bBlockActors;
	}
	else
	{
		if( !((GetPlayerPawn() || IsA(AProjectile::StaticClass())) ? Other->bBlockPlayers : Other->bBlockActors) )
			return 0;
		return (Other->GetPlayerPawn() || Other->IsA(AProjectile::StaticClass())) ? bBlockPlayers : bBlockActors;
	}
	unguardSlow;
}



// Stock 0x1036b160.
void APawn::SetBase( AActor* NewBase, FVector NewFloor, int bNotifyActor )
{
	guard(APawn::SetBase);

	Floor = NewFloor;
	Super::SetBase(NewBase,NewFloor,bNotifyActor);
	unguard;
}

/*-----------------------------------------------------------------------------
	Special editor support.
-----------------------------------------------------------------------------*/
AActor* AActor::GetHitActor()
{
	return this;
}

/*---------------------------------------------------------------------------------------
	Brush class implementation.
---------------------------------------------------------------------------------------*/

void ABrush::InitPosRotScale()
{
	guard(ABrush::InitPosRotScale);
	check(Brush);
	
	MainScale = GMath.UnitScale;
	PostScale = GMath.UnitScale;
	Location  = FVector(0,0,0);
	Rotation  = FRotator(0,0,0);
	PrePivot  = FVector(0,0,0);

	unguard;
}
void ABrush::PostLoad()
{
	guard(ABrush::PostLoad);
	Super::PostLoad();
	unguard;
}

/*---------------------------------------------------------------------------------------
	Tracing check implementation.
	ShouldTrace() returns true if actor should be checked for collision under the conditions 
	specified by traceflags
---------------------------------------------------------------------------------------*/

// Stock 0x10369d40.
UBOOL AActor::ShouldTrace(AActor *SourceActor, DWORD TraceFlags)
{
	guardSlow(AActor::ShouldTrace);
	if( bHidden && (TraceFlags & TRACE_Usable) )
		return bHiddenUsable;
	if( TraceFlags & TRACE_ShadowCast )
		return bShadowCast;
	if( bWorldGeometry )
		return (TraceFlags & TRACE_LevelGeometry);
	if( !(TraceFlags & TRACE_Others) )
		return false;
	if( TraceFlags & TRACE_OnlyProjActor )
	{
		if( !bProjTarget && !(bBlockActors && bBlockPlayers) )
			return false;
	}
	else if( TraceFlags & TRACE_Blocking )
		return SourceActor && SourceActor->IsBlockedBy(this);
	return true;
	unguardSlow;
}

// Stock 0x10369e90.
UBOOL AVolume::ShouldTrace(AActor *SourceActor, DWORD TraceFlags)
{
	guardSlow(AVolume::ShouldTrace);
	if( bHidden && (TraceFlags & TRACE_Usable) )
		return bHiddenUsable;
	if( bWorldGeometry && (TraceFlags & TRACE_LevelGeometry) )
		return true;
	if( !(TraceFlags & TRACE_Volumes) )
		return false;
	if( TraceFlags & TRACE_OnlyProjActor )
	{
		if( !bProjTarget && !(bBlockActors && bBlockPlayers) )
			return false;
	}
	else if( TraceFlags & TRACE_Blocking )
		return SourceActor && SourceActor->IsBlockedBy(this);
	return true;
	unguardSlow;
}


/*-----------------------------------------------------------------------------
	The end.
-----------------------------------------------------------------------------*/


/*-----------------------------------------------------------------------------
	Retail functions of the stock UnActor.cpp.
-----------------------------------------------------------------------------*/

// Stock 0x10369250: 1 when the actor draws translucent materials (it is sorted), -1 for one that draws later on
// its own, else its Style's (anything but STY_Normal sorts).
UBOOL AActor::RequiresSorting()
{
	guard(AActor::RequiresSorting);
	UBOOL bStyleSorts = (Style != STY_Normal);
	if( DrawType == DT_StaticMesh && StaticMesh )
	{
		if( bRenderLater )
			return -1;
		for( INT i=0; i<StaticMesh->Materials.Num(); i++ )
		{
			UMaterial* Material = GetSkin(i);
			if( !Material )
				Material = StaticMesh->Materials(i).Material;
			if( !Material )
				Material = GetDefault<UMaterial>()->DefaultMaterial;
			if( Material && Material->RequiresSorting() )
				return 1;
		}
	}
	else if( DrawType == DT_Mesh && Mesh && Mesh->IsA(ULodMesh::StaticClass()) )
	{
		ULodMesh* LodMesh = (ULodMesh*)Mesh;
		for( INT i=0; i<LodMesh->Materials.Num(); i++ )
			if( LodMesh->Materials(i) && LodMesh->Materials(i)->RequiresSorting() )
				return 1;
	}
	else if( DrawType == DT_Mesh && Mesh && Mesh->IsA(ULegendMesh::StaticClass()) )
	{
		ULegendMesh* LegendMesh = (ULegendMesh*)Mesh;
		if( LegendMesh->ParticleAttachments.Num() )
			return 1;
		if( bStyleSorts )
			return bStyleSorts;
		for( INT i=0; i<Skins.Num(); i++ )
			if( Skins(i) && Skins(i)->RequiresSorting() )
				return 1;
		ULegendMeshInstance* Instance = CastChecked<ULegendMeshInstance>( Mesh->MeshGetInstance(this) );
		GLM::REntEntity* Entity = Instance->GetEntity(0);
		DWORD Count = Entity->EntityGetMaterialCount();
		for( DWORD i=0; i<Count; i++ )
		{
			GLM::REntMaterial* Material = Entity->EntityGetMaterial( i, 0 );
			if( Material && Material->MaterialGetBlendMode() == 4 )
				return 1;
		}
		goto CheckSkins;
	}
	else
	{
		if( DrawType == DT_Custom )
		{
			// (Stock 0x1036949c compares the style with 2, STY_Masked, not STY_Translucent: a translucent particle
			// system draws later on its own (-1). With STY_Translucent sorted with the translucent surfaces, TutB's
			// haze sprites round the lift's lamps were not seen.)
			if( Style == STY_Masked )
				return 1;
			if( Style != STY_Normal )
				return -1;
		}
		if( DrawType == DT_Sprite && Texture && Texture->RequiresSorting() )
			return 1;
		if( DrawType == DT_Brush || DrawType == DT_AntiPortal )
			return 1;
	}
	if( bStyleSorts )
		return bStyleSorts;
CheckSkins:
	if( DrawType != DT_StaticMesh && DrawType != DT_Mesh && DrawType != DT_FluidSurface )
		return bStyleSorts;
	for( INT i=0; i<Skins.Num(); i++ )
		if( Skins(i) && Skins(i)->RequiresSorting() )
			return 1;
	return bStyleSorts;
	unguard;
}

// Stock 0x10368e90: the actor is sent again on every connection as if new.
void AActor::RedoBNetInitial()
{
	guard(AActor::RedoBNetInitial);
	UNetDriver* NetDriver = GetLevel()->NetDriver;
	if( !NetDriver )
		return;
	for( INT i=0; i<NetDriver->ClientConnections.Num(); i++ )
	{
		UActorChannel* Channel = NetDriver->ClientConnections(i)->ActorChannels.FindRef(this);
		if( Channel )
			Channel->bActorStillInitial = 1;
	}
	unguard;
}

// Stock 0x10368f10.
void AActor::execRedoBNetInitial( FFrame& Stack, RESULT_DECL )
{
	guard(AActor::execRedoBNetInitial);
	P_FINISH;
	RedoBNetInitial();
	unguardexec;
}

// Stock 0x10313cf0: movers (unless they only crush or ignore), and Karma bodies but constraints.
UBOOL AActor::IsEncroachingMover() const
{
	if( StaticMesh && IsA(AMover::StaticClass()) && ((AMover*)this)->MoverEncroachType != 3 && ((AMover*)this)->MoverEncroachType != 4 )
		return 1;
	if( Physics == PHYS_KarmaRagDoll )
		return 1;
	if( Physics == PHYS_Karma && !IsA(AKConstraint::StaticClass()) )
		return 1;
	return 0;
}

// Stock 0x1031a0b0: the other actor is of a class on the CanEncroachList.
UBOOL AActor::CanEncroach( const AActor* Other ) const
{
	for( INT i=0; i<CanEncroachList.Num(); i++ )
		if( Other->IsA(CanEncroachList(i)) )
			return 1;
	return 0;
}

// Stock 0x103604b0: the box of VisibilityRadius and VisibilityHeight (one unit more) around the actor.
FBox AActor::GetVisibilityBox()
{
	FVector Extent( VisibilityRadius + 1.f, VisibilityRadius + 1.f, VisibilityHeight + 1.f );
	return FBox( Location - Extent, Location + Extent );
}

// Stock 0x1041b8d0.
INT AActor::GetAnimCount()
{
	if( !Mesh )
		return 0;
	return Mesh->MeshGetInstance(this)->GetAnimCount();
}
