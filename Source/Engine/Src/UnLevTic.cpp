/*=============================================================================
	UnLevTic.cpp: Level timer tick function
	Copyright 1997-2002 Epic Games, Inc. All Rights Reserved.

	Revision history:
		* Created by Tim Sweeney
=============================================================================*/

#include "EnginePrivate.h"
#include "UnNet.h"
#include "UnPath.h"
#include "FLineManager.h"
/*-----------------------------------------------------------------------------
	Helper classes.
-----------------------------------------------------------------------------*/

//
// Priority sortable list.
//
struct FActorPriority
{
	INT			    Priority;	// Update priority, higher = more important.
	AActor*			Actor;		// Actor.
	UActorChannel*	Channel;	// Actor channel.
	FActorPriority()
	{}
	// Stock 0x103b4090.
	FActorPriority( FVector& ViewPos, FVector& ViewDir, UNetConnection* InConnection, AActor* InActor )
	{
		guard(FActorPriority::FActorPriority);

		Actor       = InActor;
		Channel     = InConnection->ActorChannels.FindRef(Actor);
		FLOAT Time  = Channel ? (InConnection->Driver->Time - Channel->LastUpdateTime) : InConnection->Driver->SpawnPrioritySeconds;
		FLOAT Dot   = 0.f;
		if( !Actor->bAlwaysRelevant )
		{
			if( InConnection->Actor->Pawn && Actor->IsOwnedBy(InConnection->Actor->Pawn) )
				Dot = 1.f;
			else if( Actor->RemoteRole>ROLE_DumbProxy || Actor->Physics==PHYS_None )
			{
				FVector Dir = Actor->Location - ViewPos;
				if( (Dir | ViewDir) >= 0.f )
					Dot = Dir.SafeNormal() | ViewDir;
				else
					Dot = -1.f;
			}
		}
		Priority = appRound( (Dot + 3.f) * Actor->GetNetPriority( (Channel && Channel->Recent.Num()) ? (AActor*)&Channel->Recent(0) : NULL, Time, InConnection->BestLag ) * 65536.f );
		if( InActor->bNetOptional )
			Priority -= 3000000;
		unguard;
	}
	friend INT Compare( const FActorPriority* A, const FActorPriority* B )
	{
		return B->Priority - A->Priority;
	}
};

/*-----------------------------------------------------------------------------
	Tick a single actor.
-----------------------------------------------------------------------------*/

UBOOL AActor::CheckOwnerUpdated()
{
	guardSlow(AActor::CheckOwnerUpdated);
	if( Owner && (INT)Owner->bTicked!=GetLevel()->Ticked )
	{
		GetLevel()->NewlySpawned = new(GEngineMem)FActorLink(this,GetLevel()->NewlySpawned);
		return 0;
	}
	return 1;
	unguardSlow;
}

UBOOL APawn::CheckOwnerUpdated()
{
	guardSlow(APawn::CheckOwnerUpdated);
	if( Owner && (INT)Owner->bTicked!=GetLevel()->Ticked )
	{
		GetLevel()->NewlySpawned = new(GEngineMem)FActorLink(this,GetLevel()->NewlySpawned);
		return 0;
	}
	// Handle controller-first updating.
	if( Controller && (INT)Controller->bTicked!=GetLevel()->Ticked )
	{
		GetLevel()->NewlySpawned = new(GEngineMem)FActorLink(this,GetLevel()->NewlySpawned);
		return 0;
	}
	return 1;
	unguardSlow;
}

void ALineOfSightTrigger::TickAuthoritative( FLOAT DeltaSeconds )
{
	guardSlow(ALineOfSightTrigger::TickAuthoritative);

	AActor::TickAuthoritative(DeltaSeconds);

	if ( bEnabled && !bTriggered && SeenActor
		&& (SeenActor->LastRenderTime >= OldTickTime) )
	{
		// find player pawn, and check if close enough
		for ( AController *C=Level->ControllerList; C; C=C->nextController )
		{
			// (stock 0x103b6470: a player with a viewport whose view target is not hidden)
			APlayerController *PC = Cast<APlayerController>(C);
			if ( PC && PC->Player && !PC->ViewTarget->bHidden && PC->Player->IsA(UViewport::StaticClass()) )
			{
				if ( (PC->ViewTarget->Location - Location).SizeSquared() < MaxViewDist*MaxViewDist )
				{
					// check if looking directly enough at target
					FVector Dir = (SeenActor->Location - PC->ViewTarget->Location).SafeNormal();
					if ( (PC->Rotation.Vector() | Dir) > RequiredViewDir )
					{
						FCheckResult Hit(1.f);
						GetLevel()->SingleLineCheck( Hit, this, SeenActor->Location, PC->ViewTarget->Location, TRACE_World|TRACE_StopAtFirstHit );
						if ( !Hit.Actor )
							eventPlayerSeesMe(PC);
					}
					break;
				}
			}
		}
	}
	OldTickTime = Level->TimeSeconds;

	unguardSlow;
}

// Stock 0x103b4290.
void AActor::TickAuthoritative( FLOAT DeltaSeconds )
{
	guardSlow(AActor::TickAuthoritative);

	// Tick the nonplayer.
	clock(XLevel->ScriptTickCycles);
	eventTick(DeltaSeconds);
	unclock(XLevel->ScriptTickCycles);

	// Update the actor's script state code.
	ProcessState( DeltaSeconds );

	UpdateTimers(DeltaSeconds );

	// Update LifeSpan.
	if( LifeSpan!=0.f )
	{
		LifeSpan -= DeltaSeconds;
		if( LifeSpan <= 0.0001f )
		{
			// Actor's LifeSpan expired.
			GetLevel()->DestroyActor( this );
			return;
		}
	}

	// Perform physics: a player's pawn is moved by its controller.
	if ( !bDeleteMe && (Physics!=PHYS_None) )
	{
		APawn* P = Cast<APawn>(this);
		if( !P || !P->Controller || !P->Controller->IsA(APlayerController::StaticClass()) )
			performPhysics( DeltaSeconds );
	}
	unguardSlow;
}

