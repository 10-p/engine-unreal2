/*=============================================================================
	UnRoute.cpp: Unreal AI routing code.
	Copyright 1997-1999 Epic Games, Inc. All Rights Reserved.

Revision history:
	* ...

	The routing of the retail Unreal II: Epic's of build 829 with Legend's
	changes (reach constraints, path cost multipliers of the pawn, costs and
	teams of reach specs). Written from the stock Engine.dll; each function
	names its stock address.
=============================================================================*/

#include "EnginePrivate.h"
#include "UnPath.h"

// The squared distance within which path nodes are anchors, and which the reach tests of the search allow.
#define MAXANCHORDISTSQ 1440000.f

//
// The first of the nodes (nearest first) that the pawn sees and can reach. (Stock 0x10415200.)
//
ANavigationPoint* FSortedPathList::findStartAnchor(APawn *Searcher) 
{
	guard(FSortedPathList::findStartAnchor);

	// see which nodes are visible and reachable
	FCheckResult Hit(1.f);
	for ( INT i=0; i<numPoints; i++ )
	{
		Searcher->GetLevel()->SingleLineCheck( Hit, Searcher, Path[i]->Location, Searcher->Location, TRACE_World|TRACE_StopAtFirstHit );
		if ( Hit.Actor )
			Searcher->GetLevel()->SingleLineCheck( Hit, Searcher, Path[i]->Location + FVector(0.f,0.f, Path[i]->CollisionHeight), Searcher->Location + FVector(0.f,0.f, Searcher->CollisionHeight), TRACE_World|TRACE_StopAtFirstHit );
		if ( !Hit.Actor && Searcher->actorReachable(Path[i], 1, 1, MAXANCHORDISTSQ) )
			return Path[i];
	}
	return NULL;
	unguard;
}

//
// The first of the nodes from which the end is seen and reached; bReachable tells that it is. With bAnyVisible,
// failing that, the first node the pawn fits at that sees the end. (Stock 0x104153f0.)
//
ANavigationPoint* FSortedPathList::findEndAnchor(APawn *Searcher, AActor *GoalActor, FVector EndLocation, UBOOL bAnyVisible, UBOOL& bReachable ) 
{
	guard(FSortedPathList::findEndAnchor);

	ANavigationPoint* NearestVisible = NULL;
	ULevel* MyLevel = Searcher->GetLevel();
	FVector RealLoc = Searcher->Location;
	bReachable = 0;

	// now see from which nodes EndLocation is visible and reachable
	FCheckResult Hit(1.f);
	for ( INT i=0; i<numPoints; i++ )
	{
		MyLevel->SingleLineCheck( Hit, Searcher, EndLocation, Path[i]->Location, TRACE_World|TRACE_StopAtFirstHit );
		if ( Hit.Actor )
		{
			if ( GoalActor )
				MyLevel->SingleLineCheck( Hit, Searcher, EndLocation + FVector(0.f,0.f,GoalActor->CollisionHeight), Path[i]->Location  + FVector(0.f,0.f, Path[i]->CollisionHeight), TRACE_World|TRACE_StopAtFirstHit );
			else
				MyLevel->SingleLineCheck( Hit, Searcher, EndLocation, Path[i]->Location  + FVector(0.f,0.f, Path[i]->CollisionHeight), TRACE_World|TRACE_StopAtFirstHit );
		}
		if ( !Hit.Actor )
		{
			// (the pawn stands on the node: lifted by its own height, less the node's when the node has a base)
			FLOAT Up = Searcher->CollisionHeight;
			if ( Path[i]->Base )
				Up -= Path[i]->CollisionHeight;
			FVector AdjustedDest = Path[i]->Location + FVector(0.f,0.f,Up);
			if ( MyLevel->FarMoveActor(Searcher,AdjustedDest,1,1) )
			{
				if ( GoalActor ? Searcher->actorReachable(GoalActor,1,1,MAXANCHORDISTSQ) : Searcher->pointReachable(EndLocation,1,MAXANCHORDISTSQ) )
				{
					MyLevel->FarMoveActor(Searcher, RealLoc, 1, 1);
					bReachable = 1;
					return Path[i];
				}
				else if ( bAnyVisible && !NearestVisible )
					NearestVisible = Path[i];
			}
		}
	}

	if ( Searcher->Location != RealLoc )
		MyLevel->FarMoveActor(Searcher, RealLoc, 1, 1);

	return NearestVisible;
	unguard;
}

