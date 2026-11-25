/*=============================================================================
	USparkEmitter.h: the functions of the retail Unreal II's USparkEmitter
	(Epic's particle system of build 829), as the stock Engine.dll exports them.
	The numbers are the slots of the stock table (no UpdateParticles of its own
	in this build). Code: Src/Retail/UnEmitterSpark.cpp.
=============================================================================*/

	// Constructors. (Stock 0x1033f4d0: public, nothing of its own.)
	USparkEmitter() {}

	// UObject interface.
	virtual void PostEditChange();																// 21

	// UParticleEmitter interface.
	virtual void Initialize( INT InMaxParticles );												// 28
	virtual void CleanUp();																		// 29
	virtual void SpawnParticle( INT Index, FLOAT SpawnTime, INT Flags = 0, INT SpawnFlags = 0, const FVector& LocalLocationOffset = FVector(0,0,0) );	// 34
	virtual INT  RenderParticles( FDynamicActor* DynActor, class FLevelSceneNode* SceneNode, TList<class FDynamicLight*>* Lights, FRenderInterface* RI );	// 36

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