void AActor::TickSimulated( FLOAT DeltaSeconds )
{
	guardSlow(AActor::TickSimulated);

	TickAuthoritative(DeltaSeconds);
	unguardSlow;
}

// Stock 0x103b2f50.
void APawn::TickSimulated( FLOAT DeltaSeconds )
{
	guardSlow(APawn::TickSimulated);

	// Simulated Physics for pawns
	// simulate gravity
	Acceleration = Velocity.SafeNormal();
	if ( PhysicsVolume->bWaterVolume )
		Physics = PHYS_Swimming;
	else if ( bCanClimbLadders && PhysicsVolume->IsA(ALadderVolume::StaticClass()) )
		Physics = PHYS_Ladder;
	else if ( bSimulateGravity )
		Physics = PHYS_Walking;	// set physics mode guess for use by animation
	else 
		Physics = PHYS_Flying;

	//simulated pawns just predict location, no script execution
	moveSmooth(Velocity * DeltaSeconds);

	// if simulated gravity, check if falling
	if ( bSimulateGravity )
	{
		FCheckResult Hit(1.f);
		UBOOL bOnFloor = 0;
		if ( Velocity.Z <= 0.f )
		{
			FLOAT Down = (Velocity.Z == 0.f) ? 0.5f * CollisionHeight : 8.f;
			GetLevel()->SingleLineCheck(Hit, this, Location - FVector(0.f,0.f,Down), Location, TRACE_AllBlocking, GetCylinderExtent());
			bOnFloor = (Hit.Time != 1.f) && (Hit.Normal.Z >= UCONST_MINFLOORZ);
		}
		if ( !bOnFloor )
		{
			if ( Velocity.Z == 0.f )
				Velocity.Z = 0.15f * PhysicsVolume->Gravity.Z;
			Velocity += 0.5f * PhysicsVolume->Gravity * DeltaSeconds;
			Physics = PHYS_Falling; 
		}
	}

	if ( bPhysicsAnimUpdate && Mesh )
		UpdateMovementAnimation(DeltaSeconds);

	// Tick the nonplayer.
	clock(XLevel->ScriptTickCycles);
	eventTick(DeltaSeconds);
	unclock(XLevel->ScriptTickCycles);
	unguardSlow;
}

void AActor::TickSpecial( FLOAT DeltaSeconds )
{
}

// Stock 0x103b32d0.
void APawn::TickSpecial( FLOAT DeltaSeconds )
{
	guardSlow(APawn::TickSpecial);

	if ( !bInterpolating && bPhysicsAnimUpdate && Mesh )
		UpdateMovementAnimation(DeltaSeconds);

	// update eyeheight if someone is viewing through this pawn's eyes
	if ( bUpdateEyeheight )
		eventUpdateEyeHeight(DeltaSeconds);

	if( (Role==ROLE_Authority) && (BreathTime > 0.f) )
	{
		BreathTime -= DeltaSeconds;
		if (BreathTime < 0.001f)
		{
			BreathTime = 0.0f;
			eventBreathTimer();
		}
	}
	unguardSlow;
}

UBOOL AActor::PlayerControlled()
{
	return 0;
}

UBOOL APawn::PlayerControlled()
{
	return ( IsLocallyControlled() );
}

// Stock 0x103b3380. GRetailMountTickDepth is the stock 0x10642020.
static INT GRetailMountTickDepth = 0;
UBOOL AActor::Tick( FLOAT DeltaSeconds, ELevelTick TickType )
{
	guard(AActor::Tick);

	// Ignore actors in stasis
	if
	(	bStasis 
	&&	((Physics==PHYS_None) || (Physics == PHYS_Rotating))
	&&	(GetLevel()->TimeSeconds - LastRenderTime > 5)
	&&	(Level->NetMode == NM_Standalone) )
	{
		bTicked = GetLevel()->Ticked;
		return 1;
	}

	// Handle owner-first updating.
	if ( !CheckOwnerUpdated() )
		return 0;

	// What the actor is mounted to is ticked before it (Legend).
	if( GRetailMountTickDepth > 1000 )
		GError->Logf( TEXT("Runaway mounting loop; potentially circular MountParentActor references") );
	GRetailMountTickDepth++;
	if( MountParentActor && (INT)bTicked!=GetLevel()->Ticked && (INT)MountParentActor->bTicked!=GetLevel()->Ticked )
		MountParentActor->Tick( DeltaSeconds, TickType );
	GRetailMountTickDepth--;

	bTicked = GetLevel()->Ticked;

	// Non-player update.
	if( (TickType==LEVELTICK_ViewportsOnly) && !PlayerControlled() )
		return 1;

	// The actor's own speed of time (Legend).
	DeltaSeconds *= Clamp( ActorTimeDilation, 0.1f, 255.f );

	// Update all animation, including multiple passes if necessary.
	unclock(XLevel->ActorTickCycles);
	clock(XLevel->AnimTickCycles);
	UpdateAnimation(DeltaSeconds);
	unclock(XLevel->AnimTickCycles);
	clock(XLevel->ActorTickCycles);

	// This actor is tickable.
	if ( Role>ROLE_SimulatedProxy )
		TickAuthoritative(DeltaSeconds);
	else if ( Role == ROLE_SimulatedProxy )
		TickSimulated(DeltaSeconds);
	else
	{
		if ( bDeleteMe )
			return 1;
		if ( (Physics == PHYS_Falling) || (Physics == PHYS_Rotating) ) // dumbproxies simulate falling if client side physics set
			performPhysics( DeltaSeconds );
	}

	if ( bDeleteMe )
		return 1;

	TickSpecial(DeltaSeconds);	// perform any tick functions unique to an actor subclass
	return 1;
	unguard;
}