// (Stock 0x10414ee0.)
UBOOL APawn::ValidAnchor()
{
	guard(APawn::ValidAnchor);
	if ( Anchor && !Anchor->bBlocked && ReachedDestination(Anchor->Location-Location,Anchor,0) )
		return true;
	return false;
	unguard;
}

// (Stock 0x10414fd0.)
static FLOAT FindEndPoint( ANavigationPoint* CurrentNode, APawn* seeker, FLOAT bestWeight )
{
	if ( CurrentNode->bEndPoint )
		return 1.f;
	else
		return 0.f;
}

// (Stock 0x104150e0.)
void APawn::clearPath( ANavigationPoint* Node )
{
	guard(APawn::clearPath);
	Node->bEndPoint = 0;
	Node->visitedWeight = 10000000;
	Node->nextOrdered = NULL;
	Node->prevOrdered = NULL;
	Node->previousPath = NULL;
	if ( Node->bSpecialCost )
		Node->cost = Node->eventSpecialCost(this);
	else
		Node->cost = Node->ExtraCost;
	unguard;
}

// (Stock 0x10415170.)
void APawn::clearPaths()
{
	guard(APawn::clearPaths);
	for ( ANavigationPoint* Nav=Level->NavigationPointList; Nav; Nav=Nav->nextNavigationPoint )
		clearPath(Nav);
	unguard;
}

//
// What a node costs this pawn: its cost, and what the pawn's SpecialNavigationList adds for nodes that are not
// of the listed classes. (Stock 0x104157d0.)
//
INT APawn::GetNodeCost( ANavigationPoint* Node )
{
	guard(APawn::GetNodeCost);
	if ( bSpecialNavigation && SpecialNavigationList.Num() > 0 )
	{
		INT Extra = 0;
		for ( INT i=0; i<SpecialNavigationList.Num(); i++ )
			if ( !Node->GetClass()->IsChildOf(SpecialNavigationList(i).NPClass) )
				Extra += SpecialNavigationList(i).NPCost;
		return Node->cost + Extra;
	}
	return Node->cost;
	unguard;
}

