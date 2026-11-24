#include "ParticleSystems.h"

/*-----------------------------------------------------------------------------
	ParticleSprayer and its render iterator (retail Unreal II only): see
	UParticleSprayerRI.h. Written from the stock ParticleSystems.dll.
-----------------------------------------------------------------------------*/

#define SPRAYER_TICK (1.f/120.f)	// the longest step the particles are moved by

//------------------------------------------------------------------------------
UParticleSprayerRI::UParticleSprayerRI()
:	ParticleTimer(0.f)
,	Cursor(0)
,	TemplateIndex(0)
,	TemplateIteration(1)
,	LargestWeight(0.f)
,	NumParticles(0)
,	bClipped(0)
{
	guard(UParticleSprayerRI::UParticleSprayerRI);

	MaxItems = MAX_PARTICLES;

	check( GetOuter()->IsA( AParticleSprayer::StaticClass() ) );

	if( StaticClass()->GetPropertiesSize() != sizeof(UParticleSprayerRI) )
	{
		debugf( NAME_Warning, TEXT("Change ActorBuffer.Padding[XXX] in RenderIterator.uc to: %d"), sizeof(AActor) );
		check(false);
	}

	// Every stand-in starts as a hidden copy of the sprayer.
	for( INT i=0; i<MaxItems; i++ )
	{
		appMemcpy( &Actors[i], GetOuter(), sizeof(AActor) );
		GetActor(i)->LifeSpan = 0.f;
		GetActor(i)->bHidden = 1;
	}

	AParticleSprayer* Sprayer = (AParticleSprayer*)GetOuter();

	LastLocation = Sprayer->FollowActor ? Sprayer->FollowActor->Location + Sprayer->FollowOffset : Sprayer->Location;
	LastRotation = LastParticleRotation = Sprayer->FollowActor ? Sprayer->FollowActor->Rotation : Sprayer->Rotation;

	// Prime.
	INT PrimeCount = (INT)Sprayer->PrimeCount;
	FLOAT PrimeTick = 1.f/30.f;
	for( INT i=0; i<PrimeCount; i++ )
	{
		PreviousTickTime = Sprayer->Level->TimeSeconds - PrimeTick;
		UParticleSprayerRI::First();
	}
	PreviousTickTime = Sprayer->Level->TimeSeconds;

	unguard;
}

//------------------------------------------------------------------------------
void UParticleSprayerRI::First()
{
	guard(UParticleSprayerRI::First);

	AParticleSprayer* Sprayer = (AParticleSprayer*)GetOuter();
	if( !Sprayer )
		return;

	// Nothing with no particle density, unless the sprayer has a least volume.
	bClipped = Sprayer->GetLevel()->Engine->Client->ParticleDensity==0 && Sprayer->MinVolume<=0.f;
	if( bClipped )
		return;

	// Nothing when the viewer does not see the sprayer.
	if( Sprayer->bLOSClip && Frame )
	{
		FCheckResult Hit(1.f);
		Sprayer->GetLevel()->SingleLineCheck( Hit, Sprayer, Sprayer->Location, Frame->ViewOrigin, TRACE_World, FVector(0,0,0) );
		bClipped = Hit.Actor!=NULL;
		if( bClipped )
			return;
	}

	FVector  Location = Sprayer->FollowActor ? Sprayer->FollowActor->Location + Sprayer->FollowOffset : Sprayer->Location;
	FRotator Rotation = Sprayer->FollowActor ? Sprayer->FollowActor->Rotation : Sprayer->Rotation;

	// Particles that move and turn with the sprayer.
	if( Sprayer->bGrouped && Location!=LastLocation )
		ShiftParticles( Location - LastLocation );

	if( Sprayer->bRotationGrouped && Rotation!=LastRotation )
		RotateParticles( Rotation - LastRotation, Sprayer->RotationPoint!=FVector(0,0,0) ? Sprayer->RotationPoint : Location );

	Super::First();

	FLOAT DeltaTime = Sprayer->Level->TimeSeconds - PreviousTickTime;
	if( DeltaTime != 0.f )
	{
		PreviousTickTime = Sprayer->Level->TimeSeconds;

		if( DeltaTime > 1.f )
			DeltaTime = 1.f;

		// In steps, from where the sprayer was to where it is.
		FVector TickLocation = Location;
		FVector Step(0,0,0);
		if( Sprayer->bInterpolate && LastLocation!=Location && DeltaTime!=0.0 )
		{
			Step = (Location - LastLocation) / (INT)(DeltaTime * 119.99999f);
			TickLocation = LastLocation + Step;
		}
		while( DeltaTime > SPRAYER_TICK )
		{
			DeltaTime -= SPRAYER_TICK;
			TickLocation += Step;
			ParticleTick( SPRAYER_TICK, TickLocation );
		}
		ParticleTick( DeltaTime, Location );
	}

	LastLocation = Location;
	LastRotation = Rotation;

	Next();

	unguard;
}

