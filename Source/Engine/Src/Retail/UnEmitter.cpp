/*=============================================================================
	UnEmitter.cpp: Epic's particle system of build 829 in the retail Unreal II:
	AEmitter and UParticleEmitter (the stock UnParticleSystem.cpp and
	UnParticleEmitter.cpp). The sprite, spark, mesh and beam emitters are in
	UnEmitterSprite.cpp, UnEmitterSpark.cpp, UnEmitterMesh.cpp and
	UnEmitterBeam.cpp.

	Written from the stock Engine.dll, each function's address in a comment;
	UT2003's source (build 2107) was the starting point. The retail game's own
	particles are Legend's ParticleSystems: no retail map places an emitter.
=============================================================================*/

#include "EnginePrivate.h"
#include "UnEmitterPrivate.h"

/*-----------------------------------------------------------------------------
	AEmitter.
-----------------------------------------------------------------------------*/

IMPLEMENT_CLASS(AEmitter);

// (stock 0x10339a10: empty, the code of all of AActor's empty functions)
void AEmitter::Spawned()
{
}

// (stock 0x103d13b0: no guard)
void AEmitter::PostLoad()
{
	Super::PostLoad();
	GlobalOffset	= GlobalOffsetRange.GetRand();
	TimeTillReset	= TimeTillResetRange.GetRand();
}

// (stock 0x103d1400: guard named so)
void AEmitter::Destroy()
{
	guard(AEMitter::Destroy);
	Super::Destroy();
	unguard;
}

// (stock 0x103d1340)
void AEmitter::PostEditChange()
{
	guard(AEmitter::PostEditChange);
	Super::PostEditChange();
	unguard;
}

// Global tick. (stock 0x103d1470)
UBOOL AEmitter::Tick( FLOAT DeltaTime, enum ELevelTick TickType )
{
	guard(AEmitter::Tick);
	if ( !Super::Tick(DeltaTime, TickType) )
		return 0;

	// Don't tick if ViewportsOnly or if actor just got deleted.
	if ( bDeleteMe || ((TickType == LEVELTICK_ViewportsOnly) && !GIsEditor) )
		return 1;

	clock(XLevel->ParticleTickCycles);

	// Initialize bounding box.
	BoundingBox.Init();

	UBOOL AllDead			= 1;
	UBOOL AllDisabled		= 1;
	UBOOL ActorForces		= 0;

	// Route the ticking.
	for( INT i=0; i<Emitters.Num(); i++ )
	{
		UParticleEmitter* Emitter = Emitters(i);

		if( !Emitter || Emitter->Disabled )
			continue;

		// Set the owner.
		Emitter->Owner = this;

		// This one is alive.
		AllDisabled = 0;

		// In case it has been imported via T3D (cut & paste)
		if( !Emitter->Initialized )
			Emitter->Initialize( Emitter->MaxParticles );

		// Set fogging behaviour.
		Emitter->RealDisableFogging = Emitter->DisableFogging || DisableFogging;

		// Handle initial delay.
		if( Emitter->InitialDelay )
		{
			Emitter->InitialDelay -= DeltaTime;
			if( Emitter->InitialDelay > 0.f )
				continue;
			else
				Emitter->InitialDelay = 0.f;
		}

		// Handle global offset.
		Emitter->GlobalOffset = GlobalOffset;

		// Prime the particle system.
		if( !Emitter->WarmedUp && Emitter->WarmupTicksPerSecond && Emitter->RelativeWarmupTime )
		{
			FLOAT PrimeTime = Emitter->LifetimeRange.GetCenter() * Emitter->RelativeWarmupTime;
			FLOAT WarmupDeltaTime = 1.f / Emitter->WarmupTicksPerSecond;
			for( INT n=0; n < (INT)(Emitter->WarmupTicksPerSecond * PrimeTime); n++ )
				Emitter->UpdateParticles( WarmupDeltaTime );
			Emitter->WarmedUp = 1;
		}

		// Local tick.
		if( !Emitter->AllParticlesDead )
		{
			if( Emitter->Inactive )
				Emitter->InactiveTime += DeltaTime;
			else
				Emitter->InactiveTime = 0;

			// Don't tick if ParticleEmitter hasn't been visible for SecondsBeforeInactive seconds.
			if( !(Emitter->SecondsBeforeInactive && (Emitter->InactiveTime > Emitter->SecondsBeforeInactive)) )
				Emitter->UpdateParticles( DeltaTime );

			Emitter->Inactive	= 1;
			ActorForces			|= Emitter->UseActorForces;
			AllDead				= 0;

			// Handle actor forces.
			if( Emitter->UseActorForces )
				for( INT n=0; n<Touching.Num(); n++ )
					if( Touching(n) && Touching(n)->ForceType != FT_None )
						Emitter->HandleActorForce( Touching(n), DeltaTime );
		}
		else if( Emitters(i)->AutoReset && !AutoReset )
		{
			if( (Emitters(i)->TimeTillReset - DeltaTime) > 0 )
			{
				Emitters(i)->TimeTillReset -= DeltaTime;
			}
			else
			{
				Emitters(i)->TimeTillReset = Emitters(i)->AutoResetTimeRange.GetRand();
				Emitters(i)->Reset();
			}
		}
		// AutoDestroy ParticleEmitter.
		else if( Emitters(i)->AutoDestroy && !AutoDestroy )
		{
			Emitters(i)->Disabled = 1;
		}

		// Expand bounding box.
		BoundingBox = BoundingBox + Emitter->BoundingBox;
	}

	// Add to collision hash.
	if( ActorForces )
	{
		// Don't block anything.
		if( !ActorForcesEnabled )
			SetCollision( 1, 0, 0 );

		// (As UT2003: all three from the X extent.)
		FLOAT X = Max( Abs(BoundingBox.Min.X - Location.X), Abs(BoundingBox.Max.X - Location.X) );
		FLOAT Y = Max( Abs(BoundingBox.Min.X - Location.X), Abs(BoundingBox.Max.X - Location.X) );
		FLOAT Z = Max( Abs(BoundingBox.Min.X - Location.X), Abs(BoundingBox.Max.X - Location.X) );

		FLOAT NewEmitterRadius = appSqrt( Square(X) + Square(Y) );
		FLOAT NewEmitterHeight = Z;

		// If new radius or height are bigger than old one increase new one by 20% to decrease
		// frequency of updates.
		if( (NewEmitterRadius > EmitterRadius) || (NewEmitterHeight > EmitterHeight) )
		{
			if( NewEmitterRadius > EmitterRadius )
				EmitterRadius = 1.2 * NewEmitterRadius;

			if( NewEmitterHeight > EmitterHeight )
				EmitterHeight = 1.2 * NewEmitterHeight;

			SetCollisionSize( EmitterRadius, EmitterHeight );
		}

		ActorForcesEnabled = 1;
	}
	// Remove from collision hash.
	else if( ActorForcesEnabled )
	{
		SetCollision( 0, 0, 0 );
		ActorForcesEnabled = 0;
	}

	if( AllDead )
	{
		// AutoDelete Emitter. (The stock code destroys in the editor too, and goes on.)
		if( !AllDisabled && Emitters.Num() && AutoDestroy )
			XLevel->DestroyActor( this );

		// AutoReset Emitter.
		if( AutoReset && !AutoDestroy )
		{
			if( (TimeTillReset - DeltaTime) > 0 )
			{
				TimeTillReset -= DeltaTime;
			}
			else
			{
				GlobalOffset	= GlobalOffsetRange.GetRand();
				TimeTillReset	= TimeTillResetRange.GetRand();
				for( INT i=0; i<Emitters.Num(); i++ )
					Emitters(i)->Reset();
			}
		}
	}

	// Pass updated bounding box to visibility code.
	ClearRenderData();

	unclock(XLevel->ParticleTickCycles);
	return 1;
	unguard;
}

