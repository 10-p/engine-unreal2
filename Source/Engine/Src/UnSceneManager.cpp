/*=============================================================================
	UnSceneManager.cpp: Manages a Matinee scene
	Copyright 2001 Epic Games, Inc. All Rights Reserved.

	Revision history:
		* Created by Warren Marshall
		* Support for simple in-editor animated actor previewing - Erik de Neve
=============================================================================*/

#include "EnginePrivate.h"

/*-----------------------------------------------------------------------------
	ASceneManager.
-----------------------------------------------------------------------------*/

IMPLEMENT_CLASS(ASceneManager);

IMPLEMENT_CLASS(UMatObject);

IMPLEMENT_CLASS(UMatAction);
IMPLEMENT_CLASS(UActionMoveCamera);
IMPLEMENT_CLASS(UActionPause);

IMPLEMENT_CLASS(UMatSubAction);
IMPLEMENT_CLASS(USubActionFade);
IMPLEMENT_CLASS(USubActionTrigger);
IMPLEMENT_CLASS(USubActionParticleTrigger);
IMPLEMENT_CLASS(USubActionConsoleCommand);
IMPLEMENT_CLASS(USubActionFOV);
IMPLEMENT_CLASS(USubActionOrientation);
IMPLEMENT_CLASS(USubActionGameSpeed);
IMPLEMENT_CLASS(USubActionSceneSpeed);

IMPLEMENT_CLASS(ALookTarget);

void ASceneManager::PostEditChange()
{
	guard(ASceneManager::PostEditChange);
	Super::PostEditChange();
	PreparePath();
	unguard;
}

void ASceneManager::CheckForErrors()
{
	guard(ASceneManager::CheckForErrors);

	for( TArrayNoInit<class UMatAction*>::TIterator It( Actions ) ; It ; ++It )
	{
		if( (*It)->IntPoint == NULL )
			GWarn->MapCheck_Add( MCTYPE_ERROR, this, TEXT("Action found with NULL InterpolationPoint") );
	}

	unguard;
}

void UMatAction::PostEditChange()
{
	guard(UMatAction::PostEditChange);
	Super::PostEditChange();
#ifndef CONSOLE
	if( GMatineeTools.GetCurrent() )
		GMatineeTools.GetCurrent()->PreparePath();
#endif
	unguard;
}

void UMatSubAction::PostEditChange()
{
	guard(UMatSubAction::PostEditChange);
	Super::PostEditChange();
#ifndef CONSOLE
	if( GMatineeTools.GetCurrent() )
		GMatineeTools.GetCurrent()->PreparePath();
#endif
	unguard;
}

void AInterpolationPoint::PostEditChange()
{
	guard(AInterpolationPoint::PostEditChange);
	Super::PostEditChange();
#ifndef CONSOLE
	if( GMatineeTools.GetCurrent() )
		GMatineeTools.GetCurrent()->PreparePath();
#endif
	unguard;
}
void AInterpolationPoint::PostEditMove()
{
	guard(AInterpolationPoint::PostEditMove);
	Super::PostEditMove();
#ifndef CONSOLE
	if( GMatineeTools.GetCurrent() )
		GMatineeTools.GetCurrent()->PreparePath();
#endif
	unguard;
}

UMatAction* ASceneManager::GetActionFromPct( FLOAT InPctSceneComplete )
{
	guard(ASceneManager::GetActionFromPct);

	for( INT x = 0 ; x < Actions.Num() ; ++x )
		if( Actions(x)->PctEnding >= InPctSceneComplete )
			return Actions(x);

	check(0);
	return NULL;

	unguard;
}


// Temp structure for anim playback digestion.
struct MatAnimSimEvent
{
	FName ScriptTag;
	FName WaitsFor;
	FName Sequence;		
	FLOAT Rate;
	FLOAT Time;
	FLOAT StartFrame;
};

void ASceneManager::SceneEnded()
{
	guard(ASceneManager::SceneEnded);

	bIsRunning = 0;
	bIsSceneStarted = 0;
	PrevOrientation.MA = NULL;

	eventSceneEnded();
	DeletePathSamples();

	GMatineeTools.ScenesExecuting--;

	APlayerController* PC = Cast<APlayerController>(Viewer);
	if( bCinematicView && PC )
	{
		UViewport* VP = Cast<UViewport>(PC->Player);
		if( VP )	VP->bRenderCinematics = 0;
	}

	// Notify all Objects to allow them to release references to deleted Actors.
	for( TObjectIterator<UMatObject> It; It; ++It )
		It->eventCleanup();

	unguard;
}

void ASceneManager::SceneStarted()
{
	guard(ASceneManager::SceneStarted);

	bIsRunning = 1;

	SetSceneStartTime();
	eventSceneStarted();

	// Reset all work variables to something reasonable
	SceneSpeed = 1.f;
	CurrentAction = NULL;
	ChangeOrientation( FOrientation() );

	GMatineeTools.ScenesExecuting++;

	APlayerController* PC = Cast<APlayerController>(Viewer);
	if( bCinematicView && PC )
	{
		UViewport* VP = Cast<UViewport>(PC->Player);
		if( VP )	VP->bRenderCinematics = 1;
	}

	unguard;
}

