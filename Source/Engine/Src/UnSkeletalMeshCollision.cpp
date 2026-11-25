/*=============================================================================
	UnSkeletalMeshCollision.cpp: collision with the retail Unreal II's skeletal
	mesh. Legacy in the retail game (see UnSkeletalMesh.cpp). XMP's per-bone
	collision boxes and spheres are not in the retail mesh.
=============================================================================*/

#include "EnginePrivate.h"

// !!NOT PORTED: stock 0x10430b70, 657 bytes.
UBOOL USkeletalMesh::LineCheck( FCheckResult &Result,AActor* Owner,FVector End,FVector Start,FVector Extent,DWORD ExtraNodeFlags, DWORD TraceFlags )
{
	RETAIL_NOT_PORTED( TEXT("USkeletalMesh::LineCheck") );
	return 1;
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
