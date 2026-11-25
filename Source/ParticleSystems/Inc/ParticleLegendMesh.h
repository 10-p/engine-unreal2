/*=============================================================================
	ParticleLegendMesh.h: the Golem mesh (Legend's skeletal mesh of the retail
	Unreal II) for the particle systems.

	The mesh classes are Engine's (UnLegendMesh.h: ULegendMesh,
	ULegendMeshInstance) and the Golem library's interfaces are in Engine's
	Retail/GlmLib.h; both come with Engine.h in the retail build. What is left
	here is the particle systems' own helper.
=============================================================================*/

#ifndef _INC_ParticleLegendMesh
#define _INC_ParticleLegendMesh

// Golem's axes in Unreal's.
inline FVector GolemToUnreal( const FVector &V ){ return FVector(V.Z,-V.X,V.Y); }
//inline FVector UnrealToGolem( const FVector &V ){ return FVector(-V.Y,V.Z,V.X); }

#endif
