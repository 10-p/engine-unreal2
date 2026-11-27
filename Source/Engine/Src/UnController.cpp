/*=============================================================================
	UnController.cpp: AI implementation

  This contains both C++ methods (movement and reachability), as well as some 
  AI related natives

	Copyright 2000-2002 Epic MegaGames, Inc. This software is a trade secret.

	Revision history:
		* Created by Steven Polge 4/00

	U2_RETAIL: the retail Unreal II's controllers (Epic build 829 with Legend's AI: latent MoveToPoint /
	MoveToActor, range transitions, cover spots), written from the stock Engine.dll in its order; each
	function names its stock address.
=============================================================================*/
#include "EnginePrivate.h"
#include "UnNet.h"
#include "FConfigCacheIni.h"
#include "UnPath.h"

IMPLEMENT_CLASS(UPlayerInput);
IMPLEMENT_CLASS(ACoverPoint);
IMPLEMENT_CLASS(ACoverSpot);
IMPLEMENT_CLASS(ACoverVolume);

// The latent actions of the controller natives (their native numbers).
enum EAIFunctions
{
	AI_PollMoveToPoint = 501,
	AI_PollMoveToActor = 503,
	AI_PollFinishRotation = 509,
	AI_PollWaitForLanding = 528,
};

/*-----------------------------------------------------------------------------
	Ledges and mantling.
-----------------------------------------------------------------------------*/

// Stock 0x10378d60: the player holds the up key.
UBOOL APlayerController::TryingToMantle()
{
	return bUpPressed;
}

// Stock 0x10378d70: a walking player that may not walk off ledges.
UBOOL APlayerController::WantsLedgeCheck()
{
	return Pawn && !Pawn->bCanWalkOffLedges && Pawn->bIsWalking;
}

// Stock 0x10378da0.
UBOOL AController::StopAtLedge()
{
	if( Pawn->bCanJump && !Pawn->bStopAtLedges )
		return false;
	MoveTimer = -1.f;
	return true;
}

// Stock 0x10302220 (one body, return 0, for several functions).
UBOOL APlayerController::StopAtLedge()
{
	return 0;
}

// Stock 0x10359c50: empty (the AI controller's moves the adjusting location).
void AController::SetAdjustLocation( FVector NewLoc )
{
}

/*-----------------------------------------------------------------------------
	Player controller natives.
-----------------------------------------------------------------------------*/

// Stock 0x10378df0.
void APlayerController::execSendEvent( FFrame& Stack, RESULT_DECL )
{
	guard(APlayerController::execSendEvent);
	P_GET_STR(EventName);
	P_FINISH;
	if( Player && Player->Console )
		Player->Console->SendEvent( EventName );
	unguardexec;
}

// Stock 0x10378f30: no target means the pawn, or the controller itself.
void APlayerController::execSetViewTarget( FFrame& Stack, RESULT_DECL )
{
	guard(APlayerController::execSetViewTarget);
	P_GET_ACTOR(NewViewTarget);
	P_FINISH;
	if( !NewViewTarget )
	{
		NewViewTarget = Pawn;
		if( !NewViewTarget || NewViewTarget->bDeleteMe )
		{
			ViewTarget = this;
			return;
		}
	}
	ViewTarget = NewViewTarget;
	unguardexec;
}

/*-----------------------------------------------------------------------------
	Controller natives: enemy, target, latent moves.
-----------------------------------------------------------------------------*/

// Stock 0x10379060.
void AController::exec_SetControllerEnemy( FFrame& Stack, RESULT_DECL )
{
	guard(AController::exec_SetControllerEnemy);
	P_GET_OBJECT(APawn,NewEnemy);
	P_FINISH;
	ControllerEnemy = NewEnemy;
	unguardexec;
}

// Stock 0x10379160.
void AController::exec_SetControllerTarget( FFrame& Stack, RESULT_DECL )
{
	guard(AController::exec_SetControllerTarget);
	P_GET_ACTOR(NewTarget);
	P_FINISH;
	ControllerTarget = NewTarget;
	unguardexec;
}

// Stock 0x10379260.
void AController::execIsHandlingLatentMove( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execIsHandlingLatentMove);
	P_FINISH;
	*(DWORD*)Result = (GetStateFrame()->LatentAction == AI_PollMoveToActor) || (GetStateFrame()->LatentAction == AI_PollMoveToPoint);
	unguardexec;
}

// Stock 0x10379350: ends a latent Sleep.
void AController::execStopWaiting( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execStopWaiting);
	P_FINISH;
	if( GetStateFrame()->LatentAction == EPOLL_Sleep )
		LatentFloat = -1.f;
	unguardexec;
}

// Stock 0x103793c0.
void AController::AddController()
{
	nextController = Level->ControllerList;
	Level->ControllerList = this;
}

// Stock 0x103793e0.
void APlayerController::AddController()
{
	nextController = Level->ControllerList;
	Level->ControllerList = this;
	nextPlayerController = Level->PlayerControllerList;
	Level->PlayerControllerList = this;
}

// Stock 0x10379420.
void AController::RemoveController()
{
	AController* Next = Level->ControllerList;
	if( Next == this )
		Level->ControllerList = Next->nextController;
	else
	{
		while( Next )
		{
			if( Next->nextController == this )
			{
				Next->nextController = nextController;
				break;
			}
			Next = Next->nextController;
		}
	}
}

// Stock 0x10379460.
void APlayerController::RemoveController()
{
	AController::RemoveController();
	APlayerController* Next = Level->PlayerControllerList;
	if( Next == this )
		Level->PlayerControllerList = Next->nextPlayerController;
	else
	{
		while( Next )
		{
			if( Next->nextPlayerController == this )
			{
				Next->nextPlayerController = nextPlayerController;
				break;
			}
			Next = Next->nextPlayerController;
		}
	}
}

// Stock 0x103794b0.
void AController::execAddController( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execAddController);
	P_FINISH;
	AddController();
	unguardexec;
}

// Stock 0x10379510.
void AController::execRemoveController( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execRemoveController);
	P_FINISH;
	RemoveController();
	unguardexec;
}

// Stock 0x10379570.
INT AController::PointReachable( FVector Point, FLOAT MaxDistSq )
{
	return Pawn->pointReachable( Point, 0, MaxDistSq );
}

// Stock 0x103795b0.
void AController::execEAdjustJump( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execEAdjustJump);
	P_GET_VECTOR(TargetLocation);
	P_GET_FLOAT(BaseZ);
	P_GET_FLOAT(XYSpeed);
	P_FINISH;
	if( Pawn )
		*(FVector*)Result = Pawn->SuggestJumpVelocity( TargetLocation, XYSpeed, BaseZ );
	else
		*(FVector*)Result = FVector(0.f,0.f,0.f);
	unguardexec;
}

// Stock 0x10379730: with no distance, the test of the latent moves.
void AController::execAtDestinationPoint( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execAtDestinationPoint);
	P_GET_VECTOR(TestDestination);
	P_GET_FLOAT_OPTX(AtDestinationDistance,-1.f);
	P_FINISH;
	if( !Pawn )
	{
		*(DWORD*)Result = 0;
		return;
	}
	if( AtDestinationDistance > 0.f )
		*(DWORD*)Result = Pawn->AtDestinationPoint( TestDestination, AtDestinationDistance );
	else
		*(DWORD*)Result = Pawn->ReachedDestination( Pawn->Location - TestDestination, NULL );
	unguardexec;
}

// Stock 0x103798a0.
void AController::execAtDestinationActor( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execAtDestinationActor);
	P_GET_ACTOR(DestinationActor);
	P_GET_FLOAT_OPTX(AtDestinationDistance,-1.f);
	P_FINISH;
	if( !Pawn || !DestinationActor )
	{
		*(DWORD*)Result = 0;
		return;
	}
	if( AtDestinationDistance > 0.f )
		*(DWORD*)Result = Pawn->AtDestinationActor( DestinationActor, AtDestinationDistance );
	else
		*(DWORD*)Result = Pawn->ReachedDestination( Pawn->Location - DestinationActor->Location, DestinationActor );
	unguardexec;
}

// Stock 0x10379a20: within Range (the pawn's MeleeRange when not given) of the target, edges of the cylinders;
// a flying or swimming pawn reaches at any height.
UBOOL AController::CheckMeleeAttackRange( AActor* MeleeTarget, FLOAT Range )
{
	guard(AController::CheckMeleeAttackRange);
	if( !Pawn || !MeleeTarget )
		return 0;
	if( Range <= 0.0 )
		Range = Pawn->MeleeRange;
	if( Range <= 0.0 )
		return 0;
	FVector Delta = MeleeTarget->Location - Pawn->Location;
	if( Delta.Size2D() - MeleeTarget->CollisionRadius - Pawn->CollisionRadius > Range )
		return 0;
	FLOAT PawnBottom = Pawn->Location.Z - Pawn->CollisionHeight;
	FLOAT TargetTop = MeleeTarget->Location.Z + MeleeTarget->CollisionHeight;
	if( PawnBottom - TargetTop > Range )
		return 0;
	FLOAT TargetBottom = MeleeTarget->Location.Z - MeleeTarget->CollisionHeight;
	FLOAT PawnTop = Pawn->CollisionHeight + Pawn->Location.Z;
	if( TargetBottom - PawnTop > Range )
		return 0;
	if( Pawn->Physics == PHYS_Swimming || Pawn->Physics == PHYS_Flying )
		return 1;
	return (PawnBottom < TargetTop) && (TargetBottom <= PawnTop);
	unguard;
}

// Stock 0x10379b70.
void AController::execCheckMeleeAttackRange( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execCheckMeleeAttackRange);
	P_GET_ACTOR(MeleeTarget);
	P_GET_FLOAT_OPTX(Range,0.f);
	P_FINISH;
	*(DWORD*)Result = CheckMeleeAttackRange( MeleeTarget, Range );
	unguardexec;
}

// Stock 0x10379c60: the InRangeActor and InRangeDistance when not given.
UBOOL AController::CheckActorInRange( AActor* Target, FLOAT Range )
{
	guard(AController::CheckActorInRange);
	if( !Pawn )
		return 0;
	if( !Target && !(Target = InRangeActor) )
		return 0;
	if( Range <= 0.0 )
		Range = InRangeDistance;
	if( Range <= 0.0 )
		return 0;
	return (Target->Location - Pawn->Location).Size() - Target->CollisionRadius - Pawn->CollisionRadius <= Range;
	unguard;
}

// Stock 0x10379d30.
void AController::execCheckActorInRange( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execCheckActorInRange);
	P_GET_ACTOR(Target);
	P_GET_FLOAT(Range);
	P_FINISH;
	*(DWORD*)Result = CheckActorInRange( Target, Range );
	unguardexec;
}

// Stock 0x10379e20.
void AController::EndLatentMovement()
{
	GetStateFrame()->LatentAction = 0;
	MoveTimer = -1.f;
}

// Stock 0x10379e40: the latent part of MoveToPoint; an adjustment around a wall comes first.
void AController::execPollMoveToPoint( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execPollMoveToPoint);
	if( !Pawn )
		MoveResult = MR_NoPawn;
	else if( MoveTimer >= 0.f )
	{
		if( bAdjusting )
		{
			MoveResult = Pawn->moveToward( AdjustLoc, NULL );
			bAdjusting = (MoveResult == MR_Continue);
			if( bAdjusting )
				return;
		}
		MoveResult = Pawn->moveToward( Destination, NULL );
		if( MoveResult != MR_Continue )
			EndLatentMovement();
		return;
	}
	else if( MoveResult == MR_DestinationReachedPending )
		MoveResult = MR_DestinationReached;
	else
		MoveResult = (MoveResult == MR_DestinationReachedFinalPending) ? MR_DestinationReachedFinal : MR_TimeOut;
	GetStateFrame()->LatentAction = 0;
	MoveTimer = -1.f;
	unguardexec;
}
IMPLEMENT_FUNCTION( AController, AI_PollMoveToPoint, execPollMoveToPoint );

// Stock 0x10379f10.
AActor* AController::GetViewTarget()
{
	if ( Pawn )
		return Pawn;
	return this;
}

// Stock 0x10379f20.
AActor* APlayerController::GetViewTarget()
{
	return ViewTarget;
}

// Stock 0x10379f30.
UBOOL AController::ValidPawn( APawn* P )
{
	return P && !P->bDeleteMe && P->Health > 0 && !P->bHidden;
}

// Stock 0x10379f60: a controller in stasis, without a visible pawn, or of an ambient creature.
UBOOL AController::IgnoredByOthers() const
{
	if( bStasis || !Pawn || Pawn->bHidden )
		return 1;
	return Pawn->bAmbientCreature;
}

// Stock 0x1037a600.
void AController::execGetAttitudeTo( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execGetAttitudeTo);
	P_GET_OBJECT(APawn,Other);
	P_FINISH;
	*(BYTE*)Result = GetAttitudeTo( Other );
	unguardexec;
}

