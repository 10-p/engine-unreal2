/*=============================================================================
	UnEmitterBeam.cpp: UBeamEmitter of Epic's particle system of build 829 in
	the retail Unreal II (the stock UnBeamEmitter.cpp). Written from the stock
	Engine.dll, each function's address in a comment; UT2003's source was the
	starting point.
=============================================================================*/

#include "EnginePrivate.h"
#include "UnEmitterPrivate.h"

/*-----------------------------------------------------------------------------
	UBeamEmitter.
-----------------------------------------------------------------------------*/

IMPLEMENT_CLASS(UBeamEmitter);

// (stock 0x1036ef60)
void UBeamEmitter::PostEditChange()
{
	guard(UBeamEmitter::PostEditChange);
	Super::PostEditChange();
	CleanUp();
	Initialize( MaxParticles );
	unguard;
}

// Initializes the Emitter. (stock 0x1036f140)
void UBeamEmitter::Initialize( INT InMaxParticles )
{
	guard(UBeamEmitter::Initialize);
	Super::Initialize( InMaxParticles );
	if ( RotatingSheets )
		SheetsUsed = RotatingSheets;
	else
		SheetsUsed = 1;
	VerticesPerParticle		= 2 * (HighFrequencyPoints) * SheetsUsed;
	IndicesPerParticle		= 6 * (HighFrequencyPoints-1) * SheetsUsed;
	PrimitivesPerParticle	= 2 * (HighFrequencyPoints-1) * SheetsUsed;
	HFPoints.Add( HighFrequencyPoints*InMaxParticles );
	LFPoints.Add( LowFrequencyPoints*InMaxParticles );
	UpdateActorHitList();
	unguard;
}

// CleanUp. (stock 0x1036f3a0)
void UBeamEmitter::CleanUp()
{
	guard(UBeamEmitter::CleanUp);
	HFPoints.Empty();
	LFPoints.Empty();
	Super::CleanUp();
	unguard;
}

// Finds first Actor with corresponding tag. (stock 0x1036f450: no guard)
void UBeamEmitter::UpdateActorHitList()
{
	if (!Owner)
		return;
	HitActors.Empty();
	HitActors.Add( BeamEndPoints.Num() );
	ULevel* Level = Owner->GetLevel();
	for (INT i=0; i<BeamEndPoints.Num(); i++)
	{
		HitActors(i) = NULL;
		for (INT n=0; n<Level->Actors.Num(); n++)
		{
			if ( Level->Actors(n) && (Level->Actors(n)->Tag == BeamEndPoints(i).ActorTag ))
			{
				HitActors(i) = Level->Actors(n);
				break;
			}
		}
	}
}

// (stock 0x1036f240)
void UBeamEmitter::Scale( FLOAT ScaleFactor )
{
	guard(UBeamEmitter::Scale);
	Super::Scale( ScaleFactor );
	for (INT i=0; i<BeamEndPoints.Num(); i++)
		BeamEndPoints(i).Offset *= ScaleFactor;
	BeamDistanceRange		*= ScaleFactor;
	LowFrequencyNoiseRange  *= ScaleFactor;
	HighFrequencyNoiseRange *= ScaleFactor;
	unguard;
}

