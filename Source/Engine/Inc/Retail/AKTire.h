/*=============================================================================
	AKTire.h: the C++ part of the retail game's AKTire.
	The retail source kept it in a file of this name, which we do not have: this
	is the cpptext block of the XMP script (Engine/Classes/KTire.uc), to be
	corrected against the retail DLLs where they differ.
=============================================================================*/

	NO_DEFAULT_CONSTRUCTOR(AKTire)	// (the stock Engine.dll exports it)

#ifdef WITH_KARMA
	// Actor interface.
	XMP_VIRTUAL void preContactUpdate();
#endif