/* Controller Tick
Controllers are never animated, and do not look for an owner to be ticked before them
Non-player controllers don't support being an autonomous proxy
*/
/* Controller Tick
Controllers are never animated, and do not look for an owner to be ticked before them
Non-player controllers don't support being an autonomous proxy
Stock 0x103b36a0.
*/
UBOOL AController::Tick( FLOAT DeltaSeconds, ELevelTick TickType )
{
	guard(AController::Tick);

	// Ignore controllers with no pawn, or pawn is in stasis
	if
	(	bStasis
	|| (TickType==LEVELTICK_ViewportsOnly) 
	|| (Pawn && Pawn->bStasis 
	&&	((Pawn->Physics==PHYS_None) || (Pawn->Physics == PHYS_Rotating))
	&&	(GetLevel()->TimeSeconds - Pawn->LastRenderTime > 5)
	&&	(Level->NetMode == NM_Standalone)) )
	{
		bTicked = GetLevel()->Ticked;
		return 1;
	}

	bTicked = GetLevel()->Ticked;

	// The actor's own speed of time (Legend).
	DeltaSeconds *= Clamp( ActorTimeDilation, 0.1f, 255.f );

	if( Role>=ROLE_SimulatedProxy )
		TickAuthoritative(DeltaSeconds);

	// The enemy and range notifications of Legend's AI.
	if( Role==ROLE_Authority && TickType==LEVELTICK_All && Pawn && Pawn->Health > 0 )
	{
		UBOOL bValidEnemy = ValidPawn( ControllerEnemy ); // note: doesn't take changes in attitude to enemy into account
		if( !bValidEnemy )
		{
			// current enemy is set but isn't valid
			if( ControllerEnemy && IsProbing( NAME_EnemyInvalid ) )
				eventEnemyInvalid();
		}
		else
		{
			// has a valid enemy
			if( Pawn->MeleeOdds > 0.0 )
			{
				if( MeleeCounter < 0.0f )
				{
					if( IsProbing( NAME_EnemyInMeleeRange ) )
						CheckForEnemyInMeleeRange();
					else if( IsProbing( NAME_EnemyNotInMeleeRange ) )
						CheckForEnemyNotInMeleeRange();
					MeleeCounter += 0.25f;
				}
				MeleeCounter = MeleeCounter - DeltaSeconds;
			}

			if( Pawn->LeapOdds > 0.0 )
			{
				if( LeapCounter < 0.0f )
				{
					if( IsProbing( NAME_EnemyInLeapRange ) )
						CheckForEnemyInLeapRange();
					LeapCounter += 0.25f;
				}
				LeapCounter = LeapCounter - DeltaSeconds;
			}

			// check for other range transiton
			if( Ranges.Num() > 0 )
			{
				if( RangeCounter < 0.0f )
				{
					if( IsProbing( NAME_EnemyRangeTransition ) )
						CheckForEnemyRangeTransition();
					RangeCounter += 0.25f;
				}
				RangeCounter = RangeCounter - DeltaSeconds; 
			}
		}

		if( ActorRangeCounter < 0.0f )
		{
			if( IsProbing( NAME_ActorRangeTransition ) )
				CheckForActorRangeTransition();
			ActorRangeCounter += 0.25f;
		}
		ActorRangeCounter = ActorRangeCounter - DeltaSeconds;

		// check for loss of LOS
		if( SightCounter < 0.0f && bValidEnemy )
		{
			CheckEnemyVisible();
			SightCounter += 0.10f;
		}
		SightCounter = SightCounter - DeltaSeconds; 
	}

	if ( Pawn )
	{
		// rotate pawn toward focus
		if ( Pawn->bRotateToDesired )
		{
			if( Focus )
				FocalPoint = Focus->Location;
			Pawn->rotateToward( FocalPoint );
		}

		// face same direction as pawn
		Rotation = Pawn->Rotation;
	}
	return 1;
	unguard;
}



/* 
PlayerControllers
Controllers are never animated, and do not look for an owner to be ticked before them
*/
/* 
PlayerControllers
Controllers are never animated, and do not look for an owner to be ticked before them
Stock 0x103b4580.
*/
UBOOL APlayerController::Tick( FLOAT DeltaSeconds, ELevelTick TickType )
{
	guard(APlayerController::Tick);

	bTicked = GetLevel()->Ticked;
	TimeSinceLastFogChange += DeltaSeconds;

	if( !ViewTarget )
		ViewTarget = Pawn ? (AActor*)Pawn : (AActor*)this;

	// The actor's own speed of time (Legend).
	DeltaSeconds *= Clamp( ActorTimeDilation, 0.1f, 255.f );

	if( RemoteRole == ROLE_AutonomousProxy ) 
	{
		// update viewtarget replicated info
		if( ViewTarget != Pawn )
		{
			APawn* TargetPawn = Cast<APawn>(ViewTarget);
			if ( TargetPawn )
			{
				TargetViewRotation = Rotation;
				TargetEyeHeight = TargetPawn->EyeHeight;
				if ( TargetPawn->Weapon )
					TargetWeaponViewOffset = TargetPawn->Weapon->PlayerViewOffset;
			}
		}

		// Update the actor's script state code.
		ProcessState( DeltaSeconds );
		// Server handles timers for autonomous proxy.
		UpdateTimers( DeltaSeconds );
	}
	else if( Role>=ROLE_SimulatedProxy )
	{
		// Player update.
		if( IsA(ACamera::StaticClass()) && !(ShowFlags & SHOW_PlayerCtrl) )
			return 1;

		// Process PlayerTick with input.
		if ( Player )
		{
			if ( !PlayerInput )
				eventInitInputSystem();
			if ( PlayerInput )
			{
				Player->ReadInput( DeltaSeconds );
				eventPlayerTick( DeltaSeconds );
				Player->ReadInput( -1.0f );
			}
		}

		// Update the actor's script state code.
		ProcessState( DeltaSeconds );

		UpdateTimers( DeltaSeconds );

		if ( bDeleteMe )
			return 1;
	}

	// During demo playback, setup view offsets for viewtarget
	if( GetLevel()->DemoRecDriver && GetLevel()->DemoRecDriver->ServerConnection )
	{
		if( Role != ROLE_Authority )
			return 1;

		// update viewtarget replicated info
		if( !bBehindView )
		{
			APawn* TargetPawn = Cast<APawn>(ViewTarget);
			if ( TargetPawn )
			{
				TargetViewRotation = Rotation;
				TargetEyeHeight = TargetPawn->EyeHeight;
				if ( TargetPawn->Weapon )
					TargetWeaponViewOffset = TargetPawn->Weapon->PlayerViewOffset;
			}
		}
	}

	if( Role==ROLE_Authority && TickType==LEVELTICK_All )
	{
		if( SightCounter < 0.0f )
			SightCounter += 0.2f;
		SightCounter = SightCounter - DeltaSeconds; 
	}

	return 1;
	unguard;
}

