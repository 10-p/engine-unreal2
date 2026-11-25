/*=============================================================================
	APlayerController.h: the functions of the retail Unreal II's APlayerController, as the stock Engine.dll
	exports them (tools: analysis/engine-work/b/gencpp.py). The virtual ones are
	in the order of the stock table; the numbers are its slots.
=============================================================================*/

	// Constructors.
	APlayerController() {}

	virtual void Destroy();	// 11
	virtual INT* GetOptimizedRepList( BYTE* InDefault, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel );	// 28
	virtual UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );	// 34
	virtual UBOOL IsNetRelevantFor( APlayerController* RealViewer, AActor* Viewer, FVector SrcLocation );	// 66
	virtual void CheckHearSound(AActor* SoundMaker, INT Id, USound* Sound, FVector Parameters, FLOAT Radius, UBOOL Attenuate);	// 94
	virtual void AddController();	// 95
	virtual void RemoveController();	// 96
	virtual AActor* GetViewTarget();	// 99
	virtual UBOOL WantsLedgeCheck();	// 103
	virtual UBOOL StopAtLedge();	// 104
	virtual UBOOL TryingToMantle();	// 105

	void SetPlayer( UPlayer* Player );