/* findPathToward()
The path to an actor or a point (NodeEval NULL), or to the best node by NodeEval. Returns the distance (or the
weight of the node found), 0 when there is no path; the path is in the controller's RouteCache.
bClearPaths: the nodes still carry an earlier search. bCanReachGoal (out, stock's last parameter) says that the
end anchor reaches the goal itself.
(Stock 0x10416090.)
*/
FLOAT APawn::findPathToward(AActor *goal, FVector GoalLocation, NodeEvaluator NodeEval, UBOOL bClearPaths, UBOOL bUseSpecialCollisionPaths, FLOAT BestWeight, UBOOL& bCanReachGoal)
{
	guard(APawn::findPathToward);

	bCanReachGoal = 1;
	NextPathRadius = 0.f;
	if ( !Level->NavigationPointList )
	{
		debugf( NAME_Warning, TEXT("APawn::findPathToward -- Level (%s) has no paths in it!?"), Level->GetFullName() );
		return 0.f;
	}

	int bSpecifiedEnd = (NodeEval == NULL);

	// a falling pawn is sought where it will land
	if ( goal && (Physics != PHYS_Flying) && goal->IsA(APawn::StaticClass()) && (goal->Physics == PHYS_Falling) )
	{
		FVector GoalRealLocation = goal->Location;
		goal->FallLanding( goal->Velocity, ((APawn*)goal)->MaxFallSpeed, 1 );
		GoalLocation = goal->Location;
		GetLevel()->FarMoveActor( goal, GoalRealLocation, 1, 1 );
		if ( (GoalLocation - Location).Size2D() < 2.f * CollisionRadius + goal->CollisionRadius )
			GoalLocation = Location;
		goal = NULL;
	}

	FVector RealLocation = Location;
	ANavigationPoint * EndAnchor = NULL;
	FLOAT EndDist=0, StartDist=0;

	if ( goal )
	{
		GoalLocation = goal->Location;

		// a walking pawn goes for the place under the goal where it stands
		if ( Physics == PHYS_Walking )
		{
			FLOAT Up = CollisionHeight;
			if ( goal->Base )
				Up -= goal->CollisionHeight;
			if ( GetLevel()->FarMoveActor( this, GoalLocation + FVector(0.f,0.f,Up), 1, 0 ) )
			{
				if ( !goal->Base )
				{
					FCheckResult Hit(1.f);
					GetLevel()->MoveActor( this, FVector(0.f,0.f,-1000.f), Rotation, Hit, 1, 1 );
				}
				GoalLocation = Location;
				GetLevel()->FarMoveActor( this, RealLocation, 1, 1 );
			}
		}

		// find EndAnchor (destination path on navigation network)
		if ( goal->IsA(ANavigationPoint::StaticClass()) )
			EndAnchor = Cast<ANavigationPoint>(goal);
		else if ( goal->IsA(APawn::StaticClass()) && ((APawn*)goal)->ValidAnchor() )
		{
			EndAnchor = ((APawn*)goal)->Anchor;
			EndDist = (EndAnchor->Location - GoalLocation).Size();
		}
	}

	if ( !ValidAnchor() )
		Anchor = NULL;

	if ( !Anchor || (!EndAnchor && bSpecifiedEnd) )
	{
		// find anchors (and clear the nodes on the way)
		FSortedPathList StartPoints, DestPoints;
		for ( ANavigationPoint *Nav=Level->NavigationPointList; Nav; Nav=Nav->nextNavigationPoint )
		{
			if ( bClearPaths )
				clearPath(Nav);
			if ( !Nav->bBlocked )
			{
				if ( !Anchor && (Nav->PathOutCount > 0) )
				{
					FLOAT DistSq = (Location - Nav->Location).SizeSquared();
					if ( DistSq < MAXANCHORDISTSQ )
						StartPoints.addPath(Nav, (INT)DistSq);
				}
				if ( !EndAnchor && bSpecifiedEnd && (Nav->PathInCount > 0) )
				{
					FLOAT DistSq = (GoalLocation - Nav->Location).SizeSquared();
					if ( DistSq < MAXANCHORDISTSQ )
						DestPoints.addPath(Nav, (INT)DistSq);
				}
			}
		}

		if ( !Anchor )
		{
			if ( StartPoints.numPoints > 0 )
			{
				Anchor = StartPoints.findStartAnchor(this);
				if ( !Anchor && ConstrainedReachability() )
				{
					// (Legend) once more without the limits on the pawn's jumps
					ConstrainedReachabilityT Saved;
					SaveReachabilityConstraints( Saved );
					ClearReachabilityConstraints();
					Anchor = StartPoints.findStartAnchor(this);
					RestoreReachabilityConstraints( Saved );
				}
			}
			if ( !Anchor )
				return 0.f;
			StartDist = (Anchor->Location - Location).Size();
			if ( StartDist <= Anchor->CollisionRadius + CollisionRadius )
				StartDist = 0.f;
		}

		if ( !EndAnchor && bSpecifiedEnd )
		{
			if ( DestPoints.numPoints <= 0 )
				return 0.f;
			UBOOL bAnyVisible = (goal && Controller->AcceptNearbyPath(goal)) ? 1 : 0;
			EndAnchor = DestPoints.findEndAnchor( this, goal, GoalLocation, bAnyVisible, bCanReachGoal );
			if ( !EndAnchor )
				return 0.f;
			EndDist = (EndAnchor->Location - GoalLocation).Size();
		}

		if ( EndAnchor == Anchor )
		{
			// no way needed: go to the goal itself, or to the anchor first
			UBOOL bGoToGoal = 0;
			if ( ReachedDestination( Anchor->Location - Location, Anchor, 0 ) )
			{
				bGoToGoal = 1;
				if ( !goal )
					return 0.f;
			}
			else if ( bCanReachGoal )
			{
				// the anchor is not on the way when the goal lies on our side of it
				FVector ToGoal = (GoalLocation - Anchor->Location).SafeNormal();
				FVector ToUs = (Location - Anchor->Location).SafeNormal();
				if ( (ToUs | ToGoal) > 0.9f )
					bGoToGoal = 1;
			}
			if ( bCanReachGoal && bGoToGoal )
				Controller->RouteCache[0] = goal;
			else
				Controller->RouteCache[0] = Anchor;
			return (GoalLocation - Location).Size();
		}
	}
	else if ( bClearPaths )
		clearPaths();

	clearPath(Anchor);
	if ( EndAnchor )
		EndAnchor->bEndPoint = 1;

	GetLevel()->FarMoveActor(this, RealLocation, 1, 1);
	Anchor->visitedWeight = (INT)StartDist;
	if ( bSpecifiedEnd )
		NodeEval = &FindEndPoint;
	ANavigationPoint* BestDest = breadthPathTo( NodeEval, Anchor, calcMoveFlags(), bUseSpecialCollisionPaths, &BestWeight );
	if ( !BestDest )
		return 0.f;
	Controller->SetRouteCache( BestDest, StartDist, EndDist );
	return BestWeight;
	unguard;
}

