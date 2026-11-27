/*=============================================================================
	UnPawn.cpp: APawn AI implementation

  This contains both C++ methods (movement and reachability), as well as some 
  AI related natives

	Copyright 1997-2002 Epic MegaGames, Inc. This software is a trade secret.

	Revision history:
		* Created by Steven Polge 3/97
=============================================================================*/

#include "EnginePrivate.h"
#include "UnNet.h"
#include "FConfigCacheIni.h"
#include "UnPath.h"
#include "xForceFeedback.h"

/*-----------------------------------------------------------------------------
	APawn object implementation.
-----------------------------------------------------------------------------*/

IMPLEMENT_CLASS(APawn);

// Stock 0x103d72f0.
UBOOL APawn::IsPlayer() const
{ 
	return ( Controller && Controller->bIsPlayer ); 
}

// Stock 0x103d7c70.
UBOOL APawn::IsHumanControlled() 
{ 
	return ( Controller && Controller->IsA(APlayerController::StaticClass()) ); 
}

// Stock 0x103d7ca0.
UBOOL APawn::IsLocallyControlled() 
{
	APlayerController* PC = Cast<APlayerController>(Controller);
	return ( PC && PC->Player && PC->Player->IsA(UViewport::StaticClass()) );
}

// Stock 0x103082d0.
UBOOL APawn::ShouldTrace(AActor *SourceActor, DWORD TraceFlags)
{
	return (TraceFlags & TRACE_Pawns);
}

// Stock 0x103d7ce0.
void APawn::NotifyAnimEnd( int Channel )
{
	if ( Channel == 0 )
	{
		bAnimFinished = 1;
		bAnimLoopFinished = 1;
	}
	if ( bStasis )
		return;

	if ( Controller && Controller->IsProbing(NAME_AnimEnd) )
		Controller->eventAnimEnd(Channel);
	else
		eventAnimEnd(Channel);
}

#if 1 //NEW (mdf)
void APawn::execAddPawn( FFrame& Stack, RESULT_DECL )
{
	guardSlow(APawn::execAddPawn);

	P_FINISH;

	nextPawn = Level->PawnList;
	Level->PawnList = this;
	unguardSlow;
}

void APawn::execRemovePawn( FFrame& Stack, RESULT_DECL )
{
	guardSlow(APawn::execRemovePawn);

	P_FINISH;

	APawn* next = Level->PawnList;
	if( next == this )
		Level->PawnList = next->nextPawn;
	else
	{
		while ( next )
		{
			if ( next->nextPawn == this )
			{
				next->nextPawn = nextPawn;
				break;
			}
			next = next->nextPawn;
		}
	}
	unguardSlow;
}
#endif

/* PlayerCanSeeMe()
	returns true if actor is visible to some player
*/
void AActor::execPlayerCanSeeMe( FFrame& Stack, RESULT_DECL )
{
	guard(AActor::PlayerCanSeeMe);
	P_FINISH;

	int seen = 0;
	if ( (Level->NetMode == NM_Standalone) || (Level->NetMode == NM_Client) )
	{
		// just check local player visibility
		seen = (GetLevel()->TimeSeconds - LastRenderTime < 1);
	}
	else
	{
		for ( AController *next=Level->ControllerList; next!=NULL; next=next->nextController )
			if ( next->IsAPlayerController() && TestCanSeeMe( Cast<APlayerController>(next) ) )
			{
				seen = 1;
				break;
			}
	}
	*(DWORD*)Result = seen;
	unguard;
}

// Stock 0x103d7d50.
int AActor::TestCanSeeMe( APlayerController *Viewer )
{
	guard(AActor::TestCanSeeMe);

	if ( !Viewer )
		return 0;
	if ( Viewer->ViewTarget == this )
		return 1;
	float distSq = (Location - Viewer->ViewTarget->Location).SizeSquared();

	return ( (distSq < 100000.f * (CollisionRadius + 3.6)) 
		&& (Viewer->bBehindView 
			|| (Square(Viewer->Rotation.Vector() | (Location - Viewer->ViewTarget->Location)) >= 0.25f * distSq))
		&& Viewer->LineOfSightTo(this, 0, 0, TRACE_World|TRACE_StopAtFirstHit) );

	unguard;
}

/*-----------------------------------------------------------------------------
	Pawn related functions.
-----------------------------------------------------------------------------*/

/*MakeNoise
- check to see if other creatures can hear this noise
*/
void AActor::execMakeNoise( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMakeNoise);

	P_GET_FLOAT(Loudness);
	P_FINISH;
	
	// Stock 0x103d7ee0.
	clock(XLevel->HearCycles);
	if ( (Level->NetMode != NM_Client) && Instigator && Instigator->Controller && !Instigator->Controller->IgnoredByOthers() )
	{
		if ( (Owner == Instigator) || (Instigator == this) )
			Loudness *= Instigator->SoundDampening;
		CheckNoiseHearing(Loudness);
	}
	unclock(XLevel->HearCycles);
	unguardSlow;
}

// Stock 0x103d8010.
void APawn::setMoveTimer( FLOAT MoveSize, AActor* GoalActor )
{
	guard(APawn::setMoveTimer);

	if ( !Controller )
		return;

	FLOAT MaxSpeed = 200.f;
	switch( Physics )
	{
		case PHYS_Walking:
		case PHYS_Falling:
		case PHYS_Spider:	MaxSpeed = GroundSpeed; break;
		case PHYS_Flying:
		case PHYS_Swinging:	MaxSpeed = AirSpeed; break;
		case PHYS_Swimming:	MaxSpeed = WaterSpeed; break;
	}
	MaxSpeed *= bIsWalking ? WalkingPct * DesiredSpeed : DesiredSpeed;

	// Going for a pawn: come back soon to see where it is now.
	if ( GoalActor && GoalActor->IsA(APawn::StaticClass()) && !Controller->MoveFinalDestinationActor )
		Controller->MoveTimer = 1.2f;
	else if ( MaxSpeed == 0.f )
		Controller->MoveTimer = 0.5f;
	else if ( Controller->MoveAtFinalDestinationDistance <= 0.f )
		Controller->MoveTimer = 1.f + 1.5f * MoveSize/MaxSpeed;
	else
	{
		// The move ends at a distance from its final destination (Legend).
		FLOAT Dist = Controller->MoveFinalDestinationActor
			? (Location - Controller->MoveFinalDestinationActor->Location).Size()
			: (Location - Controller->Destination).Size();
		if ( Dist < Controller->MoveAtFinalDestinationDistance )
			Controller->MoveTimer = 0.1f + 1.1f * Controller->MoveAtFinalDestinationDistance/MaxSpeed;
		else
			Controller->MoveTimer = 0.1f + 1.1f * (Dist - Controller->MoveAtFinalDestinationDistance)/MaxSpeed;
	}

	if ( Controller->bPreparingMove && Controller->PendingMover )
		Controller->MoveTimer += 2.f;

	unguard;
}

/* StartNewSerpentine()
pawn is using serpentine motion while moving to avoid being hit (while staying within the reachspec 
its using.  At this point change direction (either reverse, or go straight for a while
*/
void APawn::StartNewSerpentine(FVector Dir, FVector Start)
{
	guard(APawn::StartNewSerpentine);

	FVector NewDir(Dir.Y, -1.f * Dir.X, Dir.Z);
	if ( (NewDir | (Location - Start)) > 0.f )
		NewDir *= -1.f;
	SerpentineDir = NewDir;

	if ( Controller->TacticalMoveType != 2 )	// (stock 0x103d8290)
	{
		SerpentineTime = 9999.f;
		SerpentineDist = appFrand();
		if ( appFrand() < 0.4f )
			SerpentineDir *= -1.f;
		SerpentineDist *= ::Max(0.f,Controller->CurrentPath->CollisionRadius - CollisionRadius);
		return;
	}
	
	if ( appFrand() < 0.2f )
	{
		SerpentineTime = 0.1f + 0.4f * appFrand();
		return;
	}
	SerpentineTime = 0.f;


	FLOAT ForcedStrafe = ::Min(1.f, 4.f * CollisionRadius/Controller->CurrentPath->CollisionRadius);
	SerpentineDist = (ForcedStrafe + (1.f - ForcedStrafe) * appFrand());
	SerpentineDist *= (Controller->CurrentPath->CollisionRadius - CollisionRadius);
	unguard;
}

/* ClearSerpentine()
completely clear all serpentine related attributes
*/
void APawn::ClearSerpentine()
{
	guard(APawn::ClearSerpentine);

	SerpentineTime = 999.f;
	SerpentineDist = 0.f;
	unguard;
}

