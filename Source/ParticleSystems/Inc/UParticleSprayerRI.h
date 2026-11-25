/*=============================================================================
	UParticleSprayerRI.h: the render iterator of ParticleSprayer, the particle
	system of the first Unreal that the retail Unreal II still carries (XMP
	has neither). A ParticleSprayer draws nothing itself: its render iterator
	hands the renderer up to 128 stand-ins, copies of the sprayer actor that
	it moves about as particles.

	The class is noexport (ParticleSprayerRI.uc mirrors it); this is written
	from that script and from the stock ParticleSystems.dll.
=============================================================================*/

#if !U2_STOCK_ABI
#pragma pack (push,4)	// a script mirror: laid out as the script (and Visual C++'s /Zp4) lays it out, 8-byte members on 4
#endif
class PARTICLESYSTEMS_API UParticleSprayerRI : public URenderIterator
{
	DECLARE_CLASS(UParticleSprayerRI,URenderIterator,0,ParticleSystems)

	enum { MAX_PARTICLES=128 };

	// A stand-in: the memory of an actor (RenderIterator.uc: ActorBuffer).
	struct FActorBuffer
	{
		BYTE Padding[sizeof(AActor)];
	};
	// What a particle has besides its stand-in (ParticleSprayerRI.uc: DataBuffer).
	struct FDataBuffer
	{
		FLOAT		GrowRate;
		FLOAT		GrowTime;
		FLOAT		GrowTimer;
		FLOAT		FadeRate;
		FLOAT		FadeTime;
		FLOAT		FadeTimer;
		FRotator	RotationRate;
	};

	// Variables (ParticleSprayerRI.uc).
	FActorBuffer	Actors[MAX_PARTICLES];
	FDataBuffer		Data[MAX_PARTICLES];
	FLOAT			PreviousTickTime;
	FLOAT			ParticleTimer;
	INT				Cursor;
	INT				TemplateIndex;
	INT				TemplateIteration;
	FLOAT			LargestWeight;
	INT				NumParticles;
	bool			bClipped;
	FVector			LastLocation;
	FRotator		LastRotation;
	FRotator		LastParticleRotation;

	// Constructor.
	UParticleSprayerRI();

	// URenderIterator interface.
	void First();
	void Next();
	bool IsDone();
	AActor* CurrentItem();

	// UParticleSprayerRI interface.
	void ParticleTick( FLOAT DeltaTime, FVector Location );
	void ShiftParticles( FVector Delta );
	void RotateParticles( FRotator Delta, FVector Origin );

	AActor* GetActor( INT i ) { return (AActor*)&Actors[i]; }
};
#if !U2_STOCK_ABI
#pragma pack (pop)
#endif
