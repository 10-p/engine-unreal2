/*=============================================================================
	AIKTrailer.h: the C++ part of the retail Legend package's IKTrailer,
	included into the class by Retail/LegendClasses.h.

	Written from the stock Legend.dll's exports: a public constructor and the
	three functions IKTrailer.uc says were moved to C++.
=============================================================================*/

	// Constructor.
	AIKTrailer() {}

	// The script's native (IKTrailer.uc, 1020) and its helpers.
	void Reposition( AActor* Parent );
	void AngleExtents2( AActor* Parent );
	void AdjustAngle( INT& DeltaAngle, INT NormalAngle );
