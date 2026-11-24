/*=============================================================================
	AKVehicle.h: the C++ part of the retail game's AKVehicle.
	The retail source kept it in a file of this name, which we do not have: this
	is the cpptext block of the XMP script (Engine/Classes/KVehicle.uc), to be
	corrected against the retail DLLs where they differ.
=============================================================================*/

#ifdef WITH_KARMA
	XMP_VIRTUAL void PostNetReceive();
    virtual void PostEditChange();
	virtual void setPhysics(BYTE NewPhysics, AActor *NewFloor, FVector NewFloorV);
	virtual void TickSimulated( FLOAT DeltaSeconds );
	virtual void TickAuthoritative( FLOAT DeltaSeconds );
#endif

