/*=============================================================================
	APlayerController.h: A player pawn.
	Copyright 2000 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

	//  Player Pawn interface.
	void SetPlayer( UPlayer* Player );

	// AActor interface.
	INT* GetOptimizedRepList( BYTE* InDefault, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel );
	void CheckHearSound(AActor* SoundMaker, INT Id, USound* Sound, FVector Parameters, FLOAT Radius, UBOOL Attenuate);
	UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );
	UBOOL IsNetRelevantFor( APlayerController* RealViewer, AActor* Viewer, FVector SrcLocation );
	AActor* GetViewTarget();
	XMP_VIRTUAL UBOOL LocalPlayerController();
	virtual UBOOL WantsLedgeCheck();
	virtual UBOOL StopAtLedge();
#if U2_RETAIL	// (Slot 105 of the retail APlayerController's table.)
	virtual UBOOL TryingToMantle();
#endif

    XMP_VIRTUAL UBOOL IsAPlayerController() { return true; }
	XMP_VIRTUAL void PostScriptDestroyed();

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/