// (stock 0x1036f530)
void UBeamEmitter::SpawnParticle( INT Index, FLOAT SpawnTime, INT Flags, INT SpawnFlags, const FVector& LocalLocationOffset )
{
	guard(UBeamEmitter::SpawnParticle);
	Super::SpawnParticle( Index, SpawnTime, Flags, SpawnFlags, LocalLocationOffset );

	FParticle& Particle = Particles(Index);

	FVector	Direction = FVector(0,0,0);
	FVector	EndPoint  = FVector(0,0,0);
	UBOOL SetEndPoint = 0;

	// Calculate which actor/ offset to use for endpoint determination.
	INT EPIndex       = -1;
	switch ( DetermineEndPointBy )
	{
	case PTEP_Offset:
	case PTEP_TraceOffset:
	case PTEP_Actor:
		if ( BeamValueSum )
		{
			FLOAT Random = appFrand() * BeamValueSum;
			FLOAT Sum	 = 0;
			for (INT i=0; i<BeamEndPoints.Num(); i++)
			{
				if ( (Sum < Random) && (Random <= (Sum + BeamEndPoints(i).Weight) ) )
				{
					EPIndex = i;
					break;
				}
				Sum += BeamEndPoints(i).Weight;
			}
		}
		else if( BeamEndPoints.Num() )
			EPIndex = 0;
		break;
	default:
		break;
	}

	if ( (DetermineEndPointBy == PTEP_TraceOffset) && (CoordinateSystem == PTCS_Relative) )
			debugf(TEXT("PTCS_Relative is not supported in conjunction with PTEP_TraceOffset"));

	// Setup endpoint.
	switch ( DetermineEndPointBy )
	{
	case PTEP_Velocity :
		Direction = Particle.MaxLifetime * Particle.Velocity;
		break;
	case PTEP_Distance :
		Particle.Velocity.Normalize();
		Direction = BeamDistanceRange.GetRand() * Particle.Velocity;
		break;
	case PTEP_Offset :
		if ( EPIndex != -1 )
		{
			FVector Offset = BeamEndPoints(EPIndex).Offset.GetRand();
			Direction = Offset;
			EndPoint  = Offset + Particle.Location;
		}
		SetEndPoint = 1;
		break;
	case PTEP_TraceOffset :
		if ( EPIndex != -1 )
		{
			FVector Offset = BeamEndPoints(EPIndex).Offset.GetRand();
			Direction = Offset;
			EndPoint  = Offset + Particle.Location;

			FCheckResult Hit;
			if ( !Owner->GetLevel()->SingleLineCheck(
				Hit,
				Owner,
				EndPoint,
				Particle.Location,
				TRACE_AllBlocking
				))
			{
				EndPoint  = Hit.Location;
				Direction = EndPoint - Particle.Location;
			}
		}
		SetEndPoint = 1;
		break;
	case PTEP_Actor :
		if ( (EPIndex != -1) && HitActors(EPIndex) )
		{
			Direction = HitActors(EPIndex)->Location - Particle.Location;
			EndPoint  = HitActors(EPIndex)->Location;
		}
		SetEndPoint = 1;
		break;
	default:
		break;
	}

	if ( NoiseDeterminesEndPoint )
		SetEndPoint = 0;

	// Handle low & high frequency noise by modulating the high frequency on top of the low frequency one.
	// Sorry for the code complexity  -- vogel
	FLOAT RHF    = 1.f / (HighFrequencyPoints-1);
	FLOAT RLF    = 1.f / (LowFrequencyPoints-1);
	FLOAT TH     = RHF;
	FLOAT TL     = 0;
	FLOAT RLFPs = 1.f / LowFrequencyPoints;
	FLOAT RHFPs = 1.f / HighFrequencyPoints;
	FVector* LFPoint = &LFPoints(Index * LowFrequencyPoints);
	*(LFPoint++) = Particle.Location;
	FVector LFNoise = FVector(0,0,0);
	for ( INT i=1; i<LowFrequencyPoints; i++ )
	{
		if ( UseLowFrequencyScale )
		{
			FLOAT RelativeLength = appFractional( (LFScaleRepeats+1) * i * RLFPs );
			for (INT n=0; n<LFScaleFactors.Num(); n++)
			{
				if ( LFScaleFactors(n).RelativeLength >= RelativeLength )
				{
					FLOAT R1;
					FLOAT R2  = LFScaleFactors(n).RelativeLength;
					FVector V1;
					FVector V2 = LFScaleFactors(n).FrequencyScale;
					if (n)
					{
						V1 = LFScaleFactors(n-1).FrequencyScale;
						R1 = LFScaleFactors(n-1).RelativeLength;
					}
					else
					{
						V1 = FVector(1,1,1);
						R1 = 0.f;
					}
					FLOAT A;
					if ( R2 )
						A = (RelativeLength - R1) / (R2 - R1);
					else
						A = 1.f;

					// Interpolate between two vectors and apply noise. (As UT2003, the high frequency's.)
					LFNoise = Lerp(V1, V2, A) * HighFrequencyNoiseRange.GetRand();
					break;
				}
			}
		}
		else
			LFNoise = LowFrequencyNoiseRange.GetRand();
		*(LFPoint++) = Particle.Location + Direction * i * RLF + LFNoise;
	}
	if ( SetEndPoint )
		*(--LFPoint) = EndPoint;
	LFPoint = &LFPoints(Index * LowFrequencyPoints);
	FParticleBeamData* HFPoint = &HFPoints(Index * HighFrequencyPoints);
	HFPoint->Location	= *LFPoint;
	HFPoint->t			= 0;
	HFPoint++;
	FVector HFNoise = FVector(0,0,0);
	for ( INT i=1; i<HighFrequencyPoints; i++ )
	{
		if ( UseHighFrequencyScale )
		{
			FLOAT RelativeLength = appFractional( (HFScaleRepeats+1) * i * RHFPs );
			for (INT n=0; n<HFScaleFactors.Num(); n++)
			{
				if ( HFScaleFactors(n).RelativeLength >= RelativeLength )
				{
					FLOAT R1;
					FLOAT R2  = HFScaleFactors(n).RelativeLength;
					FVector V1;
					FVector V2 = HFScaleFactors(n).FrequencyScale;
					if (n)
					{
						V1 = HFScaleFactors(n-1).FrequencyScale;
						R1 = HFScaleFactors(n-1).RelativeLength;
					}
					else
					{
						V1 = FVector(1,1,1);
						R1 = 0.f;
					}
					FLOAT A;
					if ( R2 )
						A = (RelativeLength - R1) / (R2 - R1);
					else
						A = 1.f;

					// Interpolate between two vectors and apply noise.
					HFNoise = Lerp(V1, V2, A) * HighFrequencyNoiseRange.GetRand();
					break;
				}
			}
		}
		else
			HFNoise = HighFrequencyNoiseRange.GetRand();
		TL = TH * (LowFrequencyPoints-1);
		HFPoint->Location = (1-TL) * (*LFPoint) + TL * (*(LFPoint+1)) + HFNoise;
		HFPoint->t = i * RHF;

		// Spawn particle in another emitter.
		if ( UseBranching )
		{
			FLOAT Probability = BranchProbability.GetRand();
			if ( (Probability >= appFrand()) && (BranchEmitter >= 0) )
			{
				UParticleEmitter* OtherEmitter = Owner->Emitters(BranchEmitter);
				if ( OtherEmitter->Initialized )
				{
					// In case OtherEmitter hasn't been ticked yet.
					OtherEmitter->Owner = Owner;

					INT Amount = (INT)BranchSpawnAmountRange.GetRand();
					for (INT j=0; j<Amount; j++)
					{
						OtherEmitter->SpawnParticle( OtherEmitter->ParticleIndex, SpawnTime, 0, PSF_NoGlobalOffset | PSF_NoOwnerLocation, HFPoint->Location );
						// Let particles die at the same time.
						if ( LinkupLifetime )
						{
							FParticle& OtherParticle = OtherEmitter->Particles(OtherEmitter->ParticleIndex);
							OtherParticle.Time = Particle.Time;
							OtherParticle.MaxLifetime = Particle.MaxLifetime;
						}
						OtherEmitter->ActiveParticles = Max(OtherEmitter->ActiveParticles, OtherEmitter->ParticleIndex+1);
						OtherEmitter->ParticleIndex = (OtherEmitter->ParticleIndex+1) % OtherEmitter->MaxParticles;
					}
				}
			}
		}

		HFPoint++;
		TH += RHF;
		if ( TH >= RLF)
		{
			TH -= RLF;
			LFPoint++;
		}
	}
	if ( SetEndPoint )
		(--HFPoint)->Location = EndPoint;

	unguard;
}

