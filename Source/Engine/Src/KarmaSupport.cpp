/*============================================================================
	Karma Integration Support
    
    - PerContact/PerPair Callbacks
    - Game/Level/Actor/Constraint Init/Term
============================================================================*/

#include "EnginePrivate.h"

#ifdef WITH_KARMA

/* Global data */
ENGINE_API KarmaGlobals* KGData = 0;

const int K_collisionGeometryTypesMaxCount = 3;
const int K_collisionGroupsMaxCount = 1;
const int K_materialsMaxCount = 2;
const int K_bridgeModelPairBufferSize = 1024;

#define ME_UNIT_LENGTH	((MeReal)0.95) // 0.95
#define ME_UNIT_MASS	((MeReal)0.95) // 0.95
#define ME_GAMMA_PERSEC ((MeReal)6) // 6
#define ME_EPSILON		((MeReal)0.001) // 0.001
#define ME_PENOFFSET	((MeReal)0.015) // 0.015
#define ME_PENSCALE		((MeReal)1.0) // 1
#define ME_CONTACTSOFT	((MeReal)0.01) // 0.005

// Try and make the effect of both slip and box friction the same.
#define ME_FRICTIONSCALE ((MeReal)0.5)
#define ME_MAX_TIMESTEP  ((MeReal)0.04)

// If the timestep goes above this, start double-ticking bDoubleTickRate actors
#define ME_DO_DOUBLETICK_TIMESTEP	((MeReal)0.025)
//#define ME_DO_DOUBLETICK_TIMESTEP	((MeReal)0.0)

#define ME_MAX_PENETRATION ((MeReal)0.1)


/********************* BODY ENABLE/DISABLE CALLBACKS **********************/

// Currently these only deal with single-model karma actors (ie not ragdolls).





// Straight add or remove from the 

/********************* COPIED FROM TOOLKIT ***********************/

#define TM_STACK_SIZE 1000
#define MAX_ENTRY_COUNT 1000
#define CONTACT_BUFFER_SIZE 1000
#define MAX_PAIR_COUNT 1000
#define AGGREGATE_ARRAY_COUNT 16
#define AGGREGATE_ARRAY_SIZE 800 // 128
#define ATOMIC_ARRAY_SIZE 1024



/********************* CONTACTS ***********************/
// Do we always assume world geometry (blocking volumes etc.) have friction of 1.
#define WORLD_FRICTION_ONE (1)

/* Called for all contacts. */

/* Called for pairs of contacts. */

/********************** INIT/TERM *************************/


/*	This destroys the model, and the geometry if nothing else needs it. 
    Will also try to shutdown if bKGShutdownPending and no models/geometry left. */

/*  Add dynamics to an Actor.
    Should call KInitActorCollision first. */

/*  Remove dynamics from an Actor (leaving just collision). */

// Cleanup all McdGeometry currently in this StaticMesh. Must be called before the StaticMesh is destroyed.




/*  Create the McdModel for an actor.
	If makeNull == true, create a 'null' geometry that wont collide with anything.
	For things with StaticMeshes with Karma collision props, use that.
	For Pawns without static meshes, use a cylinder.
	For anything else - just its bounding box. 

	This function assumes that the Actor has a KarmaParamsCollision (or child) */

/* Remove _all_ existing dynamics & collision from this Actor. */

/*  Initialise collision/constraint/skeleton for an Actor. 
    Dynamics is done inside AActor::physKarma */
    


/* Terminate all dynamics and collision for an Actor. */



/*  Initialise Karma for a level.
    theFramework needs to be valid for this to work. */


/* Destroy all dynamics/collision from this level (including from actors). */




/* Called once at startup - stuff that persists during entire game. */

/* 
    Cleanup on exit. 
    This function is 'safe' because it will do nothing if the game is not shutting down,
    or there are still any geometries/models around.
*/

/* ********************* */

// 'newBlock' indicates if this Actor should have Karma collision now.
// Doesn't look at bBlockKarma.

#endif // WITH_KARMA

