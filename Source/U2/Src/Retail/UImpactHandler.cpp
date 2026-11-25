/*=============================================================================
	UImpactHandler.cpp: what a shot does to the surface it hits in the retail
	Unreal II, rewritten from the stock U2.dll (see U2.cpp).

	A weapon or projectile names an ImpactHandler class. The class's default
	object holds, for every kind of surface (Material.TextureType), the sounds
	of the impact and its effects: a decal, an actor to spawn, a particle
	system, and whether and how the shot ricochets. A CustomImpactSurface is a
	material that replaces the effects for the surfaces it is on. U2Decal is the
	decal.
=============================================================================*/

#include "U2.h"

IMPLEMENT_CLASS(UCustomImpactSurface);
IMPLEMENT_CLASS(UImpactHandler);
IMPLEMENT_CLASS(AU2Decal);

AActor* UImpactHandler::ProxySoundActor = NULL;

/*-----------------------------------------------------------------------------
	UImpactHandler.
-----------------------------------------------------------------------------*/

//
// A copy of a particle system at a location (the source's, when none is given).
// Decompiled (0x10004410).
//
AParticleGenerator* UImpactHandler::CreateNewParticle( const AActor* Source, AParticleGenerator* Template, FVector Location )
{
	guard(UImpactHandler::CreateNewParticle);

	AParticleGenerator* Particles = NULL;
	if( Template )
	{
		if( Location == FVector(0,0,0) )
			Location = Source->Location;

		Particles = (AParticleGenerator*)Source->GetLevel()->SpawnActor( Template->GetClass(), NAME_None, Location, Template->Rotation, Template );
		if( Particles )
		{
			Particles->Conform( Template, 0 );
			Particles->RegisterExternallyAffectedTemplates();
		}
	}
	return Particles;

	unguard;
}

//
// Whether chance decides if and where a shot of that direction ricochets with these effects. (A client leaves
// such ricochets to the server.)
// Decompiled (0x10004550).
//
UBOOL UImpactHandler::RandomRicochet( const FTMaterialEffects& Effects, const FVector& HitDirection )
{
	if( HitDirection == FVector(0,0,0) )
		return 1;
	if( (Effects.RicochetProbability==0.f || Effects.RicochetProbability==1.f) && Effects.RicochetSpreadAngle==0.f )
		return 0;
	return 1;
}

//
// Forgets the actor that plays the impact sounds of weapons (the script calls it when a level starts).
// Decompiled (0x100045c0). The stock function's guard carries execInit's name.
//
void UImpactHandler::Init( const AActor* ContextActor )
{
	guard(UImpactHandler::execInit);

	if( ProxySoundActor )
	{
		ContextActor->GetLevel()->DestroyActor( ProxySoundActor );
		ProxySoundActor = NULL;
	}

	unguard;
}

// Decompiled (0x10004660).
void UImpactHandler::execInit( FFrame& Stack, RESULT_DECL )
{
	guard(UImpactHandler::execInit);

	P_GET_OBJECT(AActor,ContextActor);
	P_FINISH;

	Init( ContextActor );

	unguard;
}

/*-----------------------------------------------------------------------------
	AU2Decal.
-----------------------------------------------------------------------------*/

//
// A decal without a texture projects nothing.
// Decompiled (0x10004750).
//
void AU2Decal::InitializeProjector()
{
	if( ProjTexture )
		Super::InitializeProjector();
}

// Decompiled (0x10004770).
void AU2Decal::Init( FLOAT InScale, UTexture* InTexture )
{
	guard(AU2Decal::Init);

	SetDrawScale( InScale );
	ProjTexture = InTexture;
	InitializeProjector();

	unguard;
}

// Decompiled (0x10004800).
void AU2Decal::execInit( FFrame& Stack, RESULT_DECL )
{
	guard(AU2Decal::execInit());

	P_GET_FLOAT(InScale);
	P_GET_OBJECT(UTexture,InTexture);
	P_FINISH;

	Init( InScale, InTexture );

	unguard;
}

/*-----------------------------------------------------------------------------
	UImpactHandler: effects.
-----------------------------------------------------------------------------*/

