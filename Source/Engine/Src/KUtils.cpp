/*============================================================================
	Karma Integration Support
    
    - MeMemory/MeMessage glue
    - Debug line drawing
============================================================================*/

#include "EnginePrivate.h"

#ifdef WITH_KARMA

#include "MeStream.h"
#include "MeAssetDBXMLIO.h"




// (Retail: the section name is never set - the stock function is empty - so the allocations below carry an empty
// tag. Stock 0x10359c70, folded with other empty functions.)
void MEAPI KSetSecName(TCHAR* name)
{
}

/* ******************** MEMORY HANDLERS **************************** */

void* MEAPI KMemCreate(size_t bytes)
{
    guardSlow(KMemCreate);
    return appMalloc(bytes, KGData->SectionName);
    unguardSlow;
}

void MEAPI KMemDestroy(void *const block)
{
    guardSlow(KMemDestroy);
    appFree(block);
    unguardSlow;
}

void* MEAPI KMemResize(void *const block, size_t bytes)
{
    guardSlow(KMemResize);
    return appRealloc(block, bytes, KGData->SectionName);
    unguardSlow;
}

void* MEAPI KMemCreateZeroed(size_t bytes)
{
    guardSlow(KMemCreateZeroed);
    size_t i;
    BYTE* mem = (BYTE*)appMalloc(bytes, KGData->SectionName);
    for(i=0; i<bytes; i++)
        mem[i] = BYTE(0);
    return (void*)mem;
    unguardSlow;
}

/* ******************** POOL HANDLERS **************************** */

// (The toolkit's malloc pool, as Epic copied it into the engine: stock 0x10357560 to 0x10357660. KInitGameKarma
// gives these to the library, with the library's own MePoolMallocGetUsed for the count in use.)

void MEAPI KPoolMallocReset(MePool* u)
{
    MeWarning(1,"%s\n","MePoolMallocReset() not implemented");
}

void MEAPI KPoolMallocInit(MePool* u, int poolSize, int structSize, int alignment)
{
    struct MePoolMalloc *const pool = &u->u.malloc;

    u->t = MePoolMALLOC;
    pool->usedStructs = 0;
    pool->poolSize = poolSize;
    pool->structSize = structSize;
    pool->alignment = alignment;
}

void MEAPI KPoolMallocDestroy(MePool* u)
{
	struct MePoolMalloc *const pool = &u->u.malloc;

    if (pool->usedStructs != 0)
        MeFatalError(0,"MePoolMallocDestroy(): %d structs still allocated", pool->usedStructs);
}

void* MEAPI KPoolMallocGetStruct(MePool* u)
{
	struct MePoolMalloc *const pool = &u->u.malloc;

    void * p;
	if(pool->alignment == 0)
		p = MeMemoryAPI.create(pool->structSize);
	else
		p = MeMemoryAPI.createAligned(pool->structSize, pool->alignment);

	if (p == 0)
		return 0;

	pool->usedStructs++;

	return p;
}

void MEAPI KPoolMallocPutStruct(MePool* u, void* s)
{
    struct MePoolMalloc *const pool = &u->u.malloc;

    if (pool->usedStructs == 0)
        MeWarning(0, "%s\n","MePoolMallocPutStruct: Putting structure back "
            "into pool 0x%08x with no allocated structs.",(long) pool);

    if (s != 0)
    {
		if(pool->alignment == 0)
			MeMemoryAPI.destroy(s);
		else
			MeMemoryAPI.destroyAligned(s);

        if (pool->usedStructs > 0)
          --pool->usedStructs;
    }
}

int MEAPI KPoolMallocGetUnused(MePool* u)
{
    const struct MePoolMalloc *const pool = &u->u.malloc;
    return pool->poolSize - pool->usedStructs;
}

/* ******************** MESSAGE HANDLERS **************************** */

// The library's messages go to the log (stock 0x10357670)...
void MEAPI KDebugShow(const int level,const char *const string)
{
    guard(KDebugShow);
    TCHAR tmp[MeMAXMESSAGE];
    appSprintf(tmp, TEXT("%hs"), string);
    debugf(tmp);
    unguard;
}