// This is broken out to allow the editor to set up the scene.
void ASceneManager::SetSceneStartTime()
{
	guard(ASceneManager::SetSceneStartTime);

#if U2_RETAIL
	// (Stock 0x10417d70, at the game's 53-bit x87 = DOUBLE, storing where the stock stores: each end is kept
	// unrounded for its duration, which subtracts the stored start; the running time is a stored float.)
	TotalSceneTime = appStoredFloat( GetTotalSceneTime() );
	if( !GIsEditor )
		CurrentTime = 0;
	FLOAT WkCurrentTime = 0;
	SubActions.Empty();
	for( INT x = 0 ; x < Actions.Num() ; ++x )
	{
		UMatAction* MA = Actions(x);
		FLOAT Starting = appStoredFloat( (DOUBLE)WkCurrentTime / TotalSceneTime );
		MA->PctStarting = Starting;
		DOUBLE Ending = ((DOUBLE)WkCurrentTime + MA->Duration) / TotalSceneTime;
		MA->PctEnding = Ending;
		MA->PctDuration = Ending - Starting;
		for( INT y = 0 ; y < MA->SubActions.Num() ; ++y )
		{
			UMatSubAction* MSA = MA->SubActions(y);
			MSA->Status = SASTATUS_Waiting;
			FLOAT SubStarting = appStoredFloat( ((DOUBLE)WkCurrentTime + MSA->Delay) / TotalSceneTime );
			MSA->PctStarting = SubStarting;
			DOUBLE SubEnding = (((DOUBLE)MSA->Duration + MSA->Delay) + WkCurrentTime) / TotalSceneTime;
			MSA->PctEnding = SubEnding;
			MSA->PctDuration = SubEnding - SubStarting;
			USubActionOrientation* SAO = Cast<USubActionOrientation>( MSA );
			if( SAO )
			{
				SAO->CamOrientation.MA = MSA;
				SAO->CamOrientation.PctInStart = SubStarting;
				DOUBLE InEnd = (DOUBLE)SubStarting + (DOUBLE)SAO->CamOrientation.EaseInTime / TotalSceneTime;
				SAO->CamOrientation.PctInEnd = InEnd;
				SAO->CamOrientation.PctInDuration = InEnd - SubStarting;
			}
			SubActions.AddItem( MSA );
		}
		WkCurrentTime = appStoredFloat( (DOUBLE)WkCurrentTime + MA->Duration );
	}
#else
	TotalSceneTime = GetTotalSceneTime();

	if( !GIsEditor )
		CurrentTime = 0;

	// Set up the actions/subactions
	FLOAT WkCurrentTime = 0;
	SubActions.Empty();
	for( INT x = 0 ; x < Actions.Num() ; ++x )
	{
		UMatAction* MA = Actions(x);
		MA->PctStarting = WkCurrentTime / TotalSceneTime;
		MA->PctEnding = (WkCurrentTime + MA->Duration) / TotalSceneTime;
		MA->PctDuration = MA->PctEnding - MA->PctStarting;

		for( INT y = 0 ; y < MA->SubActions.Num() ; ++y )
		{
			UMatSubAction* MSA = MA->SubActions(y);

			MSA->Status = SASTATUS_Waiting;

			MSA->PctStarting = (WkCurrentTime + MSA->Delay) / TotalSceneTime;
			MSA->PctEnding = (WkCurrentTime + MSA->Delay + MSA->Duration) / TotalSceneTime;
			MSA->PctDuration = MSA->PctEnding - MSA->PctStarting;

			USubActionOrientation* SAO = Cast<USubActionOrientation>( MSA );
			if( SAO )
			{
				SAO->CamOrientation.MA = MSA;

				SAO->CamOrientation.PctInStart = MSA->PctStarting;
				SAO->CamOrientation.PctInEnd = SAO->CamOrientation.PctInStart + ( SAO->CamOrientation.EaseInTime / TotalSceneTime );
				SAO->CamOrientation.PctInDuration = SAO->CamOrientation.PctInEnd - SAO->CamOrientation.PctInStart;
			}

			SubActions.AddItem( MSA );
		}

		WkCurrentTime += MA->Duration;
	}
#endif

	unguard;
}

// Refreshes all subactions and updates their status indicators based on the % passed in.
void ASceneManager::RefreshSubActions( float InScenePct )
{
	for( INT x = 0 ; x < Actions.Num() ; ++x )
		for( INT y = 0 ; y < Actions(x)->SubActions.Num() ; ++y )
		{
			UMatSubAction* MSA = Actions(x)->SubActions(y);

			if( InScenePct < MSA->PctStarting )
				MSA->Status = SASTATUS_Waiting;
			else if( InScenePct >= MSA->PctStarting && InScenePct <= MSA->PctEnding )
				MSA->Status = SASTATUS_Running;
			else if( InScenePct > MSA->PctEnding )
				MSA->Status = SASTATUS_Expired;
		}
}

