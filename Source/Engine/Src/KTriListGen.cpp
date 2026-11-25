/*============================================================================
	Karma Integration Support

    - TriList BSP/Terrain/StaticMesh query

	The retail Unreal II's version (Legend's Karma integration of build 829),
	written from the stock Engine.dll. The level is one Karma triangle-list
	model; when a ragdoll's model comes near it, Karma calls KTriListGenerator
	for the level's triangles inside a sphere, and gets them straight into its
	own list: terrain, level BSP, blocking volumes and static meshes. Later
	engines (XMP's source) keep a list per actor and tag every triangle with
	its material; the retail game does neither.
============================================================================*/

#include "EnginePrivate.h"

#ifdef WITH_KARMA

// Which kinds of geometry the generator hands to Karma (exec variables, all on).
EXECVAR( UBOOL, KarmaUseTerrain, 1 );
EXECVAR( UBOOL, KarmaUseBSP, 1 );
EXECVAR( UBOOL, KarmaUseSM, 1 );

// The actor whose brush or static mesh is being added: its triangles are moved to the world. (Stock 0x105f01e0.)
static AActor* GKTriListActor = NULL;

// The static mesh being added: world to its space and back, and the query's box in its space.
// (Stock 0x105f01e8, 0x105f0228 and 0x105f0268.)
static FMatrix GKWorldToLocal, GKLocalToWorld;
static FBox GKLocalBox;

// Logs the collision tree of every static mesh that is added, while it is set (nothing in the stock DLL sets
// it; the generator clears it. Stock 0x105f02d8.)
static UBOOL GKDumpStaticMeshes = 0;

/*********************** TRI LIST GENERATOR *********************/

/*  Gets the offset in the vertex_memory of a vertex at position
    (lx, ly) within region. */
#define GET_VERT(lx, ly) ((lx) + ((ly)*spanX))

/*  Add all visible tris in region to trilist. (Stock 0x103564d0.) */
void MEAPI KAddHeightmapTriangles(ATerrainInfo* t, INT min[2], INT max[2], McdUserTriangle* triangles)
{
    guard(KAddHeightmapTriangles);
    /* Defines how me make 2 triangles out of a heightfield square.
       First/second triangle, vertex1/2/3, dx/dy */
    static int normalOrder[2][3][2] =
    {
        {{0, 0}, {1, 1}, {0, 1}},
        {{0, 0}, {1, 0}, {1, 1}}
    };
    static int turnedOrder[2][3][2] =
    {
        {{0, 0}, {1, 0}, {0, 1}},
        {{1, 0}, {1, 1}, {0, 1}}
    };
    KarmaTriListData* triData = &KGData->TriListData;
    INT ix, iy, k, m, vert_count = 0, tri_count = 0;

    /* First, copy all vertices into vertex_memory */
    for(iy=min[1]; iy<=max[1]; iy++)
    {
        for(ix=min[0]; ix<=max[0]; ix++)
        {
            KU2MEPosition(triData->vertex_memory[triData->num_vert+vert_count],
                t->Vertices(t->GetGlobalVertex(ix, iy)));
            vert_count++;
        }
    }

    /* Number of vertices in X and Y directions. */
    INT spanX = max[0] - min[0] + 1;
    INT spanY = max[1] - min[1] + 1;

    /* Then make each triangle. */
    for(iy=0; iy<spanY-1; iy++)
    {
        for(ix=0; ix<spanX-1; ix++)
        {
            /* Check if this sqare is 'visible' */
            if(t->GetQuadVisibilityBitmap(min[0]+ix, min[1]+iy))
            {
                /* [ix,iy] now points at bottom left-hand corner of possible square (2 triangles). */
                for(k=0; k<2; k++)
                {
                    McdUserTriangle *tri = &(triangles[triData->num_tri + tri_count]);
                    MeBool turn = t->GetEdgeTurnBitmap(min[0]+ix, min[1]+iy);

                    for(m=0; m<3; m++)
                    {
                        INT vOffset;

                        if(turn)
                            vOffset = GET_VERT(ix + turnedOrder[k][m][0], iy + turnedOrder[k][m][1]);
                        else
                            vOffset = GET_VERT(ix + normalOrder[k][m][0], iy + normalOrder[k][m][1]);

                        tri->vertices[m] = &(triData->vertex_memory[triData->num_vert+vOffset]);
                    }

                    /* Calculate Normal -- Must be related to vertices / edges using RH rule */
                    MeVector3 edge1, edge2;

                    MeVector3Subtract(edge1, *(tri->vertices[1]), *(tri->vertices[0]));
                    MeVector3Subtract(edge2, *(tri->vertices[2]), *(tri->vertices[1]));

                    int nix = triData->num_norm + tri_count;

                    MeVector3Cross(triData->normal_memory[nix], edge1, edge2);
                    MeVector3Normalize(triData->normal_memory[nix]);

                    tri->normal = (&triData->normal_memory[nix]);

                    tri_count++;

                    tri->flags = kMcdTriangleUseSmallestPenetration;
                    tri->triangleData.ptr = NULL;
                } /* for k (each triangle) */
            } /* if visible */
        } /* for ix */
    } /* for iy */

    triData->num_tri += tri_count;
    triData->num_norm += tri_count;
    triData->num_vert += vert_count;
    unguard;
}