// Stock 0x10379f90.
EAttitude AController::GetAttitudeTo( APawn* Other )
{
	guard(AController::GetAttitudeTo);
	// pathological cases (can't/shouldn't compare)
	if( !Pawn || !Other || bStasis || Other->bStasis || Other->Health <= 0 || !Other->Controller || Other == Pawn )
		return ATTITUDE_None;
	// neutral to other if ambient
	if( Other->bAmbientCreature )
		return ATTITUDE_Neutral;
	// comparing 2 players (multiplayer)?
	if( bIsPlayer && Other->Controller->bIsPlayer )
	{
		if( Level->Game->bTeamGame && Pawn->CompareTeams( Other, -1, 0 ) == 1 )
			return ATTITUDE_Friend;
		return ATTITUDE_Enemy;
	}
	INT TeamRes = Pawn->CompareTeams( Other, -1, 0 );
	if( Pawn->bAmbientCreature )
		return (TeamRes == 1) ? ATTITUDE_Friend : ATTITUDE_Neutral;
	if( TeamRes == 1 )
		return ATTITUDE_Friend;
	if( TeamRes == 0 )
		return ATTITUDE_Neutral;
	// on different teams: an aggressive ambient that isn't attacking my friends is neutral
	if( ((APawn*)Other->GetClass()->GetDefaultObject())->bAmbientCreature && Other->Controller
		&& !Pawn->CompareTeams( Other->Controller->ControllerEnemy, -1, 0 ) )
		return ATTITUDE_Neutral;
	return ATTITUDE_Enemy;
	unguard;
}

// Stock 0x1063bd98: the paths SetPath gave since the last initial path (loop detection).
static AActor* GSavedPaths[4];

// Stock 0x1037a170.
AActor* AController::SetPath( INT bInitialPath, INT bClearSpecialColliders )
{
	guard(AController::SetPath);

	AActor * bestPath = RouteCache[0];
	if ( !Pawn->ValidAnchor() )
		return bestPath;

	if ( !bInitialPath )
	{
		// if this is a subsequent path, check to see if already have a goal list (for path following)
		for ( INT i=0; i<4; i++ )
		{
			if ( GoalList[i] == RouteGoal )
				break;
			if ( !GoalList[i] )
			{
				GoalList[i] = RouteGoal;
				break;
			}
		}
	}
	else
	{
		for ( INT i=0; i<4; i++ )
			GSavedPaths[i] = NULL;
		if ( GoalList[0] == RouteGoal )
		{
			// finished goal list
			if ( GoalList[1] )
			{
				INT i=1;
				while ( GoalList[i] )
					i++;
				AActor* RealGoal = GoalList[i-1];
				if ( Pawn->actorReachable(RealGoal) )
				{
					GoalList[i-1] = NULL;
					return RealGoal;
				}
				UBOOL bCanReachGoal = 0;
				if ( Pawn->findPathToward( RealGoal, RealGoal->Location, NULL, 1, bClearSpecialColliders, 0.f, bCanReachGoal ) > 0.f )
					bestPath = SetPath( 0, bClearSpecialColliders );
			}
		}
		else
		{
			GoalList[0] = RouteGoal;
			for ( INT i=1; i<4; i++ )
				GoalList[i] = NULL;
		}
	}
	for ( INT i=0; i<4; i++ )
	{
		if ( !GSavedPaths[i] )
		{
			GSavedPaths[i] = bestPath;
			break;
		}
		if ( GSavedPaths[i] == bestPath )
			return bestPath;
	}
	if ( bestPath && bestPath->IsProbing(NAME_SpecialHandling) )
		bestPath = HandleSpecial( bestPath, bClearSpecialColliders );
	return bestPath;
	unguard;
}

// Stock 0x10359c60 (an empty function).
void AController::AdjustFromWall( FVector HitNormal, AActor* HitActor )
{
}

// Stock 0x1037a380.
void AAIController::SetAdjustLocation( FVector NewLoc )
{
	bAdjusting = true;
	AdjustLoc = NewLoc;
}

// Stock 0x1037a3b0: a pawn that can jump checks ledges unless it follows a path to its move target and is on
// the line of the path.
UBOOL AController::WantsLedgeCheck()
{
	guard(AController::WantsLedgeCheck);
	if ( !Pawn )
		return false;
	if ( Pawn->bCanJump && MoveTarget && (GetStateFrame()->LatentAction == AI_PollMoveToActor)
		&& CurrentPath && (CurrentPath->End == MoveTarget) )
	{
		// check if on path
		AActor* Start = CurrentPath->Start;
		FVector Dir = Pawn->Location - Start->Location;
		FVector OnPath = ((Dir | CurrentPathDir) * CurrentPathDir) + Start->Location;
		if ( (Pawn->Location - OnPath).SizeSquared() < Pawn->CollisionRadius * 0.5f )
			return false;
	}
	return !Pawn->bCanFly;
	unguard;
}

// Stock 0x1037a560: the node evaluator of FindBestInventoryPath.
static FLOAT FindBestInventory( ANavigationPoint* CurrentNode, APawn* seeker, FLOAT bestWeight )
{
	if ( CurrentNode->IsA(AInventorySpot::StaticClass()) && seeker->Controller && ((AInventorySpot*)CurrentNode)->markedItem )
	{
		APickup* item = ((AInventorySpot*)CurrentNode)->markedItem;
		if ( (item->IsProbing(NAME_Touch) || item->LatentFloat < 5.f)
			&& (item->MaxDesireability/CurrentNode->visitedWeight >= bestWeight) )
			return seeker->Controller->eventDesireability(item)/CurrentNode->visitedWeight;
	}
	return 0.f;
}

// Stock 0x1037a700.
void AController::execFindBestInventoryPath( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execFindBestInventoryPath);
	P_GET_ACTOR_REF(BestPath);
	P_GET_FLOAT(MinWeight);
	P_GET_UBOOL(bPredictRespawns);
	P_GET_UBOOL_OPTX(bClearSpecialColliders,1);
	P_FINISH;

	*BestPath = NULL;
	*(FLOAT*)Result = -1.f;
	if ( !Pawn || !Pawn->bCanPickupInventory )
		return;
	UnClockScriptCycles();
	clock(GetLevel()->FindPathCycles);
	UBOOL bCanReachGoal = 0;
	FLOAT bestWeight = Pawn->findPathToward( NULL, FVector(0,0,0), &FindBestInventory, 1, bClearSpecialColliders, MinWeight, bCanReachGoal );
	if ( bestWeight > 0.f )
	{
		*BestPath = SetPath( 1, bClearSpecialColliders );
		*(FLOAT*)Result = bestWeight;
	}
	unclock(GetLevel()->FindPathCycles);
	ClockScriptCycles();
	unguardexec;
}

// Stock 0x1037ab70.
void AController::execWaitForLanding( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execWaitForLanding);
	P_GET_FLOAT_OPTX(MaxWaitTime,0.f);
	P_FINISH;
	if( Pawn && Pawn->Physics == PHYS_Falling )
	{
		LatentFloat = 4.f;
		FallWaitTime = (MaxWaitTime > 0.f) ? MaxWaitTime : 0.f;
		GetStateFrame()->LatentAction = AI_PollWaitForLanding;
	}
	unguardexec;
}

// Stock 0x1037ac60.
void AController::execPollWaitForLanding( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execPollWaitForLanding);
	if( !Pawn )
		return;
	if( Pawn->Physics != PHYS_Falling )
	{
		GetStateFrame()->LatentAction = 0;
		return;
	}
	FLOAT DeltaSeconds = *(FLOAT*)Result;
	if( FallWaitTime > 0.f )
	{
		FallWaitTime -= DeltaSeconds;
		if( FallWaitTime <= 0.f )
			GetStateFrame()->LatentAction = 0;
	}
	if( GetStateFrame()->LatentAction )
	{
		LatentFloat -= DeltaSeconds;
		if( LatentFloat < 0.f )
			eventLongFall();
	}
	unguardexec;
}
IMPLEMENT_FUNCTION( AController, AI_PollWaitForLanding, execPollWaitForLanding );

// Stock 0x1037ad10.
void AController::execPickWallAdjust( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execPickWallAdjust);
	P_GET_VECTOR(HitNormal);
	P_FINISH;
	if ( !Pawn )
		return;
	UnClockScriptCycles();
	clock(GetLevel()->FindPathCycles);
	*(DWORD*)Result = Pawn->PickWallAdjust(HitNormal);
	unclock(GetLevel()->FindPathCycles);
	ClockScriptCycles();
	unguardexec;
}

// Stock 0x1037b530: a falling pawn is tested where it will land.
INT AController::ActorReachable( AActor* TargetActor, FLOAT MaxDistSq )
{
	guard(AController::ActorReachable);
	INT bReachable = Pawn->actorReachable( TargetActor, 0, 0, MaxDistSq );
	if( !bReachable && TargetActor->IsA(APawn::StaticClass()) && TargetActor->Physics == PHYS_Falling )
	{
		FVector RealLocation = TargetActor->Location;
		TargetActor->FallLanding( TargetActor->Velocity, ((APawn*)TargetActor)->MaxFallSpeed, 1 );
		bReachable = Pawn->actorReachable( TargetActor, 0, 0, 1440000.f );
		GetLevel()->FarMoveActor( TargetActor, RealLocation, 1, 1 );
	}
	return bReachable;
	unguard;
}

// Stock 0x1037b620.
void AController::execActorReachable( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execActorReachable);
	P_GET_ACTOR(TargetActor);
	P_GET_FLOAT_OPTX(MaxDistSq,1440000.f);
	P_FINISH;
	UnClockScriptCycles();
	clock(GetLevel()->FindPathCycles);
	if ( !Pawn )
	{
		debugf(NAME_DevPath,TEXT("Warning: No pawn for execactorReachable by %s in %s"),GetName(), GetStateFrame()->Describe() );
		*(DWORD*)Result = 0;
	}
	else if ( !TargetActor )
	{
		debugf(NAME_DevPath,TEXT("Warning: No goal for execactorReachable by %s in %s"),GetName(), GetStateFrame()->Describe() );
		*(DWORD*)Result = 0;
	}
	else
		*(DWORD*)Result = ActorReachable( TargetActor, MaxDistSq );
	unclock(GetLevel()->FindPathCycles);
	ClockScriptCycles();
	unguardexec;
}

// Stock 0x1037b7f0: the distance goes where pointReachable takes bKnowVisible (as in PointReachable).
void AController::execPointReachable( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execPointReachable);
	P_GET_VECTOR(Point);
	P_GET_FLOAT_OPTX(MaxDistSq,1440000.f);
	P_FINISH;
	UnClockScriptCycles();
	clock(GetLevel()->FindPathCycles);
	if ( !Pawn )
	{
		debugf(NAME_DevPath,TEXT("Warning: No pawn for pointReachable by %s in %s"),GetName(), GetStateFrame()->Describe() );
		*(DWORD*)Result = 0;
	}
	else
		*(DWORD*)Result = Pawn->pointReachable( Point, (INT)MaxDistSq, 1440000.f );
	unclock(GetLevel()->FindPathCycles);
	ClockScriptCycles();
	unguardexec;
}

// Stock 0x1037b990: the special colliders of the level block only while paths are not being found.
void AController::EnableSpecialColliders( INT bEnable )
{
	guard(AController::EnableSpecialColliders);
	for( INT i=0; i<Level->SpecialColliderList.Num(); i++ )
	{
		AActor* A = Level->SpecialColliderList(i);
		if( A && !A->bDeleteMe )
		{
			A->bBlockActors = bEnable;
			A->bBlockPlayers = bEnable;
		}
	}
	unguard;
}

// Stock 0x1037ba60.
EPathResult AController::FindPathToPoint( const FVector& TargetVector, FVector* ReturnedVector, INT bIncludeDirect, INT bClearPaths, INT bClearSpecialColliders )
{
	guard(AController::FindPathToPoint);
	UnClockScriptCycles();
	clock(GetLevel()->FindPathCycles);
	MoveFinalDestinationActor = NULL;
	MoveAtFinalDestinationDistance = -1.f;
	EPathResult PathResult = PR_None;
	if( !Pawn )
		debugf(NAME_DevPath,TEXT("Warning (FindPathToPoint): no pawn (%s in %s)"),GetName(), GetStateFrame()->Describe() );
	else
	{
		if( Pawn->Physics == PHYS_Falling )
			debugf(NAME_DevPath,TEXT("Warning (FindPathToPoint): pawn is falling (%s in %s)"),GetName(), GetStateFrame()->Describe() );
		if( bClearSpecialColliders )
			EnableSpecialColliders( 0 );
		if( bIncludeDirect && Pawn->pointReachable( TargetVector, (INT)1440000.f, 1440000.f ) )
		{
			if( ReturnedVector )
				*ReturnedVector = TargetVector;
			PathResult = PR_Direct;
		}
		else
		{
			PendingMover = NULL;
			bPreparingMove = false;
			UBOOL bCanReachGoal = 0;
			FLOAT Weight = Pawn->findPathToward( NULL, TargetVector, NULL, bClearPaths, bClearSpecialColliders, 0.f, bCanReachGoal );
			AActor* Path = NULL;
			if( Weight > 0.f && (Path = SetPath( 1, bClearSpecialColliders )) != NULL )
			{
				if( ReturnedVector )
					*ReturnedVector = Path->Location;
				PathResult = bCanReachGoal ? PR_Reachable : PR_Visible;
			}
			else if( bIncludeDirect && Pawn->ConstrainedReachability() )
			{
				// try once more without the limits of the pawn's reach
				ConstrainedReachabilityT Saved;
				Pawn->SaveReachabilityConstraints( Saved );
				Pawn->ClearReachabilityConstraints();
				if( PointReachable( TargetVector, 1440000.f ) )
				{
					if( ReturnedVector )
						*ReturnedVector = TargetVector;
					PathResult = PR_Direct;
				}
				Pawn->RestoreReachabilityConstraints( Saved );
			}
		}
		if( bClearSpecialColliders )
			EnableSpecialColliders( 1 );
	}
	unclock(GetLevel()->FindPathCycles);
	ClockScriptCycles();
	return PathResult;
	unguard;
}

