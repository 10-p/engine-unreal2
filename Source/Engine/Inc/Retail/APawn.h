/*=============================================================================
	APawn.h: the functions of the retail Unreal II's APawn, as the stock Engine.dll
	exports them (tools: analysis/engine-work/b/gencpp.py). The virtual ones are
	in the order of the stock table; the numbers are its slots.
=============================================================================*/

// declare type for node evaluation functions
typedef FLOAT ( *NodeEvaluator ) (ANavigationPoint*, APawn*, FLOAT);

	// Constructors.
	APawn() {}

	virtual void ClockScriptCycles();	// 15
	virtual void UnClockScriptCycles();	// 16
	virtual INT* GetOptimizedRepList( BYTE* InDefault, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel );	// 28
	virtual UBOOL IsPlayer() const;	// 29
	virtual FLOAT GetNetPriority(AActor *, FLOAT, FLOAT);	// 30
	virtual void PostNetReceiveLocation();	// 43
	virtual UBOOL ShouldTrace(AActor *SourceActor, DWORD TraceFlags);	// 51
	virtual void NotifyBump(AActor *Other);	// 54
	virtual void SetBase(AActor *NewBase, FVector NewFloor = FVector(0,0,1), int bNotifyActor=1);	// 55
	virtual void NotifyAnimEnd( int Channel );	// 57
	virtual UBOOL CheckOwnerUpdated();	// 61
	virtual void TickSimulated( FLOAT DeltaSeconds );	// 63
	virtual void TickSpecial( FLOAT DeltaSeconds );	// 64
	virtual UBOOL PlayerControlled();	// 65
	virtual void SetZone( UBOOL bTest, UBOOL bForceRefresh );	// 71
	virtual void performPhysics(FLOAT DeltaSeconds);	// 75
	virtual void processHitWall(FCheckResult &);	// 78
	virtual void processLanded(FCheckResult &, FLOAT, INT);	// 79
	virtual void physFalling(FLOAT deltaTime, INT Iterations);	// 81
	virtual FRotator FindSlopeRotation(FVector FloorNormal, FRotator NewRotation);	// 82
	virtual void SmoothHitWall(FCheckResult &);	// 83
	virtual void stepUp(FVector GravDir, FVector DesiredDir, FVector Delta, FCheckResult &Hit);	// 84
	virtual void CheckForErrors();	// 90
	virtual UBOOL HurtByVolume(AActor *A);	// 94
	virtual void physFlying(FLOAT deltaTime, INT Iterations);	// 95
	virtual void physicsRotation(FLOAT deltaTime, FVector OldVelocity);	// 96
	virtual void AttemptStanceChange( BYTE NewStance, INT Flags );	// 97
	virtual UBOOL IsStanding();	// 98
	virtual UBOOL IsCrouching();	// 99
	virtual UBOOL IsProne();	// 100
	virtual UBOOL IsPawnWalking();	// 101

	INT actorReachable(AActor *Other, UBOOL bKnowVisible=0, UBOOL bNoAnchorCheck=0, FLOAT MaxDistSq=1440000.f);	// (MAXPATHDISTSQ)
	INT AtDestinationActor(AActor const *, FLOAT);
	INT AtDestinationPoint(FVector const &, FLOAT);
	ANavigationPoint* breadthPathTo(NodeEvaluator NodeEval, ANavigationPoint *start, int moveFlags, UBOOL bUseSpecialCollisionPaths, FLOAT *Weight);
	int calcMoveFlags();
private:
	void calcVelocity(FVector AccelDir, FLOAT deltaTime, FLOAT maxSpeed, FLOAT friction, INT bFluid, INT bBrake, INT bBuoyant);
public:
	UBOOL CanCrouchWalk( const FVector& StartLocation, const FVector& EndLocation );
private:
	int checkFloor(FVector Dir, FCheckResult &Hit);
