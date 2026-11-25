/*=============================================================================
	UMeshEmitter.h: the functions of the retail Unreal II's UMeshEmitter
	(Epic's particle system of build 829), as the stock Engine.dll exports them.
	The numbers are the slots of the stock table (no CleanUp of its own).
	Code: Src/Retail/UnEmitterMesh.cpp.
=============================================================================*/

	// Constructors. (Stock 0x1033f700: public, nothing of its own.)
	UMeshEmitter() {}

	// UObject interface.
	virtual void PostEditChange();																// 21

	// UParticleEmitter interface.
	virtual void Initialize( INT InMaxParticles );												// 28
	virtual INT  UpdateParticles( FLOAT DeltaTime );											// 35
	virtual INT  RenderParticles( FDynamicActor* DynActor, class FLevelSceneNode* SceneNode, TList<class FDynamicLight*>* Lights, FRenderInterface* RI );	// 36

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