// ...and its fatal errors stop the game (stock 0x10357720).
void MEAPI KErrorShow(const int level,const char *const string)
{
    guard(KErrorShow);
    TCHAR tmp[MeMAXMESSAGE];
    appSprintf(tmp, TEXT("%hs"), string);
    GError->Logf(tmp);
    unguard;
}

// One handler for all four kinds of message: "(Karma): " in front, the final newline off, and on to the info
// channel's show function. (Stock 0x103577d0.)
void MEAPI KMessageHandler(const int level, const char *const format,va_list ap)
{
    guard(KMessageHandler);
    char message[MeMAXMESSAGE];
    char *tmp, *karmaString = "(Karma): ";

    if (level > MeInfoLevel)
        return;

    strncpy(message, karmaString, sizeof message);
    tmp = message + strlen(karmaString);
    (void) vsprintf(tmp,format,ap);
    tmp = message + strlen(message) - 1; /* Knock off final character (if its a newline) */
    if(*tmp == '\n')
        *tmp = '\0';

    (*MeInfoShow)(level,message);
    unguard;
}


/* ******************** MATHS / CONVERSION **************************** */




void ENGINE_API KU2MEPosition(MeVector3 mv, const FVector fv)
{
    guardSlow(KU2MEPosition);
    mv[0] = K_U2MEScale * fv.X;
    mv[1] = K_U2MEScale * fv.Y;
    mv[2] = K_U2MEScale * fv.Z;
    unguardSlow;
}

void ENGINE_API KME2UPosition(FVector* fv, const MeVector3 mv)
{
    guardSlow(KME2UPosition);
    fv->X = K_ME2UScale * mv[0];
    fv->Y = K_ME2UScale * mv[1];
    fv->Z = K_ME2UScale * mv[2];
    unguardSlow;
}

void ENGINE_API KU2MEVecCopy(MeVector3 out, const FVector in)
{
    guardSlow(KU2MEVecCopy);
    out[0] = in.X;
    out[1] = in.Y;
    out[2] = in.Z;
    unguardSlow;
}

void ENGINE_API KME2UVecCopy(FVector* out, const MeVector3 in)
{
    guardSlow(KME2UVecCopy);
    out->X = in[0];
    out->Y = in[1];
    out->Z = in[2];
    unguardSlow;
}

void ENGINE_API KME2UMatrixCopy(FMatrix* out, MeMatrix4 in)
{
    guardSlow(KME2UVecCopy);
	
	out->M[0][0] = in[0][0];
	out->M[0][1] = in[0][1];
	out->M[0][2] = in[0][2];
	out->M[0][3] = in[0][3];

	out->M[1][0] = in[1][0];
	out->M[1][1] = in[1][1];
	out->M[1][2] = in[1][2];
	out->M[1][3] = in[1][3];

	out->M[2][0] = in[2][0];
	out->M[2][1] = in[2][1];
	out->M[2][2] = in[2][2];
	out->M[2][3] = in[2][3];

	out->M[3][0] = in[3][0];
	out->M[3][1] = in[3][1];
	out->M[3][2] = in[3][2];
	out->M[3][3] = in[3][3];

    unguardSlow;
}

void ENGINE_API KU2MEMatrixCopy(MeMatrix4 out, FMatrix* in)
{
    guardSlow(KME2UVecCopy);
	
	out[0][0] = in->M[0][0];
	out[0][1] = in->M[0][1];
	out[0][2] = in->M[0][2];
	out[0][3] = in->M[0][3];

	out[1][0] = in->M[1][0];
	out[1][1] = in->M[1][1];
	out[1][2] = in->M[1][2];
	out[1][3] = in->M[1][3];

	out[2][0] = in->M[2][0];
	out[2][1] = in->M[2][1];
	out[2][2] = in->M[2][2];
	out[2][3] = in->M[2][3];

	out[3][0] = in->M[3][0];
	out[3][1] = in->M[3][1];
	out[3][2] = in->M[3][2];
	out[3][3] = in->M[3][3];

    unguardSlow;
}



/********************* OTHER... *****************************/

