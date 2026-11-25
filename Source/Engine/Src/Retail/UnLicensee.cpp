/*=============================================================================
	UnLicensee.cpp: the retail Unreal II's licensee pawn and controller
	(ALicenseePawn, ALicenseeController, Legend's): mantling - a pawn that
	jumps or falls at a ledge it can reach with its hands pulls itself up.
	Written from the stock Engine.dll (0x103bae60 to 0x103bc556); each
	function names its stock address.
=============================================================================*/

#include "EnginePrivate.h"
#include "FLineManager.h"

IMPLEMENT_CLASS(ALicenseePawn);
IMPLEMENT_CLASS(ALicenseeController);

// Stock 0x105c933c: the line list of the mantle checks' debug arrows (MantleDebugLevel).
static INT GRetailMantleLineList = -1;

// The stock code's debug test: the debug level and a controller that is trying to mantle.
#define MANTLE_DEBUG(Level) (MantleDebugLevel >= (Level) && LController && LController->TryingToMantle())

/*-----------------------------------------------------------------------------
	ALicenseeController.
-----------------------------------------------------------------------------*/

// Stock 0x10302220 (one body, return 0, for several functions): only players mantle.
INT ALicenseeController::TryingToMantle()
{
	return 0;
}

/*-----------------------------------------------------------------------------
	ALicenseePawn.
-----------------------------------------------------------------------------*/

// Stock 0x103bada0 (registers in, no name): an arrow of a ledge test, blue a reach found, green a catch found,
// white a reach not found, red a catch not found.
static void DrawMantleTrace( UBOOL bFound, UBOOL bReach, const FVector& Start, const FVector& End )
{
	FPlane Color;
	if( bFound )
		Color = bReach ? FPlane(0.f,0.f,1.f,0.f) : FPlane(0.f,1.f,0.f,0.f);
	else
		Color = bReach ? FPlane(1.f,1.f,1.f,0.f) : FPlane(1.f,0.f,0.f,0.f);
	FLineManager::GetInstance()->AddArrow( GRetailMantleLineList, Start, End, Color, Color, 0.f, 2.f, 8.f );
}

// Stock 0x103bae60: where the hands are (MantleHandsUpwardReach over the top of the pawn) and the direction
// they reach in (the heading, flat).
void ALicenseePawn::GetBaseHandsInfo( const FVector& InLocation, const FRotator& InRotation, FVector& HandsLocation, FVector& HandsDir )
{
	HandsLocation = InLocation;
	HandsLocation.Z += MantleHandsUpwardReach + CollisionHeight;
	HandsDir = InRotation.Vector();
	HandsDir.Z = 0.f;
	HandsDir.Normalize();
}

// Stock 0x103baed0: a mantling pawn does not walk.
INT ALicenseePawn::IsPawnWalking()
{
	if( !bMantling && APawn::IsPawnWalking() )
		return 1;
	return 0;
}

// Stock 0x103baef0: the pawn flies up to the ledge hit. (The stock debug line has a %s more than it passes.)
void ALicenseePawn::MantleBegin( const FCheckResult& Hit, INT bStanding )
{
	MantleDestination = Hit.Location;
	MantleDestination.Z += CollisionHeight + 5.f;
	MantleHeight = bStanding ? Hit.Location.Z - (Location.Z - CollisionHeight) : 9999.f;
	if( MantleDebugLevel >= 2 )
		appTracef( NAME_TR_Temp2, NULL, TEXT("Mantle begin (bStanding: %d) (hit: %s ledge height: %f units (%f, HitFloor Actor: %s)"),
			bStanding, Hit.Actor->GetName(), MantleHeight, Hit.Location.Z );
	bMantling = 1;
	setPhysics( PHYS_Flying, NULL, FVector(0.f,0.f,1.f) );
	LController->eventMantleBegin();
}

// Stock 0x103bb010.
void ALicenseePawn::MantleEnd()
{
	if( MANTLE_DEBUG(2) )
		appTracef( NAME_TR_Temp2, NULL, TEXT("MantleEnd") );
	bMantling = 0;
	if( Physics == PHYS_Flying )
	{
		if( MANTLE_DEBUG(2) )
			appTracef( NAME_TR_Temp2, NULL, TEXT("MantleEnd setting physics to PHYS_Falling") );
		setPhysics( PHYS_Falling, NULL, FVector(0.f,0.f,1.f) );
	}
	if( LController )
		LController->eventMantleEnd();
}