// (stock 0x103700f0)
INT UBeamEmitter::UpdateParticles( FLOAT DeltaTime )
{
	guard(UBeamEmitter::UpdateParticles)

	BeamValueSum = 0;
	for (INT i=0; i<BeamEndPoints.Num(); i++)
		BeamValueSum += BeamEndPoints(i).Weight;

	// Update list of actors to hit.
	if ( HitActors.Num() != BeamEndPoints.Num() )
		UpdateActorHitList();

	// Verify range of critical variables.
	if ( Owner )
	{
		if ( BranchEmitter >= 0 )
			BranchEmitter = Clamp(BranchEmitter, 0, Owner->Emitters.Num() - 1 );
	}
	else
		return 0;

	INT Value =	Super::UpdateParticles( DeltaTime );

	BoundingBox.Init();
	for (INT Index=0; Index<ActiveParticles; Index++)
	{
		if ( !(Particles(Index).Flags & PTF_Active) )
			continue;

		// Bounding box.
		if ( CoordinateSystem == PTCS_Independent )
		{
			BoundingBox += HFPoints(Index * HighFrequencyPoints).Location;
			BoundingBox += HFPoints((Index+1) * HighFrequencyPoints - 1).Location;
		}
		else
		{
			BoundingBox += Owner->Location + HFPoints(Index * HighFrequencyPoints).Location;
			BoundingBox += Owner->Location + HFPoints((Index+1) * HighFrequencyPoints - 1).Location;
		}
	}

	// Expand the bounding box: by the noise.
	FLOAT Expand = 0;
	Expand += Max3(
		HighFrequencyNoiseRange.X.Size(),
		HighFrequencyNoiseRange.Y.Size(),
		HighFrequencyNoiseRange.Z.Size());
	Expand += Max3(
		LowFrequencyNoiseRange.X.Size(),
		LowFrequencyNoiseRange.Y.Size(),
		LowFrequencyNoiseRange.Z.Size());
	BoundingBox = BoundingBox.ExpandBy( Expand );

	return Value;

	unguard;
}

