/*=============================================================================
	GlmRagdoll.cpp: Golem's Karma ragdolls (part 5 of the rewrite): the
	properties, the ragdoll's state, the driver and impulse abilities, and
	Golem's own Karma world (for an entity that has no "KarmaSetup"), written
	from the stock GlmLib.dll (range 10148000-10158000); each function names
	the stock function it is. Declarations: GlmRagdoll.h.

	Karma is MathEngine's SDK and is not written here: the hybrid build calls
	the stock DLL's copy by address (the SDK names of the addresses:
	analysis/karma/GlmLib.dll.karma-names.txt; the few the matcher did not
	name were placed by the order of the functions in the SDK's objects), the
	final build the SDK's libraries.
=============================================================================*/

#include "GlmScriptsPrivate.h"
#if !GLM_HYBRID
#include "Mdt.h"
#include "Mcd.h"
#include "McdPrimitives.h"
#include "Mst.h"
#endif

namespace GLM
{

/*-----------------------------------------------------------------------------
	Karma, as this module calls it (stdcall; the handles as void*).
-----------------------------------------------------------------------------*/

#if GLM_HYBRID
	#define KARMA_FN(Ret,Name,Address,Params,Args) \
		static inline Ret Karma##Name Params { return ((Ret (__stdcall*) Params)GlmStock( Address )) Args; }
#else
	#define KARMA_FN(Ret,Name,Address,Params,Args) \
		static inline Ret Karma##Name Params { return ((Ret (__stdcall*) Params)&Name) Args; }
#endif

KARMA_FN( void*, MdtWorldCreate, 0x101ca7a0, (int MaxBodies, int MaxConstraints, float LinearScale, float AngularScale), (MaxBodies, MaxConstraints, LinearScale, AngularScale) )
KARMA_FN( void, MdtWorldDestroy, 0x101ca900, (void* World), (World) )
KARMA_FN( void, MdtWorldSetGravity, 0x101cae50, (void* World, float X, float Y, float Z), (World, X, Y, Z) )
KARMA_FN( void, MdtWorldStep, 0x101cafc0, (void* World, float Delta), (World, Delta) )
KARMA_FN( void, MdtContactParamsSetType, 0x101cb8f0, (void* Params, int Type), (Params, Type) )
KARMA_FN( void, MdtContactParamsSetFrictionModel, 0x101cb9e0, (void* Params, int Model), (Params, Model) )
KARMA_FN( void, MdtContactParamsSetFrictionCoeffecient, 0x101cbcf0, (void* Params, float Coefficient), (Params, Coefficient) )
KARMA_FN( void, MdtBodyDestroy, 0x101cbdf0, (void* Body), (Body) )
KARMA_FN( void, MdtBodyDisable, 0x101ccf80, (void* Body), (Body) )
KARMA_FN( void, MdtConstraintDestroy, 0x101cd940, (void* Constraint), (Constraint) )
KARMA_FN( void, MdtConstraintDisable, 0x101cda10, (void* Constraint), (Constraint) )
KARMA_FN( void*, McdInit, 0x101e98a0, (int GeoTypes, int Models, int Instances, float Scale), (GeoTypes, Models, Instances, Scale) )
KARMA_FN( void, McdTerm, 0x101e9a40, (void* Framework), (Framework) )
KARMA_FN( void, McdFrameworkDestroyAllModelsAndGeometries, 0x101e99b0, (void* Framework), (Framework) )
KARMA_FN( int, McdPrimitivesRegisterTypes, 0x101ecf70, (void* Framework), (Framework) )
KARMA_FN( int, McdPrimitivesRegisterInteractions, 0x101ecef0, (void* Framework), (Framework) )
KARMA_FN( void*, McdSpaceAxisSortCreate, 0x101e7bd0, (void* Framework, int Axes, int Objects, int Pairs), (Framework, Axes, Objects, Pairs) )
KARMA_FN( void, McdSpaceDestroy, 0x101e7c30, (void* Space), (Space) )
KARMA_FN( void, McdSpaceUpdateAll, 0x101e7df0, (void* Space), (Space) )
KARMA_FN( void, McdSpaceUpdateModel, 0x101e7d70, (void* Model), (Model) )
KARMA_FN( int, McdSpaceFreezeModel, 0x101e7d90, (void* Model), (Model) )
KARMA_FN( int, McdSpaceRemoveModel, 0x101e8230, (void* Model), (Model) )
KARMA_FN( void*, McdModelGetSpace, 0x101ea1e0, (void* Model), (Model) )
KARMA_FN( void, McdModelDestroy, 0x101ea100, (void* Model), (Model) )
KARMA_FN( void, McdGeometryDestroy, 0x101e9f20, (void* Geometry), (Geometry) )
KARMA_FN( void, McdPlaneDestroy, 0x101ed020, (void* Geometry), (Geometry) )
KARMA_FN( void*, MstBridgeCreate, 0x10205460, (void* Framework, int MaxMaterials), (Framework, MaxMaterials) )
KARMA_FN( void, MstBridgeDestroy, 0x10205500, (void* Bridge), (Bridge) )
KARMA_FN( void, MstBridgeUpdateContacts, 0x102055a0, (void* Bridge, void* Space, void* World), (Bridge, Space, World) )
KARMA_FN( void, MstBridgeUpdateTransitions, 0x10205540, (void* Bridge, void* Space, void* World), (Bridge, Space, World) )
KARMA_FN( void*, MstBridgeGetContactParams, 0x10205610, (void* Bridge, int Material1, int Material2), (Bridge, Material1, Material2) )
KARMA_FN( void, MstSetWorldHandlers, 0x10206150, (void* World), (World) )
KARMA_FN( void, McdModelSetBody, 0x10206180, (void* Model, void* Body), (Model, Body) )

/*-----------------------------------------------------------------------------
	Golem's own Karma world: shared by the ragdolls of entities the engine
	gave no "KarmaSetup", made with the first and gone with the last.
-----------------------------------------------------------------------------*/

GLM_VAR( void*, GKarmaFramework, 0x102b73c0 )		// McdFrameworkID
GLM_VAR( void*, GKarmaSpace, 0x102b73c4 )			// McdSpaceID
GLM_VAR( void*, GKarmaBridge, 0x102b73c8 )			// MstBridgeID
GLM_VAR( void*, GKarmaWorld, 0x102b73cc )			// MdtWorldID
GLM_VAR( unsigned long, GKarmaUsers, 0x102b73d0 )
GLM_VAR( int, GKarmaSortAxes, 0x10274fec )			// (name?) McdSpaceAxisSortCreate's axes (7 in the stock data: all three)

// (Stock 0x1014e130.)
static void KarmaWorldAddUser()
{
	if( !GKarmaUsers() )
	{
		GKarmaWorld() = KarmaMdtWorldCreate( 200, 200, 1.f, 1.f );
		KarmaMdtWorldSetGravity( GKarmaWorld(), 0.f, -18.81f, 0.f );
		GKarmaFramework() = KarmaMcdInit( 0x14, 200, 0, 1.f );
		KarmaMcdPrimitivesRegisterTypes( GKarmaFramework() );
		KarmaMcdPrimitivesRegisterInteractions( GKarmaFramework() );
		GKarmaSpace() = KarmaMcdSpaceAxisSortCreate( GKarmaFramework(), GKarmaSortAxes(), 200, 400 );
		GKarmaBridge() = KarmaMstBridgeCreate( GKarmaFramework(), 1 );
		KarmaMstSetWorldHandlers( GKarmaWorld() );
		void* Params = KarmaMstBridgeGetContactParams( GKarmaBridge(), 0, 0 );
		KarmaMdtContactParamsSetType( Params, 2 );
		KarmaMdtContactParamsSetFrictionModel( Params, 1 );
		KarmaMdtContactParamsSetFrictionCoeffecient( Params, 0.5f );
	}
	GKarmaUsers()++;
}
GLM_HOOK( 0x1014e130, KarmaWorldAddUser )

// (Stock 0x1014d7a0.)
static void KarmaWorldRemoveUser()
{
	if( GKarmaUsers() && --GKarmaUsers()==0 )
	{
		KarmaMstBridgeDestroy( GKarmaBridge() );
		KarmaMdtWorldDestroy( GKarmaWorld() );
		KarmaMcdSpaceDestroy( GKarmaSpace() );
		KarmaMcdFrameworkDestroyAllModelsAndGeometries( GKarmaFramework() );
		KarmaMcdTerm( GKarmaFramework() );
	}
}
GLM_HOOK( 0x1014d7a0, KarmaWorldRemoveUser )

// (Stock 0x1014d7f0.)
static void KarmaWorldStep( float Delta )
{
	KarmaMcdSpaceUpdateAll( GKarmaSpace() );
	KarmaMstBridgeUpdateContacts( GKarmaBridge(), GKarmaSpace(), GKarmaWorld() );
	KarmaMdtWorldStep( GKarmaWorld(), Delta );
}
GLM_HOOK( 0x1014d7f0, KarmaWorldStep )

/*-----------------------------------------------------------------------------
	Coordinates as Karma has them.
-----------------------------------------------------------------------------*/

// The rotation of a frame (3 rows; stock 0x1014e210).
static void KarmaCopyAxes( const VAxes3& From, VAxes3& To )
{
	To = From;
}
GLM_HOOK( 0x1014e210, KarmaCopyAxes )

// A frame as a Karma transform (4x4, rows scaled; stock 0x1014e2d0).
static void KarmaCoordsToTransform( const VCoords3& Coords, float* Transform )
{
	const float* C = (const float*)&Coords;
	Transform[0] = C[0]*C[12];	Transform[1] = C[1]*C[12];	Transform[2] = C[2]*C[12];	Transform[3] = 0.f;
	Transform[4] = C[3]*C[13];	Transform[5] = C[4]*C[13];	Transform[6] = C[5]*C[13];	Transform[7] = 0.f;
	Transform[8] = C[6]*C[14];	Transform[9] = C[7]*C[14];	Transform[10] = C[8]*C[14];	Transform[11] = 0.f;
	Transform[12] = C[9];		Transform[13] = C[10];		Transform[14] = C[11];		Transform[15] = 1.f;
}
GLM_HOOK( 0x1014e2d0, KarmaCoordsToTransform )

/*-----------------------------------------------------------------------------
	RKarmaSetupProp.
-----------------------------------------------------------------------------*/

// (Stock 0x1014ec50.)
RKarmaSetupProp::RKarmaSetupProp()
:	mOwner( 0 ), mFramework( 0 ), mSpace( 0 ), mBridge( 0 ), mWorld( 0 ), mMemoryApi( 0 ), mPoolApi( 0 ), mCallback( 0 ),
	mCallbackOwner( 0 )
{}
GLM_HOOK_SYM( 0x1014ec50, "??0RKarmaSetupProp@GLM@@QAE@XZ" )
// (Stock 0x1014ecc0.)
RKarmaSetupProp::~RKarmaSetupProp()
{}
GLM_HOOK_SYM( 0x1014ecc0, "??1RKarmaSetupProp@GLM@@UAE@XZ" )
GLM_HOOK( 0x1014ee90, FScriptDeleter<RKarmaSetupProp>::Delete )
// (Stock 0x1014e030.)
void* RKarmaSetupProp::operator new( unsigned int Size )
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RKarmaSetupProp) );
	memset( Memory, 0, sizeof(RKarmaSetupProp) );
	return Memory;
}
GLM_HOOK_SYM( 0x1014e030, "??2RKarmaSetupProp@GLM@@SAPAXI@Z" )
// (Stock 0x1014e050.)
void RKarmaSetupProp::operator delete( void* Memory )
{
	MEM_GetAlloc()->MemFree( Memory );
}
GLM_HOOK_SYM( 0x1014e050, "??3RKarmaSetupProp@GLM@@SAXPAX@Z" )
// (Stock 0x1014e070.)
unsigned long RKarmaSetupProp::StaticGetClassFlags()	{ return 0; }
// (Stock 0x1014e080.)
void RKarmaSetupProp::StaticClassInit()					{}

