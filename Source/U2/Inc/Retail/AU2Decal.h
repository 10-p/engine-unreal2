/*=============================================================================
	AU2Decal.h: the C++ part of the retail U2 package's U2Decal, included into
	the class by Retail/U2Classes.h.

	Written from the stock U2.dll: one function of AProjector's replaced (slot
	100 of the table) and one of its own (slot 101), which the script's native
	Init calls.
=============================================================================*/

	// AProjector interface.
	virtual void InitializeProjector();

	// AU2Decal interface.
	virtual void Init( FLOAT InScale, UTexture* InTexture );