/* moveToward()
move Actor toward a point.  Returns 1 if Actor reached point
(Set Acceleration, let physics do actual move)
*/
// Stock 0x103dacd0. Returns an EMoveResult.
BYTE APawn::moveToward(const FVector &Dest, AActor *GoalActor )
{
	guard(APawn::moveToward);

	if ( !Controller )
		return MR_DestinationInvalid;

	FVector Direction = Dest - Location;
	if (Physics == PHYS_Walking) 
		Direction.Z = 0.f;
	else if (Physics == PHYS_Falling)
	{
		// use air control if low grav
		if ( PhysicsVolume->Gravity.Z > 0.9 * ((APhysicsVolume *)PhysicsVolume->GetClass()->GetDefaultObject())->Gravity.Z )
		{
			Direction.Z = 0.f;
			Acceleration = Direction.SafeNormal();
			Acceleration *= AccelRate;
			// falling, and the destination is well above: it will not be reached
			if ( (Velocity.Z < 0.f) && (Dest.Z > Location.Z + 100.f) )
				return MR_DestinationInvalid;
		}
	}
	else if ( (Physics == PHYS_Ladder) && OnLadder )
	{
		if ( ReachedDestination(Dest - Location, GoalActor, 0) )
		{
			Acceleration = FVector(0.f,0.f,0.f);
			if ( !GoalActor )
				return MR_DestinationReached;

			// if Pawn just reached a navigation point, set a new anchor
			if ( GoalActor->IsA(ANavigationPoint::StaticClass()) )
				Anchor = Cast<ANavigationPoint>(GoalActor);
			return (GoalActor == Controller->MoveFinalDestinationActor) ? MR_DestinationReachedFinal : MR_DestinationReached;
		}
		Acceleration = Direction.SafeNormal();
		if ( GoalActor && (OnLadder != GoalActor->PhysicsVolume)
			&& ((Acceleration | (OnLadder->ClimbDir + OnLadder->LookDir)) > 0.f)
			&& (GoalActor->Location.Z < Location.Z) )
			setPhysics(PHYS_Falling);
		Acceleration *= LadderSpeed;
		// (the stock code goes on from here as for the other kinds of movement)
	}

	if ( Controller->MoveTarget && Controller->MoveTarget->IsA(APickup::StaticClass()) 
		 && (Abs(Location.Z - Controller->MoveTarget->Location.Z) < CollisionHeight)
		 && (Square(Location.X - Controller->MoveTarget->Location.X) + Square(Location.Y - Controller->MoveTarget->Location.Y) < Square(CollisionRadius)) )
		 Controller->MoveTarget->eventTouch(this);

#if U2_RETAIL
	// (Stock: the distance stored.)
	FLOAT Distance = appStoredFloat( Direction.Size() );
#else
	FLOAT Distance = Direction.Size();
#endif
	INT bGlider = ( !bCanStrafe && ((Physics == PHYS_Flying) || (Physics == PHYS_Swimming)) );

	// close enough to where the whole move ends (Legend)
	UBOOL bAtFinal = Controller->MoveTarget
		&& AtDestinationActor( Controller->MoveFinalDestinationActor, Controller->MoveAtFinalDestinationDistance );

	if ( !bAtFinal && !ReachedDestination(Dest - Location, GoalActor, 1) )
	{
		if ( bGlider )
			Direction = Rotation.Vector();
		else if ( Distance > 0.f )
		{
			Direction = Direction/Distance;
			if ( bSmoothTurns && Controller->CurrentPath )
			{
				if ( SerpentineTime > 0.f )
				{
					SerpentineTime -= AvgPhysicsTime;
					if ( SerpentineTime <= 0.f )
						StartNewSerpentine(Controller->CurrentPathDir,Controller->CurrentPath->Start->Location);
					else if ( SerpentineDist > 0.f )
					{
						if ( Distance < 2.f * SerpentineDist )
							ClearSerpentine();
						else
						{
							FVector Start = Controller->CurrentPath->Start->Location;
							FVector LineDir = Location - (Start + (Controller->CurrentPathDir | (Location - Start)) * Controller->CurrentPathDir);
							if ( (LineDir.SizeSquared() >= SerpentineDist * SerpentineDist) && ((LineDir | SerpentineDir) > 0.f) )
								Direction = (Dest - Location + SerpentineDir*SerpentineDist).SafeNormal();
							else
								Direction = (Direction + 0.2f * SerpentineDir).SafeNormal();
						}
					}
				}
				if ( SerpentineTime <= 0.f )
				{
					if ( Distance < 2.f * SerpentineDist )
						ClearSerpentine();
					else
					{
						FVector Start = Controller->CurrentPath->Start->Location;
						FVector LineDir = Location - (Start + (Controller->CurrentPathDir | (Location - Start)) * Controller->CurrentPathDir);
						if ( (LineDir.SizeSquared() >= SerpentineDist * SerpentineDist) && ((LineDir | SerpentineDir) > 0.f) )
							StartNewSerpentine(Controller->CurrentPathDir,Start);
						else
							Direction = (Direction + SerpentineDir).SafeNormal();
					}
				}
			}
		}

		Acceleration = Direction * AccelRate;

		// going for a living pawn: within melee range is there
		if ( (Controller->MoveAtFinalDestinationDistance <= 0.f) && Controller->MoveTarget && Controller->MoveTarget->IsA(APawn::StaticClass()) )
		{
			APawn* Target = (APawn*)Controller->MoveTarget;
#if U2_RETAIL
			// (Stock 0x103db70f: summed as (0.8 * MeleeRange + the target's radius) + the radius.)
			if ( (Target->Health > 0) && (Distance < ((DOUBLE)MeleeRange * 0.8f + Target->CollisionRadius) + CollisionRadius) )
#else
			if ( (Target->Health > 0) && (Distance < CollisionRadius + Target->CollisionRadius + 0.8f * MeleeRange) )
#endif
			{
				Controller->MoveTimer = -1.f;
				if ( !GoalActor )
					return MR_DestinationReached;
				return (GoalActor == Controller->MoveFinalDestinationActor) ? MR_DestinationReachedFinal : MR_DestinationReached;
			}
		}

#if U2_RETAIL
		// (Stock 0x103db757: the speed stored; the velocity's direction from Core's division and its difference
		// from Direction stored; the factor ((1 - dot) * speed) * 0.2, the dot summed X, Z, Y, stored and multiplied
		// out of line, each product stored; the overshoot test as (AvgPhysicsTime * speed) * 1.4.)
		FLOAT speed = appStoredFloat( Velocity.Size() );

		if ( !bGlider && (speed > 100.f) )
		{
			FVector VelDir = Velocity/speed;
			FVector Diff( appStoredFloat( (DOUBLE)VelDir.X - Direction.X ), appStoredFloat( (DOUBLE)VelDir.Y - Direction.Y ),
				appStoredFloat( (DOUBLE)VelDir.Z - Direction.Z ) );
			FLOAT Factor = appStoredFloat( (1.0 - (((DOUBLE)VelDir.X*Direction.X + (DOUBLE)VelDir.Z*Direction.Z) + (DOUBLE)VelDir.Y*Direction.Y))
				* speed * 0.2f );
			Acceleration = FVector( appStoredFloat( (DOUBLE)Acceleration.X - appStoredFloat( (DOUBLE)Factor*Diff.X ) ),
				appStoredFloat( (DOUBLE)Acceleration.Y - appStoredFloat( (DOUBLE)Factor*Diff.Y ) ),
				appStoredFloat( (DOUBLE)Acceleration.Z - appStoredFloat( (DOUBLE)Factor*Diff.Z ) ) );
		}
		if ( Distance >= (DOUBLE)AvgPhysicsTime * speed * 1.4 )
			return MR_Continue;
#else
		FLOAT speed = Velocity.Size(); 

		if ( !bGlider && (speed > 100.f) )
		{
			FVector VelDir = Velocity/speed;
			Acceleration -= 0.2f * (1 - (Direction | VelDir)) * speed * (VelDir - Direction); 
		}
		if ( Distance >= 1.4 * AvgPhysicsTime * speed )
			return MR_Continue;
#endif

		// slow pawn as it nears its destination to prevent overshooting
		if ( !bReducedSpeed ) //haven't reduced speed yet
		{
			bReducedSpeed = 1;
			DesiredSpeed = 0.5 * DesiredSpeed;
		}
		if ( speed > 0 )
#if U2_RETAIL
			DesiredSpeed = Min(DesiredSpeed, appStoredFloat( 200.0/speed ));
#else
			DesiredSpeed = Min(DesiredSpeed, 200.f/speed);
#endif
		if ( !bGlider || (Controller->MoveAtFinalDestinationDistance > 0.f) )
			return MR_Continue;

		Controller->MoveTimer = -1.f;
		if ( !GoalActor )
			return MR_DestinationReached;
		return (GoalActor == Controller->MoveFinalDestinationActor) ? MR_DestinationReachedFinal : MR_DestinationReached;
	}

	// if Pawn just reached a navigation point, set a new anchor
	if ( GoalActor && GoalActor->IsA(ANavigationPoint::StaticClass()) )
		Anchor = Cast<ANavigationPoint>(GoalActor);
	if ( !bGlider )
		Acceleration = FVector(0.f,0.f,0.f);
	Controller->MoveTimer = -1.f;

	if ( !bAtFinal && (!GoalActor || (GoalActor != Controller->MoveFinalDestinationActor)) )
		return MR_DestinationReached;

	// a move that ends at a distance stops where it is
	if ( Controller->MoveAtFinalDestinationDistance > 0.f )
	{
		Velocity = FVector(0.f,0.f,0.f);
		Controller->Destination = Location;
	}
	return MR_DestinationReachedFinal;
	unguard;
}

/* rotateToward()
rotate Actor toward a point.  Returns 1 if target rotation achieved.
(Set DesiredRotation, let physics do actual move)
*/
// Stock 0x103d84f0.
void APawn::rotateToward( const FVector& FocalPoint )
{
	guard(APawn::rotateToward);

	if ( Physics == PHYS_Spider )
		return;

	// a flying or swimming pawn that cannot strafe goes where it faces
	if ( !bCanStrafe && ((Physics == PHYS_Flying) || (Physics == PHYS_Swimming)) )
		Acceleration = Rotation.Vector() * AccelRate;

	DesiredRotation = (FocalPoint - Location).Rotation();
	DesiredRotation.Yaw = DesiredRotation.Yaw & 65535;
	if ( Physics == PHYS_Walking )
	{
		if ( Controller && Controller->MoveTarget && Controller->MoveTarget->IsA(APawn::StaticClass()) )
			return;
		DesiredRotation.Pitch = 0;
	}
	unguard;
}

/* HurtByVolume() - virtual	`
Returns true if pawn can be hurt by the zone Z.  By default, pawns are not hurt by pain zones
whose damagetype == their ReducedDamageType
*/
UBOOL APawn::HurtByVolume(AActor *A)
{
	guard(APawn::HurtByVolume);

	for ( INT i=0; i<A->Touching.Num(); i++ )
	{
		APhysicsVolume *V = Cast<APhysicsVolume>(A->Touching(i));
		if ( V && V->bPainCausing && (V->DamageType != ReducedDamageType) 
			&& (V->DamagePerSec > 0) )
			return true;
	}
	return false;
	unguard;
}

/* Scouts are never hurt by zones (allows paths to be created in pain zones)
*/
UBOOL AScout::HurtByVolume(AActor *A)
{
	guard(APawn::HurtByVolume);

	return false;
	unguard;
}

// Stock 0x103de9d0.
int APawn::actorReachable(AActor *Other, UBOOL bKnowVisible, UBOOL bNoAnchorCheck, FLOAT MaxDistSq)
{
	guard(APawn::actorReachable);

	if ( !Other )
		return 0;

	// If goal is on the navigation network, check if it will give me reachability
	AActor *RealActor = NULL;
	if ( Other->IsA(APickup::StaticClass()) && ((APickup*)Other)->myMarker )
	{
		RealActor = Other;
		Other = ((APickup*)Other)->myMarker;
	}
	if ( !bNoAnchorCheck && Other->IsA(ANavigationPoint::StaticClass()) && (CollisionRadius <= 100.0) )
	{
		// standing on the navigation point that is the goal
		FLOAT Radius = ::Max( CollisionRadius, 48.f );
		if ( ValidAnchor() && (Anchor == Other)
			&& (Square(Anchor->Location.X - Location.X) + Square(Anchor->Location.Y - Location.Y) < Radius*Radius) )
			return 1;
	}
	if ( RealActor )
		Other = RealActor;

	FVector Dir = Other->Location - Location;
	FLOAT distsq = Dir.SizeSquared();

	if ( !GIsEditor ) 
	{
		// Use the navigation network if too far from the goal
		if( distsq > MaxDistSq ) 
			return 0;
		if ( HurtByVolume(Other) ) 
			return 0;
		if ( Other->PhysicsVolume->bWaterVolume )
		{
			if ( !bCanSwim )
				return 0;
		}
		else if ( !bCanFly && !bCanWalk )
			return 0;
	}

	//check other visible
	if ( !bKnowVisible )
	{
		FCheckResult Hit(1.f);
		FVector	ViewPoint = Location;
		ViewPoint.Z += BaseEyeHeight; //look from eyes
		GetLevel()->SingleLineCheck(Hit, this, Other->Location, ViewPoint, TRACE_World);
		if( Hit.Time!=1.f && Hit.Actor!=Other )
			return 0;
	}

	if (Other->IsA(APawn::StaticClass()))
	{
		FLOAT Threshold = CollisionRadius + ::Min(1.5f * CollisionRadius, MeleeRange) + Other->CollisionRadius;
		FLOAT Thresholdsq = Threshold * Threshold;
		if (distsq <= Thresholdsq)
			return 1;
	}
	FVector realLoc = Location;
	FVector aPoint = Other->Location; //adjust destination
	if ( GetLevel()->FarMoveActor(this, aPoint, 1) )
	{
		aPoint = Location;
		GetLevel()->FarMoveActor(this, realLoc,1,1);
	}
	return Reachable(aPoint, Other);
	unguard;
}