void AActor::UpdateTimers(FLOAT DeltaSeconds)
{
	guardSlow(AActor::UpdateTimers);

	// Update timers.
	if( TimerRate>0.0f && (TimerCounter+=DeltaSeconds)>=TimerRate )
	{
		// Normalize the timer count.
		INT TimerTicksPassed = 1;
		if( TimerRate > 0.0f )
		{
			TimerTicksPassed     = (int)(TimerCounter/TimerRate);
			TimerCounter -= TimerRate * TimerTicksPassed;
			if( TimerTicksPassed && !bTimerLoop )
			{
				// Only want a one-shot timer message.
				TimerTicksPassed = 1;
				TimerRate = 0.0f;
			}
		}

		// Call timer routine with count of timer events that have passed.
		eventTimer();
	}

	unguardSlow;
}

/*-----------------------------------------------------------------------------
	Network client tick.
-----------------------------------------------------------------------------*/

// Stock 0x103b3bb0.
void ULevel::TickNetClient( FLOAT DeltaSeconds )
{
	guard(ULevel::TickNetClient);
	clock(NetTickCycles);
	if( NetDriver->ServerConnection->State==USOCK_Open )
	{
		// Nothing is replicated from the client to the server.
	}
	else if( NetDriver->ServerConnection->State==USOCK_Closed )
	{
		// Server disconnected.
		check(Engine->Client->Viewports.Num());
		Engine->SetClientTravel( Engine->Client->Viewports(0), TEXT("?failed"), 0, TRAVEL_Absolute );
	}
	unclock(NetTickCycles);
	unguard;
}

/*-----------------------------------------------------------------------------
	Network server ticking individual client.
-----------------------------------------------------------------------------*/


// Stock 0x103b3d00.
UBOOL AActor::IsNetRelevantFor( APlayerController* RealViewer, AActor* Viewer, FVector SrcLocation )
{
	guard(AActor::IsNetRelevantFor);
	if( bAlwaysRelevant || IsOwnedBy(Viewer) || IsOwnedBy(RealViewer) || this==Viewer || Viewer==Instigator )
		return 1;
	else if( AmbientSound 
			&& ((Location-Viewer->Location).SizeSquared() < Square(GAudioMaxRadiusMultiplier*SoundRadius)) )
		return 1;
	else if( Owner && (Base == Owner) && !bOnlyOwnerSee )
		return Owner->IsNetRelevantFor( RealViewer, Viewer, SrcLocation );
	else if( ((bHidden && !bHiddenRelevant) || bOnlyOwnerSee) && !bBlockPlayers && !AmbientSound )
		return 0;
	else
		return VisibleTo( SrcLocation );
	unguard;
}

UBOOL APlayerController::IsNetRelevantFor( APlayerController* RealViewer, AActor* Viewer, FVector SrcLocation )
{
	guardSlow(APlayerController::IsNetRelevantFor);

	return ( this==RealViewer );
	unguardSlow;
}

