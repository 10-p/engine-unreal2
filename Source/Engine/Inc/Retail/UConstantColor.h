/*=============================================================================
	UConstantColor.h: the C++ part of the retail game's UConstantColor.
	The retail source kept it in a file of this name, which we do not have: this
	is the cpptext block of the XMP script (Engine/Classes/ConstantColor.uc), to be
	corrected against the retail DLLs where they differ.
=============================================================================*/

	//
	// UConstantMaterial interface
	//
	virtual FColor GetColor(FLOAT TimeSeconds) { return Color; }