//
// The decal, the effect actor and the particles of an impact.
// Decompiled (0x10004940).
//
void UImpactHandler::HandleEffects( const FCheckResult& Hit, AActor* Source, const FTMaterialEffects& Effects )
{
	guard(UImpactHandler::HandleEffects);

	FVector HitNormal = Hit.Normal;

	// The decal: projected against the surface, turned at random. The projector is left behind for 15 seconds and
	// the actor goes at once.
	if( Effects.DecalTexture )
	{
		ULevel* Level = Source->GetLevel();
		FVector DecalDirection = -HitNormal;
		FVector DecalLocation = Hit.Location + Hit.Normal;
		FLOAT Roll = appFrand();
		AU2Decal* Decal = (AU2Decal*)Level->SpawnActor( AU2Decal::StaticClass(), NAME_None, DecalLocation, DecalDirection.Rotation() + FRotator(0,0,65536) * Roll );
		if( Decal && !Decal->bDeleteMe )
		{
			Decal->Init( Effects.DecalScale, Effects.DecalTexture );
			Decal->AbandonProjector( 15.f );
			Source->GetLevel()->DestroyActor( Decal );
		}
	}

	// The effect actor: local to this machine.
	if( Effects.HitEffectClass )
	{
		AActor* HitEffect = Source->GetLevel()->SpawnActor( Effects.HitEffectClass, NAME_None, Hit.Location, HitNormal.Rotation() );
		if( HitEffect && !HitEffect->bDeleteMe )
		{
			HitEffect->RemoteRole = ROLE_None;
			if( Effects.LifeSpan > 0.f )
				HitEffect->LifeSpan = Effects.LifeSpan;
		}
	}

	// The particles: a copy of the system, triggered once, that lasts as long as its particles.
	if( Effects.ParticleEffect )
	{
		AParticleGenerator* Particles = CreateNewParticle( Source, Effects.ParticleEffect, Hit.Location );
		if( Particles && !Particles->bDeleteMe )
		{
			Particles->SetRotation( FVector(Hit.Normal).Rotation() );

			struct { AActor* Other; APawn* EventInstigator; FName EventName; } Parms;
			Parms.Other = Source;
			Parms.EventInstigator = Source->Instigator;
			Parms.EventName = NAME_None;
			Particles->ProcessEvent( Particles->FindFunctionChecked( FName(TEXT("Trigger"),FNAME_Add) ), &Parms );

			Particles->ParticleLifeSpan = Particles->GetMaxLifeSpan() + Particles->TimerDuration;
		}
	}

	unguard;
}

//
// A random direction within an angle (in degrees) of the X axis.
// Decompiled (0x10004ca0).
//
static FVector RandomSpread( FLOAT SpreadAngle )
{
	FLOAT	OneMinusCos	= 1.0 - appCos( Clamp<DOUBLE>( SpreadAngle * (PI/360.0), 0.f, 180.f ) );
	FLOAT	Phi			= appAcos( 1.f - appFrand() * OneMinusCos );
	FLOAT	Theta		= appFrand() * (2.0*PI);
	FLOAT	SinPhi		= appSin( Phi );
	FLOAT	Z			= appCos( Theta ) * SinPhi;
	FLOAT	Y			= appSin( Theta ) * SinPhi;
	return FVector( appCos( Phi ), Y, Z );
}

//
// One of the sounds the handler has for an impact on that kind of surface (for a ricochet, when asked for one).
// The first entry's impact sound when it has none.
// Decompiled (0x10004e20).
//
USound* UImpactHandler::GetImpactSound( const UImpactHandler* Handler, ETextureType TextureType, UBOOL bRicochet )
{
	guard(UImpactHandler::GetImpactSound);

	TArray<INT> Candidates;
	for( INT i=0; i<Handler->MaterialSounds.Num(); i++ )
	{
		const FTMaterialSounds& Sounds = Handler->MaterialSounds(i);
		if( Sounds.TextureType == TextureType )
		{
			if( bRicochet )
			{
				if( Sounds.RicochetSound )
					Candidates.AddItem( i );
			}
			else
			{
				if( Sounds.ImpactSound )
					Candidates.AddItem( i );
			}
		}
	}

	if( Candidates.Num() > 0 )
	{
		INT Index = Candidates( appRand() % Candidates.Num() );
		if( bRicochet )
			return Handler->MaterialSounds(Index).RicochetSound;
		else
			return Handler->MaterialSounds(Index).ImpactSound;
	}
	return Handler->MaterialSounds(0).ImpactSound;

	unguard;
}