//------------------------------------------------------------------------------
void UParticleSprayerRI::Next()
{
	guard(UParticleSprayerRI::Next);

	while( Index<MAX_PARTICLES && GetActor(Index)->bHidden )
		Index++;

	unguard;
}

//------------------------------------------------------------------------------
bool UParticleSprayerRI::IsDone()
{
	guard(UParticleSprayerRI::IsDone);

	return (NumParticles==0 || bClipped) ? true : Super::IsDone();

	unguard;
}

//------------------------------------------------------------------------------
AActor* UParticleSprayerRI::CurrentItem()
{
	guard(UParticleSprayerRI::CurrentItem);

	return GetActor(Index++);

	unguard;
}

//------------------------------------------------------------------------------
void UParticleSprayerRI::ShiftParticles( FVector Delta )
{
	guard(UParticleSprayerRI::ShiftParticles);

	for( INT i=0; i<MAX_PARTICLES; i++ )
		if( GetActor(i)->LifeSpan > 0.0 )
			GetActor(i)->Location += Delta;

	unguard;
}

//------------------------------------------------------------------------------
void UParticleSprayerRI::RotateParticles( FRotator Delta, FVector Origin )
{
	guard(UParticleSprayerRI::RotateParticles);

	FRotator OldRotation = LastParticleRotation;
	LastParticleRotation += Delta;

	for( INT i=0; i<MAX_PARTICLES; i++ )
	{
		AActor* Particle = GetActor(i);
		if( Particle->LifeSpan > 0.0 )
		{
			FVector Offset = Particle->Location - Origin;
			Particle->Location = Origin + Offset.TransformVectorBy( GMath.UnitCoords / OldRotation ).TransformVectorBy( GMath.UnitCoords * LastParticleRotation );
		}
	}

	unguard;
}

