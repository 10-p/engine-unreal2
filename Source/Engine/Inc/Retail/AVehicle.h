/*=============================================================================
	AVehicle.h: the functions of the retail Unreal II's AVehicle, as the stock Engine.dll
	exports them (tools: analysis/engine-work/b/gencpp.py). The virtual ones are
	in the order of the stock table; the numbers are its slots.
=============================================================================*/

	// Constructors.
	AVehicle() {}

	virtual void performPhysics(FLOAT DeltaSeconds);	// 75
	virtual void physicsRotation(FLOAT deltaTime, FVector OldVelocity);	// 96