//
// One of the handler's effects for that kind of surface; the first entry (the default) when it has none.
// Decompiled (0x10004f70).
//
INT UImpactHandler::GetImpactEffectIndex( const UImpactHandler* Handler, ETextureType TextureType )
{
	guard(UImpactHandler::GetImpactEffectIndex);

	TArray<INT> Candidates;
	for( INT i=0; i<Handler->MaterialEffects.Num(); i++ )
		if( Handler->MaterialEffects(i).TextureType == TextureType )
			Candidates.AddItem( i );

	if( Candidates.Num() > 0 )
		return Candidates( appRand() % Candidates.Num() );
	return 0;

	unguard;
}

//
// The direction a shot leaves a surface in: mirrored at the surface, plus a random spread.
// Decompiled (0x10005080).
//
FRotator UImpactHandler::CalcRicochetDirection( const FVector& HitDirection, const FVector& HitNormal, FLOAT SpreadAngle )
{
	FLOAT Dot = HitDirection | HitNormal;
	FVector Mirrored
	(	HitDirection.X - (HitNormal.X+HitNormal.X) * Dot
	,	HitDirection.Y - (HitNormal.Y+HitNormal.Y) * Dot
	,	HitDirection.Z - (HitNormal.Z+HitNormal.Z) * Dot
	);
	return (Mirrored + RandomSpread(SpreadAngle)).Rotation();
}

//
// Lets the shot ricochet, if chance and the angle allow it: a projectile goes on in the new direction, a traced
// shot becomes the handler's ricochet projectile. Returns whether it did.
// Decompiled (0x10005140).
//
UBOOL UImpactHandler::HandleRicochet( const UImpactHandler* Handler, const FCheckResult& Hit, const AActor* Source, const FTMaterialEffects& Effects, const FVector& HitDirection )
{
	guard(UImpactHandler::HandleRicochet);

	UBOOL bRandom = RandomRicochet( Effects, HitDirection );

	// (surface normal dot projectile direction normal must be less than one minus the threshold)
	UBOOL bRicochet = 0;
	if( appFDecision( Effects.RicochetProbability ) && !( 1.0 - Effects.RicochetIncidenceThreshold < ((-HitDirection) | Hit.Normal) ) )
		bRicochet = 1;

	AProjectile* NewProjectile = NULL;
	AProjectile* Projectile = Source->IsA(AProjectile::StaticClass()) ? (AProjectile*)Source : NULL;
	INT RicochetCount = Projectile ? Projectile->RicochetCount+1 : 1;

	if( bRicochet && RicochetCount <= Effects.MaxRicochetCount )
	{
		FRotator Direction = CalcRicochetDirection( HitDirection, Hit.Normal, Effects.RicochetSpreadAngle );
		if( Projectile )
		{
			NewProjectile = Projectile;
			Projectile->SetLocation( Hit.Location );
			Projectile->SetRotation( Direction );
			FVector NewDirection = Direction.Vector();
			Projectile->Velocity = Projectile->Velocity.Size() * NewDirection;
			if( bRandom )
				Projectile->RedoBNetInitial();
		}
		else if( Handler->RicochetProjectile )
		{
			NewProjectile = (AProjectile*)Source->GetLevel()->SpawnActor( Handler->RicochetProjectile, NAME_None, Hit.Location, Direction );
		}
		else
		{
			debugf( NAME_Warning, TEXT("(ASSERT): RicochetProjectile not set for %s"), Handler->GetName() );
		}

		if( NewProjectile )
		{
			NewProjectile->RicochetCount = RicochetCount;
			NewProjectile->Velocity *= Effects.RicochetDamping;
			NewProjectile->bExploded = 0;
		}
	}

	// A projectile that does not go on is gone.
	if( Projectile && NewProjectile!=Projectile )
		Projectile->GetLevel()->DestroyActor( Projectile );

	return bRicochet;

	unguard;
}

