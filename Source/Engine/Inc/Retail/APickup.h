/*=============================================================================
	APickup.h: the functions of the retail Unreal II's APickup, as the stock Engine.dll
	exports them (tools: analysis/engine-work/b/gencpp.py). The virtual ones are
	in the order of the stock table; the numbers are its slots.
=============================================================================*/

	// Constructors.
	APickup() {}

	virtual INT* GetOptimizedRepList( BYTE* InDefault, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel );	// 28
	virtual ADDMYMARKER_RESULT AddMyMarker(AActor *S);	// 86
