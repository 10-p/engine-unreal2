/*=============================================================================
	AWeapon.h: the functions of the retail Unreal II's AWeapon, as the stock Engine.dll
	exports them (tools: analysis/engine-work/b/gencpp.py). The virtual ones are
	in the order of the stock table; the numbers are its slots.
=============================================================================*/

	// Constructors.
	AWeapon() {}

	virtual INT* GetOptimizedRepList( BYTE* InDefault, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel );	// 28
	virtual INT PlayerControlled();	// 65
	virtual AActor * GetProjectorBase();	// 93