// Stock 0x103dedc0.
int APawn::pointReachable(FVector aPoint, int bKnowVisible, FLOAT MaxDistSq)
{
	guard(APawn::pointReachable);

	if (!GIsEditor)
	{
		FVector Dir2D = aPoint - Location;
		Dir2D.Z = 0.f;
		if (Dir2D.SizeSquared() > MaxDistSq) 
			return 0;
	}

	//check aPoint visible
	if ( !bKnowVisible )
	{
		FVector	ViewPoint = Location;
		ViewPoint.Z += BaseEyeHeight; //look from eyes
		FCheckResult Hit(1.f);
		GetLevel()->SingleLineCheck( Hit, this, aPoint, ViewPoint, TRACE_World|TRACE_StopAtFirstHit );
		if ( Hit.Actor )
			return 0;
	}

	FVector realLoc = Location;
	if ( GetLevel()->FarMoveActor(this, aPoint, 1) )
	{
		aPoint = Location; //adjust destination
		GetLevel()->FarMoveActor(this, realLoc,1,1);
	}
	return Reachable(aPoint, NULL);

	unguard;
}

/* Crouch()
*/

// Stock 0x103de7d0: a standing pawn that can crouch is tested crouched (the stance change is a test move: the
// size, the place and the stance are put back by hand).
int APawn::Reachable(FVector aPoint, AActor* GoalActor)
{
	guard(APawn::Reachable);

	UBOOL bShouldUncrouch = false;
	INT Result = 0;
	FVector OldLocation(0,0,0);
	FLOAT OldRadius = 1.f, OldHeight = 1.f, OldPrePivotZ = 0.f;
	if ( bCanCrouch && IsStanding() )
	{
		// crouch for reach test
		OldLocation = Location;
		OldRadius = CollisionRadius;
		OldHeight = CollisionHeight;
		OldPrePivotZ = PrePivot.Z;
		bShouldUncrouch = true;
		AttemptStanceChange( 2, 1 );
	}
	if ( PhysicsVolume->bWaterVolume )
		Result = swimReachable(aPoint, 0, GoalActor);
	else if ( PhysicsVolume->IsA(ALadderVolume::StaticClass()) )
		Result = ladderReachable(aPoint, 0, GoalActor);
	else if ( (Physics == PHYS_Walking) || (Physics == PHYS_Swimming) || (Physics == PHYS_Ladder) ) 
		Result = walkReachable(aPoint, 0, GoalActor);
	else if (Physics == PHYS_Flying)
		Result = flyReachable(aPoint, 0, GoalActor);

	if ( bShouldUncrouch )
	{
		//return to full height
		PrePivot.Z = OldPrePivotZ;
		GetLevel()->FarMoveActor( this, OldLocation, 1, 1 );
		SetCollisionSize( OldRadius, OldHeight );
		Stance = 1;
	}
	return Result;
	unguard;
}

/* 
	ReachedDestination()
	Return true if sufficiently close to destination.
*/
// Stock 0x103d8b50. With bCheckFinal, a move that ends at a distance from its final destination (Legend) is
// tested against that distance.
UBOOL APawn::ReachedDestination(FVector Dir, AActor* GoalActor, bool bCheckFinal)
{
	guard(APawn::ReachedDestination);

	// if crouched, Z threshold should be based on standing
	FLOAT FullHeight = ((AActor *)(GetClass()->GetDefaultObject()))->CollisionHeight;
	FLOAT UpThreshold = FullHeight + FullHeight - CollisionHeight;
	FLOAT DownThreshold = CollisionHeight;
	FLOAT Threshold = CollisionRadius;

	if ( !GoalActor )
	{
		if ( bCheckFinal && Controller && (Controller->MoveAtFinalDestinationDistance > 0.f) )
			return AtDestinationPoint( Location + Dir, Controller->MoveAtFinalDestinationDistance );
		FLOAT NavHeight = ((AActor *)(ANavigationPoint::StaticClass()->GetDefaultObject()))->CollisionHeight;
		UpThreshold += NavHeight;
		DownThreshold += NavHeight;
	}
	else
	{
		if ( bCheckFinal && Controller && (GoalActor == Controller->MoveFinalDestinationActor) && (Controller->MoveAtFinalDestinationDistance > 0.f) )
			return AtDestinationActor( Controller->MoveFinalDestinationActor, Controller->MoveAtFinalDestinationDistance );

		// Navigation points must have their center reached for efficient navigation
		if ( GoalActor->IsA(ANavigationPoint::StaticClass()) )
		{
			if ( GoalActor->IsA(ALadder::StaticClass()) )
			{
				// look at difference along ladder direction
				return ( OnLadder && (Abs(Dir | OnLadder->ClimbDir) < CollisionHeight) );
			}
			if ( GoalActor->bCollideActors && GoalActor->IsA(ATeleporter::StaticClass()) && !GIsEditor )
			{
				// must touch teleporter
				for ( INT i=0; i<GoalActor->Touching.Num(); i++ )
					if ( GoalActor->Touching(i) == this )
						return true;
				return false;
			}

			UpThreshold = ::Max<FLOAT>(UpThreshold,2.f + GoalActor->CollisionHeight - CollisionHeight + MaxStepHeight);
			DownThreshold = ::Max<FLOAT>(DownThreshold, 2.f + CollisionHeight + MaxStepHeight - GoalActor->CollisionHeight);
		}
		else if ( GoalActor->IsA(APawn::StaticClass()) )
		{
			UpThreshold = ::Max(UpThreshold,GoalActor->CollisionHeight);
			if ( GoalActor->Physics == PHYS_Falling )
				UpThreshold += 188.f;	// (stock constant; XMP: 2 * MAXJUMPHEIGHT = 192)
			DownThreshold = ::Max(DownThreshold,GoalActor->CollisionHeight);
			Threshold = CollisionRadius + ::Min(1.5f * CollisionRadius, MeleeRange) + GoalActor->CollisionRadius;
		}
		else
		{
			UpThreshold += GoalActor->CollisionHeight;
			DownThreshold += GoalActor->CollisionHeight;
			if ( GoalActor->bBlockActors || GIsEditor )
				Threshold = CollisionRadius + GoalActor->CollisionRadius;
		}
		Threshold += DestinationOffset;
	}

	FLOAT Zdiff = Dir.Z;
	Dir.Z = 0.f;
	if ( Dir.SizeSquared() > Threshold * Threshold )
		return false;

	if ( (Zdiff > 0.f) ? (Abs(Zdiff) > UpThreshold) : (Abs(Zdiff) > DownThreshold) )
	{
		if ( (Zdiff > 0.f) ? (Abs(Zdiff) > 2.f * UpThreshold) : (Abs(Zdiff) > 2.f * DownThreshold) )
			return false;

		// Check if above or below because of slope
		FCheckResult Hit(1.f);
		GetLevel()->SingleLineCheck( Hit, this, Location - FVector(0.f,0.f,6.f), Location, TRACE_World, FVector(CollisionRadius,CollisionRadius,CollisionHeight));
		if ( (Hit.Normal.Z < 0.95f) && (Hit.Normal.Z >= UCONST_MINFLOORZ) )
		{
			// check if above because of slope
			if ( (Zdiff < 0) 
				&& (Zdiff * -1.f < FullHeight + CollisionRadius * appSqrt(1.f/(Hit.Normal.Z * Hit.Normal.Z) - 1.f)) )
				return true;
			else 
			{
				// might be below because on slope
				FLOAT adjRad = (GoalActor != NULL) ? GoalActor->CollisionRadius : ANavigationPoint::StaticClass()->GetDefaultActor()->CollisionRadius; 
				if ( (CollisionRadius < adjRad) 
					&& (Zdiff < FullHeight + (adjRad + 15.f - CollisionRadius) * appSqrt(1.f/(Hit.Normal.Z * Hit.Normal.Z) - 1.f)) ) 
					return true;
			}
		}
		return false;
	}
	return true;
	unguard;
}

// Stock 0x103d8a70: within Dist of the actor on the ground plane (plus both radii for a pawn), heights overlapping.
INT APawn::AtDestinationActor( const AActor* Dest, FLOAT Dist )
{
	if ( !Dest || (Dist <= 0.f) )
		return 0;
	FVector Dir = Dest->Location - Location;
	if ( Abs(Dir.Z) <= Dest->CollisionHeight + CollisionHeight )
	{
		if ( Dest->IsA(APawn::StaticClass()) )
			Dist += Dest->CollisionRadius + CollisionRadius;
		if ( Dir.Size2D() <= Dist )
			return 1;
	}
	return 0;
}

// Stock 0x103d89e0.
INT APawn::AtDestinationPoint( const FVector& Dest, FLOAT Dist )
{
	if ( Dist <= 0.f )
		return 0;
	FVector Dir = Dest - Location;
	if ( (Abs(Dir.Z) <= CollisionHeight) && (Dir.Size2D() <= Dist) )
		return 1;
	return 0;
}

/* ladderReachable()
Pawn is on ladder. Return false if no GoalActor, else true if GoalActor is on the same ladder
Stock 0x103de6b0.
*/
int APawn::ladderReachable(FVector Dest, int reachFlags, AActor* GoalActor)
{
	guard(APawn::ladderReachable);

	if ( !OnLadder || !GoalActor || ((GoalActor->Physics != PHYS_Ladder) && !GoalActor->IsA(ALadder::StaticClass())) )
		return walkReachable(Dest, reachFlags, GoalActor);
	
	ALadder *L = Cast<ALadder>(GoalActor);
	ALadderVolume *GoalLadder = NULL;
	if ( L )
		GoalLadder = L->MyLadder;
	else
	{
		APawn *GoalPawn = GoalActor->IsAPawn() ? Cast<APawn>(GoalActor) : NULL;
		if ( GoalPawn && GoalPawn->OnLadder )
			GoalLadder = GoalPawn->OnLadder;
		else
			return walkReachable(Dest, reachFlags, GoalActor);
	}

	if ( GoalLadder == OnLadder )
		return (reachFlags | R_LADDER);
	return walkReachable(Dest, reachFlags, GoalActor);
	unguard;
}

