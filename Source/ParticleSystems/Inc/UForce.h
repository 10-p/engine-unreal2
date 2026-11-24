
void Destroy();

virtual void AddTemplate( UParticleTemplate* T );
virtual void RemoveTemplate( UParticleTemplate* T, UBOOL bNoRemove=false );

virtual void Apply( AParticleGenerator* System, FLOAT DeltaTime ) {}
virtual FPlane Light( AParticleGenerator* System, FSceneNode* SceneNode, FTransSample& Sample, DWORD Flags ) { return FPlane(0,0,0,0); }

virtual void NotifyAttachedToSystem( AParticleGenerator* System ) {}
virtual void NotifyParticleCreated( AParticleGenerator* System, UParticle* &P ) {}

virtual void NotifyDetachedFromSystem( AParticleGenerator* System );
virtual void NotifyParticleDestroyed( AParticleGenerator* System, UParticle* &P ) {}

virtual UForce* Duplicate( UObject* NewOuter );

virtual FLOAT GetMaxLifeSpan( AParticleGenerator* System ){ return 0.0f; }	// override if you affect how long a particle system should be displayed (after it's turned off).

UBOOL IsLessThan( const UObject* A ) const { return Priority < CastChecked<UForce>(A)->Priority; }

