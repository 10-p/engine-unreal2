/*=============================================================================
	AActorRotator.h: the C++ part of the retail Legend package's ActorRotator,
	included into the class by Retail/LegendClasses.h (the exporter's way: a
	class with a header of its name gets the header instead of a protected
	default constructor).

	Written from the stock Legend.dll's exports: a public constructor, and the
	functions the script's Tick and helpers were moved into ("Moved to C++",
	ActorRotator.uc). The three helpers defined here are the ones the stock DLL
	compiled inline into their callers.
=============================================================================*/

	// Constructor.
	AActorRotator() {}

	// The script's natives (ActorRotator.uc, 1010 to 1016).
	void Update( FLOAT DeltaTime );
	void UpdateRadius( FLOAT DeltaTime );
	void UpdateRotationRate( FLOAT DeltaTime );
	void UpdateHeight( FLOAT DeltaTime );
	void CalcNextRadius();
	void CalcNextRotationRate();
	void CalcNextHeight();

	// Decompiled (0x10001d40): the script's RandRange.
	FLOAT RandRange( FLOAT Min, FLOAT Max )
	{
		return (Max - Min) * appFrand() + Min;
	}

	// Decompiled (0x10001d00): the script's SetLocation without its checks and events, a far move with the level's
	// defaults.
	DWORD MoveActor( AActor* Actor, FVector NewLocation )
	{
		return GetLevel()->FarMoveActor( Actor, NewLocation );
	}

	// Decompiled (0x10001c50): the script's SetRotation, a move by nothing to the new rotation.
	DWORD RotateActor( AActor* Actor, FRotator NewRotation )
	{
		FCheckResult Hit(1.f);
		return GetLevel()->MoveActor( Actor, FVector(0,0,0), NewRotation, Hit );
	}
