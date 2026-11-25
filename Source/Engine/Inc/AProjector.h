/*=============================================================================
	AProjector.h: Class functions residing in the Projector class.
	Copyright 2000-2002 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

	// Projector interface.
	virtual void Attach();
	virtual void Detach( UBOOL Force );
	virtual void Abandon();
	virtual void CalcMatrix();
#if U2_RETAIL
	// (retail only: slots 98 to 100 of the stock Engine.dll's table, tools/re/slots.py; the last two are what
	// the script's natives of those names call. U2.dll's decal replaces InitializeProjector.)
	virtual void UpdateParticleMaterial( class UParticleMaterial* ParticleMaterial, INT RetailUnknown );
	virtual void AbandonProjector( FLOAT Lifetime );
	virtual void InitializeProjector();
#endif


	// Actor interface.
	virtual UPrimitive* GetPrimitive();
	void PostEditChange()
	{
		Super::PostEditChange();
		Detach(1);
		Attach();
	}
	void PostEditLoad()
	{
		Super::PostEditLoad();
		SetZone( 0, 0 );
		Attach();
	}
	void PostEditMove()
	{
		Super::PostEditMove();
		if( OldLocation != Location )
		{
			Detach(1);
			Attach();
		}
	}
	void Destroy()
	{
		Detach(1);
		Super::Destroy();
	}
	void TickSpecial( FLOAT DeltaSeconds )
	{
		if( Physics==PHYS_Rotating )
			CalcMatrix();
	}
	void RenderWireframe(FRenderInterface* RI);
	void RenderEditorSelected(FLevelSceneNode* SceneNode,FRenderInterface* RI, FDynamicActor* FDA);

#if !U2_RETAIL	// (the retail AProjector keeps AActor's: slot 51 of the stock table, and no such export)
	UBOOL ShouldTrace(AActor *SourceActor, DWORD TraceFlags);
#endif

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/

