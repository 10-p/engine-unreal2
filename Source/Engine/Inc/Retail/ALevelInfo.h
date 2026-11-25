/*=============================================================================
	ALevelInfo.h: the functions of the retail Unreal II's ALevelInfo, as the stock Engine.dll
	exports them (tools: analysis/engine-work/b/gencpp.py). The virtual ones are
	in the order of the stock table; the numbers are its slots.
=============================================================================*/

	// Constructors.
	ALevelInfo() {}

	virtual void PostEditChange();	// 21
	virtual INT* GetOptimizedRepList( BYTE* InDefault, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel );	// 28
	virtual void SetVolumes();	// 35
	virtual UMaterial * GetHitTexture(FCheckResult const &);	// 53
	virtual void SetZone( UBOOL bTest, UBOOL bForceRefresh );	// 71
	virtual void CheckForErrors();	// 90

	void AddList(FName, TArray<FActorType>);
	INT AddPathNode(FVector const &, INT);
	void FilterActor(AActor *);
	void FilterActor(AActor *, INT);
	APhysicsVolume* GetDefaultPhysicsVolume();
	TArray<AActor *> * GetList(FName);
	INT GetListNum(FName);
	APhysicsVolume* GetPhysicsVolume(FVector Loc, AActor *A, UBOOL bUseTouch);
	void RegisterAffectedTemplate( UObject* ParticleTemplate );
	void RegisterExternalForce( UObject* Force );
	void RemoveList(FName);
	void UnFilterActor(AActor *);
	void UnFilterActor(AActor *, INT);
	void UnRegisterAffectedTemplate( UObject* ParticleTemplate );
	void UnRegisterExternalForce( UObject* Force );
