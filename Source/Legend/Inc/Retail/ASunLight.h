/*=============================================================================
	ASunLight.h: the C++ part of the retail Legend package's SunLight,
	included into the class by Retail/LegendClasses.h.

	Written from the stock Legend.dll: a public constructor and one function of
	AActor's replaced (slot 31 of the table).
=============================================================================*/

	// Constructor.
	ASunLight() {}

	// AActor interface.
	// Decompiled (0x100016d0): ten times an actor's (AActor: 25 units for each step of LightRadius). The stock
	// function multiplies by a double, so the literal is one.
	virtual FLOAT WorldLightRadius() const
	{
		return 250.0 * ((INT)LightRadius+1);
	}