// This is a specialty function used by the editor to jump to specific spots in the scene.
void ASceneManager::SetCurrentTime( float InTime )
{
	CurrentTime = InTime;
	PrevOrientation.MA = NULL;
	RefreshSubActions( InTime / TotalSceneTime );
}

void ASceneManager::PostBeginPlay()
{
	guard(ASceneManager::PostBeginPlay);
	Super::PostBeginPlay();
	PreparePath();
	unguard;
}

// Global tick
UBOOL ASceneManager::Tick( FLOAT DeltaTime, enum ELevelTick TickType )
{
	guard(ASceneManager::Tick);

	INT TickStartTime = appCycles();

	if( !Super::Tick(DeltaTime, TickType) && !bIsRunning )
		return false;

	// If scene is not running, we don't have anything to do.
	if( !bIsRunning )
		return true;

	// If this is the first tick since the scene was started,
	// record the starting info.
	if( !bIsSceneStarted )
	{
		bIsSceneStarted = 1;

		// ===
		// SCENE STARTING
		// ===

		SceneStarted();

		// Sanity checks
		if( !Viewer )	// Set in "eventSceneStarted"
		{
			debugf( TEXT("Matinee ERROR : Scene '%s' : Couldn't find viewer for scene"), *Tag );
			SceneEnded();
			return 1;
		}

		// When the path first starts, force the viewer rotation to match that of the first interpolation point
		if( Actions.Num() )
		{
			check(Actions(0)->IntPoint);
			Viewer->Rotation = Actions(0)->IntPoint->Rotation;
		}
	}
#if U2_RETAIL
	// (Stock 0x10418d40: the time and the percentage are stored, and the percentage is taken from the stored time.)
	else
		CurrentTime = appStoredFloat( (DOUBLE)DeltaTime*SceneSpeed + CurrentTime );

	// Figure out how far we are into the scene
	PctSceneComplete = appStoredFloat( (DOUBLE)CurrentTime / TotalSceneTime );
#else
	else
		CurrentTime += DeltaTime*SceneSpeed;

	// Figure out how far we are into the scene
	PctSceneComplete = CurrentTime / TotalSceneTime;
#endif

	// If we are over 100% along the timeline, end the scene
	// PWC 2002.9.20 Also end scene if Viewer deleted or dead (useful when an actor is attached)
	if(( PctSceneComplete > 1.f )|| (Viewer==NULL) || (Viewer->bDeleteMe) || (Affect == AFFECT_Actor && Cast<APawn>(AffectedActor) && Cast<APawn>(AffectedActor)->Health<=0))
	{
		// ===
		// SCENE ENDING
		// ===

		SceneEnded();
		if( bLooping )
			eventTriggerEvent( Tag, Viewer, OldPawn );
	}
	else
	{
		// Update the viewer
		UpdateViewerFromPct( PctSceneComplete );
	}

	GRetailStats->Matinee_TickCycles += (appCycles() - TickStartTime);	// (the scene managers' cycles)

	return true;
	unguard;
}

// Converts a scene wide % into a % relative to the current action.
FLOAT ASceneManager::GetActionPctFromScenePct( FLOAT InScenePct )
{
	guard(ASceneManager::GetActionPctFromScenePct);

	if( !CurrentAction )
		CurrentAction = GetActionFromPct( InScenePct );

#if U2_RETAIL
	// (Stock 0x10416d10 stores the quotient as a float before clamping.)
	FLOAT Pct = appStoredFloat( ((DOUBLE)InScenePct - CurrentAction->PctStarting) / (CurrentAction->PctDuration?CurrentAction->PctDuration:1) );
#else
	FLOAT Pct = (InScenePct - CurrentAction->PctStarting) / (CurrentAction->PctDuration?CurrentAction->PctDuration:1);
#endif
	Pct = Min<FLOAT>( Max<FLOAT>( Pct, 0.0001f ), 100.f );	// Clamp the percentage between 0-100%
	return Pct;
	
	unguard;
}

