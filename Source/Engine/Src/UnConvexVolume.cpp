/*=============================================================================
	UnConvexVolume.cpp
	Copyright 1997-2001 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"

IMPLEMENT_CLASS(UConvexVolume);

//
//	UConvexVolume::UConvexVolume
//

UConvexVolume::UConvexVolume()
{
}

//
//	UConvexVolume::Serialize
//	(Stock 0x103830a0 with the face/edge serializers 0x10382e80 / 0x10382d20, compared (rev1): same.)
//

void UConvexVolume::Serialize(FArchive& Ar)
{
	guard(UConvexVolume::Serialize);

	Super::Serialize(Ar);

	Ar	<< Faces
		<< Edges
		<< BoundingBox;

	unguard;
}