// Stock 0x103bb100: whether the pawn fits at Dest; it stays where it was.
INT ALicenseePawn::ActorFits( const FVector& Dest )
{
	FVector OldLocation = Location;
	INT bFits = 0;
	if( XLevel->FarMoveActor( this, Dest, 1, 0, 0 ) )
		bFits = 1;
	else if( MANTLE_DEBUG(3) )
		appTracef( NAME_TR_Temp2, NULL, TEXT("Couldn't set location to mantle location") );
	if( !XLevel->FarMoveActor( this, OldLocation, 1, 1, 0 ) )
		GLog->Logf( NAME_Warning, TEXT("ALicenseePawn::ActorFits -- couldn't restore pre-mantle test location!") );
	return bFits;
}

// Stock 0x103bb1f0: a trace from Start to End that hits a mantleable floor: the level, terrain or a blocking
// actor with bCanMantle, flat enough (MantleMinHitNormalDeltaZ).
INT ALicenseePawn::FindMantleSpot( FCheckResult& Hit, const FVector& Start, const FVector& End )
{
	XLevel->SingleLineCheck( Hit, NULL, End, Start, TRACE_ProjTargets, FVector(0.f,0.f,0.f) );
	if( MANTLE_DEBUG(3) )
		appTracef( NAME_TR_Temp2, NULL, TEXT("Hit Actor: %s (Normal.Z: %f)"),
			Hit.Actor ? Hit.Actor->GetName() : TEXT("None"), Hit.Actor ? (DOUBLE)Hit.Normal.Z : 0.0 );
	AActor* HitActor = Hit.Actor;
	if
	(	HitActor
	&&	HitActor->bCanMantle
	&&	HitActor != this
	&&	(HitActor->IsA(ALevelInfo::StaticClass()) || HitActor->IsA(ATerrainInfo::StaticClass()) || HitActor->bBlockActors || HitActor->bBlockPlayers)
	&&	Hit.Normal.Z >= MantleMinHitNormalDeltaZ
	)
		return 1;
	return 0;
}

// Stock 0x103bb330: the flight up to a ledge, which ends when the pawn is there, too high or stuck, or no
// longer wants to mantle.
void ALicenseePawn::physFlying( FLOAT DeltaTime, INT Iterations )
{
	if( !bMantling )
	{
		APawn::physFlying( DeltaTime, Iterations );
		return;
	}
	if( !LController || !LController->TryingToMantle() )
	{
		if( MANTLE_DEBUG(2) )
			appTracef( NAME_TR_Temp2, NULL, TEXT("mantle end because player no longer trying to mantle") );
		MantleEnd();
		return;
	}
	FVector OldLocation = Location;
	APawn::physFlying( DeltaTime, Iterations );
	if( !(MantleDestination.Z <= Location.Z && (Location - MantleDestination).Size2D() < 5.f) )
	{
		if( Location.Z - MantleDestination.Z <= CollisionRadius && (Location - OldLocation).Size() >= 0.001 )
			return;
	}
	if( MANTLE_DEBUG(2) )
	{
		const TCHAR* Why;
		if( (Location - OldLocation).Size() < 0.001 )
			Why = TEXT("mantle end because stuck");
		else if( Location.Z - MantleDestination.Z <= CollisionRadius )
			Why = TEXT("mantle end because destination reached");
		else
			Why = TEXT("mantle end because got too high!");
		appTracef( NAME_TR_Temp2, NULL, Why );
	}
	NextCheckMantleTime = XLevel->TimeSeconds + 1.f;
	MantleEnd();
}