// Updates the viewing actor from a percentage.  The percentage represents where
// we are along the timeline.
void ASceneManager::UpdateViewerFromPct( FLOAT InScenePct )
{
	guard(ASceneManager::UpdateViewerFromPct);

	InScenePct = Min<FLOAT>( Max<FLOAT>( InScenePct, 0.0001f ), 100.f );	// Clamp the percentage between 0-100%

	// ===
	// Location
	// ===

	CurrentAction = GetActionFromPct( InScenePct );

	if( CurrentAction->SampleLocations.Num() > 0 )
	{
		FVector Location = GetLocation( &CurrentAction->SampleLocations, InScenePct );
		GetLevel()->FarMoveActor( Viewer, Location, false, true, true );
	}

	// ===
	// Give the sub actions a chance to update themselves
	// ===

	if( GIsEditor ) RefreshSubActions( InScenePct );
	for( INT x = 0 ; x < SubActions.Num() ; ++x )
		if( SubActions(x)->Status != SASTATUS_Expired )
			SubActions(x)->Update( InScenePct, this );

	// ===
	// Rotation
	// ===

	// Get the rotation after the subactions update in case one of them wants to override the camera orientation.
	// (Stock 0x10418a10: the rotation is set, not moved to.)
	Viewer->Rotation = GetRotation( &SampleLocations, InScenePct, Viewer->Location, Viewer->Rotation, CurrentAction );

	unguard;
}

// Figures out how long the scene will be, in seconds, by
// examining the action list.
FLOAT ASceneManager::GetTotalSceneTime()
{
	guard(ASceneManager::GetTotalSceneTime);

	FLOAT Result = 0.0f;
	for( INT x = 0 ; x < Actions.Num() ; ++x )
#if U2_RETAIL
		Result = appStoredFloat( (DOUBLE)Result + Actions(x)->Duration );	// (stock 0x10416e10 stores the sum each time)
#else
		Result += Actions(x)->Duration;
#endif
	return Result;

	unguard;
}
void ASceneManager::execGetTotalSceneTime( FFrame& Stack, RESULT_DECL )
{
	guard(ASceneManager::execGetTotalSceneTime);
	P_FINISH;
	*(FLOAT*)Result = GetTotalSceneTime();
	unguard;
}

FVector ASceneManager::GetLocation( TArray<FVector>* InSampleLocations, FLOAT InScenePct )
{
	guard(ASceneManager::GetLocation);

#if U2_RETAIL
	// (Stock 0x10416f90: the action's percentage stored; the sample index is not rounded to a float before its
	// fraction is taken.)
	FLOAT ActionPct = appStoredFloat( GetActionPctFromScenePct( InScenePct ) );

	DOUBLE fIndex = (DOUBLE)(InSampleLocations->Num()-1) * ActionPct;
#else
	FLOAT ActionPct = GetActionPctFromScenePct( InScenePct );

	FLOAT fIndex = (InSampleLocations->Num()-1) * ActionPct;
#endif
	INT Index = (INT)fIndex;

	FVector NewLocation = Viewer->Location;
	NewLocation = (*InSampleLocations)(Index);
#if U2_RETAIL
	// (Stock: the fraction, the X difference and the Z product stored as floats.)
	if( fIndex - Index )
	{
		FLOAT Alpha = appStoredFloat( fIndex - Index );
		const FVector& Next = (*InSampleLocations)(Index+1);
		FLOAT DX = appStoredFloat( (DOUBLE)Next.X - NewLocation.X );
		FLOAT PZ = appStoredFloat( ((DOUBLE)Next.Z - NewLocation.Z) * Alpha );
		NewLocation = FVector( (FLOAT)((DOUBLE)DX * Alpha + NewLocation.X), (FLOAT)(NewLocation.Y + ((DOUBLE)Next.Y - NewLocation.Y) * Alpha), (FLOAT)((DOUBLE)NewLocation.Z + PZ) );
	}
#else
	if( fIndex - Index )	NewLocation += ((*InSampleLocations)(Index+1) - NewLocation) * (fIndex - Index);
#endif

#if U2_RETAIL || 0 //!!MERGE
	// Account for ViewShake (stock 0x10416f90 does).
	APlayerController* Player = Cast<APlayerController>(Viewer);
	if( Player )
	{
		FNotifyInfo(Player,TEXT("ViewShake")).SendNotification(&GGameDeltaTime);	// force call since it's not getting call otherwise.
		NewLocation += Player->ShakeOffset;
	}
#endif

	return NewLocation;

	unguard;
}

#if U2_RETAIL
// The stock's out-of-line Lerp of two vectors (0x1036f330): X's step stored before it is added, Y's unrounded,
// Z's difference stored.
static FVector RetailLerpVector( const FVector& A, const FVector& B, FLOAT Alpha )
{
	FLOAT StepX = appStoredFloat( ((DOUBLE)B.X - A.X) * Alpha );
	DOUBLE StepY = ((DOUBLE)B.Y - A.Y) * Alpha;
	FLOAT DZ = appStoredFloat( (DOUBLE)B.Z - A.Z );
	return FVector( appStoredFloat( (DOUBLE)StepX + A.X ), appStoredFloat( StepY + A.Y ), appStoredFloat( (DOUBLE)DZ * Alpha + A.Z ) );
}
#endif

