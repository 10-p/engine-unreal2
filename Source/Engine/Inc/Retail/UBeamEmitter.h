/*=============================================================================
	UBeamEmitter.h: the functions of the retail Unreal II's UBeamEmitter
	(Epic's particle system of build 829), as the stock Engine.dll exports them.
	The numbers are the slots of the stock table; UpdateActorHitList is the
	class's own (37). Code: Src/Retail/UnEmitterBeam.cpp.
=============================================================================*/

	// Constructors. (Stock 0x1033f8c0: public, nothing of its own.)
	UBeamEmitter() {}

	// UObject interface.
	virtual void PostEditChange();																// 21

	// UParticleEmitter interface.
	virtual void Initialize( INT InMaxParticles );												// 28
	virtual void CleanUp();																		// 29
	virtual void Scale( FLOAT ScaleFactor );													// 31
	virtual void SpawnParticle( INT Index, FLOAT SpawnTime, INT Flags = 0, INT SpawnFlags = 0, const FVector& LocalLocationOffset = FVector(0,0,0) );	// 34
	virtual INT  UpdateParticles( FLOAT DeltaTime );											// 35
	virtual INT  RenderParticles( FDynamicActor* DynActor, class FLevelSceneNode* SceneNode, TList<class FDynamicLight*>* Lights, FRenderInterface* RI );	// 36

	// UBeamEmitter interface.
	virtual void UpdateActorHitList();															// 37

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