// (stock 0x103d1b50)
void AEmitter::Render(FDynamicActor* DynActor,FLevelSceneNode* SceneNode,TList<FDynamicLight*>* Lights,FRenderInterface* RI)
{
	guard(AEmitter::Render);

	INT	RenderedParticles = 0;
	DWORD RenderStartTime = appCycles();

	// Render emitters sequentially.
	for( INT i=0; i<Emitters.Num(); i++ )
	{
		if( !Emitters(i) )
			continue;
		Emitters(i)->Owner = this;
		if( !Emitters(i)->Disabled && (SceneNode->Viewport->Actor->ShowFlags & SHOW_Particles) )
			RenderedParticles += Emitters(i)->RenderParticles( DynActor, SceneNode, Lights, RI );
	}

	// (The level's engine's counters 0x1c and 0x20: UT2003's particles rendered and their cycles.)
	XLevel->Engine->Stats->RetailUnknown01c += RenderedParticles;
	XLevel->Engine->Stats->RetailUnknown020 += appCycles() - RenderStartTime;

	unguard;
}

/*-----------------------------------------------------------------------------
	UParticleEmitter.
-----------------------------------------------------------------------------*/

IMPLEMENT_CLASS(UParticleEmitter);

//
// UnrealScript interface.
//

// (stock 0x103cf2e0: spawns at once, no deferred particles in this build)
void UParticleEmitter::execSpawnParticle( FFrame& Stack, RESULT_DECL )
{
	guard(UParticleEmitter::execSpawnParticle);
	P_GET_INT(Amount);
	P_FINISH;

	Amount = Clamp( Amount, 0, MaxParticles );
	for( INT i=0; i<Amount; i++ )
	{
		SpawnParticle( ParticleIndex, 0.f );
		ActiveParticles = Max( ActiveParticles, ParticleIndex+1 );
		ParticleIndex   = (ParticleIndex+1) % MaxParticles;
	}

	unguard;
}

//
// General helper function. (stock 0x103cef40; the components are drawn Z first, as the stock code
// evaluates the arguments of FVector's constructor)
//
static FVector RandomNormal()
{
	FLOAT Size;
	FVector V;
	do
	{
		FLOAT Z	= 1-2*appFrand();
		FLOAT Y	= 1-2*appFrand();
		FLOAT X	= 1-2*appFrand();
		V		= FVector(X, Y, Z);
		Size	= V.Size();
	} while ( (Size > 1.0f) || (Size < 0.1f) );
	return V / Size;
}