// (Stock 0x1014f220.)
RKarmaSetupProp* RKarmaSetupProp::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RKarmaSetupProp) );
	memset( Memory, 0, sizeof(RKarmaSetupProp) );
	return Memory ? GlmConstruct<RKarmaSetupProp>( Memory ) : 0;
}
GLM_HOOK( 0x1014f220, RKarmaSetupProp::StaticNew )

// (Stock 0x10152050.)
RClass* RKarmaSetupProp::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RClass::StaticNew();
		sClass->ClassInit( "RKarmaSetupProp", REntPropertyObject::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( REntPropertyObject::StaticGetClass(), 0 );
	}
	return sClass;
}
GLM_HOOK( 0x10152050, RKarmaSetupProp::StaticGetClass )
// (Stock 0x10152280.)
RClass* RKarmaSetupProp::GetClass()		{ return StaticGetClass(); }
GLM_HOOK_SYM( 0x10152280, "?GetClass@RKarmaSetupProp@GLM@@UAEPAVRClass@2@XZ" )

/*-----------------------------------------------------------------------------
	RKarmaImpulseProp.
-----------------------------------------------------------------------------*/

// (Stock 0x10151af0.)
RKarmaImpulseProp::RKarmaImpulseProp()
{}
GLM_HOOK_SYM( 0x10151af0, "??0RKarmaImpulseProp@GLM@@QAE@XZ" )
// (Stock 0x10151b40.)
RKarmaImpulseProp::~RKarmaImpulseProp()
{}
GLM_HOOK_SYM( 0x10151b40, "??1RKarmaImpulseProp@GLM@@UAE@XZ" )
GLM_HOOK( 0x10151c40, FScriptDeleter<RKarmaImpulseProp>::Delete )
// (Stock 0x1014e090.)
void* RKarmaImpulseProp::operator new( unsigned int Size )
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RKarmaImpulseProp) );
	memset( Memory, 0, sizeof(RKarmaImpulseProp) );
	return Memory;
}
GLM_HOOK_SYM( 0x1014e090, "??2RKarmaImpulseProp@GLM@@SAPAXI@Z" )
// (Stock 0x1014e0b0.)
void RKarmaImpulseProp::operator delete( void* Memory )
{
	MEM_GetAlloc()->MemFree( Memory );
}
GLM_HOOK_SYM( 0x1014e0b0, "??3RKarmaImpulseProp@GLM@@SAXPAX@Z" )
// (Stock 0x1014e0d0.)
unsigned long RKarmaImpulseProp::StaticGetClassFlags()	{ return 0; }
// (Stock 0x1014e0e0.)
void RKarmaImpulseProp::StaticClassInit()				{}

