/*=============================================================================
	AWeaponAttachment.h: the functions of the retail Unreal II's AWeaponAttachment, as the stock Engine.dll
	exports them (tools: analysis/engine-work/b/gencpp.py). The virtual ones are
	in the order of the stock table; the numbers are its slots.
=============================================================================*/

	// Constructors.
	AWeaponAttachment() {}

	virtual INT* GetOptimizedRepList( BYTE* Recent, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel );	// 28