// Stock 0x103dda80.
int APawn::flyReachable(FVector Dest, int reachFlags, AActor* GoalActor)
{
	guard(APawn::flyReachable);

	reachFlags = reachFlags | R_FLY;
	int success = 0;
	FVector OriginalPos = Location;
	FVector realVel = Velocity;
	ETestMoveResult stillmoving = TESTMOVE_Moved;
	FVector Direction = Dest - Location;
	FLOAT Movesize = ::Max(200.f, CollisionRadius);
	FLOAT MoveSizeSquared = Movesize * Movesize;
	int ticks = 100; 

	while (stillmoving != TESTMOVE_Stopped ) 
	{
		Direction = Dest - Location;
		if ( !ReachedDestination(Direction, GoalActor) )  
		{
			if ( Direction.SizeSquared() < MoveSizeSquared ) 
				stillmoving = flyMove(Direction, GoalActor, 8.f);
			else
			{
				Direction = Direction.SafeNormal();
				stillmoving = flyMove(Direction * Movesize, GoalActor, MINMOVETHRESHOLD);
			}
			if ( stillmoving == TESTMOVE_HitGoal ) //bumped into goal
			{
				stillmoving = TESTMOVE_Stopped;
				success = 1;
			}
			if ( stillmoving && PhysicsVolume->bWaterVolume )
			{
				stillmoving = TESTMOVE_Stopped;
				if ( bCanSwim && !HurtByVolume(this) )
				{
					reachFlags = swimReachable(Dest, reachFlags, GoalActor);
					success = reachFlags;
				}
			}
		}
		else
		{
			stillmoving = TESTMOVE_Stopped;
			success = 1;
		}
		ticks--;
		if (ticks < 0)
			stillmoving = TESTMOVE_Stopped;
	}

	if ( !success && GoalActor && GoalActor->IsA(AWarpZoneMarker::StaticClass()) )
		success = ( Region.Zone == ((AWarpZoneMarker *)GoalActor)->markedWarpZone );
	GetLevel()->FarMoveActor(this, OriginalPos, 1, 1); //move actor back to starting point
	Velocity = realVel;	
	if (success)
		return reachFlags;
	else
		return 0;
	unguard;
}

// Stock 0x103dba00.
int APawn::swimReachable(FVector Dest, int reachFlags, AActor* GoalActor)
{
	guard(APawn::swimReachable);

	//debugf("Swim reach to %f %f %f from %f %f %f",Dest.X,Dest.Y,Dest.Z,Location.X,Location.Y, Location.Z);
	reachFlags = reachFlags | R_SWIM;
	int success = 0;
	FVector OriginalPos = Location;
	FVector realVel = Velocity;
	ETestMoveResult stillmoving = TESTMOVE_Moved;
	FVector Direction = Dest - Location;
	FLOAT Movesize = ::Max(200.f, CollisionRadius);
	FLOAT MoveSizeSquared = Movesize * Movesize;
	int ticks = 100; 

	while ( stillmoving != TESTMOVE_Stopped ) 
	{
		Direction = Dest - Location;
		if ( !ReachedDestination(Direction,GoalActor) )  
		{
			if ( Direction.SizeSquared() < MoveSizeSquared ) 
				stillmoving = swimMove(Direction, GoalActor, 8.f);
			else
			{
				Direction = Direction.SafeNormal();
				stillmoving = swimMove(Direction * Movesize, GoalActor, MINMOVETHRESHOLD);
			}
			if ( stillmoving == TESTMOVE_HitGoal ) //bumped into goal
			{
				stillmoving = TESTMOVE_Stopped;
				success = 1;
			}
			if ( !PhysicsVolume->bWaterVolume )
			{
				stillmoving = TESTMOVE_Stopped;
				if (bCanFly)
				{
					reachFlags = flyReachable(Dest, reachFlags, GoalActor);
					success = reachFlags;
				}
				else if ( bCanWalk && (Dest.Z < Location.Z + MaxStepHeight + 54.0) )	// (stock 54.0, not HUMANHEIGHT)
				{
					FCheckResult Hit(1.f);
					GetLevel()->MoveActor(this, FVector(0,0,::Max(CollisionHeight + MaxStepHeight,Dest.Z - Location.Z)), Rotation, Hit, 1, 1);
					if (Hit.Time == 1.f)
					{
						success = flyReachable(Dest, reachFlags, GoalActor);
						reachFlags = R_WALK | (success & !R_FLY);
					}
				}
			}
			else if ( HurtByVolume(this) )
			{
				stillmoving = TESTMOVE_Stopped;
				success = 0;
			}
		}
		else
		{
			stillmoving = TESTMOVE_Stopped;
			success = 1;
		}
		ticks--;
		if (ticks < 0)
			stillmoving = TESTMOVE_Stopped;
	}

	if ( !success && GoalActor && GoalActor->IsA(AWarpZoneMarker::StaticClass()) )
		success = ( Region.Zone == ((AWarpZoneMarker *)GoalActor)->markedWarpZone );

	GetLevel()->FarMoveActor(this, OriginalPos, 1, 1); //move actor back to starting point
	Velocity = realVel;	
	if (success)
		return reachFlags;
	else
		return 0;
	unguard;
}

/*walkReachable() -
walkReachable returns 0 if Actor cannot reach dest, and 1 if it can reach dest by moving in
 straight line
 actor must remain on ground at all times
 Note that Actor is not actually moved
 Stock 0x103ddd70 (Legend: the step size depends on bCanAdjustJump and the jump distances; the jumps made on
 the way are measured and checked against the pawn's (game) or the level's (editor) limits).
*/
int APawn::walkReachable(FVector Dest, int reachFlags, AActor* GoalActor)
{
	guard(APawn::walkReachable);

	FVector OriginalPos = Location;
	FVector realVel = Velocity;
	ETestMoveResult stillmoving = TESTMOVE_Moved;
	reachFlags = reachFlags | R_WALK;
	INT success = 0;
	FLOAT Movesize = 16.f;
	FLOAT MaxUp = 0.f, MaxDown = 0.f, MaxJumpDist = 0.f;
	if ( !GIsEditor )
	{
		if ( bCanAdjustJump || (MaxJumpDownDistance >= 3.4028235e+38f) )
		{
			if ( bCanJump )
				Movesize = ::Max(128.f, CollisionRadius);
			else
				Movesize = ::Max(12.f, CollisionRadius);
		}
		else
			Movesize = 32.f;
	}

	int ticks = 100;
	FLOAT MoveSizeSquared = Movesize * Movesize;
	FCheckResult Hit(1.f);
	FVector Direction;

	while ( stillmoving == TESTMOVE_Moved )
	{
		Direction = Dest - Location;
		if ( ReachedDestination(Direction, GoalActor) )
		{
			stillmoving = TESTMOVE_Stopped;
			success = 1;
			continue;
		}
		Direction.Z = 0; //this is a 2D move
		FLOAT DistanceSquared = Direction.SizeSquared(); //2D size
		if ( DistanceSquared < MoveSizeSquared )
			stillmoving = walkMove(Direction, Hit, GoalActor, ::Min(0.5f * CollisionRadius, 8.f));
		else
		{
			Direction = Direction.SafeNormal();
			Direction *= Movesize;
			stillmoving = walkMove(Direction, Hit, GoalActor, MINMOVETHRESHOLD);
		}
		if ( stillmoving == TESTMOVE_Moved )
		{
			// a ledge under the pawn's middle makes the way a jump
			FCheckResult LedgeHit(1.f);
			FVector LedgeEnd = Location;
			LedgeEnd.Z = Location.Z + -1.f * (0.5f * CollisionHeight + MaxStepHeight + 4.0);
			GetLevel()->SingleLineCheck(LedgeHit, this, LedgeEnd, Location, TRACE_World|TRACE_StopAtFirstHit, FVector(0.5f * CollisionRadius, 0.5f * CollisionRadius, 0.5f * CollisionHeight));
			if ( LedgeHit.Time == 1.f )
				reachFlags = reachFlags | R_JUMP;
		}
		else
		{
			if ( stillmoving == TESTMOVE_HitGoal ) //bumped into goal
			{
				stillmoving = TESTMOVE_Stopped;
				success = 1;
			}
			else if ( Region.ZoneNumber == 0 )
			{
				stillmoving = TESTMOVE_Stopped;
				success = 0;
			}
			else if ( bCanFly )
			{
				stillmoving = TESTMOVE_Stopped;
				reachFlags = flyReachable(Dest, reachFlags, GoalActor);
				success = reachFlags;
			}
			if ( bCanJump && (bIsRealPlayer || !Hit.Actor || !Hit.Actor->bBlockNavigation) )
			{
				reachFlags = reachFlags | R_JUMP;
				FVector JumpStart = Location;
				if ( stillmoving == TESTMOVE_Fell )
				{
					FVector Landing = Dest;
					if ( GoalActor )
						Landing.Z = Landing.Z - GoalActor->CollisionHeight + CollisionHeight;
					stillmoving = FindBestJump(Landing);
				}
				else if ( stillmoving == TESTMOVE_Stopped )
				{
					stillmoving = FindJumpUp(Direction);
					if ( stillmoving == TESTMOVE_HitGoal ) //bumped into goal
					{
						stillmoving = TESTMOVE_Stopped;
						success = 1;
					}
				}
				FLOAT JumpDist = (Location - JumpStart).Size();
				FLOAT JumpZ = Location.Z - JumpStart.Z;
				MaxJumpDist = ::Max(MaxJumpDist, JumpDist);
				if ( JumpZ > 0.f )
					MaxUp = ::Max(MaxUp, JumpZ);
				else
					MaxDown = ::Max(MaxDown, -JumpZ);
			}
			else if ( (stillmoving == TESTMOVE_Fell) && (Movesize > MaxStepHeight) ) //try smaller
			{
				stillmoving = TESTMOVE_Moved;
				Movesize = MaxStepHeight;
			}
		}

		if ( HurtByVolume(this) )
		{
			stillmoving = TESTMOVE_Stopped;
			success = 0;
		}
		else if ( PhysicsVolume->bWaterVolume )
		{
			stillmoving = TESTMOVE_Stopped;
			if ( bCanSwim )
			{
				reachFlags = swimReachable(Dest, reachFlags, GoalActor);
				success = reachFlags;
			}
		}
		else if ( bCanClimbLadders && PhysicsVolume->IsA(ALadderVolume::StaticClass())
				&& GoalActor && (GoalActor->PhysicsVolume == PhysicsVolume) )
		{
			ALadderVolume *RealLadder = OnLadder;
			stillmoving = TESTMOVE_Stopped;
			OnLadder = Cast<ALadderVolume>(PhysicsVolume);
			success = ( Abs((Dest - Location) | OnLadder->ClimbDir) < ::Max(CollisionHeight,GoalActor->CollisionHeight) );
			OnLadder = RealLadder;
		}

		ticks--;
		if ( ticks < 0 )
		{
			debugf(NAME_DevPath, TEXT("WARNING: !!mdf (%0.3f): All ticks used up in walkReachable for %s --> %s (%0.3f,%0.3f,%0.3f --> %0.3f,%0.3f,%0.3f) -- possible performance issue?!"),
				GetLevel()->TimeSeconds, GetName(), GoalActor ? GoalActor->GetName() : TEXT(""), Location.X, Location.Y, Location.Z, Dest.X, Dest.Y, Dest.Z);
			stillmoving = TESTMOVE_Stopped;
		}
	}
	if ( !success && GoalActor && GoalActor->IsA(AWarpZoneMarker::StaticClass()) )
		success = ( Region.Zone == ((AWarpZoneMarker *)GoalActor)->markedWarpZone );

	GetLevel()->FarMoveActor(this, OriginalPos, 1, 1); //move actor back to starting point
	Velocity = realVel;
	if ( !success )
		return 0;
	if ( !GIsEditor )
	{
		if ( (MaxDown <= MaxJumpDownDistance) && (MaxUp <= MaxJumpUpDistance) && (MaxJumpDist <= MaxJumpDistance) )
			return reachFlags;
	}
	else if ( (!(reachFlags & R_FLY) || !GetLevel()->GetLevelInfo()->bPathsFilterFly)
			&& (!(reachFlags & R_SWIM) || !GetLevel()->GetLevelInfo()->bPathsFilterSwim)
			&& (MaxDown <= GetLevel()->GetLevelInfo()->PathsMaxJumpDownDistance)
			&& (MaxUp <= GetLevel()->GetLevelInfo()->PathsMaxJumpUpDistance)
			&& (MaxJumpDist <= GetLevel()->GetLevelInfo()->PathsMaxJumpDistance) )
		return reachFlags;
	return 0;
	unguard;
}

