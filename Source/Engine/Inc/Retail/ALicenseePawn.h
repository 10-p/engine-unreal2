/*=============================================================================
	ALicenseePawn.h: the functions of the retail Unreal II's ALicenseePawn, as the stock Engine.dll
	exports them (tools: analysis/engine-work/b/gencpp.py). The virtual ones are
	in the order of the stock table; the numbers are its slots.
=============================================================================*/

	// Constructors.
	ALicenseePawn() {}

	virtual void setPhysics(BYTE, AActor *, FVector);	// 74
	virtual void physFalling(FLOAT, INT);	// 81
	virtual void physFlying(FLOAT, INT);	// 95
	virtual INT IsPawnWalking();	// 101

	INT ActorFits(FVector const &);
	void CheckForLedge(INT, FVector const &, FRotator const &);
	INT FindMantleSpot(FCheckResult &, FVector const &, FVector const &);
	void GetBaseHandsInfo(FVector const &, FRotator const &, FVector &, FVector &);
	void MantleBegin(FCheckResult const &, INT);
	void MantleCheck(INT, FVector const &, FRotator const &);
	void MantleEnd();
	INT TryToCatchLedge(FVector const &, FVector const &);
	INT TryToReachLedge(FVector const &);
