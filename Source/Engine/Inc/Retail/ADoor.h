/*=============================================================================
	ADoor.h: the functions of the retail Unreal II's ADoor, as the stock Engine.dll
	exports them (tools: analysis/engine-work/b/gencpp.py). The virtual ones are
	in the order of the stock table; the numbers are its slots.
=============================================================================*/

	// Constructors.
	ADoor() {}

	virtual AActor* AssociatedLevelGeometry();	// 87
	virtual UBOOL HasAssociatedLevelGeometry(AActor *Other);	// 88
	virtual void PrePath();	// 91
	virtual void PostPath();	// 92
	virtual void PostaddReachSpecs(APawn * Scout);	// 96
	virtual void InitForPathFinding();	// 97
	virtual void FindBase();	// 99