// UObject functions.

// In our case equivalent to Spawned for Actors. (stock 0x103cefe0)
void UParticleEmitter::PostLoad()
{
	guard(UParticleEmitter::PostLoad);
	Super::PostLoad();
	Initialize( MaxParticles );
	unguard;
}

// (stock 0x103cf060)
void UParticleEmitter::Destroy()
{
	guard(UParticleEmitter::Destroy);
	CleanUp();
	Super::Destroy();
	unguard;
}

// (stock 0x103cf450)
void UParticleEmitter::PostEditChange()
{
	guard(UParticleEmitter::PostEditChange);
	if ( (Particles.Num() != MaxParticles) || ResetAfterChange )
	{
		CleanUp();
		Initialize( MaxParticles );
	}
	// Make sure collision data is up- to date.
	if ( UseCollisionPlanes )
		for (INT i=0; i<CollisionPlanes.Num(); i++)
			CollisionPlanes(i).Normalize();
	unguard;
}

// Helper functions.

// (stock 0x103cf0e0: the owner stays)
void UParticleEmitter::Reset()
{
	guard(UParticleEmitter::Reset);
	ActiveParticles		= 0;
	ParticleIndex		= 0;
	OtherIndex			= 0;
	AllParticlesDead	= 0;
	WarmedUp			= 0;
	InitialDelay		= InitialDelayRange.GetRand();
	TimeTillReset		= AutoResetTimeRange.GetRand();
	unguard;
}

// (stock 0x103cf520: guard named so)
void UParticleEmitter::Initialize( INT InMaxParticles )
{
	guard(UParticleEmitter::Initialized);
	Particles.Empty();
	Particles.Add( InMaxParticles );
	Reset();
	Initialized			= 1;
	unguard;
}

// (stock 0x103cf5e0)
void UParticleEmitter::CleanUp()
{
	guard(UParticleEmitter::CleanUp);
	Particles.Empty();
	ActiveParticles		= 0;
	ParticleIndex		= 0;
	Initialized			= 0;
	unguard;
}

// (stock 0x103cf1a0)
void UParticleEmitter::Scale( FLOAT ScaleFactor )
{
	guard(UParticleEmitter::Scale);
	StartLocationRange			*= ScaleFactor;
	StartSizeRange				*= ScaleFactor;
	StartVelocityRange			*= ScaleFactor;
	MaxAbsVelocity				*= ScaleFactor;
	unguard;
}

// Particle functions.