// (Stock 0x10414ff0.)
void FSortedPathList::addPath(ANavigationPoint *node, INT dist)
{
	guard(FSortedPathList::addPath);
	int n=0; 
	if ( numPoints > 8 )
	{
		if ( dist > Dist[numPoints/2] )
		{
			n = numPoints/2;
			if ( (numPoints > 16) && (dist > Dist[n + numPoints/4]) )
				n += numPoints/4;
		}
		else if ( (numPoints > 16) && (dist > Dist[numPoints/4]) )
			n = numPoints/4;
	}

	while ((n < numPoints) && (dist > Dist[n]))
		n++;

	if (n < MAXSORTED)
	{
		ANavigationPoint *nextPath = Path[n];
		FLOAT nextDist = Dist[n];
		Path[n] = node;
		Dist[n] = dist;
		if (numPoints < MAXSORTED)
			numPoints++;
		n++;
		while (n < numPoints) 
		{
			ANavigationPoint *afterPath = Path[n];
			FLOAT afterDist = Dist[n];
			Path[n] = nextPath;
			Dist[n] = appRound(nextDist);
			nextPath = afterPath;
			nextDist = afterDist;
			n++;
		}
	}
	unguard;
}

//-------------------------------------------------------------------------------------------------
/* breadthPathTo()
Breadth First Search through navigation network
starting from path bot is on.

Return when NodeEval function returns 1
*/