// Stock 0x103dc5e0.
ETestMoveResult APawn::FindJumpUp(FVector Direction)
{
	guard(APawn::FindJumpUp);

	FVector StartLocation = Location;
	FCheckResult Hit(1.f);
	GetLevel()->MoveActor(this, FVector(0,0,94.f - MaxStepHeight), Rotation, Hit, 1, 1);
	ETestMoveResult success = walkMove(Direction, Hit, NULL, MINMOVETHRESHOLD);

	StartLocation.Z = Location.Z;
	if ( success == TESTMOVE_Stopped )
	{
		GetLevel()->FarMoveActor(this, StartLocation, 1, 1);
		return TESTMOVE_Stopped;
	}
	GetLevel()->MoveActor(this, FVector(0,0,-94.f), Rotation, Hit, 1, 1);
	// verify walkmove didn't just step down
	StartLocation.Z = Location.Z;
	if ( (StartLocation - Location).SizeSquared() < MINMOVETHRESHOLD * MINMOVETHRESHOLD )
		return TESTMOVE_Stopped;
	return success;

	unguard;
}

/* SuggestJumpVelocity()
returns a recommended Jump velocity vector, given a desired speed in the XY direction,
a minimum Z direction velocity, and a maximum Z direction jump velocity (JumpZ) to reach
the Dest point
Stock 0x103d9180: a pawn that cannot adjust its jumps jumps straight (up, or down to a lower Dest).
*/
FVector APawn::SuggestJumpVelocity(FVector Dest, FLOAT XYSpeed, FLOAT BaseZ)
{
	guard(APawn::SuggestJumpVelocity);

	FVector SuggestedVelocity = Dest - Location;
	FLOAT DistZ = SuggestedVelocity.Z;
	SuggestedVelocity.Z = 0.f;
	FLOAT XYDist = SuggestedVelocity.Size();
	if ( (XYDist == 0.f) || (XYSpeed == 0.f) || !bCanAdjustJump )
	{
		if ( DistZ < 0.0 )
			return FVector(0.f, 0.f, -1.f * ::Max(BaseZ, JumpZ));
		return FVector(0.f, 0.f, ::Max(BaseZ, JumpZ));
	}
	SuggestedVelocity = SuggestedVelocity/XYDist;

	// check for negative gravity
	if ( PhysicsVolume->Gravity.Z >= 0.f )
		return SuggestedVelocity * XYSpeed;

	FLOAT ReachTime = XYDist/XYSpeed;
	FLOAT SuggestedZ = DistZ/ReachTime - ReachTime * PhysicsVolume->Gravity.Z * 0.5f;
	if ( (SuggestedZ < BaseZ) && (PhysicsVolume->Gravity.Z != 0.f) )
	{
		FLOAT FallTime = ::Max((FLOAT)(appSqrt(BaseZ * BaseZ + 2.f * DistZ * PhysicsVolume->Gravity.Z) - BaseZ)/PhysicsVolume->Gravity.Z, 0.05f);
		XYSpeed = ::Min(GroundSpeed, XYDist/FallTime);
		SuggestedZ = BaseZ;
	}
	SuggestedVelocity.X *= XYSpeed;
	SuggestedVelocity.Y *= XYSpeed;
	SuggestedVelocity.Z = ::Min(SuggestedZ, BaseZ + JumpZ);
	return SuggestedVelocity;

	unguard;
}

/* Find best jump from current position toward destination.  Assumes that there is no immediate
barrier.  Sets Landing to the expected Landing, and moves actor if moveActor is set
Stock 0x103dc820.
*/
ETestMoveResult APawn::FindBestJump(FVector Dest)
{
	guard(APawn::FindBestJump);

	FVector vel = SuggestJumpVelocity(Dest, GroundSpeed, 0.f);

	// Now imagine jump
	ETestMoveResult success = FallLanding(vel, MaxFallSpeed, 1);
	if ( success != TESTMOVE_Stopped )
	{
		if ( HurtByVolume(this) || (!bCanSwim && PhysicsVolume->bWaterVolume) )
			success = TESTMOVE_Stopped;
	}
	return success;
	unguard;
}

/* walkMove()
- returns 1 if move happened, zero if it didn't because of barrier, and -1
if it didn't because of ledge
Move direction must not be adjusted.
Stock 0x103d9400: a pawn that is not a real player stops at actors that block navigation.
*/
ETestMoveResult APawn::walkMove(FVector Delta, FCheckResult& Hit, AActor* GoalActor, FLOAT threshold)
{
	guard(APawn::walkMove);

	FVector StartLocation = Location;
	Delta.Z = 0.f;
	//-------------------------------------------------------------------------------------------
	//Perform the move
	FLOAT GravDir = (PhysicsVolume->Gravity.Z > 0.f) ? 1.f : -1.f;
	FVector Down = FVector(0.f, 0.f, GravDir * MaxStepHeight);
	FVector Up = Down * -1.f;

	GetLevel()->MoveActor(this, Delta, Rotation, Hit, 1, 1);
	if ( GoalActor && (Hit.Actor == GoalActor) )
		return TESTMOVE_HitGoal;
	FVector StopLocation = Location;
	if ( Hit.Time < 1.f ) //try to step up
	{
		Delta = Delta * (1.f - Hit.Time);
		if ( Hit.Actor && !bIsRealPlayer && Hit.Actor->bBlockNavigation )
			return TESTMOVE_Stopped;
		GetLevel()->MoveActor(this, Up, Rotation, Hit, 1, 1);
		GetLevel()->MoveActor(this, Delta, Rotation, Hit, 1, 1);
		if ( GoalActor && (Hit.Actor == GoalActor) )
			return TESTMOVE_HitGoal;
		GetLevel()->MoveActor(this, Down, Rotation, Hit, 1, 1);
		if ( (Hit.Time < 1.f) && (Hit.Normal.Z < UCONST_MINFLOORZ) )
		{
			//Want only good floors, else undo move
			GetLevel()->FarMoveActor(this, StopLocation, 1, 1);
			return TESTMOVE_Stopped;
		}
	}

	//drop to floor
	FVector Loc = Location;
	FLOAT DropHeight = MaxStepHeight + 2.f;
	GetLevel()->MoveActor(this, FVector(DropHeight * 0.f, DropHeight * 0.f, DropHeight * GravDir), Rotation, Hit, 1, 1);
	if ( (Hit.Time == 1.f) || (Hit.Normal.Z < UCONST_MINFLOORZ) ) //then falling
	{
		GetLevel()->FarMoveActor(this, Loc, 1, 1);
		return TESTMOVE_Fell;
	}
	if ( GoalActor && (Hit.Actor == GoalActor) )
		return TESTMOVE_HitGoal;

	//check if move successful
	if ( (Location - StartLocation).SizeSquared() < threshold * threshold )
		return TESTMOVE_Stopped;

	return TESTMOVE_Moved;
	unguard;
}

// Stock 0x103d9880.
ETestMoveResult APawn::flyMove(FVector Delta, AActor* GoalActor, FLOAT threshold)
{
	guard(APawn::flyMove);

	FVector StartLocation = Location;
	FVector Down = FVector(0,0,-1) * MaxStepHeight;
	FVector Up = -1 * Down;
	FCheckResult Hit(1.f);

	GetLevel()->MoveActor(this, Delta, Rotation, Hit, 1, 1);
	if ( GoalActor && (Hit.Actor == GoalActor) )
		return TESTMOVE_HitGoal;
	if (Hit.Time < 1.f) //try to step up
	{
		Delta = Delta * (1.f - Hit.Time);
		GetLevel()->MoveActor(this, Up, Rotation, Hit, 1, 1);
		GetLevel()->MoveActor(this, Delta, Rotation, Hit, 1, 1);
		if ( GoalActor && (Hit.Actor == GoalActor) )
			return TESTMOVE_HitGoal;
	}

	if ((Location - StartLocation).SizeSquared() < threshold * threshold)
		return TESTMOVE_Stopped;

	return TESTMOVE_Moved;
	unguard;
}

