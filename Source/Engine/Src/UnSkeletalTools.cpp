/*=============================================================================
	UnSkeletalTools.cpp: the retail Unreal II's skeletal mesh and animation
	tools (import and digestion for the editor). Legacy in the retail game
	(see UnSkeletalMesh.cpp); XMP's tools work on its LOD models, which the
	retail mesh has not, and are gone. The stock functions are not ported.
=============================================================================*/

#include "EnginePrivate.h"

// !!NOT PORTED: stock 0x104359a0, 619 bytes.
void USkeletalMesh::CalculateNormals( TArray<FVector>& Normals, UBOOL Displace )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMesh::CalculateNormals") );
}

// !!NOT PORTED: stock address not found by name.
void USkeletalMesh::NormalizeInfluences()
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMesh::NormalizeInfluences") );
}

// !!NOT PORTED: stock 0x10432760, 337 bytes.
UBOOL USkeletalMesh::SetAttachAlias( FName TagName, FName BoneName, FCoords& AdjustCoords )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMesh::SetAttachAlias") );
	return 0;
}

// !!NOT PORTED: stock 0x1042f120, 142 bytes.
void USkeletalMesh::FlipFaces()
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMesh::FlipFaces") );
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
