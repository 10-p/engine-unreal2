/*=============================================================================
	AInventorySpot.h: the C++ part of the retail game's AInventorySpot.
	The retail source kept it in a file of this name, which we do not have: this
	is the cpptext block of the XMP script (Engine/Classes/InventorySpot.uc), to be
	corrected against the retail DLLs where they differ.
=============================================================================*/

	XMP_VIRTUAL UBOOL IsIdentifiedAs(FName ActorName);
    XMP_VIRTUAL AInventorySpot* GetAInventorySpot() { return this; } 