/*-----------------------------------------------------------------------------
	The retail game's Karma support.

	The retail Engine.dll has Legend's own, earlier Karma integration (build
	829): a dynamics world, a collision space (McdSpace, not XMP's farfield),
	a bridge and one triangle-list model for the level, made by KInitLevelKarma
	and stepped by KTickLevelKarma, with Golem ragdolls as its only users
	(ULegendMeshInstance's "KarmaSetup" and GolemKarmaEventSink). XMP's functions
	of this file are gone; these are the stock ones:

		KInitGameKarma		0x10358bc0		KTermGameKarma		0x10358f00
		KInitLevelKarma		0x10359420		KTermLevelKarma		0x103597f0
		KTickLevelKarma		0x103589f0
		KActorActorPerContactCB 0x103588f0	KActorWorldPerContactCB 0x103590f0

	Karma itself is the SDK's library, linked, and called by name. Four of the
	toolkit's functions exist a second time in the stock Engine.dll, compiled
	from the toolkit's source with the engine's guard around them (the engine's
	"copied from toolkit" section: McdBatchIntersectBucket 0x10358110,
	McdBatchIntersectEach 0x103583e0, MstHandleCollisions 0x10358530,
	MstBridgeUpdateContacts 0x10358800, within a few bytes of the library's own
	sizes; ConvertCollisionContact and createContactGroup beside them are
	byte for byte the library's). They are not written again here: the level's
	step calls the library's MstBridgeUpdateContacts.
-----------------------------------------------------------------------------*/

#ifdef WITH_KARMA

// What the stock code does with a contact's speed (exec variables).
EXECVAR( FLOAT, ImpactThreshold, 1000.f );			// faster than this, a pawn gets the KImpact event
EXECVAR( FLOAT, BounceThreshold, 2000.f );			// the speed at which a contact has its model's full restitution
EXECVAR( FLOAT, PenetrationThreshold, 0.2f );		// a contact is never deeper than this for the solver

// What a Karma model of a Golem ragdoll carries as its user data (the word at 0x74 of the McdModel): the
// skeleton node it stands for, a restitution and the actor. The Golem Karma code makes these (UnLegendMesh.cpp);
// the level's own model has none.
struct FKarmaModelData
{
	GLM::REntNode*	Node;
	FLOAT			Restitution;
	AActor*			Actor;
};

//
// Contacts between two ragdoll models: only between two bones of one actor that are not parent and child.
// (Stock 0x103588f0.)
//
static MeBool MEAPI KActorActorPerContactCB( McdIntersectResult* result, McdContact* colC, MdtContactID dynC )
{
	guard(KActorActorPerContactCB);

	McdModelID m1, m2;
	McdModelPairGetModels( result->pair, &m1, &m2 );
	FKarmaModelData* d1 = (FKarmaModelData*)McdModelGetUserData( m1 );
	FKarmaModelData* d2 = (FKarmaModelData*)McdModelGetUserData( m2 );
	if( !d1 && !d2 )
		return 0;

	AActor* a1 = d1 ? d1->Actor : NULL;
	AActor* a2 = d2 ? d2->Actor : NULL;
	if( a1 == a2 )
	{
		GLM::REntNode* p1 = (d1 && d1->Node) ? d1->Node->TreeGetParent() : NULL;
		GLM::REntNode* p2 = (d2 && d2->Node) ? d2->Node->TreeGetParent() : NULL;
		// (The stock code reads both nodes here without a test: with one model's data missing it would fault.)
		if( (d1 ? d1->Node : NULL) != p2 && (d2 ? d2->Node : NULL) != p1 )
			return 1;
	}
	return 0;

	unguard;
}