// Spawn one particle. (stock 0x103cf690)
void UParticleEmitter::SpawnParticle( INT Index, FLOAT SpawnTime, INT Flags, INT SpawnFlags, const FVector& LocalLocationOffset )
{
	guard(UParticleEmitter::SpawnParticle);
	if( !MaxParticles || !Owner )
		return;

	FParticle& Particle = Particles(Index);

	Particle.Location	= StartLocationOffset;

	// Handle Shape.
	if( StartLocationShape == PTLS_Box )
		Particle.Location += StartLocationRange.GetRand();
	else if( StartLocationShape == PTLS_Sphere )
	{
		FVector Normal = RandomNormal();
		Particle.Location += SphereRadiusRange.GetRand() * Normal;
	}

	OtherIndex++;
	if ( AddLocationFromOtherEmitter >= 0 )
	{
		UParticleEmitter* OtherEmitter = Owner->Emitters(AddLocationFromOtherEmitter);
		if (OtherEmitter->ActiveParticles > 0)
			Particle.Location += OtherEmitter->Particles(OtherIndex % OtherEmitter->ActiveParticles).Location - Owner->Location;
	}

	// Handle Rotation.
	switch ( UseRotationFrom )
	{
	case PTRS_Actor:
		Particle.Location = Particle.Location.TransformVectorBy(GMath.UnitCoords*RotationOffset*Owner->Rotation);
		break;
	case PTRS_Offset:
		Particle.Location = Particle.Location.TransformVectorBy(GMath.UnitCoords*RotationOffset);
		break;
	case PTRS_Normal:
		{
		FRotator Rotator  = RotationNormal.Rotation();
		// Map Z to -X if effect was created along the Z axis instead of negative X
		if ( EffectAxis == PTEA_PositiveZ )
			Rotator.Pitch -= 16384;
		Particle.Location = Particle.Location.TransformVectorBy(GMath.UnitCoords*Rotator);
		}
	default:
		break;
	}

	if ( (CoordinateSystem == PTCS_Independent) && !(SpawnFlags & PSF_NoOwnerLocation) )
		Particle.Location += Owner->Location + SpawnTime * Owner->Velocity;

	if ( !(SpawnFlags & PSF_NoGlobalOffset) )
		Particle.Location += GlobalOffset;

	Particle.Location	   += LocalLocationOffset;

	Particle.OldLocation	= Particle.Location;
	Particle.StartLocation	= Particle.Location;
	Particle.Velocity		= StartVelocityRange.GetRand();
	Particle.MaxLifetime	= LifetimeRange.GetRand();
	Particle.Time			= SpawnTime + InitialTimeRange.GetRand();
	Particle.HitCount		= 0;
	Particle.Flags			= PTF_Active | Flags;
	Particle.Mass			= StartMassRange.GetRand();
	Particle.StartSize		= StartSizeRange.GetRand();
	if ( UniformSize )
	{
		Particle.StartSize.Y = Particle.StartSize.X;
		Particle.StartSize.Z = Particle.StartSize.X;
	}
	Particle.Size			= Particle.StartSize;
	Particle.Velocity		+= Acceleration * SpawnTime;

	// Adjust velocity.
	switch ( UseRotationFrom )
	{
	case PTRS_Actor:
		Particle.Velocity	= Particle.Velocity.TransformVectorBy(GMath.UnitCoords*RotationOffset*Owner->Rotation);
		break;
	case PTRS_Offset:
		Particle.Velocity	= Particle.Velocity.TransformVectorBy(GMath.UnitCoords*RotationOffset);
		break;
	case PTRS_Normal:
		Particle.Velocity	= Particle.Velocity.TransformVectorBy(GMath.UnitCoords*RotationNormal.Rotation());
	default:
		break;
	}

	switch( GetVelocityDirectionFrom )
	{
	case PTVD_StartPositionAndOwner:
		Particle.Velocity = Particle.Velocity * (Particle.Location - Owner->Location).SafeNormal();
		break;
	case PTVD_OwnerAndStartPosition:
		Particle.Velocity = Particle.Velocity * (Owner->Location - Particle.Location).SafeNormal();
		break;
	default:
		break;
	}

	if ( AddVelocityFromOtherEmitter >= 0 )
	{
		UParticleEmitter* OtherEmitter = Owner->Emitters(AddVelocityFromOtherEmitter);
		if (OtherEmitter->ActiveParticles > 0)
			Particle.Velocity += OtherEmitter->Particles(OtherIndex % OtherEmitter->ActiveParticles).Velocity;
	}

	Particle.Location += SpawnTime * Particle.Velocity;

	// Mass is stored as one over mass internally.
	if ( Particle.Mass )
		Particle.Mass = 1.f / Particle.Mass;

	Particle.StartSpin		= StartSpinRange.GetRand();
	Particle.SpinsPerSecond = SpinsPerSecondRange.GetRand();

	// Determine spin.
	if ( SpinCCWorCW.X > appFrand() )
		Particle.SpinsPerSecond.X *= -1;
	if ( SpinCCWorCW.Y > appFrand() )
		Particle.SpinsPerSecond.Y *= -1;
	if ( SpinCCWorCW.Z > appFrand() )
		Particle.SpinsPerSecond.Z *= -1;

	Particle.StartSpin		*= 0xFFFF;
	Particle.SpinsPerSecond *= 0xFFFF;

	if ( UseRandomSubdivision )
	{
		if ( SubdivisionEnd )
			Particle.Subdivision = (INT) ((SubdivisionEnd - SubdivisionStart) * appFrand() + SubdivisionStart);
		else
		{
			FLOAT Random = appFrand();
			Particle.Subdivision = (INT) ((FLOAT)TextureVSubdivisions * TextureUSubdivisions * Random);
		}
	}
	else
		Particle.Subdivision = -1;

	if ( Particle.Time > Particle.MaxLifetime )
		SpawnParticle( Index, SpawnTime - Particle.MaxLifetime );

	// Make sure we get ticked.
	AllParticlesDead = 0;

	unguard;
}

// Spawn continuosly. (stock 0x103cfeb0)
FLOAT UParticleEmitter::SpawnParticles( FLOAT OldLeftover, FLOAT Rate, FLOAT DeltaTime )
{
	guard(UParticleEmitter::SpawnParticles);

	if (Rate <= 0 || !Owner)
		return 0;

	FLOAT NewLeftover = OldLeftover + DeltaTime * Rate;
	INT Number = appFloor(NewLeftover);
	NewLeftover = NewLeftover - Number;

	FLOAT Increment = 1.f / Rate;
	FLOAT StartTime = DeltaTime + OldLeftover * Increment - Increment;

	Number = Clamp(Number, 0, MaxParticles);

	for (INT i=0; i<Number; i++)
	{
		SpawnParticle( ParticleIndex, StartTime - i * Increment, PTF_InitialSpawn );
		ActiveParticles = Max(ActiveParticles, ParticleIndex+1);
		ParticleIndex = (ParticleIndex+1) % MaxParticles;
	}

	return NewLeftover;
	unguard;
}

