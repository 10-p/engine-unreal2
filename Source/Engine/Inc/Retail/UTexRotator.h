/*=============================================================================
	UTexRotator.h: the C++ part of the retail game's UTexRotator.
	The retail source kept it in a file of this name, which we do not have: this
	is the cpptext block of the XMP script (Engine/Classes/TexRotator.uc), to be
	corrected against the retail DLLs where they differ.
=============================================================================*/

	// UTexModifier interface
	virtual FMatrix* GetMatrix(FLOAT TimeSeconds);
	// (XMP's PostLoad turns the old ConstantRotation into a TexRotationType; the retail class has only ConstantRotation.)
