/*=============================================================================
	UFadeColor.h: the C++ part of the retail game's UFadeColor.
	The retail source kept it in a file of this name, which we do not have: this
	is the cpptext block of the XMP script (Engine/Classes/FadeColor.uc), to be
	corrected against the retail DLLs where they differ.
=============================================================================*/

	//
	// UConstantMaterial interface
	//
	// (The retail one does not fade: its code is UConstantColor::GetColor's.)
	virtual FColor GetColor() { return Color1; }