// Stock 0x103d9b20.
ETestMoveResult APawn::swimMove(FVector Delta, AActor* GoalActor, FLOAT threshold)
{
	guard(APawn::swimMove);

	FVector StartLocation = Location;
	FVector Down = FVector(0,0,-1) * MaxStepHeight;
	FVector Up = -1 * Down;
	FCheckResult Hit(1.f);

	GetLevel()->MoveActor(this, Delta, Rotation, Hit, 1, 1);
	if ( GoalActor && (Hit.Actor == GoalActor) )
		return TESTMOVE_HitGoal;
	if ( !PhysicsVolume->bWaterVolume )
	{
		FVector End = findWaterLine(StartLocation, Location);
		if (End != Location)
			GetLevel()->MoveActor(this, End - Location, Rotation, Hit, 1, 1);
		return TESTMOVE_Stopped;
	}
	else if (Hit.Time < 1.f) //try to step up
	{
		Delta = Delta * (1.f - Hit.Time);
		GetLevel()->MoveActor(this, Up, Rotation, Hit, 1, 1);
		GetLevel()->MoveActor(this, Delta, Rotation, Hit, 1, 1);
		if ( GoalActor && (Hit.Actor == GoalActor) )
			return TESTMOVE_HitGoal; //bumped into goal
	}

	if ((Location - StartLocation).SizeSquared() < threshold * threshold)
		return TESTMOVE_Stopped;

	return TESTMOVE_Moved;
	unguard;
}

/* PickWallAdjust()
Check if could jump up over obstruction (only if there is a knee height obstruction)
If so, start jump, and return current destination
Else, try to step around - return a destination 90 degrees right or left depending on traces
out and floor checks
Stock 0x103dc920 (the build 829 code: traces against all blocking actors, the jump goes away from the wall).
*/
UBOOL APawn::PickWallAdjust(FVector WallHitNormal)
{
	guard(APawn::PickWallAdjust);

	if ( (Physics == PHYS_Falling) || !Controller )
		return false;

	if ( (Physics == PHYS_Flying) || (Physics == PHYS_Swimming) )
		return Pick3DWallAdjust(WallHitNormal);

	// first pick likely dir with traces, then check with testmove
	FCheckResult Hit(1.f);
	FVector ViewPoint = Location + FVector(0.f,0.f,BaseEyeHeight);
	FVector Dir = Controller->Destination - Location;
	FLOAT zdiff = Dir.Z;
	Dir.Z = 0.f;
	FLOAT AdjustDist = 1.5f * CollisionRadius + 16.f;
	AActor *MoveTarget = ( Controller->MoveTarget ? Controller->MoveTarget->AssociatedLevelGeometry() : NULL );

	if ( (zdiff < CollisionHeight) && ((Dir | Dir) - CollisionRadius * CollisionRadius < 0) )
		return false;
	FLOAT Dist = Dir.Size();
	if ( Dist == 0.f )
		return false;
	Dir = Dir/Dist;
	GetLevel()->SingleLineCheck( Hit, this, Controller->Destination, ViewPoint, TRACE_AllBlocking|TRACE_StopAtFirstHit );
	if ( Hit.Actor != MoveTarget )
		AdjustDist += CollisionRadius;

	//look left and right
	FVector Left = FVector(Dir.Y, -1 * Dir.X, 0);
	INT bCheckRight = 0;
	FVector CheckLeft = Left * 1.4f * CollisionRadius;
	GetLevel()->SingleLineCheck(Hit, this, Controller->Destination, ViewPoint + CheckLeft, TRACE_AllBlocking|TRACE_StopAtFirstHit);
	if ( Hit.Actor != MoveTarget ) //try right
	{
		bCheckRight = 1;
		Left *= -1;
		CheckLeft *= -1;
		GetLevel()->SingleLineCheck(Hit, this, Controller->Destination, ViewPoint + CheckLeft, TRACE_AllBlocking|TRACE_StopAtFirstHit);
		if ( Hit.Actor != MoveTarget ) //neither side has visibility
			return false;
	}

	FVector Out = 14.f * Dir;
	if ( (Physics == PHYS_Walking) && bCanJump )
	{
		// try step up first
		FVector Up = FVector(0.f,0.f,94.f);
		GetLevel()->SingleLineCheck(Hit, this, Location + Up, Location, TRACE_AllBlocking, GetCylinderExtent());
		if ( Hit.Time > 0.5 )
		{
			GetLevel()->SingleLineCheck(Hit, this, Location + Up * Hit.Time + Out, Location + Up * Hit.Time, TRACE_AllBlocking|TRACE_StopAtFirstHit, GetCylinderExtent());
			if ( Hit.Time == 1.f )
			{
				Dir = -1.f * WallHitNormal;
				Dir.Z = 0.f;
				Velocity = GroundSpeed * Dir;
				Acceleration = AccelRate * Dir;
				Velocity.Z = JumpZ;
				bBlockAdjustJump = true; // don't let script adjust this jump again
				setPhysics(PHYS_Falling);
				return 1;
			}
		}
	}

	//try step left or right
	Left *= AdjustDist;
	GetLevel()->SingleLineCheck(Hit, this, Location + Left, Location, TRACE_AllBlocking|TRACE_StopAtFirstHit, GetCylinderExtent());
	if (Hit.Time == 1.f)
	{
		GetLevel()->SingleLineCheck(Hit, this, Location + Left + Out, Location + Left, TRACE_AllBlocking|TRACE_StopAtFirstHit, GetCylinderExtent());
		if (Hit.Time == 1.f)
		{
			Controller->SetAdjustLocation(Location + Left);
			return true;
		}
	}

	if ( !bCheckRight ) // if didn't already try right, now try it
	{
		CheckLeft *= -1;
		GetLevel()->SingleLineCheck(Hit, this, Controller->Destination, ViewPoint + CheckLeft, TRACE_AllBlocking|TRACE_StopAtFirstHit);
		if ( Hit.Time < 1.f )
			return false;
		Left *= -1;
		GetLevel()->SingleLineCheck(Hit, this, Location + Left, Location, TRACE_AllBlocking|TRACE_StopAtFirstHit, GetCylinderExtent());
		if (Hit.Time == 1.f)
		{
			GetLevel()->SingleLineCheck(Hit, this, Location + Left + Out, Location + Left, TRACE_AllBlocking|TRACE_StopAtFirstHit, GetCylinderExtent());
			if (Hit.Time == 1.f)
			{
				Controller->SetAdjustLocation(Location + Left);
				return true;
			}
		}
	}
	return false;
	unguard;
}

/* Pick3DWallAdjust()
pick wall adjust when swimming or flying
Stock 0x103d9e80.
*/
UBOOL APawn::Pick3DWallAdjust(FVector WallHitNormal)
{
	guard(APawn::Pick3DWallAdjust);

	// first pick likely dir with traces, then check with testmove
	FCheckResult Hit(1.f);
	FVector ViewPoint = Location + FVector(0.f,0.f,BaseEyeHeight);
	FVector Dir = Controller->Destination - Location;
	FLOAT zdiff = Dir.Z;
	Dir.Z = 0.f;
	FLOAT AdjustDist = 1.5f * CollisionRadius + 16.f;
	AActor *MoveTarget = ( Controller->MoveTarget ? Controller->MoveTarget->AssociatedLevelGeometry() : NULL );

	int bCheckUp = 0;
	if ( zdiff < CollisionHeight )
	{
		if ( (Dir | Dir) - CollisionRadius * CollisionRadius < 0 )
			return false;
		if ( Dir.SizeSquared() < 4 * CollisionHeight * CollisionHeight )
		{
			FVector Up = FVector(0,0,CollisionHeight);
			bCheckUp = 1;
			if ( Location.Z < Controller->Destination.Z )
			{
				bCheckUp = -1;
				Up *= -1;
			}
			GetLevel()->SingleLineCheck(Hit, this, Location + Up, Location, TRACE_World|TRACE_StopAtFirstHit, GetCylinderExtent());
			if (Hit.Time == 1.f)
			{
				FVector ShortDir = Dir.SafeNormal();
				ShortDir *= CollisionRadius;
				GetLevel()->SingleLineCheck(Hit, this, Location + Up + ShortDir, Location + Up, TRACE_World|TRACE_StopAtFirstHit, GetCylinderExtent());
				if (Hit.Time == 1.f)
				{
					Controller->SetAdjustLocation(Location + Up);
					return true;
				}
			}
		}
	}

	FLOAT Dist = Dir.Size();
	if ( Dist == 0.f )
		return false;
	Dir = Dir/Dist;
	GetLevel()->SingleLineCheck( Hit, this, Controller->Destination, ViewPoint, TRACE_World|TRACE_StopAtFirstHit );
	if ( (Hit.Actor != MoveTarget) && (zdiff > 0) )
	{
		FVector Up = FVector(0,0, CollisionHeight);
		GetLevel()->SingleLineCheck(Hit, this, Location + 2 * Up, Location, TRACE_World|TRACE_StopAtFirstHit, GetCylinderExtent());
		if (Hit.Time == 1.f)
		{
			Controller->SetAdjustLocation(Location + Up);
			return true;
		}
	}

	//look left and right
	FVector Left = FVector(Dir.Y, -1 * Dir.X, 0);
	INT bCheckRight = 0;
	FVector CheckLeft = Left * 1.4f * CollisionRadius;
	GetLevel()->SingleLineCheck(Hit, this, Controller->Destination, ViewPoint + CheckLeft, TRACE_World|TRACE_StopAtFirstHit); 
	if ( Hit.Actor != MoveTarget ) //try right
	{
		bCheckRight = 1;
		Left *= -1;
		CheckLeft *= -1;
		GetLevel()->SingleLineCheck(Hit, this, Controller->Destination, ViewPoint + CheckLeft, TRACE_World|TRACE_StopAtFirstHit); 
	}

	if ( Hit.Actor != MoveTarget ) //neither side has visibility
		return false;

	FVector Out = 14.f * Dir;

	//try step left or right
	Left *= AdjustDist;
	GetLevel()->SingleLineCheck(Hit, this, Location + Left, Location, TRACE_World|TRACE_StopAtFirstHit, GetCylinderExtent());
	if (Hit.Time == 1.f)
	{
		GetLevel()->SingleLineCheck(Hit, this, Location + Left + Out, Location + Left, TRACE_World|TRACE_StopAtFirstHit, GetCylinderExtent());
		if (Hit.Time == 1.f)
		{
			Controller->SetAdjustLocation(Location + Left);
			return true;
		}
	}
	
	if ( !bCheckRight ) // if didn't already try right, now try it
	{
		CheckLeft *= -1;
		GetLevel()->SingleLineCheck(Hit, this, Controller->Destination, ViewPoint + CheckLeft, TRACE_World|TRACE_StopAtFirstHit); 
		if ( Hit.Time < 1.f )
			return false;
		Left *= -1;
		GetLevel()->SingleLineCheck(Hit, this, Location + Left, Location, TRACE_World|TRACE_StopAtFirstHit, GetCylinderExtent());
		if (Hit.Time == 1.f)
		{
			GetLevel()->SingleLineCheck(Hit, this, Location + Left + Out, Location + Left, TRACE_World|TRACE_StopAtFirstHit, GetCylinderExtent());
			if (Hit.Time == 1.f)
			{
				Controller->SetAdjustLocation(Location + Left);
				return true;
			}
		}
	}

	//try adjust up or down if swimming or flying
	FVector Up = FVector(0,0,CollisionHeight);

	if ( bCheckUp != 1 )
	{
		GetLevel()->SingleLineCheck(Hit, this, Location + Up, Location, TRACE_World|TRACE_StopAtFirstHit, GetCylinderExtent());
		if (Hit.Time == 1.f)
		{
			GetLevel()->SingleLineCheck(Hit, this, Location + Up + Out, Location + Up, TRACE_World|TRACE_StopAtFirstHit, GetCylinderExtent());
			if (Hit.Time == 1.f)
			{
				Controller->SetAdjustLocation(Location + Up);
				return true;
			}
		}
	}

	if ( bCheckUp != -1 )
	{
		Up *= -1; //try adjusting down
		GetLevel()->SingleLineCheck(Hit, this, Location + Up, Location, TRACE_World|TRACE_StopAtFirstHit, GetCylinderExtent());
		if (Hit.Time == 1.f)
		{
			GetLevel()->SingleLineCheck(Hit, this, Location + Up + Out, Location + Up, TRACE_World|TRACE_StopAtFirstHit, GetCylinderExtent());
			if (Hit.Time == 1.f)
			{
				Controller->SetAdjustLocation(Location + Up);
				return true;
			}
		}
	}

	return false;
	unguard;
}