// Tick each individual particle. (stock 0x103d0020: no guard)
INT UParticleEmitter::UpdateParticles( FLOAT DeltaTime )
{
	BoundingBox.Init();
	INT	DeadParticles = 0;

	// Verify range of critical variables.
	if ( Owner )
	{
		if ( AddLocationFromOtherEmitter >= 0 )
			AddLocationFromOtherEmitter = Clamp(AddLocationFromOtherEmitter, 0, Owner->Emitters.Num() - 1 );
		if ( AddVelocityFromOtherEmitter >= 0 )
			AddVelocityFromOtherEmitter = Clamp(AddVelocityFromOtherEmitter, 0, Owner->Emitters.Num() -1 );
		if ( SpawnFromOtherEmitter >= 0 )
			SpawnFromOtherEmitter = Clamp(SpawnFromOtherEmitter, 0, Owner->Emitters.Num() - 1 );
	}
	else
		return 0;

	// Spawning.
	FLOAT Rate;
	if ( ActiveParticles < MaxParticles )
	{
		// Either spawn them continously...
		if ( AutomaticInitialSpawning )
			Rate = MaxParticles / LifetimeRange.GetCenter();
		// ... or at a fixed rate.
		else
			Rate = InitialParticlesPerSecond;
	}
	else
		Rate = ParticlesPerSecond;

	// Actually spawn them.
	if ( Rate > 0 )
		PPSFraction = SpawnParticles( PPSFraction, Rate, DeltaTime );

	for (INT Index=0; Index<ActiveParticles; Index++)
	{
		FParticle& Particle = Particles(Index);

		if ( !(Particle.Flags & PTF_Active) )
		{
			DeadParticles++;
			continue;
		}
		// Don't tick particles with PTF_NoTick
		UBOOL TickParticle = !(Particle.Flags & PTF_NoTick) || (CoordinateSystem == PTCS_Relative);
		// Don't tick particle if it just got spawned via initial spawning.
		if ( Particle.Flags & PTF_InitialSpawn )
		{
			TickParticle = 0;
			Particle.Flags &= ~PTF_InitialSpawn;
		}
		else
			Particle.Time += DeltaTime;
		if ( Particle.Time > Particle.MaxLifetime )
		{
			if ( !RespawnDeadParticles )
			{
				Particle.Flags &= ~PTF_Active;
				DeadParticles++;
				continue;
			}
			FLOAT NewTime = Particle.Time - Particle.MaxLifetime + InitialTimeRange.GetRand();
			while( NewTime > Particle.MaxLifetime )
				NewTime -= Particle.MaxLifetime;
			SpawnParticle( Index, NewTime );
		}
		else if ( TickParticle )
		{
			Particle.Velocity	+= Acceleration * DeltaTime;
			Particle.OldLocation = Particle.Location;
			Particle.Location	+= DeltaTime * Particle.Velocity;
		}

		// Colission detection.
		UBOOL	Collided	= 0;
		FVector HitNormal	= FVector(0,0,0);
		FVector HitLocation	= FVector(0,0,0);
		if ( TickParticle && (CoordinateSystem != PTCS_Relative) )
		{
			if ( UseCollision )
			{
				// (This build traces with an extent, the particle's size.)
				FCheckResult Hit;
				if ( !Owner->GetLevel()->SingleLineCheck(
					Hit,
					Owner,
					Particle.Location,
					Particle.OldLocation,
					TRACE_AllBlocking,
					Particle.Size * RealExtentMultiplier
					)
				)
				{
					HitNormal   = Hit.Normal;
					HitLocation = Hit.Location;
					Collided	= 1;
				}
			}
			if ( UseCollisionPlanes && !Collided )
			{
				for (INT i=0; i<CollisionPlanes.Num(); i++)
				{
					FPlane& Plane = CollisionPlanes(i);
					if ( Sgn(Plane.PlaneDot(Particle.Location)) != Sgn(Plane.PlaneDot(Particle.OldLocation)) )
					{
						HitLocation = FLinePlaneIntersection( Particle.Location, Particle.OldLocation, Plane );
						HitNormal	= Plane;
						Collided	= 1;
						break;
					}
				}
			}
		}

		// Handle collided particle.
		if ( Collided )
		{
			// (No kill at the last collision in this build: a particle that may not respawn bounces.)
			if ( UseMaxCollisions && (Particle.HitCount+1 >= appFloor(MaxCollisions.GetRand())) && RespawnDeadParticles )
				SpawnParticle( Index, 0.5 * DeltaTime ); //!! HACK
			else
			{
				Particle.Velocity -= Acceleration * DeltaTime * 0.5f; //!! HACK
				Particle.Velocity  = Particle.Velocity.MirrorByVector( HitNormal );
				Particle.Velocity *= DampingFactorRange.GetRand();
				if (DampRotation)
					Particle.SpinsPerSecond *= RotationDampingFactorRange.GetRand();
				Particle.Location = HitLocation + HitNormal * 0.01f;
				Particle.OldLocation = Particle.Location;
				++Particle.HitCount;
			}

			// Spawn particle in another emitter on collision.
			if ( SpawnFromOtherEmitter >= 0 )
			{
				UParticleEmitter* OtherEmitter = Owner->Emitters(SpawnFromOtherEmitter);
				if ( OtherEmitter->Initialized && OtherEmitter->Owner && DeltaTime )
				{
					for (INT i=0; i<SpawnAmount; i++)
					{
						OtherEmitter->SpawnParticle( OtherEmitter->ParticleIndex, DeltaTime, 0, PSF_NoGlobalOffset | PSF_NoOwnerLocation, HitLocation + HitNormal * 0.01f );
						if ( UseSpawnedVelocityScale )
						{
							FParticle& OtherParticle = OtherEmitter->Particles(OtherEmitter->ParticleIndex);
							OtherParticle.Velocity += HitNormal * SpawnedVelocityScaleRange.GetRand();
						}
						OtherEmitter->ActiveParticles = Max(OtherEmitter->ActiveParticles, OtherEmitter->ParticleIndex+1);
						OtherEmitter->ParticleIndex = (OtherEmitter->ParticleIndex+1) % OtherEmitter->MaxParticles;
					}
				}
			}
		}

		// Scaling over time.
		FLOAT TimeFactor	= 1.0f;
		FLOAT Time			= Particle.Time;
		FLOAT RelativeTime;
		FColor Color		= FColor(255,255,255,255);

		if ( Particle.MaxLifetime )
			RelativeTime	= Clamp( Time / Particle.MaxLifetime, 0.f, 1.f );
		else
			RelativeTime	= 0.f;

		// Size scale.
		if ( UseSizeScale )
		{
			if ( UseRegularSizeScale )
				TimeFactor = 1.f / ( 1.f + Particle.Time );
			else if	( Particle.MaxLifetime )
			{
				FLOAT SizeRelativeTime = appFractional( (SizeScaleRepeats+1) * RelativeTime );
				for (INT n=0; n<SizeScale.Num(); n++)
				{
					if ( SizeScale(n).RelativeTime >= SizeRelativeTime )
					{
						FLOAT S1, R1;
						FLOAT S2 = SizeScale(n).RelativeSize;
						FLOAT R2 = SizeScale(n).RelativeTime;
						if (n)
						{
							S1 = SizeScale(n-1).RelativeSize;
							R1 = SizeScale(n-1).RelativeTime;
						}
						else
						{
							S1 = 1.f;
							R1 = 0.f;
						}
						FLOAT A;
						if ( R2 )
							A = (SizeRelativeTime - R1) / (R2 - R1);
						else
							A = 1;

						// Interpolate between two scales.
						TimeFactor = Lerp(S1, S2, A);
						break;
					}
				}
			}
		}
		Particle.Size = TimeFactor * Particle.StartSize;

		// Color scaling. (Alpha stays opaque in this build.)
		if ( UseColorScale && Particle.MaxLifetime )
		{
			FLOAT ColorRelativeTime	= appFractional( (ColorScaleRepeats+1) * RelativeTime );
			for (INT n=0; n<ColorScale.Num(); n++)
			{
				if ( ColorScale(n).RelativeTime >= ColorRelativeTime )
				{
					FLOAT R1;
					FLOAT R2  = ColorScale(n).RelativeTime;
					FColor C1;
					FColor C2 = ColorScale(n).Color;
					if (n)
					{
						C1 = ColorScale(n-1).Color;
						R1 = ColorScale(n-1).RelativeTime;
					}
					else
					{
						C1 = FColor(255,255,255,255);
						R1 = 0.f;
					}
					FLOAT A;
					if ( R2 )
						A = (ColorRelativeTime - R1) / (R2 - R1);
					else
						A = 1.f;

					// Interpolate between two colors. (Lerp's arithmetic, through an INT as the stock
					// code converts.)
					Color.R = (BYTE)(INT)(C1.R + A * (C2.R - C1.R));
					Color.G = (BYTE)(INT)(C1.G + A * (C2.G - C1.G));
					Color.B = (BYTE)(INT)(C1.B + A * (C2.B - C1.B));
					Color.A = 255;
					break;
				}
			}
		}

		// Fade In/ Out.
		if ( (FadeOut && (Time > FadeOutStartTime) && (Particle.MaxLifetime != FadeOutStartTime))
		||   (FadeIn  && (Time < FadeInEndTime)    && FadeInEndTime)
			)
		{
			FLOAT FadeFactor;
			FPlane MaxFade;

			if ( FadeOut && (Time > FadeOutStartTime) )
			{
				FadeFactor = (Time - FadeOutStartTime) / (Particle.MaxLifetime - FadeOutStartTime);
				MaxFade = FadeOutFactor;
			}
			else
			{
				FadeFactor = (FadeInEndTime - Time) / FadeInEndTime;
				MaxFade = FadeInFactor;
			}
			FadeFactor *= 255;

			if ( DrawStyle == PTDS_Modulated )
			{
				Color = FColor(
					127,
					127,
					127,
					255 - (INT) (FadeFactor * MaxFade.W)
					);
			}
			else if ( DrawStyle == PTDS_AlphaBlend )
			{
				Color.A = (BYTE)Clamp<FLOAT>(255 - FadeFactor * MaxFade.W, 0.f, 255.f);
			}
			else
			{
				// (The stock code fades the alpha from the red channel.)
				BYTE ColB = (BYTE)Clamp<FLOAT>(Color.B - FadeFactor * MaxFade.Z, 0.f, 255.f);
				BYTE ColG = (BYTE)Clamp<FLOAT>(Color.G - FadeFactor * MaxFade.Y, 0.f, 255.f);
				BYTE ColR = (BYTE)Clamp<FLOAT>(Color.R - FadeFactor * MaxFade.X, 0.f, 255.f);
				BYTE ColA = (BYTE)Clamp<FLOAT>(Color.R - FadeFactor * MaxFade.W, 0.f, 255.f);
				Color = FColor( ColR, ColG, ColB, ColA );
			}
		}
		Particle.Color = Color;

		// Bounding box creation.
		switch ( CoordinateSystem )
		{
			case PTCS_Independent:
				BoundingBox += Particle.Location;
				break;
			case PTCS_Relative:
				BoundingBox += Particle.Location + Owner->Location;
				break;
			case PTCS_Absolute:
				BoundingBox += Particle.Location;
				break;
			default:
				break;
		}

		// Clamping velocity.
		if ( MaxAbsVelocity.X )
			Particle.Velocity.X = Clamp( Particle.Velocity.X, -MaxAbsVelocity.X, MaxAbsVelocity.X );
		if ( MaxAbsVelocity.Y )
			Particle.Velocity.Y = Clamp( Particle.Velocity.Y, -MaxAbsVelocity.Y, MaxAbsVelocity.Y );
		if ( MaxAbsVelocity.Z )
			Particle.Velocity.Z = Clamp( Particle.Velocity.Z, -MaxAbsVelocity.Z, MaxAbsVelocity.Z );

		// Friction.
		Particle.Velocity -= Particle.Velocity * VelocityLossRange.GetRand() * DeltaTime;

		// Don't tick if particle is no longer moving.
		if (Collided && MinSquaredVelocity && ( Particle.Velocity.SizeSquared() < MinSquaredVelocity ) )
			Particle.Flags |= PTF_NoTick;
	}

	// Account for SizeScale when expanding bounding box.
	FLOAT MaxScale = 1.f;
	if ( UseSizeScale && !UseRegularSizeScale )
	{
		for (INT i=0; i<SizeScale.Num(); i++)
			MaxScale = Max( SizeScale(i).RelativeSize, MaxScale );
	}
	BoundingBox = BoundingBox.ExpandBy( MaxScale * Max3(StartSizeRange.X.GetMax(), StartSizeRange.Y.GetMax(), StartSizeRange.Z.GetMax()) );

	// Ugh, this is getting ugly. Subtle assumptions because of indirect spawning.
	if(	(DeadParticles == MaxParticles || (ActiveParticles == DeadParticles && Rate == 0)) && !RespawnDeadParticles )
		AllParticlesDead = 1;
	else
		AllParticlesDead = 0;

	return ActiveParticles - DeadParticles;
}