// Stock 0x1037bd50.
EPathResult AController::FindPathToActor( AActor* TargetActor, AActor** ReturnedActor, INT bIncludeDirect, INT bClearPaths, INT bClearSpecialColliders )
{
	guard(AController::FindPathToActor);
	UnClockScriptCycles();
	clock(GetLevel()->FindPathCycles);
	MoveFinalDestinationActor = NULL;
	MoveAtFinalDestinationDistance = -1.f;
	EPathResult PathResult = PR_None;
	AActor* Path = NULL;
	if( !TargetActor )
		debugf(NAME_DevPath,TEXT("Warning (FindPathToActor): no goal (%s in %s)"),GetName(), GetStateFrame()->Describe() );
	else if( !Pawn )
		debugf(NAME_DevPath,TEXT("Warning (FindPathToActor): no pawn (%s in %s)"),GetName(), GetStateFrame()->Describe() );
	else
	{
		if( Pawn->Physics == PHYS_Falling )
			debugf(NAME_DevPath,TEXT("Warning (FindPathToActor): pawn is falling (%s in %s)"),GetName(), GetStateFrame()->Describe() );
		if( bClearSpecialColliders )
			EnableSpecialColliders( 0 );
		if( bIncludeDirect && ActorReachable( TargetActor, 1440000.f ) )
		{
			RouteCache[0] = TargetActor;
			RouteCache[1] = NULL;
			PathResult = PR_Direct;
			Path = TargetActor;
		}
		else
		{
			PendingMover = NULL;
			bPreparingMove = false;
			UBOOL bCanReachGoal = 0;
			FLOAT Weight = Pawn->findPathToward( TargetActor, FVector(0,0,0), NULL, bClearPaths, bClearSpecialColliders, 0.f, bCanReachGoal );
			if( Weight > 0.f )
			{
				Path = SetPath( 1, bClearSpecialColliders );
				PathResult = bCanReachGoal ? PR_Reachable : PR_Visible;
			}
			if( !Path && bIncludeDirect && Pawn->ConstrainedReachability() )
			{
				// try once more without the limits of the pawn's reach
				ConstrainedReachabilityT Saved;
				Pawn->SaveReachabilityConstraints( Saved );
				Pawn->ClearReachabilityConstraints();
				if( ActorReachable( TargetActor, 1440000.f ) )
				{
					RouteCache[0] = TargetActor;
					RouteCache[1] = NULL;
					PathResult = PR_Direct;
					Path = TargetActor;
				}
				Pawn->RestoreReachabilityConstraints( Saved );
			}
		}
		if( bClearSpecialColliders )
			EnableSpecialColliders( 1 );
	}
	unclock(GetLevel()->FindPathCycles);
	ClockScriptCycles();
	if( ReturnedActor )
		*ReturnedActor = Path;
	return PathResult;
	unguard;
}

// Stock 0x1037c060.
void AController::execFindPathToPoint( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execFindPathToPoint);
	P_GET_VECTOR(TargetVector);
	P_GET_VECTOR_REF(ReturnedVector);
	P_GET_UBOOL_OPTX(bIncludeDirect,1);
	P_GET_UBOOL_OPTX(bClearPaths,1);
	P_GET_UBOOL_OPTX(bClearSpecialColliders,1);
	P_FINISH;
	*(BYTE*)Result = FindPathToPoint( TargetVector, ReturnedVector, bIncludeDirect, bClearPaths, bClearSpecialColliders );
	unguardexec;
}

// Stock 0x1037c240.
void AController::execFindPathToActor( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execFindPathToActor);
	P_GET_ACTOR(TargetActor);
	P_GET_ACTOR_REF(ReturnedActor);
	P_GET_UBOOL_OPTX(bIncludeDirect,1);
	P_GET_UBOOL_OPTX(bClearPaths,1);
	P_GET_UBOOL_OPTX(bClearSpecialColliders,1);
	P_FINISH;
	*(BYTE*)Result = FindPathToActor( TargetActor, ReturnedActor, bIncludeDirect, bClearPaths, bClearSpecialColliders );
	unguardexec;
}

// Stock 0x1037c410: the path toward the last navigation point of the class, all of which become end points.
void AController::execFindPathTowardNearest( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execFindPathTowardNearest);
	P_GET_OBJECT(UClass,GoalClass);
	P_GET_ACTOR_REF(ReturnedActor);
	P_GET_UBOOL_OPTX(bClearSpecialColliders,1);
	P_FINISH;
	if ( !GoalClass || !Pawn )
	{
		debugf(NAME_DevPath,TEXT("Warning: No goal for FindPathTowardNearest by %s in %s"),GetName(), GetStateFrame()->Describe() );
		*(BYTE*)Result = PR_None;
		return;
	}
	Pawn->clearPaths();
	ANavigationPoint* Found = NULL;
	for ( ANavigationPoint* Nav=Level->NavigationPointList; Nav; Nav=Nav->nextNavigationPoint )
		if ( Nav->GetClass() == GoalClass )
		{
			Nav->bEndPoint = 1;
			Found = Nav;
		}
	if ( Found )
		*(BYTE*)Result = FindPathToActor( Found, ReturnedActor, 0, 0, bClearSpecialColliders );
	else
		*(BYTE*)Result = PR_None;
	unguardexec;
}

// Stock 0x1037c600.
void AController::execClearPaths( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execClearPaths);
	P_FINISH;
	if ( !Pawn )
		return;
	UnClockScriptCycles();
	clock(GetLevel()->FindPathCycles);
	Pawn->clearPaths();
	unclock(GetLevel()->FindPathCycles);
	ClockScriptCycles();
	unguardexec;
}

/*-----------------------------------------------------------------------------
	Range transitions (Legend): events when the enemy or the InRangeActor comes into or leaves a range.
-----------------------------------------------------------------------------*/

// Stock 0x1037c6c0: Ranges are ascending distances; the event comes when the enemy changes range.
void AController::CheckForEnemyRangeTransition()
{
	guard(AController::CheckForEnemyRangeTransition);
	clock(GetLevel()->SeeCycles);
	if( !Pawn || !ControllerEnemy )
		return;		// (the stock code leaves the counter running here)
	FLOAT Dist = (ControllerEnemy->Location - Pawn->Location).Size();
	INT Range = Ranges.Num();
	for( INT i=0; i<Ranges.Num(); i++ )
		if( Ranges(i) > Dist )
		{
			Range = i;
			break;
		}
	Range++;
	if( LastRange != Range || LastRangeEnemy != ControllerEnemy )
	{
		LastRange = Range;
		LastRangeEnemy = ControllerEnemy;
		if( Range <= Ranges.Num() )
			eventEnemyRangeTransition( Dist );
	}
	unclock(GetLevel()->SeeCycles);
	unguard;
}

// Stock 0x1037c860.
void AController::CheckForEnemyInMeleeRange()
{
	guard(AController::CheckForEnemyInMeleeRange);
	clock(GetLevel()->SeeCycles);
	if( CheckMeleeAttackRange( ControllerEnemy, 0.f ) )
		eventEnemyInMeleeRange();
	unclock(GetLevel()->SeeCycles);
	unguard;
}

// Stock 0x1037c950.
void AController::CheckForEnemyNotInMeleeRange()
{
	guard(AController::CheckForEnemyNotInMeleeRange);
	clock(GetLevel()->SeeCycles);
	if( !CheckMeleeAttackRange( ControllerEnemy, 0.f ) )
		eventEnemyNotInMeleeRange();
	unclock(GetLevel()->SeeCycles);
	unguard;
}

// Stock 0x1037ca40: between the pawn's LeapMinRange and LeapMaxRange.
void AController::CheckForEnemyInLeapRange()
{
	guard(AController::CheckForEnemyInLeapRange);
	clock(GetLevel()->SeeCycles);
	if( !Pawn || !ControllerEnemy || Pawn->LeapMaxRange <= 0.0 )
		return;		// (the stock code leaves the counter running here)
	FLOAT Dist = (ControllerEnemy->Location - Pawn->Location).Size();
	if( Pawn->LeapMinRange <= Dist && Dist < Pawn->LeapMaxRange )
		eventEnemyInLeapRange( Dist );
	unclock(GetLevel()->SeeCycles);
	unguard;
}

// Stock 0x1037cb90: the event when the InRangeActor comes within or leaves InRangeDistance.
void AController::CheckForActorRangeTransition()
{
	guard(AController::CheckForActorRangeTransition);
	clock(GetLevel()->SeeCycles);
	if( InRangeActor && InRangeDistance > 0.f )
	{
		UBOOL bInRange = 0;
		if( Pawn && InRangeDistance > 0.0 )
			bInRange = ((InRangeActor->Location - Pawn->Location).Size() - InRangeActor->CollisionRadius - Pawn->CollisionRadius <= InRangeDistance);
		if( bInRange ? !LastInRangeResult : LastInRangeResult )
		{
			eventActorRangeTransition( bInRange );
			LastInRangeResult = bInRange;
		}
	}
	unclock(GetLevel()->SeeCycles);
	unguard;
}

// Stock 0x1037cd00: the tactical moves of build 829 (a walking pawn strafes beside its way).
void AController::ApplyBasicTacticalMoves()
{
	guard(AController::ApplyBasicTacticalMoves);
	if( StrafeTimer < Level->TimeSeconds && Pawn->Physics == PHYS_Walking )
	{
		eventUpdateTactics();
		StrafeTimer = Level->TimeSeconds + 0.5f;
	}
	if( Pawn->Physics != PHYS_Walking )
		return;
#if U2_RETAIL
	// (Stock: the distance compared unrounded and then stored; the factor (Side * Dist) * 1.2 stored; the sideways
	// direction (Dir.Y, -Dir.X, 0) times it added to the destination unrounded.)
	FVector ToDest( appStoredFloat( (DOUBLE)Destination.X - Pawn->Location.X ), appStoredFloat( (DOUBLE)Destination.Y - Pawn->Location.Y ),
		appStoredFloat( (DOUBLE)Destination.Z - Pawn->Location.Z ) );
	DOUBLE DistD = appSqrt( ((DOUBLE)ToDest.X*ToDest.X + (DOUBLE)ToDest.Y*ToDest.Y) + (DOUBLE)ToDest.Z*ToDest.Z );
	if( DistD < 120.f )
	{
		TacticalMoveType = 0;
		return;
	}
	FLOAT Dist = appStoredFloat( DistD );
	if( !bNoTact )
	{
		FLOAT Side = bTacticalDir ? 1.f : -1.f;
		FVector Dir = ToDest.SafeNormal();
		FLOAT Scale = appStoredFloat( (DOUBLE)Side * Dist * 1.2f );
		Destination = FVector( appStoredFloat( (DOUBLE)Destination.X + (DOUBLE)Dir.Y*Scale ),
			appStoredFloat( (DOUBLE)Destination.Y + (DOUBLE)-Dir.X*Scale ), Destination.Z );
	}
#else
	FLOAT Dist = (Destination - Pawn->Location).Size();
	if( Dist < 120.f )
	{
		TacticalMoveType = 0;
		return;
	}
	if( !bNoTact )
	{
		FLOAT Side = bTacticalDir ? 1.f : -1.f;
		FVector Dir = (Destination - Pawn->Location).SafeNormal();
		Destination += (Dir ^ FVector(0.f,0.f,1.f)) * (Side * Dist * 1.2f);
	}
#endif
	unguard;
}

/*-----------------------------------------------------------------------------
	Latent moves (Legend): MoveToPoint and MoveToActor set MoveResult.
-----------------------------------------------------------------------------*/

// The speed of a latent move: at or below WalkingPct the pawn walks.
static void SetMoveSpeed( APawn* Pawn, FLOAT Speed )
{
	Pawn->NavigationStance = 0;
	Pawn->bIsWalking = (Speed <= Pawn->WalkingPct);
	if( Pawn->bIsWalking )
		Speed = Speed / Pawn->WalkingPct;
	Pawn->bReducedSpeed = false;
	Pawn->DesiredSpeed = (Speed < 0.f) ? 0.f : ::Min(Speed, Pawn->MaxDesiredSpeed);
}