// Stock 0x103d7a20.
int APawn::calcMoveFlags()
{
	guardSlow(APawn::calcMoveFlags);
	return ( bCanWalk * R_WALK + bCanFly * R_FLY + bCanSwim * R_SWIM + bCanJump * R_JUMP 
			+ bCanOpenDoors * R_DOOR + bCanDoSpecial * R_SPECIAL + bCanClimbLadders * R_LADDER ); 
	unguardSlow;
}

/*-----------------------------------------------------------------------------
	Networking functions.
-----------------------------------------------------------------------------*/

// Stock 0x103d7a70.
FLOAT APawn::GetNetPriority( AActor* Sent, FLOAT Time, FLOAT Lag )
{
	guard(APawn::GetNetPriority);
	if
	(	Controller
	&&	Controller->bIsPlayer
	&&	Sent
	&&	!Sent->bNetOwner
	&&	Weapon==((APawn*)Sent)->Weapon
	&&  Sent->bHidden==bHidden
	&&	Physics==PHYS_Walking )
	{
		FLOAT LocationError = ((Sent->Location+(Time+0.5f*Lag)*Sent->Velocity) - (Location+0.5f*Lag*Velocity)).Size();
		// Note: Lags and surges in position occur for other players because of
		// ServerMove/ClientAdjustPosition temporal wobble.
		Time = Time*0.5f + 2.f*LocationError / GroundSpeed;
	}
	return NetPriority * Time;
	unguard;
}

/* ZeroMovementAlpha()
Used by UpdateMovementAnimation() for zeroing out specified groups of channels
*/
void APawn::ZeroMovementAlpha(INT iStart, INT iEnd, FLOAT StepSize)
{
	guard(APawn::ZeroMovementAlpha);

	USkeletalMeshInstance *SkMeshInstance = Cast<USkeletalMeshInstance>(MeshInstance);
	UBOOL bZeroMovementAlpha = true;

	// blend alphas to zero 
	for ( INT i=iStart; i<iEnd; i++ )
		if ( SkMeshInstance->GetBlendAlpha(i) > 0.f )
		{
			bZeroMovementAlpha = false;
			SkMeshInstance->UpdateBlendAlpha(i,0.f,StepSize);
		}

	// if all are zero, stop movement animation
	if ( bZeroMovementAlpha )
		for ( INT i=iStart; i<iEnd; i++ )
		{
			SkMeshInstance->SetAnimRate(i, 0.f);
			SkMeshInstance->SetAnimFrame(i, 0.f);
		}
	unguard;
}

