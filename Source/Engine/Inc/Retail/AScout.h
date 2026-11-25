/*=============================================================================
	AScout.h: the functions of the retail Unreal II's AScout, as the stock Engine.dll
	exports them (tools: analysis/engine-work/b/gencpp.py). The virtual ones are
	in the order of the stock table; the numbers are its slots.
=============================================================================*/

	// Constructors.
	AScout() {}

	virtual UBOOL HurtByVolume(AActor *A);	// 94

	INT findStart(FVector start);