class FPathIdx
{
public:
	FPathIdx()
	{}
	FPathIdx( ASceneManager* InSM, INT InIdx, UMatAction* InMA )
	{
		Idx = InIdx;
		MA = InMA;

		if( Idx >= FMatineeTools::NUM_SAMPLE_POINTS-1 )
		{
			Idx -= FMatineeTools::NUM_SAMPLE_POINTS-1;
			MA = GMatineeTools.GetNextAction( InSM, MA );
		}

		// If this is the last action, don't wrap around to the first action.  It causes wild camera swings.
		if( MA == InSM->Actions( 0 ) )
		{
			MA = InMA;
			Idx = FMatineeTools::NUM_SAMPLE_POINTS-1;
		}
	}
	~FPathIdx()
	{}

	INT Idx;
	UMatAction* MA;
};

// (Stock 0x10417f20: whole rotator units, eased in over the orientation's part of the scene.)
FRotator ASceneManager::GetRotation( TArray<FVector>* InSampleLocations, FLOAT InScenePct, FVector InViewerLocation, FRotator InViewerRotation, UMatAction* InMA, UBOOL bUseBlending )
{
	guard(ASceneManager::GetRotation);

	// For the editor, figure out which orientation is current each time this function is called.
	if( GIsEditor )
	{
		// Find the relevant orientation
		FOrientation CO;
		for( INT x = 0 ; x < SubActions.Num() ; ++x )
		{
			USubActionOrientation* SAO = Cast<USubActionOrientation>( SubActions(x) );
			if( SAO && SAO->PctStarting < InScenePct )
				CO = SAO->CamOrientation;
		}

		// Only change the orientation if we need to.
		if( CO != PrevOrientation )
		{
			PrevOrientation = CO;
			ChangeOrientation( CO );
		}
	}

	FRotator DesiredRotation = InViewerRotation;	// This will be used for CAMORIENT_None
#if U2_RETAIL
	FLOAT ActionPct = appStoredFloat( GetActionPctFromScenePct( InScenePct ) );
#else
	FLOAT ActionPct = GetActionPctFromScenePct( InScenePct );
#endif

	//
	// FACE PATH
	//
	if( CamOrientation.CamOrientation==CAMORIENT_FacePath )
	{
#if U2_RETAIL
		// (Stock 0x10417f20: the index truncated unrounded, its fraction taken from the index stored as a float.)
		DOUBLE fIndexExact = (DOUBLE)ActionPct * (FLOAT)(FMatineeTools::NUM_SAMPLE_POINTS-1);
		FLOAT fIndex = appStoredFloat( fIndexExact );
		INT Index = (INT)fIndexExact;
#else
		FLOAT fIndex = ((FMatineeTools::NUM_SAMPLE_POINTS-1) * ActionPct);
		INT Index = (INT)fIndex;
#endif

		FPathIdx fpi[3];

		fpi[0] = FPathIdx( this, Index, InMA );
		fpi[1] = FPathIdx( this, Index+1, InMA );
		fpi[2] = FPathIdx( this, Index+2, InMA );

		FVector v1 = fpi[0].MA->SampleLocations( fpi[0].Idx ),
				v2 = fpi[1].MA->SampleLocations( fpi[1].Idx ),
				v3 = fpi[2].MA->SampleLocations( fpi[2].Idx );

		//!!vogel: changed interpolation code to fix "random weird orientation" bug.
#if 0
		// Interpolate Orientation using Quaternions.
		FVector P1 = (v2 - v1).SafeNormal(),
				P2 = (v3 - v2).SafeNormal();

		FQuat	Q1 = FQuat( P1.X, P1.Y, P1.Z, 1.f ),
				Q2 = FQuat( P2.X, P2.Y, P2.Z, 1.f );

		FQuat	Quat	= SlerpQuat( Q1, Q2, fIndex - Index );
		Quat.Normalize();
		FVector	Rot		= FVector( Quat.X, Quat.Y, Quat.Z );

		DesiredRotation = Rot.Rotation();
#else
#if 1
		// Interpolate Orientation linearly.
#if U2_RETAIL
		// (Stock 0x10417f20 stores the differences as floats before the Lerp.)
		FVector P1( appStoredFloat((DOUBLE)v2.X - v1.X), appStoredFloat((DOUBLE)v2.Y - v1.Y), appStoredFloat((DOUBLE)v2.Z - v1.Z) ),
				P2( appStoredFloat((DOUBLE)v3.X - v2.X), appStoredFloat((DOUBLE)v3.Y - v2.Y), appStoredFloat((DOUBLE)v3.Z - v2.Z) );
#else
		FVector P1 = (v2 - v1),//.SafeNormal(),
				P2 = (v3 - v2);//.SafeNormal();
#endif

#if U2_RETAIL
		DesiredRotation = RetailLerpVector( P1, P2, appStoredFloat( (DOUBLE)fIndex - Index ) ).Rotation();
#else
		DesiredRotation = Lerp( P1, P2, fIndex - Index ).Rotation();//.SafeNormal().Rotation();
#endif
#else
		// Interpolate Orientation the old buggy way.
		DesiredRotation = (v2 - v1).Rotation();
		if( fIndex - Index )
		{
			FRotator Wk = (v3 - v2).Rotation();
			DesiredRotation -= (DesiredRotation - Wk) * (fIndex - Index);
		}
#endif
#endif
	}
	//
	// LOOK AT ACTOR
	//
	else if( CamOrientation.CamOrientation==CAMORIENT_LookAtActor && CamOrientation.LookAt )
	{
		// Face a specific actor while moving
		DesiredRotation = (CamOrientation.LookAt->Location - InViewerLocation).Rotation();
	}
	//
	// INTERPOLATE
	//
	else if( CamOrientation.CamOrientation==CAMORIENT_Interpolate )
	{
		UMatAction* PrevAction = GMatineeTools.GetPrevAction( this, InMA );
		if( InMA && PrevAction )
		{
			FRotator Delta = InMA->IntPoint->Rotation - PrevAction->IntPoint->Rotation;
			DesiredRotation = PrevAction->IntPoint->Rotation + (Delta * ActionPct);
		}
	}

	// "DesiredRotation" is where we should be pointing according to the current orientation.  However, if
	// that rotation is still easing in, we need to blend it with whatever the viewer rotation was
	// when this orientation was set.

	FRotator FinalRotation = DesiredRotation;

	if( bUseBlending )
		if( InScenePct >= CamOrientation.PctInStart && InScenePct < CamOrientation.PctInEnd )
		{
			FRotator Delta;

			Delta.Pitch = DesiredRotation.Pitch - CamOrientation.StartingRotation.Pitch;
			Delta.Yaw = DesiredRotation.Yaw - CamOrientation.StartingRotation.Yaw;
			Delta.Roll = DesiredRotation.Roll - CamOrientation.StartingRotation.Roll;

			Delta = Delta.Clamp();

			if( CamOrientation.bReversePitch )	if( Delta.Pitch < 0 )	Delta.Pitch = Delta.Pitch + 65535;	else	Delta.Pitch = Delta.Pitch - 65535;
			if( CamOrientation.bReverseYaw )	if( Delta.Yaw < 0 )		Delta.Yaw = Delta.Yaw + 65535;		else	Delta.Yaw = Delta.Yaw - 65535;
			if( CamOrientation.bReverseRoll )	if( Delta.Roll < 0 )	Delta.Roll = Delta.Roll + 65535;	else	Delta.Roll = Delta.Roll - 65535;

			FLOAT Start = InScenePct - CamOrientation.PctInStart;
#if U2_RETAIL
			Delta *= appStoredFloat( Start / CamOrientation.PctInDuration );	// (stock 0x104183bd passes it as a float)
#else
			Delta *= Start / CamOrientation.PctInDuration;
#endif
			FinalRotation = CamOrientation.StartingRotation + Delta;
		}

	return FinalRotation;

	unguard;
}