// Stock 0x103b4880.
INT ULevel::ServerTickClient( UNetConnection* Connection, FLOAT DeltaSeconds )
{
	guard(ULevel::ServerTickClient);
	check(Connection);
	check(Connection->State==USOCK_Pending || Connection->State==USOCK_Open || Connection->State==USOCK_Closed);

	// Handle not ready channels.
	INT Updated=0;
	if( Connection->Actor && Connection->IsNetReady(0) && Connection->State==USOCK_Open 
		&& Connection->Driver->Time-Connection->LastReceiveTime<1.5 )
	{
		// Get list of visible/relevant actors.
		FMemMark Mark(GMem);
		NetTag++;
		Connection->TickCount++;

		// Set up to skip all sent temporary actors.
		guard(SkipSentTemporaries);
		for( INT i=0; i<Connection->SentTemporaries.Num(); i++ )
			Connection->SentTemporaries(i)->NetTag = NetTag;
		unguard;

		// Get viewer coordinates.
		APlayerController* InViewer  = Connection->Actor;
		AActor*      Viewer    = InViewer->ViewTarget;
		FVector      Location  = Viewer->Location;
		FRotator     Rotation  = InViewer->Rotation;
		InViewer->eventPlayerCalcView( Viewer, Location, Rotation );
		check(Viewer);

		// Compute ahead-vectors for prediction.
		FVector Ahead = FVector(0,0,0);
		if( Connection->TickCount & 1 )
		{
			FLOAT PredictSeconds = (Connection->TickCount&2) ? 0.4f : 0.9f;
			Ahead = PredictSeconds * Viewer->Velocity;
			if( Viewer->Base )
				Ahead += PredictSeconds * Viewer->Base->Velocity;
			FCheckResult Hit(1.0f);
			Hit.Location = Location + Ahead;
			Viewer->GetLevel()->Model->LineCheck(Hit,NULL,Hit.Location,Location,FVector(0,0,0),NF_NotVisBlocking,0);
			Location = Hit.Location;
		}

		// Make list of all actors to consider.
		INT              ConsiderCount  = 0;
		FActorPriority*  PriorityList   = new(GMem,Actors.Num())FActorPriority;
		FActorPriority** PriorityActors = new(GMem,Actors.Num())FActorPriority*;
		FVector          ViewPos        = Viewer->Location;
		FVector          ViewDir        = InViewer->Rotation.Vector();
		DOUBLE			 LastTime		= Connection->LastRepTime;
		DOUBLE           ThisTime       = Connection->Driver->Time;
		guard(MakeConsiderList);

		// The level info and the level's brush.
		for( INT i=0; i<2; i++ )
		{
			AActor* Actor = Actors(i);
			if( Actor && (Actor->NetTag!=NetTag) && (Actor->RemoteRole!=ROLE_None) )
			{
				if( !Actor->bAlwaysRelevant )
				{
					Actor->NetTag                 = NetTag;
					PriorityList  [ConsiderCount] = FActorPriority( ViewPos, ViewDir, Connection, Actor );
					PriorityActors[ConsiderCount] = PriorityList + ConsiderCount;
					ConsiderCount++;
				}
				else
				{
					if ( appRound(LastTime*Actor->NetUpdateFrequency)!=appRound(ThisTime*Actor->NetUpdateFrequency) )
					{
						UActorChannel* Channel = NULL;
						if ( Actor->bOnlyDirtyReplication ) 
							Channel = Connection->ActorChannels.FindRef(Actor);
						if ( Channel 
							&& Channel->Recent.Num() 
							&& Channel->Dirty.Num() == 0
							&& !Channel->ActorDirty )
						{
							Channel->RelevantTime = NetDriver->Time;
						}
						else
						{
							Actor->NetTag                 = NetTag;
							PriorityList  [ConsiderCount] = FActorPriority( ViewPos, ViewDir, Connection, Actor );
							PriorityActors[ConsiderCount] = PriorityList + ConsiderCount;
							ConsiderCount++;
						}
					}
					LastTime += 0.023f;
					ThisTime += 0.023f;
				}
			}
		}

		FLOAT ServerTickRate = Engine->GetMaxTickRate();
		for( INT i=iFirstNetRelevantActor; i<Actors.Num(); i++ )
		{
			AActor* Actor = Actors(i);
			if( Actor && (Actor->NetTag!=NetTag) && (Actor->RemoteRole!=ROLE_None) )
			{
				if( !Actor->bAlwaysRelevant )
				{
					// An optional actor that has lived for a while is no longer worth sending.
					if( Actor->bNetOptional && Actor->LifeSpan <= Actor->GetClass()->GetDefaultActor()->LifeSpan - 0.15f )
						continue;
					if ( (Actor->NetUpdateFrequency >= ServerTickRate)
						|| appRound(LastTime*Actor->NetUpdateFrequency)!=appRound(ThisTime*Actor->NetUpdateFrequency) )
					{
						Actor->NetTag                 = NetTag;
						PriorityList  [ConsiderCount] = FActorPriority( ViewPos, ViewDir, Connection, Actor );
						PriorityActors[ConsiderCount] = PriorityList + ConsiderCount;
						ConsiderCount++;
					}
				}
				else if ( appRound(LastTime*Actor->NetUpdateFrequency)!=appRound(ThisTime*Actor->NetUpdateFrequency) )
				{
					UActorChannel* Channel = NULL;
					if ( Actor->bOnlyDirtyReplication ) 
						Channel = Connection->ActorChannels.FindRef(Actor);
					if ( Channel 
						&& Channel->Recent.Num() 
						&& Channel->Dirty.Num() == 0
						&& !Channel->ActorDirty )
					{
						Channel->RelevantTime = NetDriver->Time;
					}
					else
					{
						Actor->NetTag                 = NetTag;
						PriorityList  [ConsiderCount] = FActorPriority( ViewPos, ViewDir, Connection, Actor );
						PriorityActors[ConsiderCount] = PriorityList + ConsiderCount;
						ConsiderCount++;
					}
				}
				LastTime += 0.023f;
				ThisTime += 0.023f;
			}
		}
		Connection->LastRepTime = Connection->Driver->Time;
		unguard;

		// Sort by priority.
		guard(SortConsiderList);
		Sort( PriorityActors, ConsiderCount );
		unguard;

		// Update all relevant actors in sorted order.
		guard(UpdateRelevant);
		for( INT j=0; j<ConsiderCount; j++ )
		{
			AActor*        Actor       = PriorityActors[j]->Actor;
			UActorChannel* Channel     = PriorityActors[j]->Channel;
			UBOOL          CanSee      = 0;

			// only check visibility on already visible actors every 0.7 + 0.3R seconds
			// bTearOff actors should never be checked
			if ( !Actor->bTearOff && (!Channel || NetDriver->Time-Channel->RelevantTime>0.7f) )
				CanSee = Actor->IsNetRelevantFor( InViewer, Viewer, Location );
			if( CanSee || (Channel && NetDriver->Time-Channel->RelevantTime<NetDriver->RelevantTimeout) )
			{
				// Find or create the channel for this actor.
				Actor->XLevel->NumPV++;
				if( !Channel )
				{
					if( Connection->PackageMap->ObjectToIndex(Actor->GetClass())==INDEX_NONE )
						continue;
					// Create a new channel for this actor.
					Channel = (UActorChannel*)Connection->CreateChannel( CHTYPE_Actor, 1 );
					if( !Channel )
						continue;
					Channel->SetChannelActor( Actor );
				}
				if ( !Connection->IsNetReady(0) )
					break;
				if( CanSee )
					Channel->RelevantTime = NetDriver->Time + 0.3f * appFrand();
				if( Channel->IsNetReady(0) )
				{
					Channel->ReplicateActor();
					Updated++;
				}
				if ( !Connection->IsNetReady(0) )
					break;
			}
			else if( Channel )
			{
				Channel->Close();
			}
		}
		unguard;
		Mark.Pop();
	}
	return Updated;
	unguard;
}

/*-----------------------------------------------------------------------------
	Network server tick.
-----------------------------------------------------------------------------*/