// (Stock 0x101520a0.)
RKarmaImpulseProp* RKarmaImpulseProp::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RKarmaImpulseProp) );
	memset( Memory, 0, sizeof(RKarmaImpulseProp) );
	return Memory ? GlmConstruct<RKarmaImpulseProp>( Memory ) : 0;
}
GLM_HOOK( 0x101520a0, RKarmaImpulseProp::StaticNew )

// (Stock 0x10152100.)
RClass* RKarmaImpulseProp::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RClass::StaticNew();
		sClass->ClassInit( "RKarmaImpulseProp", REntPropertyObject::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( REntPropertyObject::StaticGetClass(), 0 );
	}
	return sClass;
}
GLM_HOOK( 0x10152100, RKarmaImpulseProp::StaticGetClass )
// (Stock 0x10152290.)
RClass* RKarmaImpulseProp::GetClass()		{ return StaticGetClass(); }
GLM_HOOK_SYM( 0x10152290, "?GetClass@RKarmaImpulseProp@GLM@@UAEPAVRClass@2@XZ" )

// The casts the stock DLL has out of line (stock 0x10152240, 0x10152260).
static RKarmaSetupProp* KarmaCastSetup( RObject* Object )		{ return Object ? (RKarmaSetupProp*)Object->Cast( RKarmaSetupProp::StaticGetClass() ) : 0; }
static RKarmaImpulseProp* KarmaCastImpulses( RObject* Object )	{ return Object ? (RKarmaImpulseProp*)Object->Cast( RKarmaImpulseProp::StaticGetClass() ) : 0; }
GLM_HOOK( 0x10152240, KarmaCastSetup )
GLM_HOOK( 0x10152260, KarmaCastImpulses )