// Starting at this actor - 'walk' to every other actor connected by a KConstraint,
// setting eaches JoinedTag to be the same.
// This function is recursive. If calling externally - always use newTag==1.


/* Debug line-drawing - Takes lines in MathEngine scale!! Color components between 0 and 1. */
// (Retail: the lines are kept in the level - ULevel::KDebugLines, which KGData points at - and drawn and emptied by
// the level's scene node. Stock 0x10357b60.)
void MEAPI KLineDraw(MeVector3 start, MeVector3 end, MeReal r, MeReal g, MeReal b)
{
    guard(KLineDraw);

	if(!KGData->DebugLines)
        return;

	KGData->DebugLines->Starts.AddItem( K_ME2UScale * FVector(start[0], start[1], start[2]) );
	KGData->DebugLines->Ends.AddItem( K_ME2UScale * FVector(end[0], end[1], end[2]) );
	KGData->DebugLines->Colors.AddItem( FColor(255*r, 255*g, 255*b) );

    unguard;
}



/* For creating joints, find the nearest body in this actor and return it. */

// Karma-related console command handling (stock 0x103579b0)
UBOOL MEAPI KExecCommand(const TCHAR* Cmd, FOutputDevice* Ar)
{
    if( ParseCommand( &Cmd, TEXT("KDRAW")))
    {
		if(!KGData)
		{
			Ar->Log(TEXT("Cannot execute Karma debugging options (No KGData).") );
			return 0;
		}

        if(ParseCommand( &Cmd, TEXT("COLLISION")))
            KGData->DebugDrawOpt = KGData->DebugDrawOpt ^ KDRAW_Collision;
        else if(ParseCommand( &Cmd, TEXT("CONTACTS")))
            KGData->DebugDrawOpt = KGData->DebugDrawOpt ^ KDRAW_Contacts;
        else if(ParseCommand( &Cmd, TEXT("JOINTS")))
            KGData->DebugDrawOpt = KGData->DebugDrawOpt ^ (KDRAW_Axis | KDRAW_Limits);
        else if(ParseCommand( &Cmd, TEXT("TRIANGLES")))
            KGData->DebugDrawOpt = KGData->DebugDrawOpt ^ KDRAW_Triangles;
        else if(ParseCommand( &Cmd, TEXT("COM")))
            KGData->DebugDrawOpt = KGData->DebugDrawOpt ^ KDRAW_COM;
        else if(ParseCommand( &Cmd, TEXT("ORIGIN")))
            KGData->DebugDrawOpt = KGData->DebugDrawOpt ^ KDRAW_Origin;
		else
            return 0;

        Ar->Log(TEXT("Karma debugging option recognized") );
        return 1;
    }
    else if( ParseCommand( &Cmd, TEXT("KSTEP")))
    {
		if(!KGData)
		{
			Ar->Log(TEXT("Cannot execute Karma debugging options (No KGData).") );
			return 0;
		}

        KGData->bDoTick = !KGData->bDoTick;
        return 1;
    }
    else if( ParseCommand( &Cmd, TEXT("KSTOP")))
    {
		if(!KGData)
		{
			Ar->Log(TEXT("Cannot execute Karma debugging options (No KGData).") );
			return 0;
		}

        KGData->bAutoEvolve = !KGData->bAutoEvolve;
        return 1;
    }

    return 0;
}

// Safe to pass in NULL

// Safe to pass in NULL

// Utility for drawing all constraints and bodies in the world.
// This is done outside the physics function, so that it can be viewed even if game is paused.

// Turn off (Term) any AKConstraints attached to this body.

/* ******************************************************************** */


// Create an McdGeometry (at the correct scale) from this static mesh.
// 'name' is really just for debugging
// The order of creation MUST be the same in order for KBoneNameFromElementIndex to work!!



/* *********************************************************************** */
/* *********************************************************************** */
/* *********************** MODELTOHULLS  ********************************* */
/* *********************************************************************** */
/* *********************************************************************** */

#define LOCAL_EPS (0.01f)

