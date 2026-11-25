/*=============================================================================
	UnRetailNatives.cpp: native classes and functions of the retail Engine.u
	that XMP's Engine did not have and whose stock homes are not in this tree
	(the Epic particle emitters' UnParticleEmitter.cpp) or are other parts'
	files (the HUD and InternetInfo natives sit in the stock UnScript.cpp and
	UnActor.cpp).

	The natives are registered by the class header (Inc/Retail/EngineClasses.h,
	AUTOGENERATE_FUNCTION, expanded in UnEngine.cpp); each body is written from
	the stock Engine.dll, its address in a comment.
=============================================================================*/

#include "EnginePrivate.h"

/*-----------------------------------------------------------------------------
	AInternetInfo (stock UnActor.cpp).
-----------------------------------------------------------------------------*/

// (stock 0x1036b200: up to sixteen addresses, until the first empty one)
void AInternetInfo::execGetBeaconAddressList( FFrame& Stack, RESULT_DECL )
{
	guard(AInternetInfo::execGetBeaconAddressList);
	P_FINISH;

	TArray<FString> List;
	for( INT i=0; i<16; i++ )
	{
		FString Address = eventGetBeaconAddress(i);
		if( Address != TEXT("") )
			new(List)FString(Address);
		else
			break;
	}
	*(TArray<FString>*)Result = List;

	unguardexec;
}

// (stock 0x1036b390)
void AInternetInfo::execGetBeaconTextList( FFrame& Stack, RESULT_DECL )
{
	guard(AInternetInfo::execGetBeaconTextList);
	P_FINISH;

	TArray<FString> List;
	for( INT i=0; i<16; i++ )
	{
		FString Text = eventGetBeaconText(i);
		if( Text != TEXT("") )
			new(List)FString(Text);
		else
			break;
	}
	*(TArray<FString>*)Result = List;

	unguardexec;
}

/*-----------------------------------------------------------------------------
	AHUD (stock UnScript.cpp).
-----------------------------------------------------------------------------*/

// (A native class of the retail Engine.u; XMP's HUD was a script class.)
IMPLEMENT_CLASS(AHUD);

// (stock 0x10429460: UT2003's text; no guard in the stock code)
void AHUD::execDraw3DLine( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AHUD::execDraw3DLine);

	P_GET_VECTOR(Start);
	P_GET_VECTOR(End);
	P_GET_STRUCT(FColor,LineColor);
	P_FINISH;

	if ( PlayerOwner && PlayerOwner->Player )
	{
		UViewport *V = Cast<UViewport>(PlayerOwner->Player);
		if ( V )
		{
			FLineBatcher LineBatcher(V->RI);
			LineBatcher.DrawLine(Start,End,LineColor);
		}
	}

	unguardexecSlow;
}

/*-----------------------------------------------------------------------------
	The Epic particle emitters (stock UnParticleEmitter.cpp and its siblings).

	!!NOT PORTED: the stock Engine.dll has Epic's particle system of build 829
	(ParticleEmitter, SpriteEmitter, MeshEmitter, BeamEmitter, SparkEmitter,
	Emitter), XMP's Engine none of it. Only the classes are registered here, so
	that Engine.u binds; their virtual functions are not declared or written:
	  UParticleEmitter (slots 28-36 after UObject's): Initialize, CleanUp, Reset,
	    Scale, HandleActorForce, SpawnParticles, SpawnParticle (0x103cf690),
	    UpdateParticles, RenderParticles; and PostLoad (0x103cefe0), Destroy
	    (0x103cf060), PostEditChange (0x103cf450).
	  USpriteEmitter, USparkEmitter, UMeshEmitter, UBeamEmitter: their
	    overrides (and FillVertexBuffer, UpdateActorHitList).
	  AEmitter: Spawned, PostLoad, Destroy, PostEditChange, Tick, Render.
	No retail map places an emitter (none of Maps/*.un2 names these classes).
	Checked again (cover worker): no retail script but these classes' own names
	them, and no package but Engine.u (maps, textures, static meshes, meshes,
	prefabs, sounds, System/*.u, ParticleRes) has their names: the game's
	particles are Legend's ParticleSystems. execSpawnParticle stays unported.
-----------------------------------------------------------------------------*/

IMPLEMENT_CLASS(UParticleEmitter);
IMPLEMENT_CLASS(USpriteEmitter);
IMPLEMENT_CLASS(USparkEmitter);
IMPLEMENT_CLASS(UMeshEmitter);
IMPLEMENT_CLASS(UBeamEmitter);
IMPLEMENT_CLASS(AEmitter);

// (stock 0x103cf2e0) The stock body, for when the emitters are ported; it calls the emitter's virtual
// SpawnParticle (slot 34 of the stock table), which this tree does not declare:
//
//	Amount = Clamp( Amount, 0, MaxParticles );
//	for( INT i=0; i<Amount; i++ )
//	{
//		SpawnParticle( ParticleIndex, 0.f, 0, 0, FVector(0,0,0) );
//		ActiveParticles = Max( ActiveParticles, ParticleIndex+1 );
//		ParticleIndex   = (ParticleIndex+1) % MaxParticles;
//	}
void UParticleEmitter::execSpawnParticle( FFrame& Stack, RESULT_DECL )
{
	guard(UParticleEmitter::execSpawnParticle);
	P_GET_INT(Amount);
	P_FINISH;

	RETAIL_NOT_PORTED( TEXT("UParticleEmitter::execSpawnParticle (stock 0x103cf2e0): the Epic particle emitters") );

	unguard;
}

/*-----------------------------------------------------------------------------
	The end.
-----------------------------------------------------------------------------*/