void UNetConnection::SetActorDirty(AActor* DirtyActor )
{
	guardSlow(UNetConnection::SetActorDirty);
	if( Actor && State==USOCK_Open )
	{
		UActorChannel* Channel = ActorChannels.FindRef(DirtyActor);
		if ( Channel )
			Channel->ActorDirty = true;
	}
	unguardSlow;
}

// Stock 0x103b5270.
void ULevel::TickNetServer( FLOAT DeltaSeconds )
{
	guard(ULevel::TickNetServer);

	// Update all clients.
	INT Updated=0;

	// first, set which channels have dirty actors (need replication)
	for( INT i=0; i<2; i++ )
	{
		AActor* Actor = Actors(i);
		if( Actor && Actor->bNetDirty )
		{
			for( INT j=NetDriver->ClientConnections.Num()-1; j>=0; j-- )
				NetDriver->ClientConnections(j)->SetActorDirty(Actor);
			Actor->bNetDirty = 0;
		}
	}
	for( INT i=iFirstNetRelevantActor; i<Actors.Num(); i++ )
	{
		AActor* Actor = Actors(i);
		if( Actor && Actor->bNetDirty )
		{
			for( INT j=NetDriver->ClientConnections.Num()-1; j>=0; j-- )
				NetDriver->ClientConnections(j)->SetActorDirty(Actor);
			Actor->bNetDirty = 0;
		}
	}
	clock(NetTickCycles);
	for( INT i=NetDriver->ClientConnections.Num()-1; i>=0; i-- )
		Updated += ServerTickClient( NetDriver->ClientConnections(i), DeltaSeconds );
	unclock(NetTickCycles);

	// Log message.
	if( (INT)(TimeSeconds-DeltaSeconds)!=(INT)(TimeSeconds) )
		debugf( NAME_Title, LocalizeProgress(TEXT("RunningNet"),TEXT("Engine")), *GetLevelInfo()->Title, *URL.Map, NetDriver->ClientConnections.Num() );

	// Stats.
	if( Updated )
	{
		FString Stats;
		for( INT i=0; i<NetDriver->ClientConnections.Num(); i++ )
		{
			UNetConnection* Connection = NetDriver->ClientConnections(i);
			if( Connection->Actor && Connection->State==USOCK_Open )
			{
				if( Connection->UserFlags&1 )
				{
					// Send stats (made once for all the clients).
					if( Stats==TEXT("") )
					{
						INT NumActors=0;
						for( INT i=0; i<Actors.Num(); i++ )
							NumActors += Actors(i)!=NULL;

						Stats = FString::Printf
						(
							TEXT("r=%i cli=%i act=%03.1f (%i) net=%03.1f pv/c=%i rep/c=%i rpc/c=%i"),
							appRound(Engine->GetMaxTickRate()),
							NetDriver->ClientConnections.Num(),
							GSecondsPerCycle*1000*ActorTickCycles,
							NumActors,
							GSecondsPerCycle*1000*NetTickCycles,
							NumPV   / NetDriver->ClientConnections.Num(),
							NumReps / NetDriver->ClientConnections.Num(),
							NumRPC  / NetDriver->ClientConnections.Num()
						);
					}
					Connection->Actor->eventClientMessage( *Stats, NAME_None );
				}
				if( Connection->UserFlags&2 )
				{
					FString Stats = FString::Printf
					(
						TEXT("snd=%02.1f recv=%02.1f"),
						GSecondsPerCycle*1000*Connection->Driver->SendCycles,
						GSecondsPerCycle*1000*Connection->Driver->RecvCycles
					);
					Connection->Actor->eventClientMessage( *Stats, NAME_None );
				}
			}
		}
		if( Stats!=TEXT("") )
			debugf( TEXT("%s"), *Stats );
	}
	unguard;
}

/*-----------------------------------------------------------------------------
	Demo Recording tick.
-----------------------------------------------------------------------------*/

// Stock 0x103b57e0.
INT ULevel::TickDemoRecord( FLOAT DeltaSeconds )
{
	guard(ULevel::TickDemo);
	// All replicatable actors are assumed to be relevant for demo recording.
	UNetConnection* Connection = DemoRecDriver->ClientConnections(0);
	for( INT i=0; i<Actors.Num(); i++ )
	{
		AActor* Actor = Actors(i);
		UBOOL IsNetClient = (GetLevelInfo()->NetMode == NM_Client);
		if
		(	Actor
		&&	(Actor->RemoteRole!=ROLE_None || (IsNetClient && Actor->Role!=ROLE_None && Actor->Role != ROLE_Authority))
		&&  (i>=iFirstDynamicActor || Actor->IsA(AZoneInfo::StaticClass()))
		&&  (!Actor->bNetTemporary || Connection->SentTemporaries.FindItemIndex(Actor)==INDEX_NONE)
		&&  (Actor->bStatic || !Actor->GetClass()->GetDefaultActor()->bStatic))
		{
			// Create a new channel for this actor.
			UActorChannel* Channel = Connection->ActorChannels.FindRef( Actor );
			if( !Channel && Connection->PackageMap->ObjectToIndex(Actor->GetClass())!=INDEX_NONE )
			{
				// Check we haven't run out of actor channels.
				Channel = (UActorChannel*)Connection->CreateChannel( CHTYPE_Actor, 1 );
				check(Channel);
				Channel->SetChannelActor( Actor );
			}
			if( Channel )
			{
				// Send it out!
				check(!Channel->Closing);
				if( Channel->IsNetReady(0) )
				{
					Actor->bDemoRecording = 1;
					Actor->bClientDemoRecording = IsNetClient;
					if(IsNetClient)
						Exchange(Actor->RemoteRole, Actor->Role);
					Channel->ReplicateActor();
					if(IsNetClient)
						Exchange(Actor->RemoteRole, Actor->Role);
					Actor->bDemoRecording = 0;
					Actor->bClientDemoRecording = 0;
				}
			}
		}
	}
	return 1;
	unguard;
}
// Stock 0x103b5a90.
INT ULevel::TickDemoPlayback( FLOAT DeltaSeconds )
{
	guard(ULevel::TickDemoPlayback);
	if
	(	GetLevelInfo()->LevelAction==LEVACT_Connecting 
	&&	DemoRecDriver->ServerConnection->State!=USOCK_Pending )
	{
		GetLevelInfo()->LevelAction = LEVACT_None;
		Engine->SetProgress( TEXT(""), TEXT(""), 0.0f );
	} 
	if( DemoRecDriver->ServerConnection->State==USOCK_Closed )
	{
		// Demo stopped playing
		check(Engine->Client->Viewports.Num());
		Engine->SetClientTravel( Engine->Client->Viewports(0), TEXT("?entry"), 0, TRAVEL_Absolute );
	}
	return 1;
	unguard;
}