//
// An impact: the effects, the ricochet and the sound of the kind of surface that was hit.
// Decompiled (0x10005440).
//
void UImpactHandler::HandleImpact( const UImpactHandler* Handler, AActor* Source, const FVector& HitDirection, const FCheckResult& Hit, UBOOL bImpactSound )
{
	guard(UImpactHandler::HandleImpact);

	// (The stock code never sets this and puts a weapon back there after its sound, which cannot happen: by then
	// Source is the proxy.)
	FVector OldLocation;

	ETextureType TextureType = UMaterial::GetHitTextureType( Hit );
	if( TextureType==TT_None )
		TextureType = TT_Default;

	INT EffectIndex = 0;
	if( Handler->ReturnDefaultEffectOdds==0.f || !appFDecision( Handler->ReturnDefaultEffectOdds ) )
		EffectIndex = GetImpactEffectIndex( Handler, TextureType );
	FTMaterialEffects Effects = Handler->MaterialEffects(EffectIndex);

	// A material can have effects of its own.
	UCustomImpactSurface* Surface = Cast<UCustomImpactSurface>(Hit.Material);
	if( Surface )
	{
		Surface->eventGet( Effects.DecalTexture, Effects.DecalScale, Effects.HitEffectClass, Effects.ParticleEffect, Effects.LifeSpan );
		Surface->eventProcessTrigger( Source );
	}

	if( Source->Level->NetMode != NM_DedicatedServer )
		HandleEffects( Hit, Source, Effects );

	UBOOL bRicochet = 0;
	if( Source->Level->NetMode != NM_Client || !RandomRicochet( Effects, HitDirection ) )
		bRicochet = HandleRicochet( Handler, Hit, Source, Effects, HitDirection );

	if( bImpactSound )
	{
		USound* Sound = GetImpactSound( Handler, TextureType, bRicochet );

		// A weapon's shot sounds where it hit: an actor there plays the sound.
		if( Source->IsA(AWeapon::StaticClass()) )
		{
			if( !ProxySoundActor )
				ProxySoundActor = Source->GetLevel()->SpawnActor( AProjectileSoundProxy::StaticClass(), NAME_None, Hit.Location, Source->Rotation, NULL, 0, 0, Source );
			else
				ProxySoundActor->SetLocation( Hit.Location );
			Source = ProxySoundActor;
		}

		if( Source )
			Source->PlaySound( Sound, SLOT_Misc, 2.f, 0, 800.f, appRandRange(0.95f,1.05f), 1, 1 );

		if( Source->IsA(AWeapon::StaticClass()) )
			Source->SetLocation( OldLocation );
	}

	unguard;
}

// Decompiled (0x10005710).
void UImpactHandler::execGetImpactSound( FFrame& Stack, RESULT_DECL )
{
	guard(UImpactHandler::execGetImpactSound);

	P_GET_BYTE(TextureType);
	P_GET_UBOOL(bRicochet);
	P_FINISH;

	*(USound**)Result = GetImpactSound( (UImpactHandler*)GetClass()->GetDefaultObject(), (ETextureType)TextureType, bRicochet );

	unguard;
}

// Decompiled (0x10005860).
void UImpactHandler::execHandleImpact( FFrame& Stack, RESULT_DECL )
{
	guard(UImpactHandler::execHandleImpact);

	P_GET_OBJECT(AActor,Source);
	P_GET_VECTOR(HitDirection);
	P_GET_STRUCT_REF(FCheckResult,Hit);
	P_GET_UBOOL(bImpactSound);
	P_FINISH;

	if( !Source )
	{
		debugf( NAME_Warning, TEXT("No Source specified for HandleImpact!") );
		return;
	}

	HandleImpact( (UImpactHandler*)GetClass()->GetDefaultObject(), Source, HitDirection, *Hit, bImpactSound );

	unguard;
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
