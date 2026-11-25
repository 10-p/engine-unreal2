/*=============================================================================
	UnEmitterMesh.cpp: UMeshEmitter of Epic's particle system of build 829 in
	the retail Unreal II (the stock UnMeshEmitter.cpp). Written from the stock
	Engine.dll, each function's address in a comment; UT2003's source was the
	starting point.

	In this build the mesh emitter draws nothing: RenderParticles sets up the
	lighting and returns.
=============================================================================*/

#include "EnginePrivate.h"
#include "UnEmitterPrivate.h"

/*-----------------------------------------------------------------------------
	UMeshEmitter.
-----------------------------------------------------------------------------*/

IMPLEMENT_CLASS(UMeshEmitter);

// (stock 0x103c09f0)
void UMeshEmitter::PostEditChange()
{
	guard(UMeshEmitter::PostEditChange);
	Super::PostEditChange();
	CleanUp();
	Initialize( MaxParticles );
	unguard;
}

// Initializes the Emitter. (stock 0x103c0a80)
void UMeshEmitter::Initialize( INT InMaxParticles )
{
	guard(UMeshEmitter::Initialize);
	Super::Initialize( InMaxParticles );
	if ( StaticMesh )
	{
		MeshExtent.X = Max( StaticMesh->BoundingBox.Min.X, StaticMesh->BoundingBox.Max.X );
		MeshExtent.Y = Max( StaticMesh->BoundingBox.Min.Y, StaticMesh->BoundingBox.Max.Y );
		MeshExtent.Z = Max( StaticMesh->BoundingBox.Min.Z, StaticMesh->BoundingBox.Max.Z );
		MeshExtent -= StaticMesh->BoundingBox.GetCenter();
	}
	RealExtentMultiplier = ExtentMultiplier * MeshExtent;
	unguard;
}

// Update active particles. (stock 0x103c0be0)
INT UMeshEmitter::UpdateParticles( FLOAT DeltaTime )
{
	guard(UMeshEmitter::UpdateParticles);
	INT Value = Super::UpdateParticles( DeltaTime );
	if ( StaticMesh )
		BoundingBox = BoundingBox.ExpandBy( Max3( MeshExtent.X, MeshExtent.Y, MeshExtent.Z ) );
	return Value;
	unguard;
}

// Render particles. (stock 0x103c0cd0: only the lighting)
INT UMeshEmitter::RenderParticles(FDynamicActor* DynActor,FLevelSceneNode* SceneNode,TList<FDynamicLight*>* Lights,FRenderInterface* RI)
{
	guard(UMeshEmitter::RenderParticles);

	UParticleEmitter::RenderParticles( DynActor, SceneNode, Lights, RI );

	if ( StaticMesh == NULL )
		return 0;

	INT UseMeshLighting = UseMeshBlendMode;

	// (One material of the emitter class, made and not used: the stock 0x1064b918.)
	DECLARE_STATIC_UOBJECT( UParticleMaterial, ParticleMaterial, {} );

	if( UseMeshLighting )
	{
		// Set ambient light.
		RI->SetAmbientLight( DynActor->AmbientColor );

		// Find lights affecting this particle system.
		INT	NumHardwareLights = 0;
		for(TList<FDynamicLight*>* LightList = Lights;LightList;LightList = LightList->Next)
			RI->SetLight(NumHardwareLights++,LightList->Element);
	}

	RI->EnableLighting( UseMeshLighting, 1 );

	return 0;

	unguard;
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