/*-----------------------------------------------------------------------------
	Main level timer tick handler.
-----------------------------------------------------------------------------*/
UBOOL ULevel::IsPaused()
{
	guardSlow(ULevel::IsPaused);
	
	return ( GetLevelInfo()->Pauser && (TimeSeconds >= GetLevelInfo()->PauseDelay) );
	unguardSlow;
}

#if U2_RETAIL
// Stock 0x103b6db0: the level's counters of the frame, and the script's.
void ULevel::ClearStats()
{
	TraceCycles[3] = 0;
	TraceCycles[2] = 0;
	TraceCycles[1] = 0;
	TraceCycles[0] = 0;
	Temp3Cycles = 0;
	Temp2Cycles = 0;
	Temp1Cycles = 0;
	SeeCycles = 0;
	ScriptTickCycles = 0;
	PhysicsCycles = 0;
	PCNPCScriptCycles = 0;
	ParticleTickCycles = 0;
	NumRPC = 0;
	NumReps = 0;
	NumPV = 0;
	NumMoves = 0;
	NetTickCycles = 0;
	MoveCycles = 0;
	HearCycles = 0;
	GScriptEntryTag = 0;
	GScriptCycles = 0;
	FindPathCycles = 0;
	CanvasCycles = 0;
	AudioTickCycles = 0;
	AnimTickCycles = 0;
	ActorTickCycles = 0;
}

// Stock 0x103b6e60: the counters as milliseconds, each times Scale (NumMoves too); zeroed after unless bKeep.
FString ULevel::GetStats( INT bKeep, FLOAT Scale )
{
	guard(ULevel::GetStats);
	#define LEVEL_STAT_MS(Cycles) ((Cycles) * Scale * GSecondsPerCycle * 1000.0)
	FString Result = FString::Printf
	(
		TEXT("ActorTick=%04.1f Anim=%04.1f ScriptTick=%04.1f Script=%05.1f PCNPCScript=%05.1f Path=%04.1f Hear=%04.1f See=%04.1f Physics=%04.1f Audio=%04.1f Move=%04.1f (%d) Net=%04.1f Canvas=%04.1f T1=%04.1f T2=%04.1f T3=%04.1f"),
		LEVEL_STAT_MS(ActorTickCycles),
		LEVEL_STAT_MS(AnimTickCycles),
		LEVEL_STAT_MS(ScriptTickCycles),
		LEVEL_STAT_MS(GScriptCycles),
		LEVEL_STAT_MS(PCNPCScriptCycles),
		LEVEL_STAT_MS(FindPathCycles),
		LEVEL_STAT_MS(HearCycles),
		LEVEL_STAT_MS(SeeCycles),
		LEVEL_STAT_MS(PhysicsCycles),
		LEVEL_STAT_MS(AudioTickCycles),
		LEVEL_STAT_MS(MoveCycles),
		(INT)(NumMoves * Scale),
		LEVEL_STAT_MS(NetTickCycles),
		LEVEL_STAT_MS(CanvasCycles),
		LEVEL_STAT_MS(Temp1Cycles),
		LEVEL_STAT_MS(Temp2Cycles),
		LEVEL_STAT_MS(Temp3Cycles)
	);
	#undef LEVEL_STAT_MS
	if( !bKeep )
		ClearStats();
	GScriptEntryTag = 0;
	return Result;
	unguard;
}
#endif

#if 1 //NEW (mdf) randomize order in which controllers show themselves
void ULevel::ShowControllers()
{
	guard(ULevel::ShowControllers)

	// start in the controller list at a random offset
	INT NumControllers = 0;
	for ( AController* C=GetLevelInfo()->ControllerList; C; C=C->nextController )
		NumControllers++;

	INT StartOffset = appRandRange( 0, NumControllers );

	AController* StartController = GetLevelInfo()->ControllerList;
	for ( INT ii=0; ii<StartOffset; ii++ )
		StartController = StartController->nextController;

	for( INT ii=0; ii<NumControllers; ii++ )
	{
		if( StartController->Role==ROLE_Authority )
		{
			if( StartController->Pawn && !StartController->Pawn->bHidden )
			{
				//debugf( L"%0.3f calling ShowSelf #1", TimeSeconds );
				StartController->ShowSelf(); 
			}
		}
		StartController = StartController->nextController;
		if( !StartController )
			StartController = GetLevelInfo()->ControllerList; //wrap
	}

	unguard;
}
#endif

// Stock 0x10642000 (see ULevel::Tick).
static INT GRetailDrawActorBounds = 0;