//------------------------------------------------------------------------------
void UParticleSprayerRI::ParticleTick( FLOAT DeltaTime, FVector Location )
{
	guard(UParticleSprayerRI::Tick);	// (the name the stock DLL has here)

	AParticleSprayer* Sprayer = (AParticleSprayer*)GetOuter();
	if( !Sprayer )
		return;

	//
	// Scale the volume based on the global ParticleDensity value from MinVolume to Volume,
	// and down to nothing over the last VolumeScalePct of the visibility radius and height.
	//

	UClient* Client = Sprayer->GetLevel()->Engine->Client;
	FLOAT ScaledVolume = Client ? appBlend( Sprayer->MinVolume, Sprayer->Volume, (FLOAT)Client->ParticleDensity / 255.f ) : Sprayer->Volume;

	Sprayer->VolumeScalePct = Clamp( Sprayer->VolumeScalePct, 0.f, 1.f );

	if( Frame && Sprayer->bOn && Sprayer->VolumeScalePct!=0.f )
	{
		if( Sprayer->VisibilityRadius != 0.f )
		{
			FLOAT Dist = appSqrt( (Sprayer->Location - Frame->ViewOrigin).SizeSquared2D() );
			if( Dist >= Sprayer->VisibilityRadius )
				ScaledVolume = 0.f;
			else if( Dist > Sprayer->VisibilityRadius - Sprayer->VolumeScalePct * Sprayer->VisibilityRadius )
				ScaledVolume *= (Sprayer->VisibilityRadius - Dist) / (Sprayer->VolumeScalePct * Sprayer->VisibilityRadius);
			else
				ScaledVolume *= 1.f;
		}
		if( Sprayer->VisibilityHeight != 0.f )
		{
			FLOAT Dist = Abs( Sprayer->Location.Z - Frame->ViewOrigin.Z );
			if( Dist >= Sprayer->VisibilityHeight )
				ScaledVolume = 0.f;
			else if( Dist > Sprayer->VisibilityHeight - Sprayer->VolumeScalePct * Sprayer->VisibilityHeight )
				ScaledVolume *= (Sprayer->VisibilityHeight - Dist) / (Sprayer->VolumeScalePct * Sprayer->VisibilityHeight);
			else
				ScaledVolume *= 1.f;
		}
	}

	//
	// Create new particles as needed.
	//

	if( Sprayer->bOn && Sprayer->NumTemplates && ScaledVolume > 0.0 )
	{
		ParticleTimer += DeltaTime;
		while( ParticleTimer >= 1.0 / ScaledVolume )
		{
			ParticleTimer -= 1.0 / ScaledVolume;

			AActor* Particle = GetActor(Cursor);

			// Choose the template.
			if( Sprayer->ParticleDistribution == DIST_Linear )
			{
				// Weights A:4 B:4 C:2 give AB ABC AB ABC (as AParticleGenerator::GetNextTemplate).
				if( Sprayer->bLinearFrequenciesChanged )
				{
					// Integerize weights and find biggest value.
					LargestWeight = 0.f;
					for( INT i=0; i<Sprayer->NumTemplates; i++ )
					{
						Sprayer->Templates[i].Weight = (INT)Sprayer->Templates[i].Weight;
						if( Sprayer->Templates[i].Weight > LargestWeight )
							LargestWeight = Sprayer->Templates[i].Weight;
					}

					// Recalculate CumulativeFreqs.
					for( INT i=0; i<Sprayer->NumTemplates; i++ )
					{
						if( Sprayer->Templates[i].Weight == 0.f )
						{
							Sprayer->Frequencies[i]		= 0.0;
							Sprayer->CumulativeFreqs[i]	= 0.0;
						}
						else
						{
							Sprayer->Frequencies[i]		= LargestWeight / Sprayer->Templates[i].Weight;
							Sprayer->CumulativeFreqs[i]	= LargestWeight / Sprayer->Templates[i].Weight;
						}
					}

					// Reset vars.
					TemplateIndex = 0;
					TemplateIteration = 1;
					Sprayer->bLinearFrequenciesChanged = false;
				}

				if( LargestWeight > 0.0 )
				{
					while( Sprayer->CumulativeFreqs[TemplateIndex]==0.0 || Sprayer->CumulativeFreqs[TemplateIndex]>TemplateIteration )
					{
						TemplateIndex = (TemplateIndex + 1) % Sprayer->NumTemplates;
						if( TemplateIndex == 0 )
						{
							TemplateIteration++;
							if( TemplateIteration > LargestWeight )
							{
								TemplateIteration = 1;
								for( INT i=0; i<Sprayer->NumTemplates; i++ )
									Sprayer->CumulativeFreqs[i] = Sprayer->Frequencies[i];
							}
						}
					}
					Sprayer->CumulativeFreqs[TemplateIndex] += Sprayer->Frequencies[TemplateIndex];
				}
			}
			else
			{
				FLOAT TotalWeight = 0.f;
				for( INT i=0; i<Sprayer->NumTemplates; i++ )
					TotalWeight += Sprayer->Templates[i].Weight;

				FLOAT WeightedVal = appFrand() * TotalWeight;
				TemplateIndex = 0;
				for( FLOAT Weight=Sprayer->Templates[0].Weight; Weight<WeightedVal; Weight+=Sprayer->Templates[TemplateIndex].Weight )
					TemplateIndex++;
			}

			if( Sprayer->Templates[TemplateIndex].Weight == 0.0 )
				break;

			FSTRUCT_Particle	Template	= Sprayer->Templates[TemplateIndex];
			FAdditionalData		MeshData	= Sprayer->MeshData[TemplateIndex];

			// Direction: the sprayer's, within Spread degrees of it.
			FLOAT TanSpread = appTan( Sprayer->Spread * (PI/360.0) );
			FLOAT Pct = appFrand();
			FLOAT SpreadZ = TanSpread - (Pct*TanSpread + Pct*TanSpread);
			Pct = appFrand();
			FLOAT SpreadY = TanSpread - (Pct*TanSpread + Pct*TanSpread);
			FCoords Coords = GMath.UnitCoords / Sprayer->Rotation;
			Particle->Velocity = (Coords.ZAxis * SpreadZ + Coords.YAxis * SpreadY + Sprayer->Rotation.Vector()).SafeNormal();
			Particle->Velocity *= (Template.MaxInitialVelocity - Template.MinInitialVelocity) * appFrand() + Template.MinInitialVelocity;

			Particle->Location	= Location;
			Particle->bHidden	= 0;
			Particle->Texture	= Sprayer->Particles[TemplateIndex];
			Particle->AnimRate	= (Sprayer->MaxAnimRate - Sprayer->MinAnimRate) * appFrand() + Sprayer->MinAnimRate;
			Particle->AnimFrame	= appFrand();
			Particle->LifeSpan	= Template.LifeSpan;
			Particle->DrawScale	= (Template.MaxDrawScale - Template.MinDrawScale) * appFrand() + Template.MinDrawScale;
			Particle->ScaleGlow	= (Template.MaxScaleGlow - Template.MinScaleGlow) * appFrand() + Template.MinScaleGlow;

			Particle->Rotation.Pitch	= (INT)( (MeshData.MaxInitialRotation.Pitch - MeshData.MinInitialRotation.Pitch) * appFrand() + MeshData.MinInitialRotation.Pitch );
			Particle->Rotation.Yaw		= (INT)( (MeshData.MaxInitialRotation.Yaw   - MeshData.MinInitialRotation.Yaw  ) * appFrand() + MeshData.MinInitialRotation.Yaw   );
			Particle->Rotation.Roll		= (INT)( (MeshData.MaxInitialRotation.Roll  - MeshData.MinInitialRotation.Roll ) * appFrand() + MeshData.MinInitialRotation.Roll  );

			FDataBuffer& D = Data[Cursor];
			D.GrowRate	= Template.GrowPhase ? (Template.MaxGrowRate - Template.MinGrowRate) * appFrand() + Template.MinGrowRate : 0.0;
			D.FadeRate	= Template.FadePhase ? (Template.MaxFadeRate - Template.MinFadeRate) * appFrand() + Template.MinFadeRate : 0.0;
			D.GrowTime	= Template.GrowPhase ? Template.LifeSpan / Template.GrowPhase : 0.0;
			D.FadeTime	= Template.FadePhase ? Template.LifeSpan / Template.FadePhase : 0.0;
			D.GrowTimer	= 0.f;
			D.FadeTimer	= 0.f;

			D.RotationRate.Pitch	= (INT)( (MeshData.MaxRotationRate.Pitch - MeshData.MinRotationRate.Pitch) * appFrand() + MeshData.MinRotationRate.Pitch );
			D.RotationRate.Yaw		= (INT)( (MeshData.MaxRotationRate.Yaw   - MeshData.MinRotationRate.Yaw  ) * appFrand() + MeshData.MinRotationRate.Yaw   );
			D.RotationRate.Roll		= (INT)( (MeshData.MaxRotationRate.Roll  - MeshData.MinRotationRate.Roll ) * appFrand() + MeshData.MinRotationRate.Roll  );

			NumParticles++;
			Cursor = (Cursor + 1) % MAX_PARTICLES;
		}
	}

	//
	// Update the particles.
	//

	if( NumParticles > 0 )
	{
		// Age.
		for( INT i=0; i<MAX_PARTICLES; i++ )
		{
			AActor* Particle = GetActor(i);
			if( Particle->LifeSpan > 0.0 )
			{
				Particle->LifeSpan -= DeltaTime;
				if( Particle->LifeSpan <= 0.0 )
				{
					Particle->bHidden = 1;
					NumParticles--;
				}
			}
		}

		for( INT i=0; i<MAX_PARTICLES; i++ )
		{
			AActor* Particle = GetActor(i);
			if( Particle->LifeSpan > 0.0 )
			{
				FDataBuffer& D = Data[i];

				// Move.
				Particle->Velocity += Sprayer->Gravity * DeltaTime;
				Particle->Location += Particle->Velocity * DeltaTime;

				// Grow.
				if( D.GrowRate != 0.0 )
				{
					D.GrowTimer += DeltaTime;
					while( D.GrowTimer >= D.GrowTime )
					{
						D.GrowRate *= -1.0;
						D.GrowTimer -= D.GrowTime;
					}
					Particle->DrawScale += DeltaTime * D.GrowRate;
					Particle->bHidden = Particle->DrawScale <= 0.0;
				}

				// Fade.
				if( D.FadeRate != 0.0 )
				{
					D.FadeTimer += DeltaTime;
					while( D.FadeTimer >= D.FadeTime )
					{
						D.FadeRate *= -1.0;
						D.FadeTimer -= D.FadeTime;
					}
					Particle->ScaleGlow += DeltaTime * D.FadeRate;
					Particle->bHidden = Particle->ScaleGlow <= 0.0;
				}

				// Turn.
				if( D.RotationRate.Pitch )	Particle->Rotation.Pitch	= (INT)( D.RotationRate.Pitch * DeltaTime + Particle->Rotation.Pitch );
				if( D.RotationRate.Yaw )	Particle->Rotation.Yaw		= (INT)( D.RotationRate.Yaw   * DeltaTime + Particle->Rotation.Yaw   );
				if( D.RotationRate.Roll )	Particle->Rotation.Roll		= (INT)( D.RotationRate.Roll  * DeltaTime + Particle->Rotation.Roll  );

				// Animate.
				if( Particle->DrawType == DT_Mesh )
				{
					Particle->AnimFrame += DeltaTime * Particle->AnimRate;
					while( Particle->AnimFrame > 1.0 )
						Particle->AnimFrame -= 1.0;
				}
			}
		}
	}

	// Update Timer as needed.
	if( Sprayer->InternalTimer > 0.0 )
	{
		Sprayer->InternalTimer -= DeltaTime;
		if( Sprayer->InternalTimer <= 0.0 )
		{
			Sprayer->InternalTimer = 0.f;
			Sprayer->bOn = Sprayer->bInitiallyOn;
		}
	}

	unguard;
}

IMPLEMENT_CLASS(UParticleSprayerRI);

/*-----------------------------------------------------------------------------
	AParticleSprayer.
-----------------------------------------------------------------------------*/

//------------------------------------------------------------------------------
void AParticleSprayer::execShiftParticles( FFrame& Stack, RESULT_DECL )
{
	guard(AParticleSprayer::execShiftParticles);

	P_GET_VECTOR(Delta);
	P_FINISH;

	if( RenderInterface )
		((UParticleSprayerRI*)RenderInterface)->ShiftParticles( Delta );

	unguard;
}

//------------------------------------------------------------------------------
void AParticleSprayer::execRotateParticles( FFrame& Stack, RESULT_DECL )
{
	guard(AParticleSprayer::execRotateParticles);

	P_GET_ROTATOR(Delta);
	P_GET_VECTOR_OPTX(Origin,Location);
	P_FINISH;

	if( RenderInterface )
		((UParticleSprayerRI*)RenderInterface)->RotateParticles( Delta, Origin );

	unguard;
}

IMPLEMENT_CLASS(AParticleSprayer);