// Stock 0x1037cec0.
void AController::execMoveToPoint( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execMoveToPoint);
	P_GET_VECTOR(DestinationLocation);
	P_GET_FLOAT_OPTX(AtFinalDestinationDistance2D,0.f);
	P_GET_ACTOR_OPTX(ViewFocus,NULL);
	P_GET_FLOAT_OPTX(Speed,DefaultMoveSpeed);
	P_FINISH;

	if( Speed <= 0.f )
		Speed = 1.f;
	MoveResult = MR_Error;
	MoveFinalDestinationActor = NULL;
	MoveAtFinalDestinationDistance = (AtFinalDestinationDistance2D > 0.f) ? AtFinalDestinationDistance2D : -1.f;
	if( !Pawn )
		return;

	SetMoveSpeed( Pawn, Speed );
	FLOAT MoveSize = (DestinationLocation - Pawn->Location).Size();
	MoveTarget = NULL;
	Focus = ViewFocus;
	Pawn->setMoveTimer( MoveSize, NULL );
	Destination = DestinationLocation;
	if( !Focus )
		FocalPoint = Destination;
	bAdjusting = false;
	CurrentPath = NULL;
	Pawn->DestinationOffset = 0.f;
	Pawn->NextPathRadius = 0.f;
	Pawn->ClearSerpentine();
	AdjustLoc = Destination;
	TacticalMoveType = 0;
	GetStateFrame()->LatentAction = AI_PollMoveToPoint;
	MoveResult = Pawn->moveToward( Destination, NULL );
	if( MoveResult == MR_DestinationReached )
		MoveResult = MR_DestinationReachedPending;
	else if( MoveResult == MR_DestinationReachedFinal )
		MoveResult = MR_DestinationReachedFinalPending;
	unguardexec;
}

// Stock 0x1037d230.
void AController::execPollMoveToActor( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execPollMoveToActor);
	if( !Pawn || !MoveTarget )
	{
		MoveResult = Pawn ? MR_DestinationLost : MR_NoPawn;
		GetStateFrame()->LatentAction = 0;
		MoveTimer = -1.f;
		return;
	}
	if( MoveTimer < 0.f && Pawn->Physics != PHYS_Falling )
	{
		if( MoveResult == MR_DestinationReachedPending )
			MoveResult = MR_DestinationReached;
		else
			MoveResult = (MoveResult == MR_DestinationReachedFinalPending) ? MR_DestinationReachedFinal : MR_TimeOut;
		EndLatentMovement();
		return;
	}
	if( bPreparingMove )
	{
		MoveResult = MR_Continue;
		return;
	}
	if( bAdjusting )
	{
		MoveResult = Pawn->moveToward( AdjustLoc, MoveTarget );
		bAdjusting = (MoveResult == MR_Continue);
	}
	if( bAdjusting )
		return;

	Destination = MoveTarget->Location;
	if( Pawn->Physics == PHYS_Flying && MoveTarget->IsA(APawn::StaticClass()) )
		Destination.Z += 0.7f * MoveTarget->CollisionHeight;
	else if( Pawn->Physics == PHYS_Spider )
		Destination = Destination - MoveTarget->CollisionRadius * Pawn->Floor;
	if( TacticalMoveType == 1 )
		ApplyBasicTacticalMoves();

	FLOAT OldDesiredSpeed = Pawn->DesiredSpeed;
	MoveResult = Pawn->moveToward( FVector(Destination), MoveTarget );
	if( MoveResult != MR_Continue )
	{
		EndLatentMovement();
		return;
	}

	// a walking pawn above a target it cannot see gives up
	if( MoveTarget && Pawn && Pawn->Physics == PHYS_Walking )
	{
		FLOAT DeltaZ = Pawn->Location.Z - Destination.Z;
		FVector Delta2D( Pawn->Location.X - Destination.X, Pawn->Location.Y - Destination.Y, 0.f );
		FLOAT Close = ((MoveAtFinalDestinationDistance <= 0.f) || (MoveTarget != MoveFinalDestinationActor)) ? Pawn->CollisionRadius : MoveAtFinalDestinationDistance;
		if( Delta2D.SizeSquared() < Close * Close )
		{
			MoveTimer -= Pawn->AvgPhysicsTime;
			if( Pawn->MaxStepHeight + Pawn->MaxStepHeight + Pawn->CollisionRadius < DeltaZ )
			{
				FCheckResult Hit(1.f);
				GetLevel()->SingleLineCheck( Hit, Pawn, Destination, Pawn->Location, TRACE_World|TRACE_StopAtFirstHit );
				if( Hit.Time < 1.f && Hit.Actor != MoveTarget )
				{
					MoveResult = MR_TimeOut;
					EndLatentMovement();
					return;
				}
			}
		}
	}
	if( MoveTarget && Pawn )
	{
		Destination = MoveTarget->Location;
		if( !MoveTarget->IsA(APawn::StaticClass()) )
			return;
		Pawn->DesiredSpeed = OldDesiredSpeed;
		if( Pawn->bCanSwim || !MoveTarget->PhysicsVolume->bWaterVolume )
			return;
		MoveTimer = -1.f;
		return;
	}
	MoveResult = MR_NoPawn;
	EndLatentMovement();
	unguardexec;
}
IMPLEMENT_FUNCTION( AController, AI_PollMoveToActor, execPollMoveToActor );

// Stock 0x1037d6a0: the threshold is clamped to 364..32768 (default 2000).
void AController::execFinishRotation( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execFinishRotation);
	P_GET_INT_OPTX(Threshold,2000);
	P_FINISH;
	if( Threshold < 364 )
		Threshold = 364;
	else if( Threshold >= 32768 )
		Threshold = 32768;
	FinishRotationThreshold = Threshold;
	GetStateFrame()->LatentAction = AI_PollFinishRotation;
	unguardexec;
}

// Stock 0x1037d780.
void AController::execPollFinishRotation( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execPollFinishRotation);
	if( Pawn )
	{
		INT YawDiff = Pawn->DesiredRotation.Yaw - (Pawn->Rotation.Yaw & 65535);
		if( YawDiff < 0 )
			YawDiff = -YawDiff;
		if( (FLOAT)YawDiff >= FinishRotationThreshold && (FLOAT)YawDiff <= 65535.f - FinishRotationThreshold )
			return;
	}
	GetStateFrame()->LatentAction = 0;
	unguardexec;
}
IMPLEMENT_FUNCTION( AController, AI_PollFinishRotation, execPollFinishRotation );

// Stock 0x1037e800: where and when the enemy was last seen (and detected), and from where.
void AController::EnemySeen( const FVector& EnemyLocation )
{
	FLOAT Now = GetLevel()->TimeSeconds;
	LastEnemySeenLocation = EnemyLocation;
	LastEnemySeeingLocation = Pawn->Location;
	LastEnemySeenTime = Now;
	LastEnemyDetectedLocation = EnemyLocation;
	LastEnemyDetectionLocation = Pawn->Location;
	LastEnemyDetectedTime = Now;
}

// Stock 0x1037ea00.
AActor* AController::HandleSpecial( AActor* bestPath, INT bClearSpecialColliders )
{
	guard(AController::HandleSpecial);
	if ( !Pawn->bCanDoSpecial || GoalList[3] )
		return bestPath;	//limit AI special handling depth
	AActor* newGoal = bestPath->eventSpecialHandling(Pawn);
	if ( newGoal && (newGoal != bestPath) )
	{
		if ( Pawn->actorReachable(newGoal) )
			return newGoal;
		UBOOL bCanReachGoal = 0;
		if ( Pawn->findPathToward( newGoal, newGoal->Location, NULL, 1, bClearSpecialColliders, 0.f, bCanReachGoal ) > 0.f )
			bestPath = SetPath( 0, bClearSpecialColliders );
	}
	return bestPath;
	unguard;
}

// Stock 0x103064b0.
INT AController::AcceptNearbyPath( AActor* goal )
{
	return false;
}

// Stock 0x1037eb30.
INT AAIController::AcceptNearbyPath( AActor* goal )
{
	return goal && goal->IsA(APawn::StaticClass());
}

// Stock 0x103818f0: the move toward an actor, with the tactical move the script asks for (TMT_Serpentine,
// TMT_Basic) on the navigation network.
void AController::execMoveToActor( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execMoveToActor);
	P_GET_ACTOR(DestinationActor);
	P_GET_BYTE(DesiredTacticalMoveType);
	P_GET_ACTOR_OPTX(FinalDestinationActor,NULL);
	P_GET_FLOAT_OPTX(AtFinalDestinationDistance2D,0.f);
	P_GET_ACTOR_OPTX(ViewFocus,NULL);
	P_GET_FLOAT_OPTX(Speed,DefaultMoveSpeed);
	P_FINISH;

	if( Speed <= 0.f )
		Speed = 1.f;
	MoveFinalDestinationActor = FinalDestinationActor;
	MoveResult = MR_Error;
	MoveAtFinalDestinationDistance = (AtFinalDestinationDistance2D > 0.f) ? AtFinalDestinationDistance2D : -1.f;
	if( !DestinationActor || !Pawn )
		return;

	FVector Move = DestinationActor->Location - Pawn->Location;
	SetMoveSpeed( Pawn, Speed );
	MoveTarget = DestinationActor;
	Focus = ViewFocus ? ViewFocus : DestinationActor;
	Pawn->setMoveTimer( Move.Size(), DestinationActor );
	Destination = MoveTarget->Location;
	bAdjusting = false;
	GetStateFrame()->LatentAction = AI_PollMoveToActor;
	AdjustLoc = Destination;
	Pawn->ClearSerpentine();

	FLOAT NewDestinationOffset = 0.f;
	TacticalMoveType = DesiredTacticalMoveType;
	if( DesiredTacticalMoveType == 2 )
	{
		if( !Pawn->bSmoothTurns )
		{
			Pawn->bSmoothTurns = true;
			GLog->Logf( TEXT("Warning (%s/%s): execMoveToActor forced bSmoothTurns=true for NPC using TMT_Serpentine"), GetName(), Pawn->GetName() );
		}
		if( !DestinationActor->IsA(ANavigationPoint::StaticClass()) && Pawn->bResortToBasicTacticalMoves )
			TacticalMoveType = 1;
	}

	ANavigationPoint* NavGoal = DestinationActor->IsA(ANavigationPoint::StaticClass()) ? (ANavigationPoint*)DestinationActor : NULL;
	CurrentPath = NULL;
	if( NavGoal )
	{
		if( NavGoal->bSpecialMove )
			NavGoal->eventSuggestMovePreparation(Pawn);
		if( !Pawn->ValidAnchor() )
		{
			if( Pawn->bResortToBasicTacticalMoves && TacticalMoveType == 2 )
				TacticalMoveType = 1;
		}
		else
		{
			// if the reachspec isn't currently supported by the pawn
			// then give the pawn an opportunity to perform some latent preparation 
			CurrentPath = Pawn->Anchor->GetReachSpecTo(NavGoal);
			if( CurrentPath )
			{
				FVector PathDir = (CurrentPath->End->Location - CurrentPath->Start->Location).UnsafeNormal();
				if( (PathDir | Pawn->Rotation.Vector()) <= -0.707 )
					CurrentPath = NULL;		// (a path behind the pawn)
				else
				{
					if( !CurrentPath->supports( (INT)Pawn->CollisionRadius, (INT)Pawn->CollisionHeight, Pawn->calcMoveFlags(), (INT)Pawn->MaxFallSpeed ) )
						eventPrepareForMove(NavGoal, CurrentPath);
					if( TacticalMoveType == 2 )
					{
						CurrentPathDir = PathDir;
						Pawn->StartNewSerpentine( PathDir, CurrentPath->Start->Location );
					}
					else
						CurrentPathDir = FVector(0.f,0.f,0.f);
				}
			}
		}

		if( !Pawn->bSmoothTurns )
		{
			ANavigationPoint* NavTarget = MoveTarget && MoveTarget->IsA(ANavigationPoint::StaticClass()) ? (ANavigationPoint*)MoveTarget : NULL;
			if( TacticalMoveType != 0 && NavTarget && NavTarget->bNeverUseStrafing )
				TacticalMoveType = 0;
		}
		else if( !NavGoal->bNeverUseStrafing && !NavGoal->bForceNoStrafing )
		{
			if( CurrentPath && TacticalMoveType != 2 )
			{
				// round corners smoothly
				// start serpentine dir in current direction
				Pawn->SerpentineTime = 0.f;
				Pawn->SerpentineDir = Pawn->Velocity.SafeNormal();
				Pawn->SerpentineDist = Clamp((FLOAT)CurrentPath->CollisionRadius - Pawn->CollisionRadius,0.f,4.f * Pawn->CollisionRadius)
										* (appFrand() + 0.5f);
				FLOAT DP = Pawn->SerpentineDir | CurrentPathDir;
				FLOAT DistModifier = 1.f - DP*DP*DP*DP;
				if( (DP < 0.f) && (DistModifier < 0.5f) )
					Pawn->SerpentineTime = 0.8f;
				else
					Pawn->SerpentineDist *= DistModifier; 
			}
			if( NavGoal != RouteGoal )
				NewDestinationOffset = (appFrand() * 0.3f + 0.7f) * ::Max(0.f, Pawn->NextPathRadius - Pawn->CollisionRadius);
		}
	}
	Pawn->DestinationOffset = NewDestinationOffset;
	Pawn->NextPathRadius = 0.f;
	if( !bPreparingMove )
	{
		MoveResult = Pawn->moveToward( Destination, MoveTarget );
		if( MoveResult == MR_DestinationReached )
			MoveResult = MR_DestinationReachedPending;
		else if( MoveResult == MR_DestinationReachedFinal )
			MoveResult = MR_DestinationReachedFinalPending;
	}
	unguardexec;
}

/*-----------------------------------------------------------------------------
	Sight.
-----------------------------------------------------------------------------*/

