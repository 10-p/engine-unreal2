/*=============================================================================
	AKCarWheelJoint.h: the C++ part of the retail game's AKCarWheelJoint.
	The retail source kept it in a file of this name, which we do not have: this
	is the cpptext block of the XMP script (Engine/Classes/KCarWheelJoint.uc), to be
	corrected against the retail DLLs where they differ.
=============================================================================*/

#ifdef WITH_KARMA
    virtual void KUpdateConstraintParams();
	XMP_VIRTUAL void preKarmaStep(FLOAT DeltaTime);
#endif