/*-----------------------------------------------------------------------------
	RKarmaEntityState.
-----------------------------------------------------------------------------*/

// (Stock 0x101512f0.)
RKarmaEntityState::RKarmaEntityState()
{}
GLM_HOOK_SYM( 0x101512f0, "??0RKarmaEntityState@GLM@@QAE@XZ" )
// (Stock 0x10151590: the constraints, the parts, then the object.)
RKarmaEntityState::~RKarmaEntityState()
{}
GLM_HOOK_SYM( 0x10151590, "??1RKarmaEntityState@GLM@@UAE@XZ" )
// (Stock 0x10151560: the deleting destructor; arrays of states are never deleted.)
GLM_HOOK( 0x10151560, FScriptDeleter<RKarmaEntityState>::Delete )

// (Stock 0x10151500.)
RObject* RKarmaEntityState::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RKarmaEntityState) );
	memset( Memory, 0, sizeof(RKarmaEntityState) );
	return Memory ? GlmConstruct<RKarmaEntityState>( Memory ) : 0;
}
GLM_HOOK( 0x10151500, RKarmaEntityState::StaticNew )

GLM_VAR( RClass*, GKarmaEntityStateClass, 0x102b73d4 )
// (Stock 0x10152150.)
RClass* RKarmaEntityState::StaticGetClass()
{
	if( !GKarmaEntityStateClass() )
	{
		GKarmaEntityStateClass() = RClass::StaticNew();
		GKarmaEntityStateClass()->ClassInit( "RKarmaEntityState", REntPropertyObject::StaticGetClass(), 0, StaticNew );
		GKarmaEntityStateClass()->AddInterface( REntPropertyObject::StaticGetClass(), 0 );
	}
	return GKarmaEntityStateClass();
}
GLM_HOOK( 0x10152150, RKarmaEntityState::StaticGetClass )
// (Stock 0x101522a0.)
RClass* RKarmaEntityState::GetClass()		{ return StaticGetClass(); }
GLM_HOOK_SYM( 0x101522a0, "?GetClass@RKarmaEntityState@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x10151480.)
REntEntity* RKarmaEntityState::EventGetEntity()							{ return mEntity; }
// (Stock 0x10151490.)
void* RKarmaEntityState::EventGetOwner()								{ return mCallbackOwner; }
// (Stock 0x101514a0.)
bool RKarmaEntityState::EventHasRootMotion()							{ return mHasRootMotion; }
// (Stock 0x101514b0.)
unsigned long RKarmaEntityState::EventGetConstraintCount()				{ return mConstraints.mCount; }
// (Stock 0x101514c0.)
void* RKarmaEntityState::EventGetConstraint( unsigned long Index )		{ return mConstraints.mData[Index]; }
// (Stock 0x101514d0.)
unsigned long RKarmaEntityState::EventGetBodyCount()					{ return mParts.mCount; }
// (Stock 0x101514e0.)
void* RKarmaEntityState::EventGetBody( unsigned long Index )
{
	SPart& Part = mParts.mData[Index];
	return Part.mHasBody ? Part.mBody : 0;
}
#define KARMA_EVENT_HOOK(address,name,signature) GLM_HOOK_SYM( address, "?" #name "@RKarmaEntityState@GLM@@" signature )
KARMA_EVENT_HOOK( 0x10151480, EventGetEntity, "UAEPAVREntEntity@2@XZ" )
KARMA_EVENT_HOOK( 0x10151490, EventGetOwner, "UAEPAXXZ" )
KARMA_EVENT_HOOK( 0x101514a0, EventHasRootMotion, "UAE_NXZ" )
KARMA_EVENT_HOOK( 0x101514b0, EventGetConstraintCount, "UAEKXZ" )
KARMA_EVENT_HOOK( 0x101514c0, EventGetConstraint, "UAEPAXK@Z" )
KARMA_EVENT_HOOK( 0x101514d0, EventGetBodyCount, "UAEKXZ" )
KARMA_EVENT_HOOK( 0x101514e0, EventGetBody, "UAEPAXK@Z" )

// The ragdoll taken apart: the engine told (events 4, then 5), the constraints and bodies let go of, the
// collision models taken out of the space. (Stock 0x1014e3a0.)
bool RKarmaEntityState::StateTeardown()
{
	if( mCallback )
		mCallback( 4, this );
	for( unsigned long i=0; i<mConstraints.mCount; i++ )
	{
		KarmaMdtConstraintDisable( mConstraints.mData[i] );
		KarmaMdtConstraintDestroy( mConstraints.mData[i] );
	}
	for( unsigned long i=0; i<mParts.mCount; i++ )
	{
		SPart& Part = mParts.mData[i];
		if( !Part.mHasBody )
			continue;
		KarmaMdtBodyDisable( Part.mBody );
		if( Part.mHasModel )
			KarmaMcdModelSetBody( Part.mModel, 0 );
		KarmaMdtBodyDestroy( Part.mBody );
		if( Part.mHasModel )
		{
			KarmaMcdSpaceUpdateModel( Part.mModel );
			KarmaMcdSpaceFreezeModel( Part.mModel );
		}
	}
	for( unsigned long i=0; i<mParts.mCount; i++ )
	{
		SPart& Part = mParts.mData[i];
		if( !Part.mHasModel )
			continue;
		if( KarmaMcdModelGetSpace( Part.mModel ) )
		{
			KarmaMcdSpaceRemoveModel( Part.mModel );
			KarmaMstBridgeUpdateTransitions( mBridge, mSpace, mWorld );
		}
		KarmaMcdModelDestroy( Part.mModel );
		KarmaMcdGeometryDestroy( Part.mGeometry );
	}
	if( mOwnWorld )
	{
		KarmaMcdSpaceRemoveModel( mGroundModel );
		KarmaMcdModelDestroy( mGroundModel );
		KarmaMcdPlaneDestroy( mGroundGeometry );
	}
	if( mOwnWorld )
		KarmaWorldRemoveUser();
	if( mCallback )
		mCallback( 5, this );
	return true;
}
GLM_HOOK( 0x1014e3a0, RKarmaEntityState::StateTeardown )

// The nodes of the entity from the ragdoll's parts (stock 0x1014f250, 7,931 bytes: not written yet; cdecl).
static void KarmaUpdateNodes( REntNode* Root, TDatArray<RKarmaEntityState::SPart>* Parts, VCoords3* WorldCoords, VCoords3* Coords2,
	bool Flag, float Blend, VCoords3* Origin, float X, float Y, float Z )
{
#if GLM_HYBRID
	((void (__cdecl*)( REntNode*, TDatArray<RKarmaEntityState::SPart>*, VCoords3*, VCoords3*, int, float, VCoords3*, float, float, float ))
		GlmStock( 0x1014f250 ))( Root, Parts, WorldCoords, Coords2, Flag, Blend, Origin, X, Y, Z );
#else
	GLM_NOT_PORTED( "the ragdoll's node update (0x1014f250)" );
#endif
}

KARMA_FN( void, MdtBodyAddImpulse, 0x101cd2d0, (void* Body, float X, float Y, float Z), (Body, X, Y, Z) )

// A step of the ragdoll: the engine told (event 2, then 3), the setup's frame taken again, the impulses waiting
// applied, Golem's own world stepped, the entity's nodes set from the parts (and kept no longer than the model's).
// (Stock 0x10154f00.)
bool RKarmaEntityState::StateStep( float Delta, float Blend )
{
	if( !mEntity )
		return false;
	if( mCallback )
		mCallback( 2, this );
	if( IEntProperty* Property = mEntity->EntityGetProperty( "KarmaSetup" ) )
		if( RKarmaSetupProp* Setup = KarmaCastSetup( Property->PropertyGetObject() ) )
			mWorldCoords = Setup->mWorldCoords;
	if( IEntProperty* Property = mEntity->EntityGetProperty( "KarmaImpulse" ) )
		if( RKarmaImpulseProp* Impulses = KarmaCastImpulses( Property->PropertyGetObject() ) )
		{
			for( unsigned long i=0; i<Impulses->mImpulses.mCount; i++ )
			{
				RKarmaImpulseProp::SImpulse& Impulse = Impulses->mImpulses.mData[i];
				const float* R = (const float*)&mWorldCoords.r;
				float X = Impulse.mImpulse[0], Y = Impulse.mImpulse[1], Z = Impulse.mImpulse[2];
				float World[3];
				World[0] = X*R[0] + Y*R[1] + Z*R[2];
				World[1] = Y*R[4] + Z*R[5] + X*R[3];
				World[2] = Y*R[7] + Z*R[8] + X*R[6];
				float Push[3] = { World[0], World[1], World[2] };
				REntNode* Node = mEntity->EntityGetNodeNamed( *Impulse.mNode, false );
				if( !Node || Node->NodeGetIndex()>=mParts.mCount )
					continue;
				SPart* Part = &mParts.mData[Node->NodeGetIndex()];
				// The nearest part with a body, up the hierarchy.
				while( !Part->mHasBody )
				{
					Node = Node->mParent;
					if( !Node || Node->NodeGetIndex()>=mParts.mCount )
						break;
					Part = &mParts.mData[Node->NodeGetIndex()];
				}
				if( !Part->mHasBody )
					continue;
				if( Impulse.mAdjustForMass )
				{
					Push[0] = World[0]*Part->mMass;
					Push[1] = World[1]*Part->mMass;
					Push[2] = World[2]*Part->mMass;
				}
				KarmaMdtBodyAddImpulse( Part->mBody, Push[0], Push[1], Push[2] );
			}
			Impulses->mImpulses.Remove( 0, Impulses->mImpulses.mCount );
			Impulses->mImpulses.Shrink();
		}
	if( mOwnWorld )
	{
		if( Delta>0.1f )
			Delta = 0.1f;
		KarmaWorldStep( Delta );
	}
	if( REntNode* Root = mEntity->EntityGetNode( 0, false ) )
	{
		VCoords3 Origin = mEntity->EntityGetOriginCoords();
		KarmaUpdateNodes( Root, &mParts, &mWorldCoords, &mRetailUnknownD4, mRetailUnknown110, Blend, &Origin,
			mRetailUnknown15c[0], mRetailUnknown15c[1], mRetailUnknown15c[2] );
	}
	for( unsigned long i=0; i<mEntity->EntityGetNodeCount(); i++ )
	{
		REntNode* Node = mEntity->EntityGetNode( i, false );
		if( !Node || !Node->mParent )
			continue;
		REntNode* ModelNode = mEntity->EntityGetNode( i, true );
		if( !ModelNode )
			continue;
		VCoords3 Coords = Node->NodeGetCoords( false );
		VCoords3 ModelCoords = ModelNode->NodeGetCoords( false );
		float Length = Coords.t.x*Coords.t.x + Coords.t.y*Coords.t.y + Coords.t.z*Coords.t.z;
		float ModelLength = ModelCoords.t.x*ModelCoords.t.x + ModelCoords.t.y*ModelCoords.t.y + ModelCoords.t.z*ModelCoords.t.z;
		if( Length>ModelLength )
		{
			float Scale = 1.f/sqrtf( Length );
			float Keep = sqrtf( ModelLength );
			Coords.t.x = Coords.t.x*Scale*Keep;
			Coords.t.y = Coords.t.y*Scale*Keep;
			Coords.t.z = Coords.t.z*Scale*Keep;
			Node->NodeSetCoords( Coords, false );
		}
	}
	if( mCallback )
		mCallback( 3, this );
	return true;
}
GLM_HOOK( 0x10154f00, RKarmaEntityState::StateStep )

/*-----------------------------------------------------------------------------
	AKarmaDriver and AKarmaImpulse: what the small functions of the classes
	are.
-----------------------------------------------------------------------------*/

// (Stock 0x1014eef0.)
AKarmaDriver::AKarmaDriver()
{}
// (Stock 0x1014ef10.)
AKarmaDriver::~AKarmaDriver()
{}
GLM_HOOK( 0x1014efe0, FScriptDeleter<AKarmaDriver>::Delete )
// (Stock 0x1014f040.)
AKarmaImpulse::AKarmaImpulse()
{}
// (Stock 0x1014f060.)
AKarmaImpulse::~AKarmaImpulse()
{}
GLM_HOOK( 0x1014f100, FScriptDeleter<AKarmaImpulse>::Delete )

// (Stock 0x1014d910.)
unsigned long AKarmaDriver::StaticGetClassFlags()	{ return 0; }
// (Stock 0x1014d960.)
unsigned long AKarmaImpulse::StaticGetClassFlags()	{ return 0; }

// (Stock 0x10151150: the constructor inline.)
AKarmaDriver* AKarmaDriver::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(AKarmaDriver) );
	memset( Memory, 0, sizeof(AKarmaDriver) );
	return Memory ? GlmConstruct<AKarmaDriver>( Memory ) : 0;
}
// (Stock 0x10151190.)
AKarmaImpulse* AKarmaImpulse::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(AKarmaImpulse) );
	memset( Memory, 0, sizeof(AKarmaImpulse) );
	return Memory ? GlmConstruct<AKarmaImpulse>( Memory ) : 0;
}
GLM_HOOK( 0x10151190, AKarmaImpulse::StaticNew )
GLM_HOOK_SYM( 0x1014f060, "??1AKarmaImpulse@GLM@@UAE@XZ" )
GLM_HOOK_SYM( 0x1014ef10, "??1AKarmaDriver@GLM@@UAE@XZ" )

