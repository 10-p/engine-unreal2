/*=============================================================================
	UTexOscillator.h: the C++ part of the retail game's UTexOscillator.
	The retail source kept it in a file of this name, which we do not have: this
	is the cpptext block of the XMP script (Engine/Classes/TexOscillator.uc), to be
	corrected against the retail DLLs where they differ.
=============================================================================*/

	// UTexModifier interface
	virtual FMatrix* GetMatrix(FLOAT TimeSeconds);
	// UObject interface
	virtual void PostEditChange();