//
// Contacts between a ragdoll model and the level: the faster the hit, the more it bounces; a fast hit tells
// the pawn (KImpact); the depth is capped. (Stock 0x103590f0.)
//
static MeBool MEAPI KActorWorldPerContactCB( McdIntersectResult* result, McdContact* colC, MdtContactID dynC )
{
	guard(KActorWorldPerContactCB);

	McdModelID m1, m2;
	McdModelPairGetModels( result->pair, &m1, &m2 );
	FKarmaModelData* d1 = (FKarmaModelData*)McdModelGetUserData( m1 );
	FKarmaModelData* d2 = (FKarmaModelData*)McdModelGetUserData( m2 );
	if( !d1 && !d2 )
		return 0;
	AActor* a1 = d1 ? d1->Actor : NULL;
	AActor* a2 = d2 ? d2->Actor : NULL;

	MeVector3 normal;
	MdtContactGetNormal( dynC, normal );
	if( appSqrt( normal[0]*normal[0] + normal[1]*normal[1] + normal[2]*normal[2] ) < 0.0001 )
		return 0;
	FVector Normal( normal[0], normal[1], normal[2] );

	MeVector3 pos;
	MdtContactGetPosition( dynC, pos );
	FVector Position;
	KME2UPosition( &Position, pos );

	// How fast the two bodies meet at the contact.
	MeVector3 v1, v2 = { 0, 0, 0 }, rel;
	MdtBodyID b1 = MdtConstraintGetBody( MdtContactQuaConstraint(dynC), 0 );
	MdtBodyID b2 = MdtConstraintGetBody( MdtContactQuaConstraint(dynC), 1 );
	MdtBodyGetVelocityAtPoint( b1, pos, v1 );
	if( b2 )
		MdtBodyGetVelocityAtPoint( b2, pos, v2 );
	MeVector3Subtract( rel, v2, v1 );
	FVector ImpactVel;
	KME2UPosition( &ImpactVel, rel );

	MdtContactParamsID Params = MdtContactGetParams( dynC );
	FLOAT Restitution = d1 ? d1->Restitution : d2->Restitution;
	MdtContactParamsSetRestitution( Params, Restitution * 0.01f * (ImpactVel.Size() / BounceThreshold) );

	if( ImpactVel.Size() > ImpactThreshold )
	{
		if( a1 && a1->IsA(APawn::StaticClass()) && a1->IsProbing(ENGINE_KImpact) )
			a1->eventKImpact( NULL, Position, ImpactVel, Normal );
		if( a2 && a2->IsA(APawn::StaticClass()) && a2->IsProbing(ENGINE_KImpact) )
			a2->eventKImpact( NULL, Position, ImpactVel, Normal );
	}

	MdtContactSetPenetration( dynC, Min<FLOAT>( MdtContactGetPenetration(dynC), PenetrationThreshold ) );
	return 1;

	unguard;
}