// Stock 0x1037d800: from the eyes to the middle of the other actor, then to its eyes.
DWORD AController::LineOfSightToFast( AActor* Other, DWORD TraceFlags )
{
	guard(AController::LineOfSightToFast);
	if( !Other || !Pawn )
		return 0;
	FVector ViewPoint = Pawn->Location;
	ViewPoint.Z += Pawn->BaseEyeHeight;
	FCheckResult Hit(1.f);
	GetLevel()->SingleLineCheck( Hit, this, Other->Location, ViewPoint, TraceFlags );
	if( Hit.Actor )
	{
		if( Hit.Actor != Other )
		{
			FVector OtherEyes = Other->Location;
			if( Other->IsA(APawn::StaticClass()) )
				OtherEyes.Z += ((APawn*)Other)->BaseEyeHeight;
			else
				OtherEyes.Z += Other->CollisionHeight * 0.85;
			GetLevel()->SingleLineCheck( Hit, this, OtherEyes, ViewPoint, TraceFlags );
		}
		if( Hit.Actor && Hit.Actor != Other )
			return 0;
	}
	return 1;
	unguard;
}

// Stock 0x1037d9e0: the test of build 829 (middle, top and bottom, then the sides of the other actor); the
// enemy gets the fast test unless the checks must be robust, and then the sides are seen from the other's eyes.
DWORD AController::LineOfSightTo( AActor* Other, INT bUseLOSFlag, INT bRobustLOSChecks, DWORD TraceFlags )
{
	guard(AController::LineOfSightTo);
	if( !Other || !Pawn )
		return 0;

	FVector ViewPoint = Pawn->Location;
	ViewPoint.Z += Pawn->BaseEyeHeight;
	FCheckResult Hit(1.f);
	if( Other == ControllerEnemy && !bRobustLOSChecks )
		return LineOfSightToFast( Other, TraceFlags );

	GetLevel()->SingleLineCheck( Hit, this, Other->Location, ViewPoint, TraceFlags );
	if( !Hit.Actor || Hit.Actor == Other )
		return 1;

#if U2_RETAIL
	// (Stock: the squared distance stored as a float.)
	FLOAT distSq = appStoredFloat( (Other->Location - Pawn->Location).SizeSquared() );
#else
	FLOAT distSq = (Other->Location - Pawn->Location).SizeSquared();
#endif
	if( distSq > 64000000.f )
		return 0;
	if( (!bIsPlayer || !Other->IsA(APawn::StaticClass())) && distSq > 4000000.f )
		return 0;

	//try viewpoint to head
	if( !bUseLOSFlag || !bLOSflag )
	{
		GetLevel()->SingleLineCheck( Hit, this, Other->Location + FVector(0.f,0.f,Other->CollisionHeight), ViewPoint, TraceFlags );
		if( !Hit.Actor || Hit.Actor == Other )
			return 1;
		GetLevel()->SingleLineCheck( Hit, this, Other->Location - FVector(0.f,0.f,Other->CollisionHeight), ViewPoint, TraceFlags );
		if( !Hit.Actor || Hit.Actor == Other )
			return 1;
	}
	if( (!bUseLOSFlag || bLOSflag) && (Other->CollisionRadius / distSq * Other->CollisionRadius >= 0.0001f) )
	{
		//try checking sides - look at dist to four side points, and cull furthest and closest
		AActor* Target = Other;
		if( bRobustLOSChecks && Other->IsA(APawn::StaticClass()) )
		{
			ViewPoint = Other->Location;
			ViewPoint.Z += ((APawn*)Other)->BaseEyeHeight;
			Target = Pawn;
		}
		FVector SideDir = (ViewPoint - Target->Location) ^ FVector(0.f,0.f,1.f);
		SideDir.Normalize();
		FVector Points[2];
#if U2_RETAIL
		// (Stock: the radius times the side direction comes from an out-of-line product, stored.)
		FVector Side( appStoredFloat( (DOUBLE)Target->CollisionRadius*SideDir.X ), appStoredFloat( (DOUBLE)Target->CollisionRadius*SideDir.Y ),
			appStoredFloat( (DOUBLE)Target->CollisionRadius*SideDir.Z ) );
		Points[0] = Target->Location - Side;
		Points[1] = Target->Location + Side;
#else
		Points[0] = Target->Location - Target->CollisionRadius * SideDir;
		Points[1] = Target->Location + Target->CollisionRadius * SideDir;
#endif
		GetLevel()->SingleLineCheck( Hit, this, Points[0], ViewPoint, TraceFlags );
		if( Hit.Actor && Hit.Actor != Target )
		{
			GetLevel()->SingleLineCheck( Hit, this, Points[1], ViewPoint, TraceFlags );
			if( Hit.Actor && Hit.Actor != Target )
				return 0;
		}
		return 1;
	}
	return 0;
	unguard;
}

// Stock 0x1037e890: a pawn that loses its enemy beyond its SightRadius does so.
void AController::CheckEnemyVisible()
{
	guard(AController::CheckEnemyVisible);
	clock(GetLevel()->SeeCycles);
	if( (!Pawn->bSightRadiusLoseEnemy || (Pawn->Location - ControllerEnemy->Location).Size() <= Pawn->SightRadius)
		&& LineOfSightTo( ControllerEnemy, 0, 1, TRACE_World|TRACE_StopAtFirstHit ) )
		EnemySeen( ControllerEnemy->Location );
	else
		eventEnemyNotVisible();
	unclock(GetLevel()->SeeCycles);
	unguard;
}

// Stock 0x10382140: Legend's sight: radii by attitude (SightRadius, SightRadiusFriend(Alert)), the other pawn's
// Visibility and SeenRadius, SeeOtherOdds, the field of view out of SeenRadiusNoFOV; a pawn that cannot move
// (MaxDesiredSpeed <= 0) has no limits but the radius and takes the fast line test.
DWORD AController::SeeActor( AActor* Other, INT bMaySkipChecks, INT bRobustLOSChecks, EAttitude Attitude, INT bAlert, DWORD TraceFlags )
{
	guard(AController::SeeActor);
	if( !Other || !Pawn )
		return 0;
	if( Other == ControllerEnemy )
		return LineOfSightTo( Other, 0, bRobustLOSChecks, TraceFlags );
	if( bMaySkipChecks )
		bLOSflag = !bLOSflag;

	FLOAT MaxDist;
	if( Attitude == ATTITUDE_Friend )
		MaxDist = bAlert ? Pawn->SightRadiusFriendAlert : Pawn->SightRadiusFriend;
	else
		MaxDist = Pawn->SightRadius;
	UBOOL bStationary = (Pawn->MaxDesiredSpeed <= 0.f);
	FLOAT NoFOVRadius = -1.f;
	if( Other->IsA(APawn::StaticClass()) )
	{
		APawn* OtherPawn = (APawn*)Other;
		FLOAT Radius = bStationary ? MaxDist : ::Min(MaxDist, OtherPawn->SeenRadius);
		FLOAT VisFactor = OtherPawn->Visibility * 0.0078125f;
		if( VisFactor > 1.f )
			VisFactor = 1.f;
		NoFOVRadius = OtherPawn->SeenRadiusNoFOV;
#if U2_RETAIL
		MaxDist = appStoredFloat( VisFactor * Radius );
#else
		MaxDist = VisFactor * Radius;
#endif
	}
	if( MaxDist <= 0.f )
		return 0;

#if U2_RETAIL
	// (Stock: the radius, its square and the squared distance are stored as floats before they are compared.)
	FLOAT MaxDistSq = appStoredFloat( (DOUBLE)MaxDist * MaxDist );
	FLOAT DistSq = appStoredFloat( (Other->Location - Pawn->Location).SizeSquared() );
#else
	FLOAT MaxDistSq = MaxDist * MaxDist;
	FLOAT DistSq = (Other->Location - Pawn->Location).SizeSquared();
#endif
	if( DistSq > MaxDistSq )
		return 0;
	if( !bStationary && bMaySkipChecks )
	{
		if( (DistSq > MaxDistSq * 0.25f) && (appFrand() < 0.5) )
			return 0;
		if( (Pawn->Region.Zone != Other->Region.Zone) && (MaxDistSq * 0.04f < appFrand() * DistSq) )
			return 0;
	}
	if( Pawn->SeeOtherOdds > 0.f )
	{
		if( !appFDecision(Pawn->SeeOtherOdds) )
			return 0;
		return LineOfSightToFast( Other, TraceFlags );
	}

	UBOOL bCheckedFOV = 0;
	FVector SightDir(0.f,0.f,0.f), LookDir(0.f,0.f,0.f);
	if( NoFOVRadius <= 0.f || (Other->Location - Pawn->Location).Size() > NoFOVRadius )
	{
		// check field of view
		bCheckedFOV = 1;
		SightDir = (Other->Location - Pawn->Location).SafeNormal();
		LookDir = Rotation.Vector();
		if( (SightDir | LookDir) < Pawn->PeripheralVision )
			return 0;
	}
	if( bStationary )
		return LineOfSightToFast( Other, TraceFlags );
	if( bMaySkipChecks && (appFrand() * DistSq > MaxDistSq * 0.01f) )
	{
		if( bCheckedFOV )
		{
			// lower FOV vertically
			SightDir.Z *= 2.f;
			SightDir.Normalize();
			if( (SightDir | LookDir) < Pawn->PeripheralVision )
				return 0;
		}
		// notice other pawns at very different heights less than those at same height
#if U2_RETAIL
		// (Stock: the height difference and the random number are stored as floats.)
		FLOAT heightMod = appStoredFloat( Abs( appStoredFloat( (DOUBLE)Other->Location.Z - Pawn->Location.Z ) ) );
		FLOAT HeightOdds = appStoredFloat( appFrand() );
		if( HeightOdds < (DOUBLE)heightMod/DistSq * heightMod )
			return 0;
#else
		FLOAT heightMod = Abs(Other->Location.Z - Pawn->Location.Z);
		if( appFrand() < heightMod/DistSq * heightMod )
			return 0;
#endif
	}
	return LineOfSightTo( Other, bMaySkipChecks, bRobustLOSChecks, TraceFlags );
	unguard;
}

// Stock 0x103825e0: the other controllers that wait for it (SightCounter run out) may see this pawn.
void AController::ShowSelf()
{
	guard(AController::ShowSelf);
	if( !Pawn->Visibility || IgnoredByOthers() )
		return;
	clock(GetLevel()->SeeCycles);
	for( AController *C=Level->ControllerList; C!=NULL; C=C->nextController )
	{
		if( C!=this && !C->bStasis && C->Pawn && (C->SightCounter < 0.f) )
		{
			UBOOL bAlert = (ControllerEnemy != NULL) || Pawn->bAlert;
			UBOOL bSeeEnemy = C->IsProbing(NAME_SeeEnemy);
			UBOOL bSeeFriend = C->IsProbing(NAME_SeeFriend);
			UBOOL bSeeAlertFriend = bAlert && C->IsProbing(NAME_SeeAlertFriend);
			if( bSeeEnemy || bSeeFriend || bSeeAlertFriend )
			{
				EAttitude Attitude = C->GetAttitudeTo( Pawn );
				if( ((Attitude == ATTITUDE_Enemy) && bSeeEnemy) || ((Attitude == ATTITUDE_Friend) && (bSeeFriend || bSeeAlertFriend)) )
				{
					if( C->SeeActor( Pawn, 1, 0, Attitude, bAlert, TRACE_World|TRACE_StopAtFirstHit ) )
					{
						if( Attitude == ATTITUDE_Enemy )
						{
							if( C->Pawn )
								C->EnemySeen( Pawn->Location );
							C->eventSeeEnemy( Pawn );
						}
						else if( bSeeAlertFriend )
							C->eventSeeAlertFriend( Pawn );
						else if( bSeeFriend )
							C->eventSeeFriend( Pawn );
					}
				}
			}
		}
		if( !Pawn )
			break;
	}
	unclock(GetLevel()->SeeCycles);
	unguard;
}

// Stock 0x1037f060: the pawn put at TestLocation with the test size; true when the other pawn cannot see it there.
INT AController::CheckLOSFor( const APawn& Other, const FVector& TestLocation, FLOAT TestRadius, FLOAT TestHeight )
{
	guard(AController::CheckLOSFor);
	Pawn->SetCollisionSize( TestRadius, TestHeight );
	if( GetLevel()->FarMoveActor( Pawn, TestLocation, 1, 0, 0 ) )
		return !Other.Controller->LineOfSightTo( Pawn, 0, 1, TRACE_ProjTargets|TRACE_StopAtFirstHit );
	return 0;
	unguard;
}

// Stock 0x10381700.
void AController::execLineOfSightTo( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execLineOfSightTo);
	P_GET_ACTOR(Other);
	P_GET_UBOOL_OPTX(bRobustLOSChecks,0);
	P_GET_INT_OPTX(TraceFlags,TRACE_World|TRACE_StopAtFirstHit);
	P_FINISH;
	*(DWORD*)Result = LineOfSightTo( Other, 0, bRobustLOSChecks, TraceFlags );
	unguardexec;
}

// Stock 0x10382a40.
void AController::execCanSee( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execCanSee);
	P_GET_ACTOR(Other);
	P_GET_UBOOL_OPTX(bRobustLOSChecks,0);
	P_GET_INT_OPTX(TraceFlags,TRACE_World|TRACE_StopAtFirstHit);
	P_FINISH;
	*(DWORD*)Result = SeeActor( Other, 0, bRobustLOSChecks, ATTITUDE_None, 0, TraceFlags );
	unguardexec;
}