public:
	FVector CheckForLedges(FVector AccelDir, FVector Delta, FVector GravDir, int &bCheckedFall, int &bMustJump );
	void clearPath(ANavigationPoint *);
	void clearPaths();
	void ClearReachabilityConstraints();
	void ClearSerpentine();
	INT CompareTeams(APawn *, INT, INT);
	INT ConstrainedReachability();
	void DrawMove(FVector const &, FVector const &);
	ETestMoveResult FindBestJump(FVector Dest);
	ETestMoveResult FindJumpUp(FVector Direction);
private:
	int findNewFloor(FVector OldLocation, FLOAT deltaTime, FLOAT remainingTime, INT Iterations);
public:
	FLOAT findPathToward(AActor *goal, FVector GoalLocation, NodeEvaluator NodeEval, UBOOL bClearPaths, UBOOL bUseSpecialCollisionPaths, FLOAT BestWeight, UBOOL& bCanReachGoal);
private:
	FVector findWaterLine(FVector Start, FVector End);
public:
	ETestMoveResult flyMove(FVector Delta, AActor* GoalActor, FLOAT threshold);
	int flyReachable(FVector Dest, int reachFlags, AActor* GoalActor);
	FRotator GetAimRotation();
	INT GetNodeCost(ANavigationPoint *);
	INT GetTeam();
	UBOOL IsHumanControlled();
	UBOOL IsLocallyControlled();
	void KarmaPhysFlying(FLOAT);
	int ladderReachable(FVector Dest, int reachFlags, AActor* GoalActor);
	void MovedOffLadder(FLOAT, INT);
	BYTE moveToward(FVector const &, AActor *);
	FVector NewFallVelocity(FVector OldVelocity, FVector OldAcceleration, FLOAT timeTick);
	void physLadder(FLOAT deltaTime, INT Iterations);
	void physSpider(FLOAT deltaTime, INT Iterations);
	void physSwimming(FLOAT deltaTime, INT Iterations);
	void physWalking(FLOAT deltaTime, INT Iterations);
private:
	UBOOL Pick3DWallAdjust(FVector WallHitNormal);
public:
	UBOOL PickWallAdjust(FVector WallHitNormal);
	INT pointReachable(FVector aPoint, INT bKnowVisible=0, FLOAT MaxDistSq=1440000.f);
	int Reachable(FVector aPoint, AActor* GoalActor);
	UBOOL ReachedDestination(FVector Dir, AActor* GoalActor, bool RetailUnknown=0);
	void RestoreReachabilityConstraints(ConstrainedReachabilityT const &);
	void rotateToward(FVector const &);
	void SaveReachabilityConstraints(ConstrainedReachabilityT &) const;
	void setMoveTimer(FLOAT, AActor *);
	INT ShouldFit(FLOAT, FLOAT, FLOAT);
private:
	void SpiderstepUp(FVector DesiredDir, FVector Delta, FCheckResult &Hit);
public:
	void startNewPhysics(FLOAT deltaTime, INT Iterations);
	void StartNewSerpentine(FVector Dir,FVector Start);
	void startSwimming(FVector OldLocation, FVector OldVelocity, FLOAT timeTick, FLOAT remainingTime, INT Iterations);
	FVector SuggestJumpVelocity(FVector Dest, FLOAT XYSpeed, FLOAT BaseZ);
private:
	FLOAT Swim(FVector Delta, FCheckResult &Hit);
public:
	ETestMoveResult swimMove(FVector Delta, AActor* GoalActor, FLOAT threshold);
	int swimReachable(FVector Dest, int reachFlags, AActor* GoalActor);
	void UpdateMovementAnimation(FLOAT DeltaSeconds);
	UBOOL ValidAnchor();
	ETestMoveResult walkMove(FVector Delta, FCheckResult& Hit, AActor* GoalActor, FLOAT threshold);
	int walkReachable(FVector Dest, int reachFlags, AActor* GoalActor);
	void ZeroMovementAlpha(INT iStart, INT iEnd, FLOAT StepSize);