/* FindBestPathToward() assumes the desired destination is not directly reachable. 
It tries to set Destination to the location of the best waypoint, and returns true if successful
(Stock 0x10415850. bUseSpecialCollisionPaths lets reach specs marked bSpecialCollision through.)
*/
ANavigationPoint* APawn::breadthPathTo(NodeEvaluator NodeEval, ANavigationPoint *start, int moveFlags, UBOOL bUseSpecialCollisionPaths, FLOAT *Weight)
{
	guard(APawn::breadthPathTo);

	ANavigationPoint* currentnode = start;
	ANavigationPoint* nextnode = NULL;
	ANavigationPoint* BinTree = currentnode;
	ANavigationPoint* BestDest = NULL;

	INT iRadius = (INT)CollisionRadius;
	INT iHeight = (INT)CollisionHeight;
	INT iMaxFallSpeed = (INT)MaxFallSpeed;
	if ( bCanCrouch )
	{
		iHeight = (INT)CrouchHeight;
		iRadius = (INT)CrouchRadius;
	}
	int p = 0;
	int n = 0;
	int realSplit = 1;

	while ( currentnode )
	{
		FLOAT thisWeight = (*NodeEval)(currentnode, this, *Weight);
		if ( thisWeight > *Weight )
		{
			*Weight = thisWeight;
			BestDest = currentnode;
		}
		if ( *Weight >= 1.f )
			return BestDest;
		if ( n++ > 250 )
		{
			if ( *Weight > 0 )
				return BestDest;
			else
				n = 200;
		}
		if ( !currentnode->bBlocked && !HurtByVolume(currentnode) )
		{
			for ( INT i=0; i<currentnode->PathList.Num(); i++ )
			{
				UReachSpec *spec = currentnode->PathList(i);
				if ( spec->DisabledCount > 0 )
					continue;
				if ( spec->DisabledCount < 0 )
				{
					debugf( TEXT("Warning: spec between %s and %s has DisabledCount=%d (ExtraCost=%d)"), spec->Start ? spec->Start->GetName() : TEXT("NA"), spec->End ? spec->End->GetName() : TEXT("NA"), spec->DisabledCount, spec->ExtraCost );
					spec->DisabledCount = 0;
				}
				if ( spec->ExtraCost < 0 )
				{
					debugf( TEXT("Warning: spec between %s and %s has ExtraCost=%d (DisabledCount=%d )"), spec->Start ? spec->Start->GetName() : TEXT("NA"), spec->End ? spec->End->GetName() : TEXT("NA"), spec->ExtraCost, spec->DisabledCount );
					spec->ExtraCost = 0;
				}
				if ( spec->bSpecialCollision && !bUseSpecialCollisionPaths )
					continue;

				// (Legend) the spec's extra cost: not for pawns that ignore it, a quarter for the spec's own team
				INT CostAdjust = 0;
				if ( bIgnoreExtraCosts )
					CostAdjust = -spec->ExtraCost;
				else if ( (spec->SpecialTeamNumber >= 0) && CompareTeams( NULL, spec->SpecialTeamNumber, 0 ) )
					CostAdjust = (INT)(spec->ExtraCost * -0.75);

				INT SpecialCost = 0;
				if ( spec->bSpecialPath && !Controller->eventSpecialPathing( spec, SpecialCost ) )
					continue;

				if ( spec->supports(iRadius, iHeight, moveFlags, iMaxFallSpeed) )
				{
					ANavigationPoint* endnode = spec->End;

					// (Legend) the pawn's cost multipliers for the kinds of path
					FLOAT Multiplier = 1.f;
					if ( spec->CollisionHeight <= GetClass()->GetDefaultActor()->CollisionHeight )
						Multiplier = CrouchCostMultiplier / Max( WalkingPct, 0.01f );
					if ( spec->reachFlags & R_FLY )
						Multiplier *= FlyCostMultiplier;
					if ( spec->reachFlags & R_JUMP )
						Multiplier *= JumpCostMultiplier;
					if ( spec->reachFlags & R_LADDER )
						Multiplier *= LadderCostMultiplier;
					if ( spec->reachFlags & R_SWIM )
						Multiplier *= SwimCostMultiplier;
					if ( spec->reachFlags & R_DOOR )
						Multiplier *= DoorCostMultiplier;

					INT NodeCost = GetNodeCost(endnode);
					INT nextweight = (INT)( spec->Distance * Multiplier + spec->ExtraCost + NodeCost + SpecialCost + CostAdjust );
					
					int newVisit = nextweight + currentnode->visitedWeight; 
					if ( endnode->visitedWeight > newVisit )
					{
						endnode->previousPath = currentnode;
						if ( endnode->prevOrdered ) //remove from old position
						{
							endnode->prevOrdered->nextOrdered = endnode->nextOrdered;
							if (endnode->nextOrdered)
								endnode->nextOrdered->prevOrdered = endnode->prevOrdered;
							if ( BinTree == endnode )
							{
								if ( endnode->prevOrdered->visitedWeight > newVisit )
									BinTree = endnode->prevOrdered;
							}
							else if ( (endnode->visitedWeight > BinTree->visitedWeight)
								&& (newVisit < BinTree->visitedWeight) )
								realSplit--;	
						}
						else if ( newVisit > BinTree->visitedWeight )
							realSplit++;
						else
							realSplit--;
						endnode->visitedWeight = newVisit;
						if (  BinTree->visitedWeight < endnode->visitedWeight )
							nextnode = BinTree;
						else
							nextnode = currentnode;
						int numList = 0;
						while ( nextnode->nextOrdered && (nextnode->nextOrdered->visitedWeight < endnode->visitedWeight) )
						{
							if ( numList++ > 500 )
								return NULL;
							nextnode = nextnode->nextOrdered;
						}
						if (nextnode->nextOrdered != endnode)
						{
							if (nextnode->nextOrdered)
								nextnode->nextOrdered->prevOrdered = endnode;
							endnode->nextOrdered = nextnode->nextOrdered;
							nextnode->nextOrdered = endnode;
							endnode->prevOrdered = nextnode;
						}
					}
				}
			}
		}
		realSplit++;
		int move = (INT)(0.5 * realSplit);
		while ( p < move )
		{
			p++;
			if (BinTree->nextOrdered)
				BinTree = BinTree->nextOrdered;
		}
		currentnode = currentnode->nextOrdered;
	}
	return BestDest;
	unguard;
}

