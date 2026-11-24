/*=============================================================================
	UTexModifier.h: the C++ part of the retail game's UTexModifier.
	The retail source kept it in a file of this name, which we do not have: this
	is the cpptext block of the XMP script (Engine/Classes/TexModifier.uc), to be
	corrected against the retail DLLs where they differ.
=============================================================================*/

	// UTexModifier interface
	virtual FMatrix* GetMatrix(FLOAT TimeSeconds) { return NULL; }

	// Material interface.
	virtual INT MaterialUSize();
	virtual INT MaterialVSize();
	virtual BYTE RequiredUVStreams();
	virtual UBOOL GetValidated();
	virtual void SetValidated( UBOOL InValidated );
