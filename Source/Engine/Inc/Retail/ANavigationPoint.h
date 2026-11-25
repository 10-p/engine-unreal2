/*=============================================================================
	ANavigationPoint.h: the functions of the retail Unreal II's ANavigationPoint, as the stock Engine.dll
	exports them (tools: analysis/engine-work/b/gencpp.py). The virtual ones are
	in the order of the stock table; the numbers are its slots.
=============================================================================*/

	// Constructors.
	ANavigationPoint() {}

	virtual void Destroy();	// 11
	virtual void PostEditChange();	// 21
	virtual void PostEditMove();	// 35
	virtual void Spawned();	// 39
	virtual void CheckForErrors();	// 90
	virtual INT ProscribedPathTo(ANavigationPoint *Dest);	// 94
	virtual void addReachSpecs(APawn * Scout, UBOOL bOnlyChanged=false);	// 95
	virtual void PostaddReachSpecs(APawn * Scout) {};	// 96 (empty in the stock DLL too)
	virtual void InitForPathFinding() {};	// 97
	virtual void ClearPaths();	// 98
	virtual void FindBase();	// 99

	void CleanUpPruned();
	UBOOL FindAlternatePath(UReachSpec* StraightPath, INT AccumulatedDistance);
	UReachSpec* GetReachSpecTo(ANavigationPoint *Nav);
	INT PrunePaths();
