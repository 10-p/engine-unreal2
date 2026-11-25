/*=============================================================================
	AStaticMeshActor.h: the functions of the retail Unreal II's AStaticMeshActor, as the stock Engine.dll
	exports them (tools: analysis/engine-work/b/gencpp.py). The virtual ones are
	in the order of the stock table; the numbers are its slots.
=============================================================================*/

	// Constructors.
	AStaticMeshActor() {}

	virtual UMaterial * GetHitTexture(FCheckResult const &);	// 53
