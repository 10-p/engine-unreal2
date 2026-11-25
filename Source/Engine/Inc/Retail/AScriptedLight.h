/*=============================================================================
	AScriptedLight.h: the functions of the retail Unreal II's AScriptedLight, as the stock Engine.dll
	exports them (tools: analysis/engine-work/b/gencpp.py). The virtual ones are
	in the order of the stock table; the numbers are its slots.
=============================================================================*/

	// Constructors.
	AScriptedLight() {}


	INT GetIndexFromString(INT, FString const &);
	void SL_Reset();
	void SL_Tick(FLOAT);