// (Stock 0x103559d0.)
static UBOOL MEAPI KSphereCheck(const FSphere* s1, const FSphere* s2)
{
    FVector delta = *s2 - *s1;
    if(delta.SizeSquared() < (s1->W + s2->W) * (s1->W + s2->W))
        return 1;
    else
        return 0;
}

/* Traverse BSP tree (iterate/recurse) adding relevant tris. For a volume's or a static mesh's own model
   (GKTriListActor) the model is moved to the world first. (Stock 0x10355a30.) */
void MEAPI KAddBSPTriangles(UModel* model, INT iNode, const FSphere* Sphere, McdUserTriangle* triangles)
{
    guard(KAddBSPTriangles);
    KarmaTriListData* triData = &KGData->TriListData;
	do
	{
		FBspNode* Node   = &model->Nodes( iNode );

		FCoords  Coords;
		FCoords* ToWorld = NULL;
		if( GKTriListActor )
		{
			Coords  = GKTriListActor->ToWorld();
			ToWorld = &Coords;
		}

		FLOAT Dist = ToWorld ? Node->Plane.TransformPlaneByOrtho(*ToWorld).PlaneDot(*Sphere) : Node->Plane.PlaneDot(*Sphere);

		if( Dist < -Sphere->W ) /* Entirely behind plane */
			iNode = Node->iBack;
		else if(Dist > Sphere->W) /* Entirely in front of plane */
            iNode = Node->iFront;
        else /* Overlapping plane - add all coplanar polys.. */
        {
            INT iPNode = iNode;
            while(iPNode != INDEX_NONE)
            {
                FBspNode* PNode = &model->Nodes( iPNode );
    			FBspSurf* Surf = &model->Surfs(PNode->iSurf);

                int i, fVert = PNode->iVertPool;

                FSphere Bound = ToWorld
					? FSphere( PNode->ExclusiveSphereBound.TransformPointBy(*ToWorld), PNode->ExclusiveSphereBound.W )
					: PNode->ExclusiveSphereBound;
                UBOOL overlap = KSphereCheck(Sphere, &Bound);

                if(overlap && PNode->NumVertices > 0 && !(Surf->PolyFlags & PF_NotSolid)) /* If there are any triangles to add. */
                {
                    /* Add Vertices */
                    for(i=0; i<PNode->NumVertices; i++)
                    {
						FVector uPoint = model->Points(model->Verts(fVert+i).pVertex);
						if( ToWorld )
							uPoint = uPoint.TransformPointBy(*ToWorld);

                        KU2MEPosition(triData->vertex_memory[triData->num_vert+i],
                            uPoint);
                    }

                    /* Add Normal */
                    FPlane Plane = ToWorld ? PNode->Plane.TransformPlaneByOrtho(*ToWorld) : PNode->Plane;
                    triData->normal_memory[triData->num_norm][0] = Plane.X;
                    triData->normal_memory[triData->num_norm][1] = Plane.Y;
                    triData->normal_memory[triData->num_norm][2] = Plane.Z;

                    /* Add Triangles (as a fan about first vertex) */
                    for(i=0; i<PNode->NumVertices-2; i++)
                    {
                        McdUserTriangle *tri = &(triangles[triData->num_tri+i]);

                        tri->normal = &triData->normal_memory[triData->num_norm];

                        tri->vertices[0] = &(triData->vertex_memory[triData->num_vert+0]);
                        tri->vertices[1] = &(triData->vertex_memory[triData->num_vert+i+1]);
                        tri->vertices[2] = &(triData->vertex_memory[triData->num_vert+i+2]);

                        // We only want 'edge' contacts for interior edges of the polygon.
                        tri->flags = (McdTriangleFlags)(kMcdTriangleUseSmallestPenetration | kMcdTriangleUseEdge1);

                        if(i == 0)
                            tri->flags = (McdTriangleFlags)(tri->flags | kMcdTriangleUseEdge0);

                        // (Never true inside this loop, in the stock code as in Epic's.)
                        if(i == PNode->NumVertices-2)
                            tri->flags = (McdTriangleFlags)(tri->flags | kMcdTriangleUseEdge2);

                        tri->triangleData.ptr = NULL;
                    }

                    triData->num_tri += PNode->NumVertices-2;
                    triData->num_vert += PNode->NumVertices;
                    triData->num_norm += 1;
                }
                iPNode = PNode->iPlane;
            }

			if( Node->iBack != INDEX_NONE )
			    KAddBSPTriangles(model, Node->iBack, Sphere, triangles);
			iNode = Node->iFront;
		}
	}
	while(iNode != INDEX_NONE);
    unguard;
}

