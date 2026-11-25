/*=============================================================================
	AController.h: the functions of the retail Unreal II's AController, as the stock Engine.dll
	exports them (tools: analysis/engine-work/b/gencpp.py). The virtual ones are
	in the order of the stock table; the numbers are its slots.
=============================================================================*/

	// Constructors.
	AController() {}

	virtual INT* GetOptimizedRepList( BYTE* InDefault, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel );	// 28
	virtual UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );	// 34
	virtual void StartAnimPoll(INT);	// 59
	virtual INT CheckAnimFinished();	// 60
	virtual void CheckHearSound(AActor* SoundMaker, INT Id, USound* Sound, FVector Parameters, FLOAT Radius, UBOOL Attenuate);	// 94
	virtual void AddController();	// 95
	virtual void RemoveController();	// 96
	virtual FRotator GetAimRotation();	// 97
	virtual UBOOL IgnoredByOthers() const;	// 98
	virtual AActor* GetViewTarget();	// 99
	virtual INT AcceptNearbyPath(AActor* goal);	// 100
	virtual void AdjustFromWall(FVector HitNormal, AActor* HitActor);	// 101
	virtual void SetAdjustLocation(FVector NewLoc);	// 102
	virtual UBOOL WantsLedgeCheck();	// 103
	virtual UBOOL StopAtLedge();	// 104

	INT ActorReachable(AActor *, FLOAT);
	void ApplyBasicTacticalMoves();
	int CanHear(FVector NoiseLoc, FLOAT Loudness, AActor *Other);
	INT CanHearSound(FVector, AActor *, FLOAT, FVector &);
	INT CheckActorInRange(AActor *, FLOAT);
	void CheckEnemyVisible();
	void CheckForActorRangeTransition();
	void CheckForEnemyInLeapRange();
	void CheckForEnemyInMeleeRange();
	void CheckForEnemyNotInMeleeRange();
	void CheckForEnemyRangeTransition();
	INT CheckLOSFor(APawn const &, FVector const &, FLOAT, FLOAT);
	INT CheckMeleeAttackRange(AActor *, FLOAT);
	void EnableSpecialColliders(INT);
	void EndLatentMovement();
	void EnemySeen(FVector const &);
	ACoverSpot * FindCoverSpot(APawn const &, FLOAT, FLOAT, FLOAT, FLOAT, FLOAT, FLOAT, INT);
	EPathResult FindPathToActor(AActor *, AActor **, INT, INT, INT);
	EPathResult FindPathToPoint(FVector const &, FVector *, INT, INT, INT);
	EAttitude GetAttitudeTo( APawn* Other );
	AActor * HandleSpecial(AActor *, INT);
	INT IsSafeSpot(FVector const &, APawn const &);
	DWORD LineOfSightTo(AActor *, INT, INT, DWORD);
	DWORD LineOfSightToFast(AActor *, DWORD);
	void MaybeAddCoverLocation(FVector const &, APawn const &, FLOAT, FLOAT, FLOAT, FLOAT, INT, INT);
	void MaybeAddCoverLocationSpecial(AActor const &, APawn const &, FLOAT, FLOAT, FLOAT, FLOAT);
	INT PointReachable(FVector, FLOAT);
	DWORD SeeActor(AActor *, INT, INT, EAttitude, INT, DWORD);
	AActor * SetPath(INT, INT);
	void SetRouteCache(ANavigationPoint *EndPath, FLOAT StartDist, FLOAT EndDist);
	void ShowSelf();
	INT ValidCoverDestination(FVector const &, APawn const &, FLOAT, FLOAT, FLOAT, FLOAT, FLOAT, INT);
	INT ValidCoverLocation(FVector const &, APawn const &, FLOAT, INT, INT);
	UBOOL ValidPawn( APawn* P );

	// The latent parts of MoveToPoint, MoveToActor, FinishRotation and WaitForLanding (stock exports).
	DECLARE_FUNCTION(execPollMoveToPoint)
	DECLARE_FUNCTION(execPollMoveToActor)
	DECLARE_FUNCTION(execPollFinishRotation)
	DECLARE_FUNCTION(execPollWaitForLanding)