/*-----------------------------------------------------------------------------
	Hearing (Legend: hearing radius from HearingThreshold and Alertness; zone, line of sight, muffled and
	around-corner hearing by the pawn's flags).
-----------------------------------------------------------------------------*/

// Stock 0x1037df00.
INT AController::CanHear( FVector NoiseLoc, FLOAT Loudness, AActor* Other )
{
	guard(AController::CanHear);
	if ( !Other->Instigator || !Other->Instigator->Controller || !Pawn )
		return 0;

	FLOAT DistSq = (Pawn->Location - NoiseLoc).SizeSquared();
	FLOAT Perceived = ::Max(Pawn->Alertness + 1.f, 0.f) * Pawn->HearingThreshold * Pawn->HearingThreshold * Loudness;
	if ( DistSq > Perceived )
		return 0;

	if ( (Pawn->bSameZoneHearing || Pawn->bAdjacentZoneHearing) && (Pawn->Region.Zone == Other->Region.Zone) )
		return 1;
	if ( Pawn->bAdjacentZoneHearing && (GetLevel()->Model->Zones[Pawn->Region.ZoneNumber].Connectivity & ((QWORD)1 << Other->Region.ZoneNumber)) )
		return 1;
	if ( !Pawn->bLOSHearing )
		return 0;

	FVector ViewPoint = Pawn->Location;
	ViewPoint.Z += Pawn->BaseEyeHeight;
	FCheckResult Hit(1.f);
	GetLevel()->SingleLineCheck( Hit, this, NoiseLoc, ViewPoint, TRACE_Level );
	if ( Hit.Time == 1.f )
		return 1;

	if ( Pawn->bMuffledHearing && (DistSq * 4.f < Perceived) )
	{
		// the walls between muffle the noise by their thickness
		FCheckResult HitIn(1.f), HitOut(1.f);
		GetLevel()->SingleLineCheck( HitIn, this, NoiseLoc, ViewPoint, TRACE_Level );
		GetLevel()->SingleLineCheck( HitOut, this, ViewPoint, NoiseLoc, TRACE_Level );
		FLOAT Thickness = (HitIn.Location - HitOut.Location).SizeSquared();
		if ( Thickness * Thickness + DistSq * 4.f < Perceived )
			return 1;
	}

	if ( Pawn->bAroundCornerHearing )
	{
		// a path node near both, that sees both, carries the noise; the 32 closest are tried
		Perceived *= 0.125f;
		ANavigationPoint* Nodes[32];
		INT Keys[32];
		INT Num = 0;
		for ( ANavigationPoint* Nav=Level->NavigationPointList; Nav; Nav=Nav->nextNavigationPoint )
		{
			if ( !Nav->bPropagatesSound )
				continue;
			FLOAT NavDistSq = (Nav->Location - Pawn->Location).SizeSquared();
			FLOAT OtherDistSq = (Nav->Location - Other->Location).SizeSquared();
			if ( NavDistSq < Perceived && OtherDistSq < Perceived )
			{
				INT Key = (INT)(NavDistSq + OtherDistSq);
				INT i = 0;
				while ( i < Num && Keys[i] < Key )
					i++;
				if ( i < 32 )
				{
					INT Last = (Num < 32) ? Num : 31;
					for ( INT j=Last; j>i; j-- )
					{
						Nodes[j] = Nodes[j-1];
						Keys[j] = Keys[j-1];
					}
					Nodes[i] = Nav;
					Keys[i] = Key;
					if ( Num < 32 )
						Num++;
				}
			}
		}
		for ( INT i=0; i<Num; i++ )
			if ( GetLevel()->Model->FastLineCheck( Nodes[i]->Location, NoiseLoc )
				&& GetLevel()->Model->FastLineCheck( Nodes[i]->Location, ViewPoint ) )
				return 1;
	}
	return 0;
	unguard;
}

// Stock 0x1037e440: the noise goes to the controllers whose enemy its maker is (only those with the same tag,
// unless a player is involved).
void AActor::CheckNoiseHearing( FLOAT Loudness )
{
	guard(AActor::CheckNoiseHearing);

	FLOAT CurrentTime = GetLevel()->TimeSeconds;

	// allow only one noise per 0.2 seconds from a given instigator & area (within 50 units) unless much louder 
	// check the two sound slots
	if ( (Instigator->noise1time > CurrentTime - 0.2f)
		 && ((Instigator->noise1spot - Location).SizeSquared() < 2500.f) 
		 && (Instigator->noise1loudness >= 0.9f * Loudness) )
		return;
	if ( (Instigator->noise2time > CurrentTime - 0.2f)
		 && ((Instigator->noise2spot - Location).SizeSquared() < 2500.f) 
		 && (Instigator->noise2loudness >= 0.9f * Loudness) )
		return;

	// put this noise in a slot
	if ( Instigator->noise1time < CurrentTime - 0.18f )
	{
		Instigator->noise1time = CurrentTime;
		Instigator->noise1spot = Location;
		Instigator->noise1loudness = Loudness;
	}
	else if ( Instigator->noise2time < CurrentTime - 0.18f )
	{
		Instigator->noise2time = CurrentTime;
		Instigator->noise2spot = Location;
		Instigator->noise2loudness = Loudness;
	}
	else if ( (((Instigator->noise1spot - Location).SizeSquared() < 2500.f) && (Instigator->noise1loudness <= Loudness))
			|| (Instigator->noise2loudness <= Loudness) ) 
	{
		Instigator->noise1time = CurrentTime;
		Instigator->noise1spot = Location;
		Instigator->noise1loudness = Loudness;
	}

	UBOOL bOnlyTagged = !Instigator->IsPlayer()
		&& (!Instigator->Controller->ControllerEnemy || !Instigator->Controller->ControllerEnemy->IsPlayer());
	for ( AController *C=Level->ControllerList; C!=NULL; C=C->nextController )
		if ( (C->GetAttitudeTo(Instigator) == ATTITUDE_Enemy) && C->IsProbing(NAME_HearNoise)
			&& (!bOnlyTagged || (C->Tag == Tag))
			&& C->CanHear(Location, Loudness, this) )
			C->eventHearNoise(Loudness, this);

	unguard;
}

// Stock 0x10378dd0: the node evaluator of FindRandomDest; end points are worth more.
static FLOAT FindRandomPath( ANavigationPoint* CurrentNode, APawn* seeker, FLOAT bestWeight )
{
	if ( CurrentNode->bEndPoint )
		return appFrand() + 1000.f;
	return appFrand();
}

// Stock 0x10381530.
void AController::execFindRandomDest( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execFindRandomDest);
	P_GET_UBOOL_OPTX(bClearPaths,0);
	P_GET_UBOOL_OPTX(bClearSpecialColliders,1);
	P_FINISH;
	if ( !Pawn )
		return;
	UnClockScriptCycles();
	clock(GetLevel()->FindPathCycles);
	if ( bClearPaths )
		Pawn->clearPaths();
	ANavigationPoint* bestPath = NULL;
	UBOOL bCanReachGoal = 0;
	if ( Pawn->findPathToward( NULL, FVector(0,0,0), &FindRandomPath, 1, bClearSpecialColliders, 0.f, bCanReachGoal ) > 0.f
		&& RouteGoal && RouteGoal->IsA(ANavigationPoint::StaticClass()) )
		bestPath = (ANavigationPoint*)RouteGoal;
	unclock(GetLevel()->FindPathCycles);
	ClockScriptCycles();
	*(ANavigationPoint**)Result = bestPath; 
	unguardexec;
}

// Stock 0x10381820.
void AController::execEndClimbLadder( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execEndClimbLadder);
	P_FINISH;
	if ( (GetStateFrame()->LatentAction == AI_PollMoveToActor)
		&& Pawn && MoveTarget && MoveTarget->IsA(ALadder::StaticClass()) )
	{
		if ( Pawn->IsOverlapping(MoveTarget) )
			Pawn->Anchor = (ANavigationPoint*)MoveTarget;
		GetStateFrame()->LatentAction = 0;
	}
	unguardexec;
}

// Stock 0x10382870: a mover in the way of a navigation point is the script's business; else the pawn tries to
// get around the wall (the tactical move turns the other way).
void AAIController::AdjustFromWall( FVector HitNormal, AActor* HitActor )
{
	guard(AAIController::AdjustFromWall);
	if ( !bAdjustFromWalls )
		return;
	if ( (GetStateFrame()->LatentAction != AI_PollMoveToPoint) && (GetStateFrame()->LatentAction != AI_PollMoveToActor) )
		return;
	if ( Pawn && MoveTarget && HitActor && HitActor->IsA(AMover::StaticClass()) && MoveTarget->HasAssociatedLevelGeometry(HitActor) )
	{
		ANavigationPoint* Nav = MoveTarget->IsA(ANavigationPoint::StaticClass()) ? (ANavigationPoint*)MoveTarget : NULL;
		if ( Nav && Nav->eventSuggestMovePreparation(Pawn) )
			return;
		eventNotifyHitMover( HitNormal, (AMover*)HitActor );
		return;
	}
	if ( !bAdjusting )
	{
		if ( TacticalMoveType == 2 )
			Pawn->SerpentineDir *= -1.f;
		else if ( TacticalMoveType == 1 )
			bTacticalDir = !bTacticalDir;
		if ( Pawn->PickWallAdjust(HitNormal) )
			return;
	}
	MoveTimer = -1.f;
	unguard;
}

// Stock 0x103d7c10.
void AAIController::ClockScriptCycles()
{
	if( GScriptEntryTag > 0 )
		clock(GetLevel()->PCNPCScriptCycles);
}

// Stock 0x103d7c40.
void AAIController::UnClockScriptCycles()
{
	if( GScriptEntryTag > 0 )
		unclock(GetLevel()->PCNPCScriptCycles);
}

// Stock 0x10308b60.
FRotator AController::GetAimRotation()
{
	return AimRotation;
}

/*-----------------------------------------------------------------------------
	Cover (Legend): places where the pawn cannot be seen by the pawn it avoids.
-----------------------------------------------------------------------------*/

// Stock 0x1063bda8: the default pawn of the class whose size the cover tests take.
static APawn* GCoverPawnDefaults = NULL;

// Stock 0x1037f160: not near a place the controller fears, and out of the other pawn's sight there.
INT AController::IsSafeSpot( const FVector& TestLocation, const APawn& PawnToAvoid )
{
	guard(AController::IsSafeSpot);
	for( INT i=0; i<FearLocations.Num(); i++ )
		if( GetLevel()->TimeSeconds < FearLocations(i).ExpireTime && (FearLocations(i).Location - TestLocation).Size() < 384.f )
			return 0;
	FVector OldLocation = Pawn->Location;
	FLOAT OldRadius = Pawn->CollisionRadius;
	FLOAT OldHeight = Pawn->CollisionHeight;
	INT bSafe = CheckLOSFor( PawnToAvoid, TestLocation, GCoverPawnDefaults->CollisionRadius, GCoverPawnDefaults->CollisionHeight );
	Pawn->SetCollisionSize( OldRadius, OldHeight );
	GetLevel()->FarMoveActor( Pawn, OldLocation, 1, 1, 0 );
	return bSafe;
	unguard;
}

// Stock 0x1037f2f0: 0 not safe, 1 safe, 2 safe and reachable (close enough to test); with bPathable a place on
// the network counts.
INT AController::ValidCoverLocation( const FVector& TestLocation, const APawn& PawnToAvoid, FLOAT DistSq, INT bTestReach, INT bPathable )
{
	guard(AController::ValidCoverLocation);
	if( !IsSafeSpot( TestLocation, PawnToAvoid ) )
		return 0;
	if( !bTestReach )
		return 1;
	if( DistSq <= 1440000.0 && PointReachable( TestLocation, 1440000.f ) )
		return 2;
	if( bPathable )
		return FindPathToPoint( TestLocation, NULL, 1, 1, 0 ) == PR_Reachable;
	return 0;
	unguard;
}

// The cover actors of the level that are world geometry block while cover is tested (inline in the stock
// execValidCoverActor, which logs a bad entry with the time, and execFindCoverSpot, which logs it without).
static void SetCoverActorCollision( AController* C, UBOOL bOn, UBOOL bLogTime )
{
	for( INT i=0; i<C->Level->CoverActorList.Num(); i++ )
	{
		AActor* A = C->Level->CoverActorList(i);
		if( !A || A->bDeleteMe )
		{
			if( bLogTime )
				debugf( NAME_DevSpam, TEXT("%8.3f WARNING: CoverActorList contains invalid entry at %d!"), C->GetLevel()->TimeSeconds, i );
			else
				debugf( NAME_DevSpam, TEXT("WARNING: CoverActorList contains invalid entry at %d!"), i );
		}
		else if( A->bWorldGeometry )
			A->SetCollision( bOn, bOn, bOn );
	}
}

// Stock 0x10380230.
void AController::execValidCoverActor( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execValidCoverActor);
	P_GET_ACTOR(CoverActor);
	P_GET_OBJECT(APawn,PawnToAvoid);
	P_GET_UBOOL(bTestReach);
	P_FINISH;
	if( !Pawn || !Pawn->Controller || !PawnToAvoid || !PawnToAvoid->Controller )
	{
		*(DWORD*)Result = 1;
		return;
	}
	if( !CoverActor )
	{
		*(DWORD*)Result = 0;
		return;
	}
	GCoverPawnDefaults = (APawn*)Pawn->GetClass()->GetDefaultObject();
	SetCoverActorCollision( this, 1, 1 );
	FLOAT DistSq = (CoverActor->Location - Pawn->Location).SizeSquared();
	*(DWORD*)Result = ValidCoverLocation( CoverActor->Location, *PawnToAvoid, DistSq, bTestReach, 1 );
	SetCoverActorCollision( this, 0, 1 );
	unguardexec;
}