// Adds an orientation onto the stack.
void ASceneManager::ChangeOrientation( FOrientation InOrientation )
{
	guard(ASceneManager::ChangeOrientation);

	CamOrientation = InOrientation;

	// Without a viewer Tick ends the scene.
	if( !Viewer )
		return;

	CamOrientation.StartingRotation = Viewer->Rotation;

	unguard;
}

// Prepares the path for execution.  This involves things like getting sampled locations
// for every action.
void ASceneManager::PreparePath()
{
	SampleLocations.Empty();
	for( INT x = 0 ; x < Actions.Num() ; ++x )
	{
		Actions(x)->SampleLocations.Empty();

		GMatineeTools.GetSamples( this, GMatineeTools.GetPrevAction( this, Actions(x) ), &SampleLocations );
		GMatineeTools.GetSamples( this, GMatineeTools.GetPrevAction( this, Actions(x) ), &Actions(x)->SampleLocations );

		if( Actions(x)->bConstantPathVelocity
				&& Actions(x)->PathVelocity )
			Actions(x)->Duration = Actions(x)->PathLength / Actions(x)->PathVelocity;
	}

	// The editor needs this stuff set up for various reasons.
	if( GIsEditor )
		SetSceneStartTime();
}

void ASceneManager::DeletePathSamples()
{
	SampleLocations.Empty();
}

//
// UMatSubAction implementation
//

// ================================
// MATSUBACTION - Base class
// ================================

// Gives the sub action a chance to update itself (it's effect, timers, whatever)
UBOOL UMatSubAction::Update( FLOAT InScenePct, ASceneManager* InSM )
{
	if( Status == SASTATUS_Ending )
	{
		Status = SASTATUS_Expired;
		return 0;
	}

	if( InScenePct > PctStarting && InScenePct <= PctEnding )
		Status = SASTATUS_Running;
	else
	{
		// If we are over our time limit, set status to "ending" and let the subaction
		// run for one more tick.  This will insure that it's effect gets applied at 100%.
		if( InScenePct > PctEnding )
			Status = SASTATUS_Ending;
	}

	return 1;
}

