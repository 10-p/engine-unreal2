/*=============================================================================
	AWarpZoneMarker.h: the functions of the retail Unreal II's AWarpZoneMarker, as the stock Engine.dll
	exports them (tools: analysis/engine-work/b/gencpp.py). The virtual ones are
	in the order of the stock table; the numbers are its slots.
=============================================================================*/

	// Constructors.
	AWarpZoneMarker() {}

	virtual void addReachSpecs(APawn * Scout, UBOOL bOnlyChanged=false);	// 95