// Stock 0x1063c2c8 (64 entries) and 0x1063bdac (their number): the places the current cover search found,
// nearest to the pawn first.
struct FCoverCandidate
{
	FVector	Location;
	FLOAT	DistSq;		// from the pawn
	INT		Type;		// where it came from: 5 navigation point, 2 cover point, 3 cover volume, 1 other cover actor (never read)
};
static FCoverCandidate GCoverCandidates[64];
static INT GNumCoverCandidates = 0;

// Stock 0x1037f420: a found place is a destination when it is safe and directly reachable (2), or with
// bIncludePathable pathable (1), the direction to it from the pawn makes a cosine in [CosMaxAngle,
// CosMinAngle] with the direction to the pawn to avoid, and a pathable place's path (the straight distance,
// then the summed squared legs of the route cache) is not longer than MaxDistSq. MinDistSq is not used.
INT AController::ValidCoverDestination( const FVector& TestLocation, const APawn& PawnToAvoid, FLOAT DistSq, FLOAT MinDistSq, FLOAT MaxDistSq, FLOAT CosMaxAngle, FLOAT CosMinAngle, INT bIncludePathable )
{
	guard(AController::ValidCoverDestination);
	if( DistSq > 1440000.0 && !bIncludePathable )
		return 0;
	INT Valid = ValidCoverLocation( TestLocation, PawnToAvoid, DistSq, 1, bIncludePathable );
	if( !Valid )
		return 0;
	FVector ToAvoid = PawnToAvoid.Location - Pawn->Location;
	FVector ToCover = TestLocation - Pawn->Location;
	FLOAT CosAngle = ToAvoid.SafeNormal() | ToCover.SafeNormal();
	if( CosAngle < CosMaxAngle || CosAngle > CosMinAngle )
		return 0;
	if( Valid == 2 )
		return 2;
	FLOAT PathDistSq = (Pawn->Location - TestLocation).SizeSquared();
	if( PathDistSq > MaxDistSq )
		return 0;
	for( INT i=1; i<16; i++ )
	{
		if( RouteCache[i-1] )
		{
			if( !RouteCache[i] )
			{
				// The last leg: the stock computes it and does not test it.
				PathDistSq += (RouteCache[i-1]->Location - TestLocation).SizeSquared();
				break;
			}
			PathDistSq += (RouteCache[i-1]->Location - RouteCache[i]->Location).SizeSquared();
		}
		if( PathDistSq > MaxDistSq )
			return 0;
	}
	return 1;
	unguard;
}

// Stock 0x1037f710: the floor under TestLocation (traced 4096 down) must be world geometry; the pawn is put
// there (FarMoveActor finds the spot it fits) and back. The place it got is added to the candidates (sorted by
// distance, at most 64) when its squared distance from the pawn and its height above the pawn are in range,
// no living team mate's current cover spot is within 100 of it, the list is not full of nearer places, and
// with bTraceCheck the line from the eyes of the pawn to avoid to it is blocked.
void AController::MaybeAddCoverLocation( const FVector& TestLocation, const APawn& PawnToAvoid, FLOAT MinDistSq, FLOAT MaxDistSq, FLOAT MinDeltaZ, FLOAT MaxDeltaZ, INT bTraceCheck, INT Type )
{
	guard(AController::MaybeAddCoverLocation);
	FVector CoverLocation(0,0,0);
	FCheckResult Hit(1.f);
	GetLevel()->SingleLineCheck( Hit, NULL, FVector(TestLocation.X, TestLocation.Y, TestLocation.Z - 4096.f), TestLocation, TRACE_World, FVector(0,0,0) );
	if( !Hit.Actor || !Hit.Actor->bWorldGeometry )
		return;
	FVector OldLocation = Pawn->Location;
	if( !GetLevel()->FarMoveActor( Pawn, Hit.Location + FVector(0.f,0.f,1.f) * GCoverPawnDefaults->CollisionHeight, 1, 0, 0 ) )
		return;
	CoverLocation = Pawn->Location;
	if( !GetLevel()->FarMoveActor( Pawn, OldLocation, 1, 1, 0 ) )
		debugf( NAME_Warning, TEXT("(ASSERT) couldn't restore location for %s in MaybeAddCoverLocation!"), Pawn->GetName() );
	FLOAT DistSq = (Pawn->Location - CoverLocation).SizeSquared();
	if( DistSq < MinDistSq || DistSq > MaxDistSq )
		return;
	FLOAT DeltaZ = CoverLocation.Z - Pawn->Location.Z;
	if( DeltaZ < MinDeltaZ || DeltaZ > MaxDeltaZ )
		return;
	if( GNumCoverCandidates == 64 && GCoverCandidates[63].DistSq <= DistSq )
		return;
	for( AController* C=GetLevel()->GetLevelInfo()->ControllerList; C; C=C->nextController )
		if( C != this && C->Pawn && C->Pawn->Health > 0 && Pawn->CompareTeams( C->Pawn, -1, 0 ) == 1 && C->CurrentCoverSpot
			&& Abs( C->CurrentCoverSpot->Location.Z - CoverLocation.Z ) < 100.0
			&& (C->CurrentCoverSpot->Location - CoverLocation).Size2D() < 100.0 )
			return;
	if( bTraceCheck )
	{
		FVector EyeLocation( PawnToAvoid.Location.X, PawnToAvoid.Location.Y, PawnToAvoid.Location.Z + PawnToAvoid.BaseEyeHeight );
		FCheckResult EyeHit(1.f);
		GetLevel()->SingleLineCheck( EyeHit, (AActor*)&PawnToAvoid, CoverLocation, EyeLocation, TRACE_ProjTargets | TRACE_StopAtFirstHit, FVector(0,0,0) );
		if( !EyeHit.Actor )
			return;
	}
	INT i;
	for( i=0; i<GNumCoverCandidates && GCoverCandidates[i].DistSq < DistSq; i++ );
	for( INT j=Min( GNumCoverCandidates-1, 62 ); j>=i; j-- )
		GCoverCandidates[j+1] = GCoverCandidates[j];
	GCoverCandidates[i].Location = CoverLocation;
	GCoverCandidates[i].DistSq = DistSq;
	GCoverCandidates[i].Type = Type;
	if( GNumCoverCandidates < 64 )
		GNumCoverCandidates++;
	unguard;
}

// Stock 0x1037fbd0: places behind a cover actor: 50 outside each trace vertex of a cover volume (away from its
// centre, traced), 50 behind a cover volume without vertices (seen from the pawn to avoid), or behind any
// other cover actor at 4 times its radius plus 50, at the height of its top.
void AController::MaybeAddCoverLocationSpecial( const AActor& CoverActor, const APawn& PawnToAvoid, FLOAT MinDistSq, FLOAT MaxDistSq, FLOAT MinDeltaZ, FLOAT MaxDeltaZ )
{
	guard(AController::MaybeAddCoverLocationSpecial);
	FVector Spot;
	INT Type;
	if( CoverActor.IsA(ACoverVolume::StaticClass()) )
	{
		const ACoverVolume& Volume = (const ACoverVolume&)CoverActor;
		if( Volume.TraceVertices.Num() )
		{
			for( INT i=0; i<Volume.TraceVertices.Num(); i++ )
			{
				const FVector& Vertex = Volume.TraceVertices(i);
				FVector Dir = FVector( Vertex.X - CoverActor.Location.X, Vertex.Y - CoverActor.Location.Y, 0.f ).SafeNormal();
				Spot = Vertex + Dir * 50.f;
				Spot.Z += 50.0;
				MaybeAddCoverLocation( Spot, PawnToAvoid, MinDistSq, MaxDistSq, MinDeltaZ, MaxDeltaZ, 1, 3 );
			}
			return;
		}
		FVector Dir = FVector( CoverActor.Location.X - PawnToAvoid.Location.X, CoverActor.Location.Y - PawnToAvoid.Location.Y, 0.f ).SafeNormal();
		Spot = CoverActor.Location + Dir * (FLOAT)(CoverActor.CollisionRadius + 50.0);
		Spot.Z += 50.0;
		Type = 3;
	}
	else
	{
		FVector Dir = FVector( CoverActor.Location.X - PawnToAvoid.Location.X, CoverActor.Location.Y - PawnToAvoid.Location.Y, 0.f ).SafeNormal();
		Spot = FVector( CoverActor.Location.X, CoverActor.Location.Y, CoverActor.Location.Z + CoverActor.CollisionHeight )
			+ Dir * (FLOAT)((CoverActor.CollisionRadius + 50.0) * 4.0);
		Type = 1;
	}
	MaybeAddCoverLocation( Spot, PawnToAvoid, MinDistSq, MaxDistSq, MinDeltaZ, MaxDeltaZ, 0, Type );
	unguard;
}

// Stock 0x1037feb0: gathers the candidates (navigation points but doors, lift centres, ladders and teleporters;
// cover points; places behind the other cover actors) without the pawn's doors, special moves and ladders, and
// spawns a CoverSpot at the nearest one ValidCoverDestination accepts.
ACoverSpot* AController::FindCoverSpot( const APawn& PawnToAvoid, FLOAT MinDistance, FLOAT MaxDistance, FLOAT MinDeltaZ, FLOAT MaxDeltaZ, FLOAT CosMinAngle, FLOAT CosMaxAngle, INT bIncludePathable )
{
	guard(AController::FindCoverSpot);
	FLOAT MinDistSq = MinDistance * MinDistance;
	FLOAT MaxDistSq = MaxDistance * MaxDistance;
	DWORD bOldCanOpenDoors = Pawn->bCanOpenDoors;
	DWORD bOldCanDoSpecial = Pawn->bCanDoSpecial;
	DWORD bOldCanClimbLadders = Pawn->bCanClimbLadders;
	Pawn->bCanOpenDoors = 0;
	Pawn->bCanDoSpecial = 0;
	Pawn->bCanClimbLadders = 0;
	GNumCoverCandidates = 0;
	for( ANavigationPoint* Nav=Level->NavigationPointList; Nav; Nav=Nav->nextNavigationPoint )
		if( !Nav->IsA(ADoor::StaticClass()) && !Nav->IsA(ALiftCenter::StaticClass())
			&& !Nav->IsA(ALadder::StaticClass()) && !Nav->IsA(ATeleporter::StaticClass()) )
			MaybeAddCoverLocation( Nav->Location, PawnToAvoid, MinDistSq, MaxDistSq, MinDeltaZ, MaxDeltaZ, 1, 5 );
	for( INT i=0; i<Level->CoverActorList.Num(); i++ )
	{
		AActor* CoverActor = Level->CoverActorList(i);
		if( !CoverActor )
			debugf( NAME_DevSpam, TEXT("%8.3f WARNING: CoverActorList is corrupt at entry %d!"), GetLevel()->TimeSeconds, i );
		else if( CoverActor->IsA(ACoverPoint::StaticClass()) )
			MaybeAddCoverLocation( CoverActor->Location, PawnToAvoid, MinDistSq, MaxDistSq, MinDeltaZ, MaxDeltaZ, 1, 2 );
		else
			MaybeAddCoverLocationSpecial( *CoverActor, PawnToAvoid, MinDistSq, MaxDistSq, MinDeltaZ, MaxDeltaZ );
	}
	INT Best = -1;
	for( INT i=0; i<GNumCoverCandidates; i++ )
	{
		if( ValidCoverDestination( GCoverCandidates[i].Location, PawnToAvoid, GCoverCandidates[i].DistSq, MinDistSq, MaxDistSq, CosMaxAngle, CosMinAngle, bIncludePathable ) )
		{
			Best = i;
			break;
		}
	}
	ACoverSpot* Spot = NULL;
	if( Best >= 0 )
		Spot = (ACoverSpot*)GetLevel()->SpawnActor( ACoverSpot::StaticClass(), NAME_None, GCoverCandidates[Best].Location, FRotator(0,0,0) );
	Pawn->bCanOpenDoors = bOldCanOpenDoors;
	Pawn->bCanDoSpecial = bOldCanDoSpecial;
	Pawn->bCanClimbLadders = bOldCanClimbLadders;
	return Spot;
	unguard;
}