FString UMatSubAction::GetStatString()
{
	return *FString::Printf(TEXT("TYPE : %s, Status : %s, Delay : %1.1f, Duration : %1.1f"),
		*Desc, *GetStatusDesc(), Delay, Duration );
}

FString UMatSubAction::GetStatusDesc()
{
	if( Status == SASTATUS_Waiting )		return TEXT("SASTATUS_Waiting");
	else if( Status == SASTATUS_Running )	return TEXT("SASTATUS_Running");
	else if( Status == SASTATUS_Ending )	return TEXT("SASTATUS_Ending");
	else if( Status == SASTATUS_Expired )	return TEXT("SASTATUS_Expired");

	check(0);	// This should never happen
	return TEXT("Unknown");
}

UBOOL UMatSubAction::IsRunning()
{
	return (Status == SASTATUS_Running || Status == SASTATUS_Ending );
}

// ================================
// TRIGGER
// ================================

UBOOL USubActionTrigger::Update( FLOAT InScenePct, ASceneManager* InSM )
{
	if( !UMatSubAction::Update( InScenePct, InSM ) )
		return 0;

	if( IsRunning() )
	{
		InSM->eventTriggerEvent( EventName, InSM->Viewer, InSM->OldPawn );
		return 0;
	}

	return 1;
}

FString USubActionTrigger::GetStatString()
{
	FString Result = UMatSubAction::GetStatString();
	Result += *FString::Printf( TEXT(", Event : %s\n"), *EventName );
	return Result;
}

// ================================
// PARTICLETRIGGER
// ================================

UBOOL USubActionParticleTrigger::Update( FLOAT InScenePct, ASceneManager* InSM )
{
	if( !UMatSubAction::Update( InScenePct, InSM ) )
		return 0;

#if U2_RETAIL || 0 //!!MERGE
	// (Stock 0x10418580: the particle attachment of the scene's AffectedActor is triggered by name.)
	if( IsRunning() && InSM->AffectedActor )
	{
		InSM->AffectedActor->eventParticleTrigger( Name );
		return 0;
	}
#endif

	return 1;
}

FString USubActionParticleTrigger::GetStatString()
{
	FString Result = UMatSubAction::GetStatString();
	Result += *FString::Printf( TEXT(", Name : %s\n"), *Name );
	return Result;
}

// ================================
// CONSOLECOMMAND
// ================================

UBOOL USubActionConsoleCommand::Update( FLOAT InScenePct, ASceneManager* InSM )
{
	if( !UMatSubAction::Update( InScenePct, InSM ) )
		return 0;

	if( IsRunning() )
	{
		FStringOutputDevice StrOut;
		APlayerController* PC = Cast<APlayerController>(InSM->Viewer);
#if U2_RETAIL
		// (Stock 0x104173a0: cheats are on for the command, on the level's first player controller.)
		APlayerController* CPC = InSM->Level->PlayerControllerList;
		UBOOL bCheatsEnabledOld = false;
		if( CPC )
		{
			bCheatsEnabledOld = CPC->bCheatsEnabled;
			CPC->bCheatsEnabled = true;
		}
#endif
		if( PC && PC->Player )
			PC->Player->Exec( *Command, StrOut );
		else
			InSM->GetLevel()->Engine->Exec( *Command, StrOut );
#if U2_RETAIL
		if( CPC )
		{
			CPC->bCheatsEnabled = bCheatsEnabledOld;
		}
#endif
		return 0;
	}

	return 1;
}

FString USubActionConsoleCommand::GetStatString()
{
	FString Result = UMatSubAction::GetStatString();
	Result += *FString::Printf( TEXT(", Command : %s\n"), *Command );
	return Result;
}

// ================================
// FOV
// ================================

UBOOL USubActionFOV::Update( FLOAT InScenePct, ASceneManager* InSM )
{
	if( !UMatSubAction::Update( InScenePct, InSM ) )
		return 0;

	if( IsRunning() )
	{
		// If no starting value was specified, use the current one
		if( !FOV.A )
		{
			APlayerController* PC = Cast<APlayerController>(InSM->Viewer);
			if( PC )
				FOV.A = PC->FovAngle;
		}

		FLOAT Pct = (InScenePct - PctStarting) / PctDuration;
		Pct = Clamp( Pct, 0.0001f, 1.f );
		if( Status == SASTATUS_Ending )		Pct = 1.f;
		APlayerController* PC = Cast<APlayerController>(InSM->Viewer);
		if( PC )
			PC->FovAngle = appBlend( FOV.A, FOV.B, Pct );
	}

	return 1;
}

FString USubActionFOV::GetStatString()
{
	FString Result = UMatSubAction::GetStatString();
	Result += *FString::Printf( TEXT(", Start : %1.1f, End : %1.1f\n"), FOV.A, FOV.B );
	return Result;
}