//
// The game's Karma: the framework that lives as long as the game. (Stock 0x10358bc0.)
//
void MEAPI KInitGameKarma()
{
	guard(KInitGameKarma);

	if( GIsEditor )
	{
		debugf( TEXT("(Karma): Not Initialising Karma In Editor.") );
		return;
	}
	if( KGData )
	{
		debugf( TEXT("(Karma): KInitGameKarma: Already Initialised!") );
		return;
	}
	debugf( TEXT("(Karma): Beginning Karma for game.") );
	KGData = (KarmaGlobals*)appMalloc( sizeof(KarmaGlobals), TEXT("KarmaGlobals") );
	appMemset( KGData, 0, sizeof(KarmaGlobals) );
	KGData->bAutoEvolve = 1;
	KGData->bDoTick = 1;

	KSetSecName( TEXT("KARMA: SET HANDLERS") );

	/* Route memory allocation through Unreal memory allocator */
	MeMemoryAPI.create =		&KMemCreate;
	MeMemoryAPI.destroy =		&KMemDestroy;
	MeMemoryAPI.resize =		&KMemResize;
	MeMemoryAPI.createZeroed =	&KMemCreateZeroed;

	/* Don't use fixed size pools - use malloc instead. */
	MePoolAPI.init =			&KPoolMallocInit;
	MePoolAPI.destroy =			&KPoolMallocDestroy;
	MePoolAPI.deset =			&KPoolMallocReset;
	MePoolAPI.getStruct =		&KPoolMallocGetStruct;
	MePoolAPI.putStruct =		&KPoolMallocPutStruct;
	MePoolAPI.getUsed =			MePoolMallocAPI.getUsed;	// (stock: the library's own function, 0x10495db0)
	MePoolAPI.getUnused =		&KPoolMallocGetUnused;

	/* Route messages through Unreal logging */
	// (Stock 0x104d9990 to 0x104d9a70: eight of MeMessage.obj's ten setters, in the object's order; the two for
	// the log channel are not linked in. Fatal errors alone go to GError.)
	MeSetInfoShow( KDebugShow );
	MeSetWarningShow( KDebugShow );
	MeSetFatalErrorShow( KErrorShow );
	MeSetDebugShow( KDebugShow );

	MeSetInfoHandler( KMessageHandler );
	MeSetWarningHandler( KMessageHandler );
	MeSetFatalErrorHandler( KMessageHandler );
	MeSetDebugHandler( KMessageHandler );

	KSetSecName( TEXT("KARMA: MCDINIT") );

	// Most stuff lives with a ULevel - but we need this to keep McdGeometry across levels.
	KGData->Framework = McdInit( 3, 400, 600, 1.f );
	McdPrimitivesRegisterTypes( KGData->Framework );
	McdPrimitivesRegisterInteractions( KGData->Framework );
	McdAggregateRegisterType( KGData->Framework );				// (stock 0x10492d90: McdAggregate.obj's first linked function)
	McdAggregateRegisterInteractions( KGData->Framework );
	McdConvexMeshRegisterType( KGData->Framework );				// (stock 0x104aed80: in McdConvexMesh.obj before MeBoundingSphereCalc2)
	McdConvexMeshPrimitivesRegisterInteractions( KGData->Framework );
	McdConvexMeshConvexMeshRegisterInteraction( KGData->Framework );
	McdNullRegisterType( KGData->Framework );					// (stock 0x10495670: by its place beside McdNull.obj's functions and XMP's code)

	KSetSecName( TEXT("KARMA: MEFILE") );
	KSetSecName( TEXT("KARMA: POST INIT GAME") );

	unguard;
}

//
// Cleanup on exit: does nothing unless a shutdown is pending. (Stock 0x10358f00.)
//
void ENGINE_API KTermGameKarma()
{
	guard(KTermGameKarma);

	if( KGData && KGData->bShutdownPending )
	{
		debugf( TEXT("(Karma): Ending Karma for game.") );
		if( KGData->GeomMan )
		{
			debugf( TEXT("(Karma): Destroying Geometry Manager.") );
			McdGMDestroy( KGData->GeomMan );	// (stock 0x104dae30: not in the name table; the SDK's function for it)
			KGData->GeomMan = NULL;
		}
		if( KGData->AssetDB )
		{
			debugf( TEXT("(Karma): Destroying Asset Database.") );
			MeAssetDBDestroy( KGData->AssetDB );
			KGData->AssetDB = NULL;
		}
		if( KGData->Framework )
		{
			debugf( TEXT("(Karma): Destroying Framework.") );
			McdTerm( KGData->Framework );
			KGData->Framework = NULL;
		}
		appFree( KGData );
		KGData = NULL;
	}

	unguard;
}

