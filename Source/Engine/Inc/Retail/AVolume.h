/*=============================================================================
	AVolume.h: the functions of the retail Unreal II's AVolume, as the stock Engine.dll
	exports them (tools: analysis/engine-work/b/gencpp.py). The virtual ones are
	in the order of the stock table; the numbers are its slots.
=============================================================================*/

	// Constructors.
	AVolume() {}

	virtual void SetVolumes();	// 35
	virtual UBOOL ShouldTrace(AActor *SourceActor, DWORD TraceFlags);	// 51

	INT Encompasses(FVector point);