// Renders all active particles. (stock 0x10370550)
INT UBeamEmitter::RenderParticles(FDynamicActor* DynActor,FLevelSceneNode* SceneNode,TList<FDynamicLight*>* Lights,FRenderInterface* RI)
{
	guard(UBeamEmitter::RenderParticles);

	UParticleEmitter::RenderParticles( DynActor, SceneNode, Lights, RI );

	if ( (Texture == NULL) )
		return 0;

	FVector ViewLocation = SceneNode->ViewOrigin;

	// (The stock code deprojects the view's axes and does not use them.)
	FVector ProjBase     = SceneNode->Deproject(FPlane(0,0,0,1));
	FVector ProjUp		 = SceneNode->Deproject(FPlane(0,-1,0,1)) - ProjBase;
	FVector ProjRight	 = SceneNode->Deproject(FPlane(1,0,0,1)) - ProjBase;
	FVector ProjFront	 = SceneNode->Deproject(FPlane(0,0,-1,1)) - ProjBase;
	ProjUp.Normalize();
	ProjRight.Normalize();
	ProjFront.Normalize();

	FParticleVertexStream<FParticleLineVertex>	BeamVertices;
	FRawIndexBuffer								BeamIndices;

	BeamVertices.Vertices.Add(MaxParticles * VerticesPerParticle);
	BeamIndices.Indices.Add(MaxParticles * IndicesPerParticle);

	FParticleLineVertex* Vertex = &BeamVertices.Vertices(0);
	_WORD* VBIndex = &BeamIndices.Indices(0);

	// Render all active particles.
	INT RenderedParticles = 0;
	for (INT Index=0; Index<ActiveParticles; Index++)
	{
		FParticle* Particle = &Particles(Index);
		if (!(Particle->Flags & PTF_Active))
			continue;

		// Color.
		FColor Color = Particle->Color;

		// Projection code.
		FVector Up;
		FVector Right;

		// Rendering.
		for (INT r=0; r<SheetsUsed; r++)
		{
			FParticleBeamData* BeamPoint = &HFPoints(Index * HighFrequencyPoints);
			FVector OldLocation	= 2 * BeamPoint->Location - (BeamPoint+1)->Location; //!! sort of hack

			for (INT n=0; n<HighFrequencyPoints; n++)
			{
				Right = BeamPoint->Location - OldLocation;
				Up	  = Right ^  (OldLocation - ViewLocation);
				Up.Normalize();
				if ( r )
				{
					Right.Normalize();
					Up = Up.RotateAngleAxis( r * (0x8000/ SheetsUsed), Right );
				}
				Up *= Particle->Size.X;

				Vertex->Position	= BeamPoint->Location + Up;
				Vertex->Color		= Color;
				Vertex->U			= BeamPoint->t * BeamTextureUScale;
				Vertex->V			= 0;
				Vertex++;

				Vertex->Position	= BeamPoint->Location - Up;
				Vertex->Color		= Color;
				Vertex->U			= BeamPoint->t * BeamTextureUScale;
				Vertex->V			= BeamTextureVScale;
				Vertex++;

				OldLocation = BeamPoint->Location;
				BeamPoint++;
			}
			for (INT n=0; n<HighFrequencyPoints-1; n++)
			{
				*(VBIndex++) = 2*(n+0 + r*HighFrequencyPoints) + 0 + VerticesPerParticle * RenderedParticles;
				*(VBIndex++) = 2*(n+0 + r*HighFrequencyPoints) + 1 + VerticesPerParticle * RenderedParticles;
				*(VBIndex++) = 2*(n+1 + r*HighFrequencyPoints) + 0 + VerticesPerParticle * RenderedParticles;
				*(VBIndex++) = 2*(n+0 + r*HighFrequencyPoints) + 1 + VerticesPerParticle * RenderedParticles;
				*(VBIndex++) = 2*(n+1 + r*HighFrequencyPoints) + 1 + VerticesPerParticle * RenderedParticles;
				*(VBIndex++) = 2*(n+1 + r*HighFrequencyPoints) + 0 + VerticesPerParticle * RenderedParticles;
			}
		}

		RenderedParticles++;
	}

	// Rotate & translate beam effect if it is a relative coordinate system.
	if ( CoordinateSystem == PTCS_Relative )
	{
		FMatrix	LocalToWorld = FRotationMatrix(Owner->Rotation) * FTranslationMatrix(Owner->Location);

		RI->SetTransform(TT_LocalToWorld,LocalToWorld);
	}
	else
		RI->SetTransform(TT_LocalToWorld,FMatrix::Identity);

	// Render them all.
	if ( RenderedParticles > 0 )
	{
		// Set texture and blending. (One material of the emitter class: the stock 0x106394a8.)
		DECLARE_STATIC_UOBJECT( UParticleMaterial, ParticleMaterial, {} );
		ParticleMaterial->ParticleBlending			= DrawStyle;
		ParticleMaterial->BitmapMaterial			= Texture;
		ParticleMaterial->BlendBetweenSubdivisions	= BlendBetweenSubdivisions && !UseRandomSubdivision;
		ParticleMaterial->RenderTwoSided			= 1;

		RI->EnableLighting(0,1);
		RI->SetMaterial(ParticleMaterial);

		INT	BaseVertexIndex = RI->SetDynamicStream(VS_FixedFunction,&BeamVertices),
			BaseIndex = RI->SetDynamicIndexBuffer(&BeamIndices,BaseVertexIndex);

		for (INT r=0; r < SheetsUsed; r++)
		{
			RI->DrawPrimitive(
				PT_TriangleList,
				BaseIndex + RenderedParticles * IndicesPerParticle / SheetsUsed * r,
				RenderedParticles * PrimitivesPerParticle / SheetsUsed,
				0,
				RenderedParticles * VerticesPerParticle - 1
				);
		}
	}

	return RenderedParticles;

	unguard;
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