//
// A level's Karma: the dynamics world, the collision space, the bridge between them and one triangle-list
// model for the level's own geometry. (Stock 0x10359420.)
//
void MEAPI KInitLevelKarma( ULevel* level )
{
	guard(KInitLevelKarma);

	if( KGData && !GIsEditor && !level->KWorld && KGData->Framework )
	{
		debugf( TEXT("(Karma): Initializing Karma for Level.") );

		KSetSecName( TEXT("KARMA: MCDSPACE") );
		// (The stock passes the SDK's variable at 0x105ca8c8, whose value is 7: McdAllAxes.)
		level->KSpace = McdSpaceAxisSortCreate( KGData->Framework, McdAllAxes, 400, 1200 );

		KSetSecName( TEXT("KARMA: MDTWORLD") );
		level->KWorld = MdtWorldCreate( 1, 1, 1.f, 1.f );
		MdtWorldSetAutoDisable( level->KWorld, 1 );
		MdtWorldSetEpsilon( level->KWorld, 0.001f );
		MdtWorldSetAutoDisableVelocityThreshold( level->KWorld, 0.08f );
		MdtWorldSetAutoDisableAccelerationThreshold( level->KWorld, 0.5f );
		MdtWorldSetAutoDisableAngularVelocityThreshold( level->KWorld, 0.004f );
		MdtWorldSetAutoDisableAngularAccelerationThreshold( level->KWorld, 0.3f );

		KSetSecName( TEXT("KARMA: MSTBRIDGE") );
		level->KBridge = MstBridgeCreate( KGData->Framework, 2 );
		MstBridgeSetModelPairBufferSize( level->KBridge, 1200 );
		MstSetWorldHandlers( level->KWorld );

		// The level's geometry: triangles handed out on demand, in a box of +-524288.
		KSetSecName( TEXT("KARMA: TRILIST") );
		MeVector3 Min = { -524288.f, -524288.f, -524288.f }, Max = { 524288.f, 524288.f, 524288.f };
		McdGeometryID TriList = McdTriangleListCreate( KGData->Framework, Min, Max, KTRILIST_SIZE, KTriListGenerator );	// (stock 0x10498d60: the function of McdTriangleList.obj before McdTriangleListSetBoundingBox)
		McdTriangleListSetUserData( TriList, level );
		static MeMatrix4 LevelTM;	// (stock: the matrix at 0x105f02f0, made the identity here)
		MeMatrix4TMMakeIdentity( LevelTM );
		level->KLevelModel = McdModelCreate( TriList );
		McdModelSetMaterial( level->KLevelModel, 1 );
		McdModelSetTransformPtr( level->KLevelModel, LevelTM );
		McdSpaceInsertModel( level->KSpace, level->KLevelModel );	// (stock 0x10495ff0: in McdSpace.obj's order, between McdSpaceIsChanging and McdSpaceUpdateModel)
		McdSpaceUpdateModel( level->KLevelModel );
		McdSpaceFreezeModel( level->KLevelModel );
		McdModelSetUserData( level->KLevelModel, NULL );	// (stock: the model's word at 0x74, inline)

		McdRequest* Request = McdFrameworkGetDefaultRequestPtr( KGData->Framework );
		Request->faceNormalsFirst = 1;	// (the request's two words, in the SDK header's order: contactMaxCount, faceNormalsFirst)
		Request->contactMaxCount = 10;

		// Contacts between two actors (material 0 with 0), and between an actor and the level (0 with 1), both with the
		// normal-force friction model (stock 0x103596a8 and 0x103596e7 pass 1).
		MstBridgeSetPerContactCB( level->KBridge, 0, 0, KActorActorPerContactCB );
		MdtContactParamsID Params = MstBridgeGetContactParams( level->KBridge, 0, 0 );
		MdtContactParamsSetType( Params, MdtContactTypeFrictionZero );
		MdtContactParamsSetFrictionModel( Params, MdtFrictionModelNormalForce );
		MdtContactParamsSetFrictionCoeffecient( Params, 0.5f );
		MstBridgeSetPerContactCB( level->KBridge, 0, 1, KActorWorldPerContactCB );
		Params = MstBridgeGetContactParams( level->KBridge, 0, 1 );
		MdtContactParamsSetType( Params, MdtContactTypeFriction2D );
		MdtContactParamsSetFrictionModel( Params, MdtFrictionModelNormalForce );
		MdtContactParamsSetFrictionCoeffecient( Params, 0.5f );
		MdtContactParamsSetRestitution( Params, 0.25f );

		KSetSecName( TEXT("KARMA: POST INIT LEVEL") );
	}

	unguard;
}

