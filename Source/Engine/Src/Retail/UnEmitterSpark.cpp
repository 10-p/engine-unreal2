/*=============================================================================
	UnEmitterSpark.cpp: USparkEmitter of Epic's particle system of build 829
	in the retail Unreal II (the stock UnSparkEmitter.cpp). Written from the
	stock Engine.dll, each function's address in a comment; UT2003's source was
	the starting point.

	In this build the spark emitter is unfinished: its vertex stream has no
	vertex generation of its own (the stream's GetStreamData is the template's
	copy of an empty vertex array) and it has no UpdateParticles.
=============================================================================*/

#include "EnginePrivate.h"
#include "UnEmitterPrivate.h"

/*-----------------------------------------------------------------------------
	USparkEmitter.
-----------------------------------------------------------------------------*/

IMPLEMENT_CLASS(USparkEmitter);

// (stock 0x1043a080, the same code as USpriteEmitter's: no guard)
void USparkEmitter::PostEditChange()
{
	Super::PostEditChange();
	CleanUp();
	Initialize( MaxParticles );
}

// Initializes the Emitter. (stock 0x1043a0a0)
void USparkEmitter::Initialize( INT InMaxParticles )
{
	guard(USparkEmitter::Initialize);
	Super::Initialize( InMaxParticles );
	NumSegments				= (INT)LineSegmentsRange.GetMax();
	VerticesPerParticle		= 2 * NumSegments;
	IndicesPerParticle		= 2 * NumSegments;
	PrimitivesPerParticle	= NumSegments;
	SparkData.Add( InMaxParticles );
	unguard;
}

// CleanUp. (stock 0x1043a170)
void USparkEmitter::CleanUp()
{
	guard(USparkEmitter::CleanUp);
	Super::CleanUp();
	SparkData.Empty();
	unguard;
}

// (stock 0x1043a200)
void USparkEmitter::SpawnParticle( INT Index, FLOAT SpawnTime, INT Flags, INT SpawnFlags, const FVector& LocalLocationOffset )
{
	guard(USparkEmitter::SpawnParticle);
	Super::SpawnParticle( Index, SpawnTime, Flags, SpawnFlags, LocalLocationOffset );
	SparkData(Index).TimeBeforeVisible	 = TimeBeforeVisibleRange.GetRand();
	SparkData(Index).TimeBetweenSegments = TimeBetweenSegmentsRange.GetRand();
	SparkData(Index).StartLocation		 = Particles(Index).Location;
	SparkData(Index).StartVelocity		 = Particles(Index).Velocity;
	unguard;
}

//
// FSparkVertexStream (constructor stock 0x1043a400, table 0x105367bc: only GetSize is its own)
//
class FSparkVertexStream : public FParticleVertexStream<FParticleLineVertex>
{
public:

	USparkEmitter*				Emitter;
	INT							NumParticles;

	// Constructor.
	FSparkVertexStream(USparkEmitter* InEmitter,INT InNumParticles)
	{
		Emitter = InEmitter;
		NumParticles = InNumParticles;
	}

	// (stock 0x1043a450)
	virtual INT GetSize()
	{
		return NumParticles * Emitter->VerticesPerParticle * sizeof(FParticleLineVertex);
	}
};

// Renders all active particles. (stock 0x1043a470)
INT USparkEmitter::RenderParticles(FDynamicActor* DynActor,FLevelSceneNode* SceneNode,TList<FDynamicLight*>* Lights,FRenderInterface* RI)
{
	guard(USparkEmitter::RenderParticles);

	UParticleEmitter::RenderParticles( DynActor, SceneNode, Lights, RI );

	if ( Texture == NULL )
		return 0;

	INT RenderedParticles = 0;

	// Render the particles.
	if ( ActiveParticles > 0 )
	{
		// Calculate the number of active particles.
		for(INT ParticleIndex = 0;ParticleIndex < ActiveParticles;ParticleIndex++)
		{
			FParticle* Particle = &Particles(ParticleIndex);

			if(Particle->Flags & PTF_Active)
				RenderedParticles++;
		}

		// Bail out if nothing to render.
		if (!RenderedParticles)
			return 0;

		// Create the dynamic vertex stream.
		FSparkVertexStream SparkVertices(this,RenderedParticles);

		// Rotate & translate if needed.
		if ( CoordinateSystem == PTCS_Relative )
		{
			FMatrix	LocalToWorld = FRotationMatrix(Owner->Rotation) * FTranslationMatrix(Owner->Location);

			RI->SetTransform(TT_LocalToWorld,LocalToWorld);
		}
		else
			RI->SetTransform(TT_LocalToWorld,FMatrix::Identity);

		// Set texture and blending. (One material of the emitter class: the stock 0x10763dd0.)
		DECLARE_STATIC_UOBJECT( UParticleMaterial, ParticleMaterial, {} );
		ParticleMaterial->ParticleBlending			= DrawStyle;
		ParticleMaterial->BitmapMaterial			= Texture;
		ParticleMaterial->BlendBetweenSubdivisions	= 0;
		ParticleMaterial->RenderTwoSided			= 1;

		RI->EnableLighting(0,1);
		RI->SetMaterial(ParticleMaterial);

		// Set the particle vertex stream and index buffer.
		// The particle vertices aren't actually generated until now.
		INT	BaseVertexIndex = RI->SetDynamicStream(VS_FixedFunction,&SparkVertices);

		RI->SetIndexBuffer(NULL,0);

		// Draw the particles.
		RI->DrawPrimitive(
			PT_LineList,
			BaseVertexIndex,
			RenderedParticles * PrimitivesPerParticle
			);
	}

	return RenderedParticles;

	unguard;
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