// (Stock 0x10415d70.)
void AController::SetRouteCache(ANavigationPoint *EndPath, FLOAT StartDist, FLOAT EndDist)
{
	guard(AController::SetRouteCache);

	RouteGoal = EndPath;
	if ( !EndPath )
		return;
	RouteDist = EndPath->visitedWeight + EndDist;

	// reverse order of linked node list
	EndPath->nextOrdered = NULL;
	while ( EndPath->previousPath )
	{
		EndPath->previousPath->nextOrdered = EndPath;
		EndPath = EndPath->previousPath;
	}
	// if the pawn is on the start node, then the first node in the path should be the next one

	if ( Pawn && (StartDist > 0.f) )
	{
		// check if second node on path is a better destination
		if ( EndPath->nextOrdered )
		{
			FLOAT TwoDist = (Pawn->Location - EndPath->nextOrdered->Location).Size();
			FLOAT PathDist = (EndPath->Location - EndPath->nextOrdered->Location).Size();
			if ( (TwoDist < 0.75f * MAXPATHDIST) && (TwoDist < PathDist) 
				&& ((Level->NetMode != NM_Standalone) || (Level->TimeSeconds - Pawn->LastRenderTime < 5.f) || (StartDist > 250.f)) )
			{
				FCheckResult Hit(1.f);
				GetLevel()->SingleLineCheck( Hit, this, EndPath->nextOrdered->Location, Pawn->Location, TRACE_World|TRACE_StopAtFirstHit );
				if ( !Hit.Actor	&& Pawn->actorReachable(EndPath->nextOrdered, 1, 1, MAXANCHORDISTSQ) )
					EndPath = EndPath->nextOrdered;
			}
		}

	}
	else if ( EndPath->nextOrdered )
		EndPath = EndPath->nextOrdered;

	// put first 16 nodes of path into the Controller's RouteCache
	for ( int i=0; i<16; i++ )
	{
		if ( EndPath )
		{
			RouteCache[i] = EndPath;
			EndPath = EndPath->nextOrdered;
		}
		else
			RouteCache[i] = NULL;
	}
	if ( Pawn && RouteCache[1] )
	{
		ANavigationPoint *FirstPath = Cast<ANavigationPoint>(RouteCache[0]);
		UReachSpec* NextSpec = NULL;
		if ( FirstPath )
		{
			ANavigationPoint *SecondPath = Cast<ANavigationPoint>(RouteCache[1]);
			if ( SecondPath )
				NextSpec = FirstPath->GetReachSpecTo(SecondPath);
		}
		if ( NextSpec )
			Pawn->NextPathRadius = NextSpec->CollisionRadius;
		else
			Pawn->NextPathRadius = 0.f;
	}
	unguard;
}