// Stock 0x10380590. (The scripts: U2NPCControllerBasic's cover states, FindCoverActor, with MinDistance 0 and
// delta Z +-2048; the spot becomes CurrentCoverSpot, the destination of the move.)
void AController::execFindCoverSpot( FFrame& Stack, RESULT_DECL )
{
	guard(AController::execFindCoverSpot);
	P_GET_OBJECT(APawn,PawnToAvoid);
	P_GET_FLOAT(MinDistance);
	P_GET_FLOAT(MaxDistance);
	P_GET_FLOAT(MinDeltaZ);
	P_GET_FLOAT(MaxDeltaZ);
	P_GET_FLOAT(CosMinAngle);
	P_GET_FLOAT(CosMaxAngle);
	P_GET_UBOOL(bIncludePathable);
	P_FINISH;
	*(ACoverSpot**)Result = NULL;
	if( CosMinAngle <= CosMaxAngle )
	{
		debugf( NAME_Warning, TEXT("FindCoverSpot: CosMinAngle <= CosMaxAngle") );
		return;
	}
	if( MinDistance >= MaxDistance )
	{
		debugf( NAME_Warning, TEXT("FindCoverSpot: MinDistance >= MaxDistance") );
		return;
	}
	if( MinDeltaZ >= MaxDeltaZ )
	{
		debugf( NAME_Warning, TEXT("FindCoverSpot: MinDeltaZ >= MaxDeltaZ") );
		return;
	}
	if( bDeleteMe || !IsValid() )
	{
		debugf( NAME_Warning, TEXT("FindCoverSpot: Controller is invalid") );
		return;
	}
	if( !Pawn || Pawn->bDeleteMe || !Pawn->IsValid() )
	{
		debugf( NAME_Warning, TEXT("FindCoverSpot: Pawn is invalid") );
		return;
	}
	if( !PawnToAvoid || PawnToAvoid->bDeleteMe || !PawnToAvoid->IsValid()
		|| !PawnToAvoid->Controller || PawnToAvoid->Controller->bDeleteMe || !PawnToAvoid->Controller->IsValid() )
	{
		debugf( NAME_Warning, TEXT("FindCoverSpot: PawnToAvoid is invalid") );
		return;
	}
	GCoverPawnDefaults = (APawn*)Pawn->GetClass()->GetDefaultObject();
	SetCoverActorCollision( this, 1, 0 );
	*(ACoverSpot**)Result = FindCoverSpot( *PawnToAvoid, MinDistance, MaxDistance, MinDeltaZ, MaxDeltaZ, CosMinAngle, CosMaxAngle, bIncludePathable );
	SetCoverActorCollision( this, 0, 0 );
	unguardexec;
}

/*-----------------------------------------------------------------------------
	XMP's text (build 2226) of natives the stock code also has, compared with the stock code (session 3):
	APlayerController::execUpdateURL (stock 0x1037ebf0), execGetDefaultURL (0x10382b70), execGetEntryLevel
	(0x1037ee10), execResetKeyboard (0x1037ef70), execConsoleCommand (0x1037a9d0) and
	AController::execPickAnyTarget (0x10381200) do the same; execFindStairRotation (0x1037ae30) and
	execPickTarget (0x10380a70) are corrected where marked.
-----------------------------------------------------------------------------*/

void APlayerController::execUpdateURL( FFrame& Stack, RESULT_DECL )
{
	guard(APlayerController::execUpdateURL);

	P_GET_STR(NewOption);
	P_GET_STR(NewValue);
	P_GET_UBOOL(bSaveDefault);
	P_FINISH;

	UGameEngine* GameEngine = CastChecked<UGameEngine>( GetLevel()->Engine );
	GameEngine->LastURL.AddOption( *(NewOption + TEXT("=") + NewValue) );
	if( bSaveDefault )
		GameEngine->LastURL.SaveURLConfig( TEXT("DefaultPlayer"), *NewOption, TEXT("User") );
	unguard;
}

void APlayerController::execGetDefaultURL( FFrame& Stack, RESULT_DECL )
{
	guard(APlayerController::execGetDefaultURL);

	P_GET_STR(Option);
	P_FINISH;

	FURL URL;
	URL.LoadURLConfig( TEXT("DefaultPlayer"), TEXT("User") );

	*(FString*)Result = FString( URL.GetOption(*(Option + FString(TEXT("="))), TEXT("")) );
	unguard;
}

void APlayerController::execGetEntryLevel( FFrame& Stack, RESULT_DECL )
{
	guard(APlayerController::execGetEntryLevel);
	P_FINISH;

	check(XLevel);
	check(XLevel->Engine);
	check((UGameEngine*)(XLevel->Engine));
	check(((UGameEngine*)(XLevel->Engine))->GEntry);

	*(ALevelInfo**)Result = ((UGameEngine*)(XLevel->Engine))->GEntry->GetLevelInfo();

	unguard;
}

void APlayerController::execResetKeyboard( FFrame& Stack, RESULT_DECL )
{
	guard(APlayerController::execResetKeyboard);

	P_FINISH;

	UViewport* Viewport = Cast<UViewport>(Player);
	if( Viewport && Viewport->Input )
		ResetConfig(Viewport->Input->GetClass());
	unguard;
}

void APlayerController::execConsoleCommand( FFrame& Stack, RESULT_DECL )
{
	guard(APlayerController::execConsoleCommand);

	P_GET_STR(Command);
	P_FINISH;

	*(FString*)Result = TEXT("");
	FStringOutputDevice StrOut;
	if( Player )
	{

		Player->Exec( *Command, StrOut );
		*(FString*)Result = *StrOut;
	}
	else
	{
		GetLevel()->Engine->Exec( *Command, StrOut );
		*(FString*)Result = *StrOut;
	}

	unguard;
}

// Stock 0x1037ae30 (compared; two differences from XMP marked "retail").
void APlayerController::execFindStairRotation( FFrame& Stack, RESULT_DECL )
{
	guardSlow(APlayerController::execFindStairRotation);

	P_GET_FLOAT(deltaTime);
	P_FINISH;

	// only recommend pitch if controller has a pawn, and frame rate isn't ridiculously low

	if ( !Pawn || (deltaTime > 0.33) )
	{
		*(DWORD*)Result = Rotation.Pitch;
		return;
	}

	if (Rotation.Pitch > 32768)
		Rotation.Pitch = (Rotation.Pitch & 65535) - 65536;
	
	FCheckResult Hit(1.f);
	FRotator LookRot = Rotation;
	LookRot.Pitch = 0;
	FVector Dir = LookRot.Vector();
	FVector EyeSpot = Pawn->Location + FVector(0,0,Pawn->BaseEyeHeight);
	FLOAT height = Pawn->CollisionHeight + Pawn->BaseEyeHeight; 
	FVector CollisionSlice(Pawn->CollisionRadius,Pawn->CollisionRadius,1.f);

	GetLevel()->SingleLineCheck(Hit, this, EyeSpot + 2 * height * Dir, EyeSpot, TRACE_World, CollisionSlice);
	FLOAT Dist = 2 * height * Hit.Time;
	INT stairRot = 0;
	if (Dist > 0.8 * height)
	{
		FVector Spot = EyeSpot + 0.5 * Dist * Dir;
		FLOAT Down = 3 * height;
		GetLevel()->SingleLineCheck(Hit, this, Spot - FVector(0,0,Down), Spot, TRACE_World, CollisionSlice);
		if (Hit.Time < 1.f)
		{
			FLOAT firstDown = Down * Hit.Time;
			if (firstDown < 0.7f * height - 6.f) // then up or level
			{
				Spot = EyeSpot + Dist * Dir;
				GetLevel()->SingleLineCheck(Hit, this, Spot - FVector(0,0,Down), Spot, TRACE_World, CollisionSlice);
				stairRot = ::Max(0, Rotation.Pitch);
				if ( Down * Hit.Time < firstDown - 10 ) 
					stairRot = 3600;
			}
			else if  (firstDown > 0.7f * height + 6.f) // then down or level
			{
				GetLevel()->SingleLineCheck(Hit, this, Pawn->Location + 0.9*Dist*Dir, Pawn->Location, TRACE_World|TRACE_StopAtFirstHit);
				if (Hit.Time == 1.f)
				{
					Spot = EyeSpot + Dist * Dir;
					GetLevel()->SingleLineCheck(Hit, this, Spot - FVector(0,0,Down), Spot, TRACE_World, CollisionSlice);
					stairRot = ::Min(0, Rotation.Pitch);	// (retail; XMP left 0)
					if (Down * Hit.Time > firstDown + 10)
						stairRot = -4000;
				}
			}
		}
	}
	INT Diff = Abs(Rotation.Pitch - stairRot);
	if( (Diff > 0) && (Level->TimeSeconds - GroundPitchTime > 0.25) )
	{
		FLOAT RotRate = 4;
		if( Diff < 1000 )
			RotRate = 4000/Diff; 

		RotRate = ::Min(1.f, RotRate * deltaTime);
		stairRot = appRound(FLOAT(Rotation.Pitch) * (1 - RotRate) + FLOAT(stairRot) * RotRate);
	}
	else
	{
		if ( (Diff < 10) && (stairRot < 10) )	// (retail: not Abs)
			GroundPitchTime = Level->TimeSeconds;
		stairRot = Rotation.Pitch;
	}
	*(DWORD*)Result = stairRot; 
	unguardSlow;
}

// Stock 0x10380a70 (compared): the retail native has no MaxRange parameter (XMP's had); its range is 4000.
void AController::execPickTarget( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AController::execPickTarget);

	P_GET_FLOAT_REF(bestAim);
	P_GET_FLOAT_REF(bestDist);
	P_GET_VECTOR(FireDir);
	P_GET_VECTOR(projStart);
	P_FINISH;
	APawn *pick = NULL;
	FLOAT VerticalAim = *bestAim * 3.f - 2.f;
	FCheckResult Hit(1.f);
	const FLOAT MaxRange = 16000000.f;

	for ( AController *next=GetLevel()->GetLevelInfo()->ControllerList; next!=NULL; next=next->nextController )
	{
		// look for best controlled pawn target which is on same team
		if ( (next != this) && next->Pawn && (next->Pawn->Health > 0) && next->Pawn->bProjTarget
			&& (!PlayerReplicationInfo || !next->PlayerReplicationInfo
				|| !Level->Game->bTeamGame
				|| (PlayerReplicationInfo->Team != next->PlayerReplicationInfo->Team)) )
		{
			FVector AimDir = next->Pawn->Location - projStart;
			FLOAT newAim = FireDir | AimDir;
			FVector FireDir2D = FireDir;
			FireDir2D.Z = 0;
			FireDir2D.Normalize();
			FLOAT newAim2D = FireDir2D | AimDir;
			if ( newAim > 0 )
			{
				FLOAT FireDist = AimDir.SizeSquared();
				// only find targets which are < MaxRange units away
				if ( ((FireDist < MaxRange) 
					|| (IsAPlayerController() && (FovAngle != ((APlayerController*)this)->DefaultFOV))) )
				{
					FireDist = appSqrt(FireDist);
					newAim = newAim/FireDist;
					if ( newAim > *bestAim )
					{
						// target is more in line than current best - see if target is visible
						GetLevel()->SingleLineCheck( Hit, this, next->Pawn->Location, Pawn->Location + FVector(0,0,Pawn->EyeHeight), TRACE_World|TRACE_StopAtFirstHit );
						if( Hit.Actor ) 
							GetLevel()->SingleLineCheck( Hit, this, next->Pawn->Location + FVector(0,0,next->Pawn->EyeHeight), Pawn->Location + FVector(0,0,Pawn->EyeHeight), TRACE_World|TRACE_StopAtFirstHit );
						if ( !Hit.Actor )
						{
							pick = next->Pawn;
							*bestAim = newAim;
							*bestDist = FireDist;
						}
					}
					else if ( !pick )
					{
						// no target yet, so be more liberal about up/down error (more vertical autoaim help)
						newAim2D = newAim2D/FireDist;
						if ( (newAim2D > *bestAim) && (newAim > VerticalAim) )
						{
							GetLevel()->SingleLineCheck( Hit, this, next->Pawn->Location, Pawn->Location + FVector(0,0,Pawn->EyeHeight), TRACE_World|TRACE_StopAtFirstHit );
							if( Hit.Actor ) 
								GetLevel()->SingleLineCheck( Hit, this, next->Pawn->Location + FVector(0,0,next->Pawn->EyeHeight), Pawn->Location + FVector(0,0,Pawn->EyeHeight), TRACE_World|TRACE_StopAtFirstHit );
							if ( !Hit.Actor )
							{
								pick = next->Pawn;
								*bestDist = FireDist;
							}
						}
					}
				}
			}
		}
	}

	*(APawn**)Result = pick; 
	unguardSlow;
}

// Stock 0x10381200 (compared: the same).
void AController::execPickAnyTarget( FFrame& Stack, RESULT_DECL )
{
	guardSlow(APawn::execPickAnyTarget);

	P_GET_FLOAT_REF(bestAim);
	P_GET_FLOAT_REF(bestDist);
	P_GET_VECTOR(FireDir);
	P_GET_VECTOR(projStart);
	P_FINISH;
	AActor *pick = NULL;

	for( INT iActor=0; iActor<GetLevel()->Actors.Num(); iActor++ )
		if( GetLevel()->Actors(iActor) )
		{
			AActor* next = GetLevel()->Actors(iActor);
			if ( next->bProjTarget && !next->IsA(APawn::StaticClass()) )
			{
				FLOAT newAim = FireDir | (next->Location - projStart);
				if ( newAim > 0 )
				{
					FLOAT FireDist = (next->Location - projStart).SizeSquared();
					// only allow targets <2000 units away
					if ( FireDist < 4000000.f )
					{
						FireDist = appSqrt(FireDist);
						newAim = newAim/FireDist;
						// check if target is more in line and visible
						if ( (newAim > *bestAim) && LineOfSightTo(next, 0, 0, TRACE_World|TRACE_StopAtFirstHit) )
						{
							pick = next;
							*bestAim = newAim;
							*bestDist = FireDist;
						}
					}
				}
			}
		}

	*(AActor**)Result = pick; 
	unguardSlow;
}


/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