// Stock 0x103bb550: a ledge under the hands where they reach to (HandsLocation): a mantleable floor at most the
// pawn's height and reach below them, with room for the pawn on it. Falling fast, the controller is told
// (MantleBegin) and the fall slowed, and the pawn tries again later.
INT ALicenseePawn::TryToReachLedge( const FVector& HandsLocation )
{
	INT bFound = 0;
	FLOAT TraceLength = -32.f;
	if( MANTLE_DEBUG(3) )
		appTracef( NAME_TR_Temp2, NULL, TEXT("HandsLocation: %f,%f,%f"), HandsLocation.X, HandsLocation.Y, HandsLocation.Z );
	if( XLevel->Model->PointRegion( XLevel->GetLevelInfo(), HandsLocation ).ZoneNumber )
	{
		FCheckResult Hit(1.f);
		TraceLength = (CollisionHeight + CollisionHeight + MantleHandsUpwardReach) - 94.0 + 5.f;
		if( FindMantleSpot( Hit, HandsLocation, HandsLocation - FVector(0.f,0.f,1.f) * TraceLength ) )
		{
			if( MANTLE_DEBUG(2) )
				appTracef( NAME_TR_Temp2, NULL, TEXT("Hit Actor: %s (Normal.Z: %f)"),
					Hit.Actor ? Hit.Actor->GetName() : TEXT("None"), Hit.Actor ? (DOUBLE)Hit.Normal.Z : 0.0 );
			if( ActorFits( Hit.Location + FVector(0.f,0.f,1.f) * CollisionHeight ) )
			{
				if( Velocity.Z < 0.f && Velocity.Size() > 1000.f )
				{
					LController->eventMantleBegin();
					Velocity *= 0.67f;
					NextCheckMantleTime = XLevel->TimeSeconds + 0.5f;
					bFound = 1;
				}
				else
				{
					MantleBegin( Hit, 1 );
					bFound = 1;
				}
			}
		}
	}
	else if( MANTLE_DEBUG(3) )
		appTracef( NAME_TR_Temp2, NULL, TEXT("HandsLocation not in level or not in same zone as player: %f,%f,%f"), HandsLocation.X, HandsLocation.Y, HandsLocation.Z );
	if( MANTLE_DEBUG(1) )
		DrawMantleTrace( bFound, 1, HandsLocation, HandsLocation - FVector(0.f,0.f,1.f) * TraceLength );
	return bFound;
}

// Stock 0x103bb8c0: a ledge the hands pass on the way from Start to End (a fall past it): the pawn is put
// below it, hands at its height, and pushed onto it. Moving fast, the controller is told instead and the move
// slowed.
INT ALicenseePawn::TryToCatchLedge( const FVector& Start, const FVector& End )
{
	INT bFound = 0;
	if( XLevel->Model->PointRegion( XLevel->GetLevelInfo(), Start ).ZoneNumber )
	{
		FCheckResult Hit(1.f);
		XLevel->SingleLineCheck( Hit, NULL, End, Start, TRACE_ProjTargets, FVector(0.f,0.f,0.f) );
		if( FindMantleSpot( Hit, Start, End ) && ActorFits( Hit.Location + FVector(0.f,0.f,1.f) * CollisionHeight ) )
		{
			if( (Velocity.Z < 0.f && Velocity.Size() > 1000.f) || (Velocity.Z > 0.f && Velocity.Size() > 750.f) )
			{
				LController->eventMantleBegin();
				Velocity *= 0.67f;
				NextCheckMantleTime = XLevel->TimeSeconds + 0.5f;
				bFound = 1;
			}
			else
			{
				FLOAT Dist = (End - Hit.Location).Size();
				FVector Dir = Rotation.Vector();
				Dir.Z = 0.f;
				Dir.Normalize();
				FVector Below( Location.X - Dir.X * Dist, Location.Y - Dir.Y * Dist, Hit.Location.Z - (MantleHandsUpwardReach + CollisionHeight) );
				if( XLevel->FarMoveActor( this, Below, 1, 0, 0 ) )
				{
					FVector Push( Hit.Location.X - Location.X, Hit.Location.Y - Location.Y, 0.f );
					Push.Normalize();
					FCheckResult MoveHit(1.f);
					XLevel->MoveActor( this, Push * 128.f, Rotation, MoveHit, 0, 0, 0, 0 );
					MantleBegin( Hit, 0 );
					bFound = 1;
				}
			}
		}
	}
	if( MANTLE_DEBUG(1) )
		DrawMantleTrace( bFound, 0, Start, End );
	return bFound;
}

// Stock 0x103bbc90: with bJumping, a ledge before the hands where the pawn is (the upward reach a little more
// when falling); else a ledge the hands passed since OldLocation.
void ALicenseePawn::CheckForLedge( INT bJumping, const FVector& OldLocation, const FRotator& OldRotation )
{
	if( bJumping )
	{
		if( Velocity.Z < 0.f )
			MantleHandsUpwardReach += 8.f;
		FVector HandsLocation, HandsDir;
		GetBaseHandsInfo( Location, Rotation, HandsLocation, HandsDir );
		FVector Reach = HandsLocation + HandsDir * (MantleHandsForwardReachMin + CollisionRadius);
		FCheckResult Hit(1.f);
		XLevel->SingleLineCheck( Hit, this, Reach, HandsLocation, TRACE_World | TRACE_StopAtFirstHit, FVector(0.f,0.f,0.f) );
		if( !Hit.Actor && !TryToReachLedge( Reach ) )
			TryToReachLedge( HandsLocation + HandsDir * (MantleHandsForwardReachMax + CollisionRadius) );
		if( Velocity.Z < 0.f )
			MantleHandsUpwardReach -= 8.f;
	}
	else
	{
		FVector OldHands, OldDir, NewHands, NewDir;
		GetBaseHandsInfo( OldLocation, OldRotation, OldHands, OldDir );
		GetBaseHandsInfo( Location, Rotation, NewHands, NewDir );
		if( !(Velocity.Z < 0.f) )
			Exchange( NewHands, OldHands );
		FVector Offset = OldDir * (MantleHandsForwardReachMin + CollisionRadius);
		FCheckResult Hit(1.f);
		XLevel->SingleLineCheck( Hit, this, OldHands + Offset, OldHands, TRACE_World | TRACE_StopAtFirstHit, FVector(0.f,0.f,0.f) );
		if( !Hit.Actor && !TryToCatchLedge( OldHands + Offset, NewHands + Offset ) )
		{
			Offset = OldDir * (MantleHandsForwardReachMax + CollisionRadius);
			TryToCatchLedge( OldHands + Offset, NewHands + Offset );
		}
	}
}

