#include "ParticleSystems.h"
#include "UnGeneratorPrimitive.h"

UGeneratorPrimitive* GGeneratorPrimitive = NULL;

UPrimitive* AParticleGenerator::GetPrimitive()
{
	guard(AParticleGenerator::GetPrimitive);

	if( bCollisionBound )
		return Super::GetPrimitive();
	
	if( !GGeneratorPrimitive )
		GGeneratorPrimitive = ConstructObject<UGeneratorPrimitive>(UGeneratorPrimitive::StaticClass());
	return GGeneratorPrimitive;
	unguard;
}

UBOOL UGeneratorPrimitive::PointCheck
(
	FCheckResult	&Result,
	AActor			*Owner,
	FVector			Location,
	FVector			Extent,
	DWORD           ExtraNodeFlags
){
	return 0;
}

UBOOL UGeneratorPrimitive::LineCheck
(
	FCheckResult	&Result,
	AActor			*Owner,
	FVector			End,
	FVector			Start,
	FVector			Extent,
	DWORD           ExtraNodeFlags
){
	return 0;
}

FBox UGeneratorPrimitive::GetRenderBoundingBox( const AActor* Owner )
{
	guard(UGeneratorPrimitive::GetRenderBoundingBox);
	NOTE(debugf(TEXT("UGeneratorPrimitive::GetRenderBoundingBox")));

	AParticleGenerator* Gen = (AParticleGenerator*)Owner;
	FBox VisBox(0);

	for( INT i = 0; i < Gen->ParticleTemplates.Num(); i++ )
	{
		VisBox += Gen->ParticleTemplates(i)->Extents;
	}

	// Fix ARL: Doesn't correctly take particle size into account.  (Like what if you only have one particle?)
	if( VisBox.IsValid )
	{
		if( Gen->bLockParticles )
			VisBox = VisBox.TransformBy( Gen->LockedLocalToWorld * (FRotationMatrix(Gen->Rotation) * FTranslationMatrix(Gen->Location)) );
		VisBox = VisBox.ExpandBy(64.f).TransformBy( Gen->WorldToLocal() );
	}
	else VisBox = Super::GetRenderBoundingBox(Gen);

	return VisBox;

	unguard;
}

// Stock 0x1004a610: FSphere( GetRenderBoundingBox(Owner).GetExtent().Size() ), the size converted to an INT, which
// picks FSphere's zeroing constructor: the sphere is a point at the generator's origin. The lights' sort keys and
// visibility traces start there (GetRelevantLights); from the middle of the particles, which a wind-blown plume
// carries high above the map, the trace to the sun went in and out of the world and the plume's light faded in
// and out with it (MM_sulferon_Assault's dust).
FSphere UGeneratorPrimitive::GetRenderBoundingSphere( const AActor* Owner )
{
	return FSphere( 0 );
}

FBox UGeneratorPrimitive::GetCollisionBoundingBox( const AActor* Owner ) const
{
	return FBox();
}

void UGeneratorPrimitive::Destroy()
{
	guard(UGeneratorPrimitive::Destroy);
	GGeneratorPrimitive = NULL;
	Super::Destroy();
	unguard;
}

IMPLEMENT_CLASS(UGeneratorPrimitive);
