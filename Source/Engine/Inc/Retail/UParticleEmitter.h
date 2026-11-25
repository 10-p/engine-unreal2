/*=============================================================================
	UParticleEmitter.h: the functions of the retail Unreal II's UParticleEmitter
	(Epic's particle system of build 829), as the stock Engine.dll exports them.
	The emitter's own virtual functions are slots 28 to 36 of the stock table,
	in this order (UT2003's UpdateParticle is not there yet). Code:
	Src/Retail/UnEmitter.cpp.
=============================================================================*/

	// Constructors. (Stock 0x1033e990: public, nothing of its own.)
	UParticleEmitter() {}

	// UObject interface.
	virtual	void PostLoad();																	// 10
	virtual void Destroy();																		// 11
	virtual void PostEditChange();																// 21

	// UParticleEmitter interface.
	virtual void Initialize( INT InMaxParticles );												// 28
	virtual void CleanUp();																		// 29
	virtual void Reset();																		// 30
	virtual void Scale( FLOAT ScaleFactor );													// 31
	virtual void HandleActorForce( AActor* Other, FLOAT DeltaTime );							// 32
	virtual FLOAT SpawnParticles( FLOAT OldLeftover, FLOAT Rate, FLOAT DeltaTime );				// 33
	virtual void SpawnParticle( INT Index, FLOAT SpawnTime, INT Flags = 0, INT SpawnFlags = 0, const FVector& LocalLocationOffset = FVector(0,0,0) );	// 34
	virtual INT UpdateParticles( FLOAT DeltaTime );												// 35
	virtual INT RenderParticles( FDynamicActor* DynActor, class FLevelSceneNode* SceneNode, TList<class FDynamicLight*>* Lights, FRenderInterface* RI );	// 36

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
