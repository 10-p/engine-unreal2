/*=============================================================================
	AMover.h: the functions of the retail Unreal II's AMover, as the stock Engine.dll
	exports them (tools: analysis/engine-work/b/gencpp.py). The virtual ones are
	in the order of the stock table; the numbers are its slots.
=============================================================================*/

	// Constructors.
	AMover();

	virtual void PostLoad();	// 10
	virtual void PostEditChange();	// 21
	virtual INT* GetOptimizedRepList( BYTE* InDefault, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel );	// 28
	virtual void PostEditMove();	// 35
	virtual void PreRaytrace();	// 37
	virtual void PostRaytrace();	// 38
	virtual void Spawned();	// 39
	virtual bool GoodFName(FName);	// 40
	virtual void PreVarReceive(FName);	// 41
	virtual void PostVarReceive(FName);	// 42
	virtual INT ShouldTrace(AActor *, DWORD);	// 51
	virtual void performPhysics(FLOAT DeltaSeconds);	// 75
	virtual void SetWorldRaytraceKey();	// 94
	virtual void SetBrushRaytraceKey();	// 95

	void physMovingBrush(FLOAT DeltaTime);
