/*=============================================================================
	UReachSpec.h: the functions of the retail Unreal II's UReachSpec, as the stock Engine.dll
	exports them (tools: analysis/engine-work/b/gencpp.py). The virtual ones are
	in the order of the stock table; the numbers are its slots.
=============================================================================*/

	// Constructors.
	UReachSpec() {}


private:
	INT CheckReachSpecBetween(ULevel *, FOutputDevice &);
	static INT CheckReachSpecsFor(ULevel *, FOutputDevice &, ANavigationPoint *, INT);
public:
	int defineFor(ANavigationPoint *begin, ANavigationPoint * dest, APawn * Scout);
	void DrawReachSpec(ULevel *, INT);
	static void DrawReachSpecs(ULevel *, INT);
	int findBestReachable(AScout *Scout);
private:
	void GetPathCharacteristics(ULevel *, DWORD &, INT &, INT &, INT);
	DWORD GetReachSizeFlags(ULevel *);
public:
	void Init(FLOAT, FLOAT, INT);
private:
	static INT IsSpecialEndPoint(AActor *);
	INT IsSpecialReachSpec();
public:
	static INT PathsTest1(ULevel *, FOutputDevice &, INT, ANavigationPoint *);
	static INT PathsTest2(ULevel *, FOutputDevice &, INT, INT, ANavigationPoint *);
	UBOOL PlaceScout(AScout *Scout);
private:
	INT ShouldDraw(INT);
	INT ShouldFilterPath(INT);
public:
	// returns true if it supports the requirements of aPawn. Distance is not considered. (Stock 0x1030f940.)
	UBOOL supports( INT iRadius, INT iHeight, INT moveFlags, INT iMaxFallVelocity )
	{
		return ( (CollisionRadius >= iRadius)
			&& (CollisionHeight >= iHeight)
			&& ((reachFlags & moveFlags) == reachFlags)
			&& (MaxLandingVelocity <= iMaxFallVelocity) );
	}
	int operator<= (const UReachSpec &Spec);
	INT TestReach(AScout *, INT, FLOAT, FLOAT, INT &, INT &);
	static INT VerifyPaths(ULevel *, FOutputDevice &);