//
// Update the level after a variable amount of time, DeltaSeconds, has passed.
// All child actors are ticked after their owners have been ticked.
//
void ULevel::Tick( ELevelTick TickType, FLOAT DeltaSeconds )
{
	guard(ULevel::Tick);
	// Stock 0x103b5be0.
	ALevelInfo* Info = GetLevelInfo();

	FMemMark Mark(GMem);
	FMemMark EngineMark(GEngineMem);
	GInitRunaway();
	InTick=1;

	// Update the net code and fetch all incoming packets.
	guard(UpdatePreNet);
	if( NetDriver )
	{
		NetDriver->TickDispatch( DeltaSeconds );
		if( NetDriver->ServerConnection )
			TickNetClient( DeltaSeconds );
	}
	unguard;

	// Fetch demo playback packets from demo file.
	guard(UpdatePreDemoRec);
	if( DemoRecDriver )
	{
		DemoRecDriver->TickDispatch( DeltaSeconds );
		if( DemoRecDriver->ServerConnection )
			TickDemoPlayback( DeltaSeconds );
	}
	unguard;

	// Update collision.
	guard(UpdateCollision);
	if( Hash )
		Hash->Tick();
	unguard;

	// Update time.
	guard(UpdateTime);
	DeltaSeconds *= Info->TimeDilation;
	if ( !IsPaused() )
		TimeSeconds += DeltaSeconds;
	Info->TimeSeconds = TimeSeconds;
	UpdateTime(Info);
	if( Info->bPlayersOnly )
		TickType = LEVELTICK_ViewportsOnly;
	unguard;

	// Clamp time between 1000 fps and 2.5 fps.
	DeltaSeconds = Clamp(DeltaSeconds,Info->TimeDilation*0.001f,0.40f);

	// Draws the render bounds of the visible mesh actors while the flag is set (1: for one tick). Nothing in the
	// stock DLL sets the flag (0x10642000).
	if( GRetailDrawActorBounds )
	{
		for( INT iActor=iFirstDynamicActor; iActor<Actors.Num(); iActor++ )
		{
			AActor* Actor = Actors(iActor);
			if( Actor && !Actor->bDeleteMe && !Actor->bHidden && Actor->DrawType!=DT_None && (Actor->Mesh || Actor->StaticMesh) && Actor->GetPrimitive() )
			{
				FMatrix LocalToWorld = Actor->LocalToWorld();
				FBox Box = Actor->GetPrimitive()->GetRenderBoundingBox( Actor ).TransformBy( LocalToWorld );
				FLineManager::GetInstance()->AddFBox0( Box, FPlane(1,0,0,0) );
			}
		}
		if( GRetailDrawActorBounds==1 )
			GRetailDrawActorBounds = 0;
	}

	// If caller wants time update only, or we are paused, skip the rest.
	clock(ActorTickCycles);
	if
	(	(TickType!=LEVELTICK_TimeOnly)
	&&	!IsPaused()
	&&	(!NetDriver || !NetDriver->ServerConnection || NetDriver->ServerConnection->State==USOCK_Open) )
	{
		// Tick all actors, owners before owned.
		guard(TickAllActors);
		NewlySpawned = NULL;
		INT Updated  = 0;

		// Karma's step is not counted among the actors' time.
		unclock(ActorTickCycles);
		KTickLevelKarma(this, DeltaSeconds);
		clock(ActorTickCycles);

		clock(Temp1Cycles);
		for( INT iActor=iFirstDynamicActor; iActor<Actors.Num(); iActor++ )
			if( Actors( iActor ) && !Actors(iActor)->bDeleteMe )
				Updated += Actors( iActor )->Tick(DeltaSeconds,TickType);
		unclock(Temp1Cycles);

		clock(Temp2Cycles);
		while( NewlySpawned && Updated )
		{
			FActorLink* Link = NewlySpawned;
			NewlySpawned     = NULL;
			Updated          = 0;
			for( Link; Link; Link=Link->Next )
				if( Link->Actor->bTicked!=(DWORD)Ticked && !Link->Actor->bDeleteMe )
					Updated += Link->Actor->Tick( DeltaSeconds, TickType );
		}
		unclock(Temp2Cycles);

		if(KGData)
			KGData->bDoTick = 0;
		unguard;
	}
	else if( IsPaused() )
	{
		// Absorb input if paused.
		guard(AbsorbedPaused);
		for( INT iActor=iFirstDynamicActor; iActor<Actors.Num(); iActor++ )
		{
			APlayerController* PC=Cast<APlayerController>(Actors(iActor));
			if( PC && PC->Player )
			{
				PC->Player->ReadInput( DeltaSeconds );
				PC->PlayerInput->eventPlayerInput( DeltaSeconds );
				for( TFieldIterator<UFloatProperty> It(PC->GetClass()); It; ++It )
					if( It->PropertyFlags & CPF_Input )
						*(FLOAT*)((BYTE*)PC + It->Offset) = 0.f;
			}
			else if( Actors(iActor) && Actors(iActor)->bAlwaysTick && !Actors(iActor)->bDeleteMe )
				Actors(iActor)->Tick(DeltaSeconds,TickType);
		}
		unguard;
	}
	unclock(ActorTickCycles);

	// Update net server and flush networking.
	guard(UpdateNetServer);
	if( NetDriver )
	{
		if( !NetDriver->ServerConnection )
			TickNetServer( DeltaSeconds );
		NetDriver->TickFlush();
	}
	unguard;

	// Demo Recording.
	guard(UpdatePostDemoRec);
	if( DemoRecDriver )
	{
		if( !DemoRecDriver->ServerConnection )
			TickDemoRecord( DeltaSeconds );
		DemoRecDriver->TickFlush();
	}
	unguard;

	// The scripted lights (Legend).
	guard(TickScriptedLights);
	if( TickType!=LEVELTICK_TimeOnly )
	{
		TArray<AActor*>* Lights = GetLevelInfo()->GetList( FName(TEXT("ActorScriptedLight"),FNAME_Add) );
		if( Lights )
			for( INT i=0; i<Lights->Num(); i++ )
				CastChecked<AScriptedLight>( (*Lights)(i) )->SL_Tick( DeltaSeconds );
	}
	unguard;

	// Finish up.
	Ticked = !Ticked;
	InTick = 0;
	Mark.Pop();
	EngineMark.Pop();

	CleanupDestroyed( 0 );

	unguardf(( TEXT("(NetMode=%i)"), GetLevelInfo()->NetMode ));
}


// Stock 0x103b3cb0: the last test of AActor::IsNetRelevantFor, a virtual of its own in the retail game.
UBOOL AActor::VisibleTo( FVector ViewLocation )
{
	return GetLevel()->Model->FastLineCheck( Location, ViewLocation );
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/