static void AddVertexIfNotPresent(TArray<FVector> &vertices, FVector &newVertex)
{
	guard(AddVertexIfNotPresent);

	UBOOL isPresent = 0;

	for(INT i=0; i<vertices.Num() && !isPresent; i++)
	{
		FLOAT diffSqr = (newVertex - vertices(i)).SizeSquared();
		if(diffSqr < LOCAL_EPS * LOCAL_EPS)
			isPresent = 1;
	}

	if(!isPresent)
		vertices.AddItem(newVertex);

	unguard;
}


// Worker function for traversing collision mode/blocking volumes BSP.
// At each node, we record, the plane at this node, and carry on traversing.
// We are interested in 'inside' ie solid leafs.

// Function to create a set of convex geometries from a UModel.
// Replaces any convex elements already in the FKAggregateGeom.
// Create it around the model origin, and applies the UNreal->Karma scaling.

// Utility to update the mass properties.

// Copy mass properties to the clipboard. Useful form when manually doing stuff using KarmaParamsRBFull.

/* ************************* ASSET DB  *********************************** */
/* Create a MeFile and fill it from directory */




/* ******************* CUSTOM MASS PROPS ******************* */






#endif // WITH_KARMA

/*-----------------------------------------------------------------------------
	Retail only.
-----------------------------------------------------------------------------*/

#ifdef WITH_KARMA
// The convex hull of a static mesh's vertices, as points: Karma makes the hull (in a framework of its own, made
// and ended here), and every vertex of its polygons is kept once. (Stock 0x10357de0, with AddVertexIfNotPresent
// 0x10357ce0.)
void ENGINE_API KMakeConvexHull( TArray<FVector>& OutPoints, TArray<FStaticMeshVertex>& InVertices )
{
	guard(MakeConvexHull);

	McdFrameworkID Framework = McdInit( 0, 1, 1, 1.f );
	McdConvexMeshRegisterType( Framework );
	McdConvexMeshPrimitivesRegisterInteractions( Framework );
	McdConvexMeshConvexMeshRegisterInteraction( Framework );

	MeVector3* Points = (MeVector3*)appAlloca( InVertices.Num() * sizeof(MeVector3) );
	for( INT i=0; i<InVertices.Num(); i++ )
		MeVector3Set( Points[i], InVertices(i).Position.X, InVertices(i).Position.Y, InVertices(i).Position.Z );

	McdConvexMeshID Hull = (McdConvexMeshID)McdConvexMeshCreateHull( Framework, Points, InVertices.Num(), 0 );
	for( INT p=0; p<McdConvexMeshGetPolygonCount(Hull); p++ )
		for( INT v=0; v<McdConvexMeshGetPolygonVertexCount(Hull,p); v++ )
		{
			const MeReal* Vertex = McdConvexMeshGetPolygonVertexPtr( Hull, p, v );
			FVector Point( Vertex[0], Vertex[1], Vertex[2] );
			AddVertexIfNotPresent( OutPoints, Point );
		}

	McdTerm( Framework );

	unguard;
}
#endif

#if defined(WITH_KARMA) && !U2_STOCK_ABI
//
// McdSpaceDestroy for the recovered Karma, whose CxSmallSort table has the deleting destructor in both destructor
// slots: CxSmallSort::Delete then frees the space twice (operator delete, then MeMemoryAPI.destroy). While the
// table is so, the second free is skipped; a table with two destructors is used as it is.
//
static void* GKSpaceBeingDestroyed = NULL;
static void MEAPI KMemDestroyButSpace( void* const Block )
{
	if( Block != GKSpaceBeingDestroyed )
		KMemDestroy( Block );
}
void MEAPI KSpaceDestroy( McdSpaceID Space )
{
	guard(KSpaceDestroy);
	void** Table = Space ? *(void***)Space : NULL;
	if( Table && Table[0] == Table[1] && MeMemoryAPI.destroy == KMemDestroy )
	{
		GKSpaceBeingDestroyed = Space;
		MeMemoryAPI.destroy = KMemDestroyButSpace;
		McdSpaceDestroy( Space );
		MeMemoryAPI.destroy = KMemDestroy;
		GKSpaceBeingDestroyed = NULL;
	}
	else
		McdSpaceDestroy( Space );
	unguard;
}
#endif