// Stock 0x103bc0f0: a standing player that wants to mantle, jumping or falling outside water, looks for a
// ledge (not again before NextCheckMantleTime).
void ALicenseePawn::MantleCheck( INT bJumping, const FVector& OldLocation, const FRotator& OldRotation )
{
	guard(ALicenseePawn::MantleCheck);
	if( MANTLE_DEBUG(1) && GRetailMantleLineList == -1 )
		GRetailMantleLineList = FLineManager::GetInstance()->AllocateLineList( 1, 0, 0 );
	if
	(	NextCheckMantleTime <= XLevel->TimeSeconds
	&&	LController
	&&	LController->TryingToMantle()
	&&	Stance == 1
	&&	(bJumping || (PhysicsVolume && !PhysicsVolume->bWaterVolume))
	)
	{
		if( MANTLE_DEBUG(2) )
			appTracef( NAME_TR_Temp2, NULL, TEXT("checking for ledge!") );
		CheckForLedge( bJumping, OldLocation, OldRotation );
	}
	unguard;
}

// Stock 0x103bc240: a mantle ends when the physics is no longer flying; leaving the floor upwards (a jump) or
// landing looks for a ledge. (The floor normal given is always straight up.)
void ALicenseePawn::setPhysics( BYTE NewPhysics, AActor* NewFloor, FVector NewFloorV )
{
	BYTE OldPhysics = Physics;
	if( MANTLE_DEBUG(2) )
		appTracef( NAME_TR_Temp2, NULL, TEXT("setPhysics -- OldPhysics: %d  NewPhysics: %d  Velocity.Z: %0.3f Location.Z: %0.3f"),
			OldPhysics, NewPhysics, Velocity.Z, Location.Z );
	AActor::setPhysics( NewPhysics, NewFloor, FVector(0.f,0.f,1.f) );
	if( bMantling && NewPhysics != PHYS_Flying )
	{
		if( MANTLE_DEBUG(2) )
			appTracef( NAME_TR_Temp2, NULL, TEXT("mantle end because physics no longer phys_flying") );
		MantleEnd();
	}
	if( OldPhysics == PHYS_Walking )
	{
		if( NewPhysics == PHYS_Falling && Velocity.Z > 0.f )
		{
			if( MANTLE_DEBUG(2) )
				appTracef( NAME_TR_Temp2, NULL, TEXT("doing jumping mantle check Location.Z=%0.3f"), Location.Z );
			MantleCheck( 1, FVector(0.f,0.f,0.f), FRotator(0,0,0) );
		}
	}
	else if( OldPhysics == PHYS_Falling && NewPhysics == PHYS_Walking && Velocity.Z < 0.f )
	{
		if( MANTLE_DEBUG(2) )
			appTracef( NAME_TR_Temp2, NULL, TEXT("doing landed mantle check Location.Z=%0.3f"), Location.Z );
		MantleCheck( 1, FVector(0.f,0.f,0.f), FRotator(0,0,0) );
	}
}

// Stock 0x103bc480: a falling pawn looks for a ledge its hands passed.
void ALicenseePawn::physFalling( FLOAT DeltaTime, INT Iterations )
{
	guard(ALicenseePawn::physFalling);
	FVector OldLocation = Location;
	FRotator OldRotation = Rotation;
	APawn::physFalling( DeltaTime, Iterations );
	if( Physics == PHYS_Falling )
	{
		if( MANTLE_DEBUG(2) )
			appTracef( NAME_TR_Temp2, NULL, TEXT("doing PHYS_Falling check Location.Z=%0.3f"), Location.Z );
		MantleCheck( 0, OldLocation, OldRotation );
	}
	unguard;
}