// Logs a static mesh's collision tree. (Stock 0x10355ec0.)
static void KDumpStaticMesh( UStaticMesh* mesh )
{
	debugf( TEXT("SM %s"), mesh->GetFullName() );
	for( INT i=0; i<mesh->CollisionNodes.Num(); i++ )
	{
		FStaticMeshCollisionNode& Node = mesh->CollisionNodes(i);
		debugf( TEXT("Node %d: Tri %d, Back %d, Front %d, Coplanar %d"), i, Node.TriangleIndex, Node.ChildIndices[0], Node.ChildIndices[1], Node.CoplanarIndex );
	}
	for( INT i=0; i<mesh->CollisionTriangles.Num(); i++ )
	{
		FStaticMeshCollisionTriangle& Tri = mesh->CollisionTriangles(i);
		debugf( TEXT("Tri %d: V(%d, %d, %d), N(%.3f, %.3f, %.3f)"), i, Tri.VertexIndices[0], Tri.VertexIndices[1], Tri.VertexIndices[2], Tri.Plane.X, Tri.Plane.Y, Tri.Plane.Z );
	}
}

/* Traverse a static mesh's collision tree adding relevant tris: the mesh's triangles whose boxes touch the
   query's box (GKLocalBox, in the mesh's space), moved to the world (GKLocalToWorld). Stops when Karma's list is
   nearly full. (Stock 0x10355fc0.) */
void MEAPI KAddStaticMeshTriangles(UStaticMesh* mesh, INT iNode, const FSphere* Sphere, McdUserTriangle* triangles)
{
    guard(KAddStaticMeshTriangles);
    KarmaTriListData* triData = &KGData->TriListData;
	while( iNode != INDEX_NONE )
	{
		FStaticMeshCollisionNode* Node = &mesh->CollisionNodes( iNode );
		if( !Node->BoundingBox.Intersect( GKLocalBox ) )
			return;

		// (As the stock code has it: the distance is in the mesh's space, the radius in the world's.)
		FStaticMeshCollisionTriangle* Triangle = &mesh->CollisionTriangles( Node->TriangleIndex );
		FLOAT Dist = Triangle->Plane.PlaneDot( GKWorldToLocal.TransformFVector( *Sphere ) );

		if( Dist < -Sphere->W ) /* Entirely behind plane */
			iNode = Node->ChildIndices[0];
		else if( Dist > Sphere->W ) /* Entirely in front of plane */
			iNode = Node->ChildIndices[1];
		else /* Overlapping plane - add all coplanar triangles.. */
		{
			guard(OverlappingPlane);
			INT iCNode = iNode;
			while( iCNode != INDEX_NONE )
			{
				FStaticMeshCollisionNode* CNode = &mesh->CollisionNodes( iCNode );
				FStaticMeshCollisionTriangle* CTriangle = &mesh->CollisionTriangles( CNode->TriangleIndex );
				if( CNode->BoundingBox.Intersect( GKLocalBox ) )
				{
					guard(AddTriangle);

					/* Add Vertices, the other way round */
					for( INT i=0; i<3; i++ )
					{
						FVector uPoint = GKLocalToWorld.TransformFVector( mesh->VertexStream.Vertices( CTriangle->VertexIndices[2-i] ).Position );
						KU2MEPosition( triData->vertex_memory[triData->num_vert+i], uPoint );
					}

					/* Add Normal */
					FPlane Plane = CTriangle->Plane.TransformPlaneByOrtho( GKLocalToWorld );
					Plane /= Plane.Size();
					triData->normal_memory[triData->num_norm][0] = Plane.X;
					triData->normal_memory[triData->num_norm][1] = Plane.Y;
					triData->normal_memory[triData->num_norm][2] = Plane.Z;

					McdUserTriangle *tri = &(triangles[triData->num_tri]);
					tri->normal = &triData->normal_memory[triData->num_norm];
					tri->vertices[0] = &(triData->vertex_memory[triData->num_vert+0]);
					tri->vertices[1] = &(triData->vertex_memory[triData->num_vert+1]);
					tri->flags = (McdTriangleFlags)(kMcdTriangleUseEdge0 | kMcdTriangleUseEdge1 | kMcdTriangleUseEdge2 | kMcdTriangleUseSmallestPenetration);
					tri->triangleData.ptr = NULL;
					tri->vertices[2] = &(triData->vertex_memory[triData->num_vert+2]);

					triData->num_tri += 1;
					triData->num_vert += 3;
					triData->num_norm += 1;
					if( triData->num_tri >= KTRILIST_SIZE-1 )
						return;

					unguard;
				}
				iCNode = CNode->CoplanarIndex;
			}
			unguard;

			if( Node->ChildIndices[0] != INDEX_NONE )
			{
				KAddStaticMeshTriangles( mesh, Node->ChildIndices[0], Sphere, triangles );
				if( triData->num_tri >= KTRILIST_SIZE-1 )
					return;
			}
			iNode = Node->ChildIndices[1];
		}
	}
    unguard;
}