//
// (Stock 0x103597f0.)
//
void MEAPI KTermLevelKarma( ULevel* level )
{
	guard(KTermLevelKarma);

	if( KGData && level->KWorld && level->KSpace && level->KBridge )
	{
		debugf( TEXT("(Karma): Terminating Karma for Level.") );

		// Every Golem mesh that is a ragdoll gives up its Karma state first: its channels are reset, it is
		// animated once more (a millionth of a second), its script processes are refreshed, and whatever its
		// entity's channels still run is ended.
		guard(DePhysAllActors);
		for( TObjectIterator<ULegendMeshInstance> It; It; ++It )
		{
			GLM::REntEntity* Entity = It->GetEntity( 1 );
			if( Entity && GlmEntityCall<void*,const char*>( Entity, 0x94, "KarmaState" ) )
			{
				DWORD Channels = It->AgentGetChannelCount();
				for( DWORD i=0; i<Channels; i++ )
					It->AgentResetChannel( i );
				It->UpdateAnimation( 0.000001f );
				It->RefreshScriptProcesses( 7 );
				if( GlmEntityCall<void*,const char*>( Entity, 0x94, "KarmaState" ) )
				{
					DWORD EntityChannels = GlmEntityCall<DWORD>( Entity, 0x34 );
					for( DWORD i=0; i<EntityChannels; i++ )
						for( DWORD Which=0; Which<2; Which++ )
						{
							void* Process = Entity->EntityGetChannelProcess( i, Which );
							if( Process )
							{
								GlmEntityCall<void>( Process, 0 );
								GlmEntityCall<void,DWORD,void*,DWORD>( Entity, 0x38, i, NULL, Which );
							}
						}
				}
				check((GlmEntityCall<void*,const char*>( Entity, 0x94, "KarmaState" ))==NULL);	// (stock: Entity->EntityGetPropertyNamed("KarmaState")==NULL)
			}
		}
		unguard;

		if( level->KLevelModel )
		{
			McdSpaceRemoveModel( level->KLevelModel );
			MstBridgeUpdateTransitions( level->KBridge, level->KSpace, level->KWorld );
			McdGeometryID Geometry = McdModelGetGeometry( level->KLevelModel );
			McdModelDestroy( level->KLevelModel );
			level->KLevelModel = NULL;
			McdGeometryDestroy( Geometry );
		}
		if( level->KBridge )
		{
			MstBridgeDestroy( level->KBridge );
			level->KBridge = NULL;
		}
		if( level->KSpace )
		{
			McdSpaceDestroy( level->KSpace );
			level->KSpace = NULL;
		}
		if( level->KWorld )
		{
			MdtWorldDestroy( level->KWorld );
			level->KWorld = NULL;
		}
		KTermGameKarma();
	}

	unguard;
}

//
// One step of the level's Karma. (Stock 0x103589f0.)
//
void MEAPI KTickLevelKarma( ULevel* level, FLOAT DeltaSeconds )
{
	guard(KTickLevelKarma);

	if( KGData && level->KWorld )
	{
		if( KGData->bAutoEvolve )
			KGData->bDoTick = 1;
		KGData->DebugLines = &level->KDebugLines;

		// A fixed step when stepping by hand, the frame's time otherwise, 0.05 at most.
		FLOAT TimeStep;
		if( !KGData->bAutoEvolve )
			TimeStep = 0.03f;
		else
			TimeStep = DeltaSeconds < 0.05f ? DeltaSeconds : 0.05f;

		FLOAT Gamma = TimeStep * 10.f;
		if( Gamma >= 0.5f )
			Gamma = 0.5f;
		else if( Gamma < 0.f )
			Gamma = 0.f;
		MdtWorldSetGamma( level->KWorld, Gamma );
		KGData->TimeStep = TimeStep;

		FStats* Stats = GRetailStats;
		DWORD Cycles = appCycles();
		McdSpaceUpdateAll( level->KSpace );
		Stats->Karma_CollisionFarCycles = appCycles() - Cycles;

		Cycles = appCycles();
		// (The library's function: the stock Engine.dll calls its own guarded copy of it, see the top of this part.)
		MstBridgeUpdateContacts( level->KBridge, level->KSpace, level->KWorld );
		Stats->Karma_CollisionNearCycles = appCycles() - Cycles;

		if( KGData->bDoTick )
		{
			KSetSecName( TEXT("KARMA: WORLDSTEP") );
			Cycles = appCycles();
			MdtWorldStep( level->KWorld, TimeStep );
			Stats->Karma_DynamicsCycles = appCycles() - Cycles;
			KSetSecName( TEXT("KARMA: POST WORLDSTEP") );
		}
	}

	unguard;
}

#endif // WITH_KARMA
