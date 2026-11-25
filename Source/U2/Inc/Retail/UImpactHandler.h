/*=============================================================================
	UImpactHandler.h: the C++ part of the retail U2 package's ImpactHandler,
	included into the class by Retail/U2Classes.h.

	Written from the stock U2.dll, which exports all of these. An impact
	handler is never instanced: its functions are static and take the class's
	default object, where the script's default properties put the tables of
	sounds and effects.
=============================================================================*/

	// The actor that plays the impact sounds of weapons (a weapon's own sounds would move with it).
	static AActor* ProxySoundActor;

	static AParticleGenerator* CreateNewParticle( const AActor* Source, AParticleGenerator* Template, FVector Location );
	static UBOOL RandomRicochet( const FTMaterialEffects& Effects, const FVector& HitDirection );
	static void Init( const AActor* ContextActor );
	static void HandleEffects( const FCheckResult& Hit, AActor* Source, const FTMaterialEffects& Effects );
	static USound* GetImpactSound( const UImpactHandler* Handler, ETextureType TextureType, UBOOL bRicochet );
	static INT GetImpactEffectIndex( const UImpactHandler* Handler, ETextureType TextureType );
	static FRotator CalcRicochetDirection( const FVector& HitDirection, const FVector& HitNormal, FLOAT SpreadAngle );
	static UBOOL HandleRicochet( const UImpactHandler* Handler, const FCheckResult& Hit, const AActor* Source, const FTMaterialEffects& Effects, const FVector& HitDirection );
	static void HandleImpact( const UImpactHandler* Handler, AActor* Source, const FVector& HitDirection, const FCheckResult& Hit, UBOOL bImpactSound );
