/*=============================================================================
	USpriteEmitter.h: the functions of the retail Unreal II's USpriteEmitter
	(Epic's particle system of build 829), as the stock Engine.dll exports them.
	The numbers are the slots of the stock table; FillVertexBuffer is the
	class's own (37). Code: Src/Retail/UnEmitterSprite.cpp.
=============================================================================*/

	// Constructors. (Stock 0x1033f380: public, nothing of its own.)
	USpriteEmitter() {}

	// UObject interface.
	virtual void PostEditChange();																// 21

	// UParticleEmitter interface.
	virtual void Initialize( INT InMaxParticles );												// 28
	virtual void CleanUp();																		// 29
	virtual INT  RenderParticles( FDynamicActor* DynActor, class FLevelSceneNode* SceneNode, TList<class FDynamicLight*>* Lights, FRenderInterface* RI );	// 36

	// USpriteEmitter interface.
	virtual INT  FillVertexBuffer( class FSpriteParticleVertex* Vertices, class FLevelSceneNode* SceneNode );	// 37

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