/* UpdateMovementAnimation()
When bPhysicsAnimUpdate is true, movement animations are smoothly blended based on the 
current physics status of the pawn.  Scripts set up an array of movement animations to 
use based on the current movement mode.  This code also executes for pawns on network clients,
resulting in good quality animations on the client without any animation property replication.
Stock 0x103dd470 (the code of build 829: no script notifications, the rates come from MovementAnimRate).
*/ 
#define RIGHTTURNCHANNEL 2
#define LEFTTURNCHANNEL 3
#define FIRSTMOVEMENTCHANNEL 4
void APawn::UpdateMovementAnimation(FLOAT DeltaSeconds)
{
	guard(APawn::UpdateMovementAnimation);

	// no movement animation blending on dedicated server
	if ( Level->NetMode == NM_DedicatedServer )
		return;

	Mesh->MeshGetInstance(this);
	USkeletalMeshInstance *SkMeshInstance = Cast<USkeletalMeshInstance>(MeshInstance);
	if ( !SkMeshInstance )
		return;

	if ( !bInitializeAnimation )
	{
		// get movement animation channels playing anims with zero alpha
		bInitializeAnimation = true;
		PlayAnim(RIGHTTURNCHANNEL,TurnRightAnim,1.f,0.1f,true);
		PlayAnim(LEFTTURNCHANNEL,TurnLeftAnim,1.f,0.1f,true);
		for ( INT i=FIRSTMOVEMENTCHANNEL; i<FIRSTMOVEMENTCHANNEL+4; i++ )
			PlayAnim(i,MovementAnims[i-FIRSTMOVEMENTCHANNEL],1.f,0.1f,true); 
		for ( INT i=RIGHTTURNCHANNEL; i<FIRSTMOVEMENTCHANNEL+8; i++ )
		{
			SkMeshInstance->EnableChannelNotify(i,false);
			SkMeshInstance->SetBlendAlpha(i,0.f);
		}
		SkMeshInstance->EnableChannelNotify(FIRSTMOVEMENTCHANNEL,true);
	}

	FLOAT StepSize = DeltaSeconds/BlendChangeTime;

	if ( bTearOff )
	{
		ZeroMovementAlpha(RIGHTTURNCHANNEL,FIRSTMOVEMENTCHANNEL+8,StepSize);
		return;
	}

	OldPhysics = Physics;
	bWasOnGround = (Physics == PHYS_Walking);

	if ( (Physics == PHYS_Falling) || (MovementBlendStartTime > Level->TimeSeconds) )
		ZeroMovementAlpha(RIGHTTURNCHANNEL,FIRSTMOVEMENTCHANNEL+8,StepSize);
	else if ( Acceleration.IsZero() )
	{
		ZeroMovementAlpha(FIRSTMOVEMENTCHANNEL, FIRSTMOVEMENTCHANNEL+8,StepSize);

		// play turning in place animation if needed
		Rotation.Yaw = Rotation.Yaw & 65535;
		FLOAT Yaw = (FLOAT)Rotation.Yaw;
		if ( Yaw - OldRotYaw > 32768.f )
			OldRotYaw += 65536.f;
		else if ( OldRotYaw - Yaw > 32768.f )
			OldRotYaw -= 65536.f;

		if ( (Physics == PHYS_Walking) && (Role > ROLE_SimulatedProxy) ) 
		{
			FLOAT TurnRate = (Yaw - OldRotYaw)/DeltaSeconds;
			UBOOL bTurningRight = ( TurnRate > 1000.f );
			UBOOL bTurningLeft = ( TurnRate < -1000.f );
			if ( bTurningRight )
			{
				SkMeshInstance->SetAnimSequence(RIGHTTURNCHANNEL,TurnRightAnim);
				SkMeshInstance->UpdateBlendAlpha(RIGHTTURNCHANNEL,1.f,StepSize);
				SkMeshInstance->SetAnimRate(RIGHTTURNCHANNEL,Abs(TurnRate)/16384.f);
			}
			else
				ZeroMovementAlpha(RIGHTTURNCHANNEL,RIGHTTURNCHANNEL+1,StepSize);

			if ( bTurningLeft )
			{
				SkMeshInstance->SetAnimSequence(LEFTTURNCHANNEL,TurnLeftAnim);
				SkMeshInstance->UpdateBlendAlpha(LEFTTURNCHANNEL,1.f,StepSize);
				SkMeshInstance->SetAnimRate(LEFTTURNCHANNEL,Abs(TurnRate)/16384.f);
			}
			else
				ZeroMovementAlpha(LEFTTURNCHANNEL,LEFTTURNCHANNEL+1,StepSize);
		}
		if ( OldRotYaw != (FLOAT)Rotation.Yaw )
			OldRotYaw = (FLOAT)Rotation.Yaw;
	}
	else
	{
		// zero turning in place
		ZeroMovementAlpha(RIGHTTURNCHANNEL,LEFTTURNCHANNEL+1,StepSize);

		FVector LookDir = Rotation.Vector();
		if ( Physics == PHYS_Walking )
			LookDir.Z = 0.f;
		else if ( (Physics == PHYS_Ladder) && OnLadder )
			LookDir = OnLadder->ClimbDir;

		// determine desired alphas for 4 movement directions
		LookDir = LookDir.SafeNormal();
		FVector AccelDir = Acceleration.SafeNormal();
		FVector LeftDir = LookDir ^ FVector(0.f,0.f,1.f);
		LeftDir = LeftDir.SafeNormal();
		FLOAT ForwardPct = (LookDir | AccelDir);
		FLOAT LeftPct = (LeftDir | AccelDir);
		FLOAT ForwardPctSq = ForwardPct * ForwardPct;
		FLOAT LeftPctSq = LeftPct * LeftPct;

		// the rate between the rates of the two directions in use
		FLOAT ForwardShare = ForwardPctSq / (LeftPctSq + ForwardPctSq);
		FLOAT ForwardRate = (ForwardPct >= 0.f) ? MovementAnimRate[0] : MovementAnimRate[2];
		FLOAT LeftRate    = (LeftPct >= 0.f)    ? MovementAnimRate[1] : MovementAnimRate[3];
		FLOAT BlendedMovementAnimRate = (1.f - ForwardShare) * LeftRate + ForwardShare * ForwardRate;

		// blend between changes in animation set
		// note that this won't look perfect for multiple quick changes
		for ( INT i=FIRSTMOVEMENTCHANNEL; i<FIRSTMOVEMENTCHANNEL+4; i++ )
			if ( MovementAnims[i-FIRSTMOVEMENTCHANNEL] != SkMeshInstance->GetAnimSequence(i) )
			{
				SkMeshInstance->CopyAnimation(i,i+4);
				SkMeshInstance->SetAnimSequence(i,MovementAnims[i-FIRSTMOVEMENTCHANNEL]);
			}

		// update blending
		if ( ForwardPct >= 0.f )
		{
			SkMeshInstance->UpdateBlendAlpha(FIRSTMOVEMENTCHANNEL,ForwardPctSq,StepSize);
			SkMeshInstance->UpdateBlendAlpha(FIRSTMOVEMENTCHANNEL+2,0.f,StepSize);
		}
		else
		{
			SkMeshInstance->UpdateBlendAlpha(FIRSTMOVEMENTCHANNEL,0.f,StepSize);
			SkMeshInstance->UpdateBlendAlpha(FIRSTMOVEMENTCHANNEL+2,ForwardPctSq,StepSize);
		}
		if ( LeftPct >= 0.f )
		{
			SkMeshInstance->UpdateBlendAlpha(FIRSTMOVEMENTCHANNEL+1,LeftPctSq,StepSize);
			SkMeshInstance->UpdateBlendAlpha(FIRSTMOVEMENTCHANNEL+3,0.f,StepSize);
		}
		else
		{
			SkMeshInstance->UpdateBlendAlpha(FIRSTMOVEMENTCHANNEL+1,0.f,StepSize);
			SkMeshInstance->UpdateBlendAlpha(FIRSTMOVEMENTCHANNEL+3,LeftPctSq,StepSize);
		}
		for ( INT i=FIRSTMOVEMENTCHANNEL+4; i<FIRSTMOVEMENTCHANNEL+8; i++ )
			SkMeshInstance->UpdateBlendAlpha(i,0.f,StepSize);

		// synchronize animation frame and rate
		for ( INT i=FIRSTMOVEMENTCHANNEL; i<FIRSTMOVEMENTCHANNEL+8; i++ )
			SkMeshInstance->SetAnimRate(i,BlendedMovementAnimRate);
		for ( INT i=FIRSTMOVEMENTCHANNEL+1; i<FIRSTMOVEMENTCHANNEL+8; i++ )
			SkMeshInstance->SetAnimFrame(i,SkMeshInstance->GetAnimFrame(FIRSTMOVEMENTCHANNEL));
	}
	unguard;
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/


// Stock 0x103d7440: the controller's aim, or the pawn's rotation.
FRotator APawn::GetAimRotation()
{
	guard(APawn::GetAimRotation);
	if( !Controller )
		return Rotation;
	return Controller->GetAimRotation();
	unguard;
}

// Stock 0x103d7480.
void APawn::execGetAimRotation( FFrame& Stack, RESULT_DECL )
{
	guard(APawn::execGetAimRotation);
	P_FINISH;
	*(FRotator*)Result = GetAimRotation();
	unguardexec;
}

// Stock 0x103d7570.
INT APawn::GetTeam()
{
	if( PlayerReplicationInfo && PlayerReplicationInfo->Team )
		return PlayerReplicationInfo->Team->TeamIndex;
	return TeamNumber;
}

// Stock 0x103d7960.
void APawn::execGetTeam( FFrame& Stack, RESULT_DECL )
{
	guard(APawn::execGetTeam);
	P_FINISH;
	*(INT*)Result = GetTeam();
	unguardexec;
}

// Stock 0x103d77d0: friends; with bIgnoreAmbientClasses neutral pawns count as friends too.
void APawn::execSameTeam( FFrame& Stack, RESULT_DECL )
{
	guard(APawn::execSameTeam);
	P_GET_OBJECT(APawn,Other);
	P_GET_UBOOL_OPTX(bIgnoreAmbientClasses,0);
	P_GET_UBOOL_OPTX(bIgnoreFriendlyToPlayerTeam,0);
	P_FINISH;
	INT Compare = CompareTeams( Other, -1, bIgnoreFriendlyToPlayerTeam );
	if( Compare == 0 && bIgnoreAmbientClasses )
		Compare = 1;
	*(DWORD*)Result = (Compare == 1);
	unguardexec;
}

// Stock 0x103d8650: whether a cylinder of Radius and Height fits where the pawn stands: a sweep of it up (or
// down) by ZOffset, and when it is wider than the pawn, lines out to Radius in eight directions.
INT APawn::ShouldFit( FLOAT Radius, FLOAT Height, FLOAT ZOffset )
{
	// Stock 0x105c9358.
	static FVector Directions[8] =
	{
		FVector( 0.f,    1.f,    0.f ),
		FVector( 1.f,    0.f,    0.f ),
		FVector( 0.f,   -1.f,    0.f ),
		FVector(-1.f,    0.f,    0.f ),
		FVector( 0.707f, 0.707f, 0.f ),
		FVector( 0.707f,-0.707f, 0.f ),
		FVector(-0.707f, 0.707f, 0.f ),
		FVector(-0.707f,-0.707f, 0.f ),
	};
	if( Radius > CollisionRadius || Height > CollisionHeight )
	{
		FCheckResult Hit(1.f);
		XLevel->SingleLineCheck( Hit, this, FVector(Location.X, Location.Y, Location.Z + ZOffset), Location, TRACE_World, FVector(Radius, Radius, Height) );
		if( Hit.Time < 1.f )
			return 0;
		if( Radius > CollisionRadius )
		{
			for( INT i=0; i<8; i++ )
			{
				XLevel->SingleLineCheck( Hit, this, Location + Directions[i]*Radius, Location, TRACE_World, FVector(0.f,0.f,0.f) );
				if( Hit.Time < 1.f )
					return 0;
			}
		}
	}
	return 1;
}

// Stock 0x103d75a0: 1 friends, 0 neutral, -1 enemies. Team 0 is the player's (pawns bFriendlyToPlayerTeam are
// its friends unless bStrict), 100 is everybody's enemy, 101 the enemy of its own default team, 102 of its own
// class, 85 friends with its relatives; OtherTeam < 0 takes the other pawn's team.
INT APawn::CompareTeams( APawn* Other, INT OtherTeam, INT bStrict )
{
	guard(APawn::CompareTeams);
	INT MyTeam = GetTeam();
	if( !bStrict && MyTeam == 0 )
	{
		if( Other && Other->bFriendlyToPlayerTeam )
			return 1;
	}
	else if( MyTeam == 100 && Other->Controller && !Other->bAmbientCreature )
		return -1;
	if( OtherTeam < 0 )
	{
		OtherTeam = MyTeam;
		if( Other )
			OtherTeam = Other->GetTeam();
	}
	if( !bStrict && OtherTeam == 0 && bFriendlyToPlayerTeam )
		return 1;
	if( MyTeam == 101 )
	{
		INT DefaultTeam = (PlayerReplicationInfo && PlayerReplicationInfo->Team)
			? ((ATeamInfo*)PlayerReplicationInfo->Team->GetClass()->GetDefaultObject())->TeamIndex
			: ((APawn*)GetClass()->GetDefaultObject())->TeamNumber;
		if( DefaultTeam == OtherTeam )
			return -1;
	}
	else if( MyTeam == 102 )
	{
		if( !Other || GetClass() == Other->GetClass() )
			return -1;
	}
	else if( MyTeam == 85 )
	{
		if( OtherTeam != 85 )
			return -1;
		if( !Other )
			return 0;
		return (GetClass()->IsChildOf(Other->GetClass()) || Other->GetClass()->IsChildOf(GetClass())) ? 1 : 0;
	}
	return (MyTeam == OtherTeam) ? 1 : -1;
	unguard;
}

// Stock 0x103d7200: whether the pawn's jumps limit where it can go.
INT APawn::ConstrainedReachability()
{
	return !( bCanAdjustJump && MaxJumpDownDistance >= 3.4028235e+38f && MaxJumpUpDistance >= 3.4028235e+38f && MaxJumpDistance >= 3.4028235e+38f );
}

// Stock 0x103d7280.
void APawn::ClearReachabilityConstraints()
{
	bCanAdjustJump = 1;
	MaxJumpDownDistance = 3.4028235e+38f;
	MaxJumpUpDistance = 3.4028235e+38f;
	MaxJumpDistance = 3.4028235e+38f;
}

// Stock 0x103d7250.
void APawn::SaveReachabilityConstraints( ConstrainedReachabilityT& Saved ) const
{
	Saved.bCanAdjustJump      = bCanAdjustJump;
	Saved.MaxJumpDownDistance = MaxJumpDownDistance;
	Saved.MaxJumpUpDistance   = MaxJumpUpDistance;
	Saved.MaxJumpDistance     = MaxJumpDistance;
}

// Stock 0x103d72b0.
void APawn::RestoreReachabilityConstraints( const ConstrainedReachabilityT& Saved )
{
	bCanAdjustJump      = Saved.bCanAdjustJump;
	MaxJumpDownDistance = Saved.MaxJumpDownDistance;
	MaxJumpUpDistance   = Saved.MaxJumpUpDistance;
	MaxJumpDistance     = Saved.MaxJumpDistance;
}

// Stock 0x10359c70: empty (the Karma glue of the retail build has no body; the linker folded it with others).
void APawn::KarmaPhysFlying( FLOAT DeltaTime )
{
}

// (Stock: AAIController's, 0x103d7c10 / 0x103d7c40, which the pawn's table shares.)
void APawn::ClockScriptCycles()
{
	if( GScriptEntryTag > 0 )
		clock(GetLevel()->PCNPCScriptCycles);
}
void APawn::UnClockScriptCycles()
{
	if( GScriptEntryTag > 0 )
		unclock(GetLevel()->PCNPCScriptCycles);
}

// Stock 0x103d8820: the new stance's cylinder (standing: the class default), if it fits; the mesh stays on
// the floor. A test change only moves the pawn.
void APawn::AttemptStanceChange( BYTE NewStance, INT bTest )
{
	guard(APawn::AttemptStanceChange);
	if( Stance == NewStance )
		return;
	FLOAT NewRadius, NewHeight;
	if( NewStance == 1 )
	{
		NewRadius = GetClass()->GetDefaultActor()->CollisionRadius;
		NewHeight = GetClass()->GetDefaultActor()->CollisionHeight;
	}
	else if( NewStance == 2 )
	{
		NewRadius = CrouchRadius;
		NewHeight = CrouchHeight;
	}
	else if( NewStance == 3 )
	{
		NewRadius = ProneRadius;
		NewHeight = ProneHeight;
	}
	else
	{
		GLog->Logf( TEXT("WARNING: invalid stance in AttemptStanceChange") );
		return;
	}
	FLOAT HeightAdjust = NewHeight - CollisionHeight;
	if( !ShouldFit( NewRadius, NewHeight, HeightAdjust ) )
		return;
	PrePivot.Z -= HeightAdjust;
	SetCollisionSize( NewRadius, NewHeight );
	GetLevel()->FarMoveActor( this, FVector(Location.X, Location.Y, Location.Z + HeightAdjust), bTest, 0, 0 );
	if( !bTest )
	{
		bNetDirty = true;
		eventNotifyStanceChange( NewStance, HeightAdjust );
		Stance = NewStance;
	}
	unguard;
}
