/*=============================================================================
	AKVehicle.h: the C++ part of the retail game's AKVehicle.
	The retail source kept it in a file of this name, which we do not have: this
	is the cpptext block of the XMP script (Engine/Classes/KVehicle.uc), to be
	corrected against the retail DLLs where they differ.
=============================================================================*/

	NO_DEFAULT_CONSTRUCTOR(AKVehicle)	// (the stock Engine.dll exports it)

	// (XMP's PostNetReceive, PostEditChange, setPhysics, TickSimulated and TickAuthoritative: the stock AKVehicle
	// overrides none of them - its table has AKArt's and AActor's there - and the stock DLL has no body for them.)