// ================================
// Camera Shake
// ================================

// ================================
// ORIENTATION
// ================================

UBOOL USubActionOrientation::Update( FLOAT InScenePct, ASceneManager* InSM )
{
	if( !UMatSubAction::Update( InScenePct, InSM ) )
		return 0;

	if( IsRunning() )
	{
		InSM->ChangeOrientation( CamOrientation );
		Status = SASTATUS_Expired;
		return 0;
	}

	return 1;
}

UBOOL USubActionOrientation::IsRunning()
{
	// Orientation subactions are handled in a special way in the editor
	if( GIsEditor )	return 0;

	return UMatSubAction::IsRunning();
}

FString USubActionOrientation::GetStatString()
{
	FString Result = UMatSubAction::GetStatString();
	Result += *FString::Printf( TEXT(", Orientation : %s,%s EaseInTime : %1.1f\n"),
		*GMatineeTools.GetOrientationDesc(CamOrientation.CamOrientation),
		( CamOrientation.CamOrientation==CAMORIENT_LookAtActor ? *FString::Printf( TEXT(" Actor : %s," ), (CamOrientation.LookAt ? CamOrientation.LookAt->GetName() : TEXT("NULL") ) ) : TEXT("") ),
		CamOrientation.EaseInTime );
	return Result;
}

// ================================
// GAMESPEED
// ================================

UBOOL USubActionGameSpeed::Update( FLOAT InScenePct, ASceneManager* InSM )
{
	if( !UMatSubAction::Update( InScenePct, InSM ) )
		return 0;

	if( IsRunning() )
	{
		// If no starting value was specified, use the current one
		if( !GameSpeed.A )
			GameSpeed.A = InSM->Level->TimeDilation;

#if U2_RETAIL || 0 //!!MERGE
		// (Stock 0x104178a0 tells the game of the new speed.)
		FLOAT OldSpeed = InSM->Level->TimeDilation;
#endif
		FLOAT Pct = (InScenePct - PctStarting) / PctDuration;
		Pct = Clamp( Pct, 0.0001f, 1.f );
		if( Status == SASTATUS_Ending )		Pct = 1.f;
		InSM->Level->TimeDilation = appBlend( GameSpeed.A, GameSpeed.B, Pct );
#if U2_RETAIL || 0 //!!MERGE
		InSM->Level->Game->eventNotifyGameSpeedChanged( OldSpeed, InSM->Level->TimeDilation );
#endif
	}

	return 1;
}

FString USubActionGameSpeed::GetStatString()
{
	FString Result = UMatSubAction::GetStatString();
	Result += *FString::Printf( TEXT(", Start : %1.1f, End : %1.1f\n"), GameSpeed.A, GameSpeed.B );
	return Result;
}

// ================================
// SCENESPEED
// ================================

UBOOL USubActionSceneSpeed::Update( FLOAT InScenePct, ASceneManager* InSM )
{
	if( !UMatSubAction::Update( InScenePct, InSM ) )
		return 0;

	if( IsRunning() )
	{
		// If no starting value was specified, use the current one
		if( !SceneSpeed.A )
			SceneSpeed.A = InSM->SceneSpeed;

		FLOAT Pct = (InScenePct - PctStarting) / PctDuration;
		Pct = Clamp( Pct, 0.0001f, 1.f );
		if( Status == SASTATUS_Ending )		Pct = 1.f;
		InSM->SceneSpeed = appBlend( SceneSpeed.A, SceneSpeed.B, Pct );
	}

	return 1;
}

FString USubActionSceneSpeed::GetStatString()
{
	FString Result = UMatSubAction::GetStatString();
	Result += *FString::Printf( TEXT(", Start : %1.1f, End : %1.1f\n"), SceneSpeed.A, SceneSpeed.B );
	return Result;
}

// ================================
// FADE
// ================================

UBOOL USubActionFade::Update( FLOAT InScenePct, ASceneManager* InSM )
{
	if( !UMatSubAction::Update( InScenePct, InSM ) )
		return 0;

	if( IsRunning() )
	{
		APlayerController* PC = Cast<APlayerController>(InSM->Viewer);
		if( PC )
		{
			PC->FlashFog = FadeColor;

			FLOAT Pct = (InScenePct - PctStarting) / PctDuration;
			Pct = Clamp( Pct, 0.0001f, 1.f );
			if( Status == SASTATUS_Ending )		Pct = 1.f;
			PC->FlashScale.X = bFadeOut ? 1.f-Pct : Pct;
		}
		return 0;
	}

	return 1;
}

FString USubActionFade::GetStatString()
{
	FString Result = UMatSubAction::GetStatString();
	Result += *FString::Printf( TEXT("Fade [%s], Color : %d,%d,%d\n"), bFadeOut?TEXT("Out"):TEXT("In"), FadeColor.R, FadeColor.G, FadeColor.B );
	return Result;
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/