// (Stock 0x101521a0.)
AClass* AKarmaDriver::StaticGetClass()
{
	if( !sClass )
	{
		sClass = AClass::StaticNew();
		sClass->ClassInit( "AKarmaDriver", AAbility::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( AAbility::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x101521a0, AKarmaDriver::StaticGetClass )
// (Stock 0x101553c0.)
RClass* AKarmaDriver::GetClass()		{ return StaticGetClass(); }
GLM_HOOK_SYM( 0x101553c0, "?GetClass@AKarmaDriver@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x101521f0.)
AClass* AKarmaImpulse::StaticGetClass()
{
	if( !sClass )
	{
		sClass = AClass::StaticNew();
		sClass->ClassInit( "AKarmaImpulse", AAbility::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( AAbility::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x101521f0, AKarmaImpulse::StaticGetClass )
// (Stock 0x10155e40.)
RClass* AKarmaImpulse::GetClass()		{ return StaticGetClass(); }
GLM_HOOK_SYM( 0x10155e40, "?GetClass@AKarmaImpulse@GLM@@UAEPAVRClass@2@XZ" )

// Three float values of a parameter (the stock code sets them one by one).
static void KarmaSetFloats( AClass::IParam* Param, float X, float Y, float Z )
{
	Param->ParamGetValue( 0, true )->ValueSetFloat( X );
	Param->ParamGetValue( 1, true )->ValueSetFloat( Y );
	Param->ParamGetValue( 2, true )->ValueSetFloat( Z );
}

// (Stock 0x10151ca0.)
void AKarmaDriver::StaticClassInit()
{
	AClass* Class = StaticGetClass();
	Class->mNames[0] = "KarmaDriver";
	Class->mNames[1] = "Karma Ragdoll Driver";
	StaticGetClass()->AbilityClassSetCategoryName( "Karma Abilities" );
	StaticGetClass()->mDescription = "Background driver enabling Karma Ragdoll Physics on an entity which has\na supporting Physical Ragdoll object connected to a blueprint attribute.";
	KarmaSetFloats( StaticGetClass()->AbilityClassAddParamFloat( "Gravity", 3, "World gravity vector" ), 0.f, -9.81f, 0.f );
	KarmaSetFloats( StaticGetClass()->AbilityClassAddParamFloat( "GroundPlaneOffset", 3, "World offset of the ground plane; only used within the editor" ), 0.f, -100.f, 0.f );
	KarmaSetFloats( StaticGetClass()->AbilityClassAddParamFloat( "GroundPlaneNormal", 3, "World normal of the ground plane; only used within the editor" ), 0.f, 1.f, 0.f );
	StaticGetClass()->AbilityClassAddParamString( "RagdollAttribute", 1, "Name of entity attribute pointing to Physical Ragdoll object to use" )->ParamGetValue( 0, true )->ValueSetString( "Ragdoll" );
	StaticGetClass()->AbilityClassAddParamBoolean( "HasRootMotion", 1, "Indicates that motion of the mesh root should be expected; used during external events" )->ParamGetValue( 0, true )->ValueSetInt( 0 );
	StaticGetClass()->AbilityClassAddParamString( "BaseScript", 1, "Name of optional script whose first frame should be used as a starting point during setup" )->ParamGetValue( 0, true )->ValueSetString( "" );
	AClass::IParam* Param = StaticGetClass()->AbilityClassAddParamInteger( "RotationBlendMode", 1, "Blending mode used for rotations when blending in Karma's node state" );
	Param->ParamGetValue( 0, true )->ValueSetInt( 2 );
	Param->ParamSetChoices( 3, "Keep Existing State", "Apply Karma State", "Use Blend Factor" );
	Param = StaticGetClass()->AbilityClassAddParamInteger( "TranslationBlendMode", 1, "Blending mode used for translations when blending in Karma's node state" );
	Param->ParamGetValue( 0, true )->ValueSetInt( 0 );
	Param->ParamSetChoices( 3, "Keep Existing State", "Apply Karma State", "Use Blend Factor" );
	Param = StaticGetClass()->AbilityClassAddParamInteger( "ScaleBlendMode", 1, "Blending mode used for scalings when blending in Karma's node state" );
	Param->ParamGetValue( 0, true )->ValueSetInt( 0 );
	Param->ParamSetChoices( 3, "Keep Existing State", "Apply Karma State", "Use Blend Factor" );
}
GLM_HOOK( 0x10151ca0, AKarmaDriver::StaticClassInit )

// (Stock 0x10151f60.)
void AKarmaImpulse::StaticClassInit()
{
	AClass* Class = StaticGetClass();
	Class->mNames[0] = "KarmaImpulse";
	Class->mNames[1] = "Karma Impulse";
	StaticGetClass()->AbilityClassSetCategoryName( "Karma Abilities" );
	StaticGetClass()->mDescription = "Applies an instantaneous impulse to an entity running a Karma Ragdoll Driver,\nat the moment the ability is initialized.";
	StaticGetClass()->AbilityClassAddParamString( "NodeName", 1, "Name of node to receive impulse" );
	KarmaSetFloats( StaticGetClass()->AbilityClassAddParamFloat( "ImpulseVector", 3, "Impulse vector to apply to the given node" ), 0.f, 2000.f, -5000.f );
	StaticGetClass()->AbilityClassAddParamBoolean( "AdjustForMass", 1, "If true, the given impulse vector is treated as a raw velocity rather than\na momentum, and will automatically be multiplied by the bone mass internally\nto determine the actual momentum applied" )->ParamGetValue( 0, true )->ValueSetInt( 0 );
}
GLM_HOOK( 0x10151f60, AKarmaImpulse::StaticClassInit )

// (Stock 0x1014e520.)
bool AKarmaDriver::AbilityInit()
{
	if( !AbilityGetEntity() )
		return false;
	mState = 0;
	mMadeImpulses = 0;
	mStartTime = mThread->ThreadGetTime();
	mRetailUnknown28 = false;
	if( IEntScriptProcess* Process = mThread->ThreadGetProcess() )
		Process->ProcessSetFlags( Process->ProcessGetFlags() | 0x10 );
	return true;
}
GLM_HOOK_SYM( 0x1014e520, "?AbilityInit@AKarmaDriver@GLM@@UAE_NXZ" )

// (Stock 0x1014e580.)
bool AKarmaDriver::AbilityExit()
{
	bool Result = true;
	if( mState )
	{
		Result = mState->StateTeardown();
		if( IEntProperty* Property = AbilityGetEntity()->EntityGetProperty( "KarmaState" ) )
			Property->PropertyDestroy();
	}
	if( mMadeImpulses )
	{
		if( IEntProperty* Property = AbilityGetEntity()->EntityGetProperty( "KarmaImpulse" ) )
			Property->PropertyDestroy();
	}
	return Result;
}
GLM_HOOK_SYM( 0x1014e580, "?AbilityExit@AKarmaDriver@GLM@@UAE_NXZ" )

// (Stock 0x10155e50: an impulse added to the entity's "KarmaImpulse", for the driver's next step.)
bool AKarmaImpulse::AbilityInit()
{
	if( !AbilityGetEntity() )
		return false;
	IEntProperty* Property = AbilityGetEntity()->EntityGetProperty( "KarmaImpulse" );
	if( !Property )
		return false;
	RKarmaImpulseProp* Impulses = KarmaCastImpulses( Property->PropertyGetObject() );
	if( !Impulses )
		return false;
	AClass::IParam* Vector = mParams->FindParam( "ImpulseVector" );
	AClass::IParamValue* Z = Vector->ParamGetValue( 2, true );
	AClass::IParamValue* Y = Vector->ParamGetValue( 1, true );
	AClass::IParamValue* X = Vector->ParamGetValue( 0, true );
	float ZValue = Z->ValueGetFloat();
	float YValue = Y->ValueGetFloat();
	float XValue = X->ValueGetFloat();
	unsigned long ImpulseIndex = Impulses->mImpulses.Add( 1 );	// (first: the array may move)
	RKarmaImpulseProp::SImpulse& Impulse = Impulses->mImpulses.mData[ImpulseIndex];
	Impulse.mNode = mParams->FindParam( "NodeName" )->ParamGetValue( 0, true )->ValueGetString();
	Impulse.mImpulse[0] = XValue;
	Impulse.mImpulse[1] = YValue;
	Impulse.mImpulse[2] = ZValue;
	Impulse.mAdjustForMass = mParams->FindParam( "AdjustForMass" )->ParamGetValue( 0, true )->ValueGetInt()!=0;
	return true;
}
GLM_HOOK_SYM( 0x10155e50, "?AbilityInit@AKarmaImpulse@GLM@@UAE_NXZ" )

// (Stock 0x1014d970.)
bool AKarmaImpulse::AbilityEval()		{ return true; }
// (Stock 0x1014d980.)
bool AKarmaImpulse::AbilityExit()		{ return true; }
GLM_HOOK_SYM( 0x1014d970, "?AbilityEval@AKarmaImpulse@GLM@@UAE_NXZ" )
GLM_HOOK_SYM( 0x1014d980, "?AbilityExit@AKarmaImpulse@GLM@@UAE_NXZ" )

/*-----------------------------------------------------------------------------
	The out-of-line array helpers of the module (element, stock address).
-----------------------------------------------------------------------------*/

GLM_HOOK( 0x1014dc10, FScriptArray<RKarmaImpulseProp::SImpulse>::Fit )
GLM_HOOK( 0x1014dc80, FScriptArray<RKarmaImpulseProp::SImpulse>::Add )
GLM_HOOK( 0x1014dd10, FScriptArray<RKarmaEntityState::SPart>::Add )
GLM_HOOK( 0x1014de30, FScriptArray<RKarmaEntityState::SPart>::Fit )
GLM_HOOK( 0x1014dea0, FScriptArray<void*>::Fit )
GLM_HOOK( 0x1014df10, FScriptArray<void*>::Add )
GLM_HOOK( 0x101511d0, FScriptArray<RKarmaEntityState::SPart>::Destroy )
GLM_HOOK( 0x10151260, FScriptArray<void*>::Destroy )
GLM_HOOK( 0x10151930, FScriptArray<RKarmaImpulseProp::SImpulse>::AddNew )
GLM_HOOK( 0x101519d0, FScriptArray<RKarmaImpulseProp::SImpulse>::RemoveAt )
GLM_HOOK( 0x10151a80, FScriptArray<RKarmaImpulseProp::SImpulse>::Destroy )
GLM_HOOK( 0x1014dda0, FScriptArray<VCoords3>::Add )
GLM_HOOK( 0x1014eb60, FScriptArray<VCoords3>::AddNew )
GLM_HOOK( 0x1014e920, FScriptArray<RKarmaEntityState::SPart>::Construct )
GLM_HOOK( 0x1014ead0, FScriptArray<RKarmaEntityState::SPart>::AddZeroed )
GLM_HOOK( 0x1014f160, FScriptArray<void*>::AddItem )

// An impulse's destructor (its node name; stock 0x10151640).
template<class T> class FKarmaDestructor
{
public:
	void Destroy() { ((T*)this)->~T(); }
};
GLM_HOOK( 0x10151640, FKarmaDestructor<RKarmaImpulseProp::SImpulse>::Destroy )

// A walk over a list, forwards (mNext) or backwards (mPrev) (stock 0x1014f180; the ragdoll's set-up uses it).
struct FKarmaListWalk
{
	void**			mCurrent;	// 0x00
	void**			mNext;		// 0x04: the link after mCurrent
	bool			mForward;	// 0x08
	void Step()
	{
		mCurrent = mNext;
		mNext = mForward ? (void**)mNext[0] : (void**)mNext[1];
	}
};
GLM_HOOK( 0x1014f180, FKarmaListWalk::Step )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
