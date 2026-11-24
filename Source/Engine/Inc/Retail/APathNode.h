/*=============================================================================
	APathNode.h: the C++ part of the retail game's APathNode.
	The retail source kept it in a file of this name, which we do not have: this
	is the cpptext block of the XMP script (Engine/Classes/PathNode.uc), to be
	corrected against the retail DLLs where they differ.
=============================================================================*/

	virtual UBOOL ReviewPath(APawn* Scout);
	virtual void CheckSymmetry(ANavigationPoint* Other);
	virtual ADDMYMARKER_RESULT AddMyMarker(AActor *S);