// (stock 0x103cf280: no guard)
INT UParticleEmitter::RenderParticles( FDynamicActor* DynActor, FLevelSceneNode* SceneNode, TList<FDynamicLight*>* Lights, FRenderInterface* RI )
{
	Inactive = 0;
	return 0;
}

// Actor forces. (stock 0x103d1110: no guard; as UT2003, the particle pointer moves only past live particles)
void UParticleEmitter::HandleActorForce( AActor* Other, FLOAT DeltaTime )
{
	switch ( Other->ForceType )
	{
		case FT_DragAlong:
			if ( Other->ForceRadius )
			{
				FParticle* Particle	 = &Particles(0);
				FLOAT RadiusSquared	 = Square(Other->ForceRadius);
				FLOAT RRadiusSquared = 1.f / RadiusSquared;
				for (INT n=0; n<ActiveParticles; n++)
				{
					// Don't change inactive particles.
					if (!(Particle->Flags & PTF_Active))
						continue;

					// Mass == 0 indicates no influence.
					if ( Particle->Mass )
					{
						FLOAT DistSquared = FDistSquared( Particle->Location, Other->Location );
						if ( DistSquared < RadiusSquared )
						{
							FVector Direction = (Particle->Location - Other->Location).SafeNormal();
							Direction        *= (Other->Velocity | Direction) > 0 ? 1 : -1;
							FLOAT Velocity	  = Other->Velocity.Size();
							FLOAT Difference  = Velocity - (Direction | Particle->Velocity);

							if ( Difference > 0 )
							{
								FLOAT Repulsion = Difference * Other->ForceScale * DeltaTime;
								if ( Repulsion > 0 )
								{
									Particle->Velocity +=
											Repulsion *
											DistSquared *
											RRadiusSquared *
											Direction;
									// Particle has to be ticked.
									Particle->Flags &= ~PTF_NoTick;
								}
							}
						}
					}
					Particle++;
				}
			}
			break;
		default:
			break;
	}
}

