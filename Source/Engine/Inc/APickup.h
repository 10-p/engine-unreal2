/*=============================================================================
	APickup.h.
	Copyright 1997-1999 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

	// Constructors.
	APickup() {}

	// AActor interface.
	INT* GetOptimizedRepList( BYTE* InDefault, FPropertyRetirement* Retire, INT* Ptr, UPackageMap* Map, UActorChannel* Channel );
	virtual ADDMYMARKER_RESULT AddMyMarker(AActor *S);
	XMP_VIRTUAL void ClearMarker();
	virtual void CheckForErrors();
/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/

