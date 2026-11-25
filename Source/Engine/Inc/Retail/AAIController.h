/*=============================================================================
	AAIController.h: the functions of the retail Unreal II's AAIController, as the stock Engine.dll
	exports them (tools: analysis/engine-work/b/gencpp.py). The virtual ones are
	in the order of the stock table; the numbers are its slots.
=============================================================================*/

	// Constructors.
	AAIController() {}

	virtual void ClockScriptCycles();	// 15
	virtual void UnClockScriptCycles();	// 16
	virtual INT AcceptNearbyPath(AActor *goal);	// 100
	virtual void AdjustFromWall(FVector HitNormal, AActor* HitActor);	// 101
	virtual void SetAdjustLocation(FVector NewLoc);	// 102