/*-----------------------------------------------------------------------------
	FBezier.
-----------------------------------------------------------------------------*/

// Generates a list of sample points between 2 points. (stock 0x1031d4d0: retail has no path length)
//
// ControlPoints = Array of 4 FVectors (vert1, controlpoint1, controlpoint2, vert2)
//
// The coefficients and the first differences are computed as the stock's x87 code does: in DOUBLE (the game's
// 53-bit x87), rounded to FLOAT (appStoredFloat) exactly where it stores them, q never rounded.
void FBezier::Evaluate( FVector* ControlPoints, INT InNumPoints, TArray<FVector>* InResult )
{
	// var q is the change in t between successive evaluations.
	DOUBLE q = 1.0/(InNumPoints-1); // q is dependent on the number of GAPS = POINTS-1

	// recreate the names used in the derivation
	FVector& P0 = ControlPoints[0];
	FVector& P1 = ControlPoints[1];
	FVector& P2 = ControlPoints[2];
	FVector& P3 = ControlPoints[3];

	// coefficients of the cubic polynomial that we're FDing -
	// b = 3*(P1-P0), c = 3*(P2-2*P1+P0), d = P3-3*P2+3*P1-P0
	DOUBLE bX = appStoredFloat( 3.0*((DOUBLE)P1.X - P0.X) );
	DOUBLE bY = 3.0*((DOUBLE)P1.Y - P0.Y);
	DOUBLE bZ = 3.0*appStoredFloat( (DOUBLE)P1.Z - P0.Z );
	DOUBLE cX = appStoredFloat( 3.0*appStoredFloat( (DOUBLE)appStoredFloat( (DOUBLE)P2.X - 2.0*P1.X ) + P0.X ) );
	DOUBLE cY = appStoredFloat( 3.0*appStoredFloat( ((DOUBLE)P2.Y - 2.0*P1.Y) + P0.Y ) );
	DOUBLE cZ = appStoredFloat( 3.0*(((DOUBLE)P2.Z - 2.0*P1.Z) + P0.Z) );
	DOUBLE dX = appStoredFloat( (DOUBLE)appStoredFloat( (DOUBLE)appStoredFloat( (DOUBLE)P3.X - 3.0*P2.X ) + 3.0*P1.X ) - P0.X );
	DOUBLE dY = appStoredFloat( ((DOUBLE)appStoredFloat( (DOUBLE)P3.Y - 3.0*P2.Y ) + 3.0*P1.Y) - P0.Y );
	DOUBLE dZ = appStoredFloat( ((DOUBLE)appStoredFloat( (DOUBLE)P3.Z - appStoredFloat( 3.0*P2.Z ) ) + appStoredFloat( 3.0*P1.Z )) - P0.Z );

	// initial values of the poly and the 3 diffs -
	// U = b*q + c*q*q + d*q*q*q (1st order diff, quadratic)
	FVector S  = P0;					// the poly value
	FVector U
	(
		appStoredFloat( ((DOUBLE)appStoredFloat( bX*q ) + appStoredFloat( cX*q*q )) + appStoredFloat( appStoredFloat( dX*q*q )*q ) ),
		appStoredFloat( (DOUBLE)appStoredFloat( (DOUBLE)appStoredFloat( bY*q ) + appStoredFloat( cY*q*q ) ) + appStoredFloat( dY*q*q*q ) ),
		appStoredFloat( (DOUBLE)appStoredFloat( bZ*q + appStoredFloat( appStoredFloat( cZ*q )*q ) ) + appStoredFloat( appStoredFloat( dZ*q )*q*q ) )
	);
	// V = 2*c*q*q + 6*d*q*q*q (2nd order diff, linear)
	DOUBLE SixDX = appStoredFloat( 6.0*dX ), SixDZ = appStoredFloat( 6.0*dZ );
	FVector V
	(
		appStoredFloat( appStoredFloat( 2.0*cX*q )*q + appStoredFloat( SixDX*q )*q*q ),
		appStoredFloat( (DOUBLE)appStoredFloat( appStoredFloat( 2.0*cY*q )*q ) + appStoredFloat( appStoredFloat( 6.0*dY*q )*q )*q ),
		appStoredFloat( (DOUBLE)appStoredFloat( 2.0*cZ*q*q ) + appStoredFloat( appStoredFloat( 6.0*dZ*q*q )*q ) )
	);
	// W = 6*d*q*q*q (3rd order diff, constant)
	FVector W
	(
		appStoredFloat( appStoredFloat( SixDX*q )*q*q ),
		appStoredFloat( appStoredFloat( appStoredFloat( 6.0*dY*q )*q )*q ),
		appStoredFloat( appStoredFloat( SixDZ*q*q )*q )
	);

	InResult->AddItem( P0 );	// first point on the curve is always P0.

	for( INT i = 1 ; i < InNumPoints ; ++i )
	{
		// calculate the next value and update the deltas
		// (S, U and V rounded to FLOAT at every step, as the stock stores them.)
		S = FVector( appStoredFloat( (DOUBLE)S.X + U.X ), appStoredFloat( (DOUBLE)S.Y + U.Y ), appStoredFloat( (DOUBLE)S.Z + U.Z ) );	// update poly value
		U = FVector( appStoredFloat( (DOUBLE)U.X + V.X ), appStoredFloat( (DOUBLE)U.Y + V.Y ), appStoredFloat( (DOUBLE)U.Z + V.Z ) );	// update 1st order diff value
		V = FVector( appStoredFloat( (DOUBLE)V.X + W.X ), appStoredFloat( (DOUBLE)V.Y + W.Y ), appStoredFloat( (DOUBLE)V.Z + W.Z ) );	// update 2st order diff value
		// 3rd order diff is constant => no update needed.

		InResult->AddItem( S );
	}
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
