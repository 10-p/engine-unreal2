/*=============================================================================
	AEmitter.h: the functions of the retail Unreal II's AEmitter (Epic's particle
	system of build 829), as the stock Engine.dll exports them. All of them
	override AActor's; the class adds no virtual function (the stock table has
	AActor's 94 slots). The numbers are the slots of the stock table. Code:
	Src/Retail/UnEmitter.cpp.
=============================================================================*/

	// Constructors. (Stock 0x10333c60: public, nothing of its own.)
	AEmitter() {}

	// UObject interface.
	virtual void PostLoad();																	// 10
	virtual void Destroy();																		// 11
	virtual void PostEditChange();																// 21

	// AActor interface.
	virtual UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );							// 34
	virtual void Spawned();																		// 39
	virtual void Render( FDynamicActor* Actor, class FLevelSceneNode* SceneNode, TList<class FDynamicLight*>* Lights, FRenderInterface* RI );	// 50

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
