/*=============================================================================
	USubActionOrientation.h: the functions of the retail Unreal II's USubActionOrientation, as the stock Engine.dll
	exports them (tools: analysis/engine-work/b/gencpp.py). The virtual ones are
	in the order of the stock table; the numbers are its slots.
=============================================================================*/

	// Constructors.
	USubActionOrientation() {}

	virtual UBOOL Update( FLOAT InScenePct, class ASceneManager* InSM );	// 28
	virtual FString GetStatString();	// 29
	virtual UBOOL IsRunning();	// 30