/* Fill in Karma's list with 'relevant' triangles (stock 0x10356850) */
int MEAPI KTriListGenerator(McdModelPair* modelTriListPair,
							McdUserTriangle *triangles,
							MeVector3 pos,
							MeReal radius,
							int maxTriangles)
{
    guard(KTriListGenerator);

    /* Transform sphere from ME scale to Unreal scale */
    FVector fpos = FVector(0, 0, 0);
    KME2UPosition(&fpos, pos);

    FSphere sphere = FSphere(fpos, K_ME2UScale * radius);

	// Get the userdata from the triangle-list geometry, which is the level in question.
	McdModelID m1, m2;
	McdModelPairGetModels(modelTriListPair, &m1, &m2);
	McdGeometryID geom1 = McdModelGetGeometry(m1);
	McdGeometryID geom2 = McdModelGetGeometry(m2);

    ULevel* level = 0;
	if(McdGeometryGetTypeId(geom1) == kMcdGeometryTypeTriangleList)
		level = (ULevel*)(McdTriangleListGetUserData(geom1));
	else
	{
		if(McdGeometryGetTypeId(geom2) != kMcdGeometryTypeTriangleList)
			appErrorf(TEXT("(Karma:) Trilist Generator With No Trilist Geometry."));
		level = (ULevel*)(McdTriangleListGetUserData(geom2));
	}
	if( !level )
		return 0;

	KarmaTriListData* triData = &(KGData->TriListData);
	triData->num_tri = 0;
    triData->num_norm = 0;
    triData->num_vert = 0;

    /* ***** TERRAIN TRIANGLES ***** */
    guard(AddTerrain);
    for( INT z=0; z<64 && KarmaUseTerrain; z++ )
    {
        AZoneInfo* Z = level->GetZoneActor(z);
        if(Z && Z->bTerrainZone)
        {
            for(INT t=0; t<Z->Terrains.Num(); t++)
            {
                ATerrainInfo* tInfo = Z->Terrains(t);
                INT min[2], max[2];

                FVector hPos = sphere.TransformPointBy(tInfo->ToHeightmap);

                MeReal rangeX = fabs((sphere.W)/tInfo->TerrainScale.X);
                MeReal rangeY = fabs((sphere.W)/tInfo->TerrainScale.Y);

                min[0] = MeCLAMP(appFloor(hPos[0] - rangeX), 0, tInfo->HeightmapX-1);
                max[0] = MeCLAMP(appCeil(hPos[0] + rangeX), 0, tInfo->HeightmapX-1);

                min[1] = MeCLAMP(appFloor(hPos[1] - rangeY), 0, tInfo->HeightmapY-1);
                max[1] = MeCLAMP(appCeil(hPos[1] + rangeY), 0, tInfo->HeightmapY-1);

                /* If there are some triangles under this object, add to list. */
                if((max[0] > min[0]) || (max[1] > min[1]))
                {
                    KAddHeightmapTriangles(tInfo, min, max, triangles);
                }
            }
        }
    }
    unguard;
    INT TerrainTris = triData->num_tri;

    /* ***** BSP TRIANGLES: the level's, then the blocking volumes' ***** */
    if( KarmaUseBSP )
        KAddBSPTriangles(level->Model, 0, &sphere, triangles);

    for( INT i=0; i<level->Actors.Num() && KarmaUseBSP && triData->num_tri<KTRILIST_SIZE-1; i++ )
    {
        AActor* Actor = level->Actors(i);
        if( Actor && Actor->IsA(AVolume::StaticClass()) && (Actor->bBlockActors || Actor->bBlockPlayers) )
        {
            GKTriListActor = Actor;
            KAddBSPTriangles(Actor->Brush, 0, &sphere, triangles);
            GKTriListActor = NULL;
        }
    }
    INT BSPTris = triData->num_tri;

    /* ***** STATIC-MESH TRIANGLES ***** */
    if( KarmaUseSM && level->Hash )
    {
        // Query to find all actors we are overlapping.
        FVector bMin = FVector(sphere.X - sphere.W, sphere.Y - sphere.W, sphere.Z - sphere.W);
        FVector bMax = FVector(sphere.X + sphere.W, sphere.Y + sphere.W, sphere.Z + sphere.W);
        FBox box = FBox(bMin, bMax);

        FMemMark Mark(GMem);
        for( FCheckResult* result = level->Hash->ActorRadiusCheck(GMem, sphere, sphere.W, 0);
             result && triData->num_tri<KTRILIST_SIZE-1; result=result->GetNext() )
        {
            AActor* nearActor = result->Actor;
            if( !nearActor
            ||  !nearActor->bBlockNonZeroExtentTraces
            ||  !(nearActor->bBlockActors || nearActor->bBlockPlayers)
            ||  !nearActor->StaticMesh
            ||  nearActor->DrawType != DT_StaticMesh )
                continue;
            UStaticMesh* mesh = nearActor->StaticMesh;

            // A mesh with a simple collision model gives that model's polygons...
            if( mesh->CollisionModel )
            {
                GKTriListActor = nearActor;
                KAddBSPTriangles(mesh->CollisionModel, 0, &sphere, triangles);
                GKTriListActor = NULL;
                continue;
            }

            // ...any other its own triangles.
            if( mesh->CollisionNodes.Num() )
            {
                if( GKDumpStaticMeshes )
                    KDumpStaticMesh( mesh );

                // (The stock code takes the two matrices from the static mesh collision's cache entry for this actor
                // and mesh - its helper 0x104418b0, which UnStaticMeshCollision.cpp keeps to itself here - and
                // unlocks the entry afterwards. They are the actor's.)
                GKWorldToLocal = nearActor->WorldToLocal();
                GKLocalToWorld = nearActor->LocalToWorld();

                // The mesh's sphere against the query's, in the mesh's space.
                FSphere meshSphere( mesh->BoundingBox.GetCenter(), mesh->BoundingBox.GetExtent().Size() );
                FVector localCentre = GKWorldToLocal.TransformFVector( sphere );
                FVector localEdge   = GKWorldToLocal.TransformFVector( sphere + FVector(sphere.W,0,0) );
                FSphere localSphere( localCentre, (localEdge - localCentre).Size() );
                if( KSphereCheck( &meshSphere, &localSphere ) )
                {
                    GKLocalBox = box.TransformBy( GKWorldToLocal );
                    if( mesh->BoundingBox.Intersect( GKLocalBox ) )
                    {
                        GKTriListActor = nearActor;
                        KAddStaticMeshTriangles( mesh, 0, &sphere, triangles );
                        GKTriListActor = NULL;
                    }
                }
            }
        }
        GKDumpStaticMeshes = 0;
        Mark.Pop();
    }

    /* debug drawing: terrain red, BSP green, static meshes blue */
    if(KGData->DebugDrawOpt & KDRAW_Triangles)
    {
        INT AllTris = triData->num_tri;
        for(INT t=0; t<triData->num_tri; t++)
        {
            McdUserTriangle *tri = &(triangles[t]);

            MeReal r, g, b;
            if( t < TerrainTris )
                { r = 0.9f; g = 0; b = 0; }
            else if( t < BSPTris )
                { r = 0; g = 0.9f; b = 0; }
            else
                { r = g = (t < AllTris ? 0.f : 0.9f); b = 0.9f; }

            KLineDraw(*(tri->vertices[0]), *(tri->vertices[1]), r, g, b);
            KLineDraw(*(tri->vertices[1]), *(tri->vertices[2]), r, g, b);
            KLineDraw(*(tri->vertices[2]), *(tri->vertices[0]), r, g, b);
        }
    }

    return triData->num_tri;

    unguard;
}

#endif // WITH_KARMA
