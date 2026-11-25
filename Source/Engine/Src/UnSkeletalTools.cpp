/*=============================================================================
	UnSkeletalTools.cpp: the retail Unreal II's skeletal mesh tools. Legacy in
	the retail game (see UnSkeletalMesh.cpp). Build 829 has no LOD models and
	no import or digestion code in the Engine; these are the mesh functions
	that remain, written from the stock Engine.dll (where they lie among the
	skeletal mesh code: CalculateNormals next to the skinning, FlipFaces and
	SetAttachAlias among the instance's functions).
=============================================================================*/

#include "EnginePrivate.h"

// (Stock 0x104359a0.) Per-point normals from the faces (area weighted); with Displace the points moved along them,
// which is what the software skinning uses (USkeletalMesh::NormalPoints).
void USkeletalMesh::CalculateNormals( TArray<FVector>& Normals, UBOOL Displace )
{
	guard(USkeletalMesh::CalculateNormals);

	// Already filled?
	if( Normals.Num() )
		return;

	TArray<FVector> TempNormals;
	TempNormals.AddZeroed( Points.Num() );

	// Go over triangles and create face normals (in 'actor' space) by using dot products and accumulate them into the vertices.
	for( INT i=0; i<Faces.Num(); i++ )
	{
		INT V[3]; // Vertex indices.
		for( INT v=0; v<3; v++ )
			V[v] = Wedges(Faces(i).iWedge[v]).iVertex;

		FVector FaceNormal = (Points(V[0])-Points(V[1])) ^ (Points(V[2])-Points(V[0]));

		// Don't normalize at this point - the surface of the triangle is factored in due to the cross product and
		// lends appropriate bias to the normal.
		TempNormals(V[0]) += FaceNormal;
		TempNormals(V[1]) += FaceNormal;
		TempNormals(V[2]) += FaceNormal;
	}

	Normals.Add( Points.Num() );

	// Store normalized per-vertex normal.
	for( INT i=0; i<Normals.Num(); i++ )
	{
		FVector NewNormal = TempNormals(i) / appSqrt( TempNormals(i).SizeSquared() + 0.001f );
		// Store displaced point when software-skinning.
		if( Displace )
			NewNormal = ( NewNormal * 1.0f ) + Points(i);
		Normals(i) = NewNormal;
	}

	unguard;
}

// (Stock 0x10439a10: an empty function, one with many other empty ones.)
void USkeletalMesh::NormalizeInfluences()
{
}

// (Stock 0x10432760.) Add to or replace in the list of bone aliases.
UBOOL USkeletalMesh::SetAttachAlias( FName TagName, FName BoneName, FCoords& AdjustCoords )
{
	guard(USkeletalMesh::SetAttachAlias);
	if( (TagName != NAME_None) && (BoneName != NAME_None) )
	{
		INT TagNum = TagAliases.Num();
		INT TagNewIdx = TagAliases.AddUniqueItem( TagName );
		if( TagNum == TagAliases.Num() ) // No change -> replace item.
		{
			if( (TagCoords.Num() == TagAliases.Num()) && (TagNames.Num() == TagAliases.Num()) )
			{
				TagNames(TagNewIdx)  = BoneName;
				TagCoords(TagNewIdx) = AdjustCoords;
			}
		}
		else
		{
			// Add.
			TagNames.AddItem( BoneName );
			TagCoords.AddItem( AdjustCoords );
		}
		return 1;
	}
	return 0;
	unguard;
}

// (Stock 0x1042f120.) Physique flipping ('bones') doesn't always correctly flip the faces - so do it here
// specifically if needed.
void USkeletalMesh::FlipFaces()
{
	guard(USkeletalMesh::FlipFaces);
	for( INT i=0; i<Faces.Num(); i++ )
	{
		// Change handedness on faces.
		_WORD Wedge0 = Faces(i).iWedge[0];
		Faces(i).iWedge[0] = Faces(i).iWedge[1];
		Faces(i).iWedge[1] = Wedge0;
	}
	debugf( TEXT("Flipping all faces for model %s"), GetName() );
	unguard;
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
