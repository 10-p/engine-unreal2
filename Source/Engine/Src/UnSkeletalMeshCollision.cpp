/*=============================================================================
	UnSkeletalMeshCollision.cpp: collision with the retail Unreal II's skeletal
	mesh. Legacy in the retail game (see UnSkeletalMesh.cpp). XMP's per-bone
	collision boxes and spheres are not in the retail mesh; a ragdoll's bones
	are traced through their Karma models.
=============================================================================*/

#include "EnginePrivate.h"

// (Stock 0x10430b70.) A zero-extent trace against a ragdoll's bone models (the Karma SDK's line segment tests);
// anything else is the primitive's. Build 829's: no model update before the test, and a miss leaves KLastTraceHit.
UBOOL USkeletalMesh::LineCheck( FCheckResult &Result,AActor* Owner,FVector End,FVector Start,FVector Extent,DWORD ExtraNodeFlags, DWORD TraceFlags )
{
	if( Extent != FVector(0,0,0) || (Owner->Physics != PHYS_KarmaRagDoll) )
		return UPrimitive::LineCheck( Result, Owner, End, Start, Extent, ExtraNodeFlags, TraceFlags );

	USkeletalMeshInstance* inst = Cast<USkeletalMeshInstance>( MeshGetInstance(Owner) );
	if( !inst )
		return 1;

	MeVector3 meStart, meEnd;
	KU2MEPosition( meStart, Start );
	KU2MEPosition( meEnd, End );

	McdLineSegIntersectResult overallRes;
	overallRes.distance = MEINFINITY;
	INT hitBone = -1;

	for( INT kbIdx=0; kbIdx<inst->KSkelModels.Num(); kbIdx++ )
	{
		McdModelID model = inst->KSkelModels(kbIdx);
		if( model )
		{
			McdLineSegIntersectResult localRes;
			McdLineSegIntersectFnPtr lifn = McdGeometryGetLineSegIntersectFnPtr( McdModelGetGeometry(model) );
			if( lifn && (*lifn)(model, meStart, meEnd, &localRes) )
			{
				// If this is the nearest hit, use it.
				if( hitBone == -1 || localRes.distance < overallRes.distance )
				{
					overallRes = localRes;
					hitBone = kbIdx;
				}
			}
		}
	}

	if( hitBone != -1 ) // We hit something - construct result.
	{
		KME2UPosition( &Result.Location, overallRes.position );

		Result.Normal.X = overallRes.normal[0];
		Result.Normal.Y = overallRes.normal[1];
		Result.Normal.Z = overallRes.normal[2];

		Result.Primitive = this;

		MeVector3 line;
		MeVector3Subtract( line, meEnd, meStart );
		MeReal length = MeVector3Magnitude( line );
		Result.Time = overallRes.distance / length;

		Result.Item  = hitBone;
		Result.Actor = Owner;

		inst->KLastTraceHit = hitBone;
		return 0;
	}
	return 1;
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
