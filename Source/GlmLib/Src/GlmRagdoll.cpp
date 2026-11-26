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
#if GLM_KARMA_SKELETAL_GLM
#include "MdtSkeletalGlm.h"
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

// GlmLib.dll's skeletal joint is its own revision of Karma's MdtSkeletal (the sine and cosine of each half limit
// angle). The recovered Karma carries it as MdtSkeletalGlm (GLM_KARMA_SKELETAL_GLM); the SDK's libraries do not.
#if !GLM_HYBRID && GLM_KARMA_SKELETAL_GLM
	#define KARMA_SKELETAL_FN(Ret,Name,GlmName,Address,Params,Args) \
		static inline Ret Karma##Name Params { return ((Ret (__stdcall*) Params)&GlmName) Args; }
#else
	#define KARMA_SKELETAL_FN(Ret,Name,GlmName,Address,Params,Args) KARMA_FN(Ret,Name,Address,Params,Args)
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

// What the ragdoll's set-up calls. Names of the addresses the matcher left unnamed or gave several (folded) names
// are placed by the order of the functions in the SDK's objects: 0x101e7c70 McdSpaceInsertModel (McdSpace.obj,
// between McdSpaceIsChanging and McdSpaceInsertModelWithCulling), 0x101ecff0 McdPlaneCreate, 0x101ed480
// McdSphylCreate, 0x101ed8b0 McdCylinderCreate, 0x101ee230 McdSphereCreate (each after its object's GetTypeId);
// the joints' "Qua" casts (folded: one per joint object), 0x101ceba0..0x101cecb0 the skeletal setters (PART5-STATE.md),
// 0x101cede0 MdtConeLimitSetStiffness, 0x101cefd0 MdtLimitIsActive, 0x101cf000 MdtLimitGetUpperLimit.
KARMA_FN( void*, MdtBodyCreate, 0x101cbd30, (void* World), (World) )
KARMA_FN( void, MdtBodyEnable, 0x101ccff0, (void* Body), (Body) )
KARMA_FN( void, MdtBodySetPosition, 0x101cc7c0, (void* Body, float X, float Y, float Z), (Body, X, Y, Z) )
KARMA_FN( void, MdtBodySetOrientation, 0x101cc7f0, (void* Body, float* Rows), (Body, Rows) )
KARMA_FN( void, MdtBodySetMass, 0x101ccb70, (void* Body, float Mass), (Body, Mass) )
KARMA_FN( void, MdtConstraintEnable, 0x101cd980, (void* Constraint), (Constraint) )
KARMA_FN( void, MdtConstraintSetBodies, 0x101cde90, (void* Constraint, void* Body1, void* Body2), (Constraint, Body1, Body2) )
KARMA_FN( void, MdtConstraintSetPosition, 0x101cdf90, (void* Constraint, float X, float Y, float Z), (Constraint, X, Y, Z) )
KARMA_FN( void, MdtConstraintSetAxis, 0x101cdfd0, (void* Constraint, float X, float Y, float Z), (Constraint, X, Y, Z) )
KARMA_FN( void, MdtConstraintSetAxes, 0x101ce4b0, (void* Constraint, float X1, float Y1, float Z1, float X2, float Y2, float Z2), (Constraint, X1, Y1, Z1, X2, Y2, Z2) )
KARMA_FN( void*, MdtBSJointCreate, 0x101cf5a0, (void* World), (World) )
KARMA_FN( void*, MdtBSJointQuaConstraint, 0x101cf630, (void* Joint), (Joint) )
KARMA_FN( void*, MdtUniversalCreate, 0x101cf4e0, (void* World), (World) )
KARMA_FN( void*, MdtUniversalQuaConstraint, 0x101cf570, (void* Joint), (Joint) )
KARMA_FN( void*, MdtHingeCreate, 0x101cf3a0, (void* World), (World) )
KARMA_FN( void*, MdtHingeQuaConstraint, 0x101cf430, (void* Joint), (Joint) )
KARMA_FN( void*, MdtHingeGetLimit, 0x101cf460, (void* Joint), (Joint) )
KARMA_FN( void*, MdtConeLimitCreate, 0x101cecd0, (void* World), (World) )
KARMA_FN( void*, MdtConeLimitQuaConstraint, 0x101ced80, (void* Joint), (Joint) )
KARMA_FN( void, MdtConeLimitSetConeHalfAngle, 0x101cedb0, (void* Joint, float Angle), (Joint, Angle) )
KARMA_FN( void, MdtConeLimitSetStiffness, 0x101cede0, (void* Joint, float Stiffness), (Joint, Stiffness) )
KARMA_FN( void, MdtConeLimitSetDamping, 0x101cee10, (void* Joint, float Damping), (Joint, Damping) )
KARMA_SKELETAL_FN( void*, MdtSkeletalCreate, MdtSkeletalGlmCreate, 0x101ce580, (void* World), (World) )
KARMA_SKELETAL_FN( void*, MdtSkeletalQuaConstraint, MdtSkeletalGlmQuaConstraint, 0x101ce680, (void* Joint), (Joint) )
KARMA_SKELETAL_FN( void, MdtSkeletalSetConePrimaryLimitAngle, MdtSkeletalGlmSetConePrimaryLimitAngle, 0x101ceba0, (void* Joint, float Angle), (Joint, Angle) )
KARMA_SKELETAL_FN( void, MdtSkeletalSetConeSecondaryLimitAngle, MdtSkeletalGlmSetConeSecondaryLimitAngle, 0x101cebd0, (void* Joint, float Angle), (Joint, Angle) )
KARMA_SKELETAL_FN( void, MdtSkeletalSetTwistLimitAngle, MdtSkeletalGlmSetTwistLimitAngle, 0x101cec60, (void* Joint, float Angle), (Joint, Angle) )
KARMA_SKELETAL_FN( void, MdtSkeletalSetConeStiffness, MdtSkeletalGlmSetConeStiffness, 0x101cec00, (void* Joint, float Stiffness), (Joint, Stiffness) )
KARMA_SKELETAL_FN( void, MdtSkeletalSetConeDamping, MdtSkeletalGlmSetConeDamping, 0x101cec20, (void* Joint, float Damping), (Joint, Damping) )
KARMA_SKELETAL_FN( void, MdtSkeletalSetTwistStiffness, MdtSkeletalGlmSetTwistStiffness, 0x101cec90, (void* Joint, float Stiffness), (Joint, Stiffness) )
KARMA_SKELETAL_FN( void, MdtSkeletalSetTwistDamping, MdtSkeletalGlmSetTwistDamping, 0x101cecb0, (void* Joint, float Damping), (Joint, Damping) )
KARMA_SKELETAL_FN( void, MdtSkeletalSetConeOption, MdtSkeletalGlmSetConeOption, 0x101ceb80, (void* Joint, int Option), (Joint, Option) )
KARMA_SKELETAL_FN( void, MdtSkeletalSetTwistOption, MdtSkeletalGlmSetTwistOption, 0x101cec40, (void* Joint, int Option), (Joint, Option) )
KARMA_FN( void*, MdtLimitGetLowerLimit, 0x101ceff0, (void* Limit), (Limit) )
KARMA_FN( void*, MdtLimitGetUpperLimit, 0x101cf000, (void* Limit), (Limit) )
KARMA_FN( void, MdtSingleLimitSetStop, 0x101ceeb0, (void* Limit, float Stop), (Limit, Stop) )
KARMA_FN( void, MdtSingleLimitSetStiffness, 0x101ceec0, (void* Limit, float Stiffness), (Limit, Stiffness) )
KARMA_FN( void, MdtSingleLimitSetRestitution, 0x101cef20, (void* Limit, float Restitution), (Limit, Restitution) )
KARMA_FN( int, MdtLimitIsActive, 0x101cefd0, (void* Limit), (Limit) )
KARMA_FN( void, MdtLimitActivateLimits, 0x101cf1a0, (void* Limit, int Activate), (Limit, Activate) )
KARMA_FN( void*, McdPlaneCreate, 0x101ecff0, (void* Framework), (Framework) )
KARMA_FN( void*, McdSphereCreate, 0x101ee230, (void* Framework, float Radius), (Framework, Radius) )
KARMA_FN( void*, McdCylinderCreate, 0x101ed8b0, (void* Framework, float Radius, float Height), (Framework, Radius, Height) )
KARMA_FN( void*, McdSphylCreate, 0x101ed480, (void* Framework, float Radius, float Height), (Framework, Radius, Height) )
KARMA_FN( void*, McdBoxCreate, 0x101ee670, (void* Framework, float X, float Y, float Z), (Framework, X, Y, Z) )
KARMA_FN( void*, McdModelCreate, 0x101ea080, (void* Geometry), (Geometry) )
KARMA_FN( void, McdModelSetTransformPtr, 0x101ea2f0, (void* Model, float* Transform), (Model, Transform) )
KARMA_FN( void, McdModelSetMaterial, 0x101ea530, (void* Model, int Material), (Model, Material) )
KARMA_FN( void, McdSpaceInsertModel, 0x101e7c70, (void* Space, void* Model), (Space, Model) )

// Karma's memory and pool interfaces (MeMemoryAPI: 6 functions, MePoolAPI: 7): the engine's, from its setup.
#if GLM_HYBRID
static inline void* KarmaMemoryApi()	{ return GlmStock( 0x102742c8 ); }
static inline void* KarmaPoolApi()		{ return GlmStock( 0x1027421c ); }
#else
static inline void* KarmaMemoryApi()	{ return &MeMemoryAPI; }
static inline void* KarmaPoolApi()		{ return &MePoolAPI; }
#endif

/*-----------------------------------------------------------------------------
	Golem's own Karma world: shared by the ragdolls of entities the engine
	gave no "KarmaSetup", made with the first and gone with the last.
-----------------------------------------------------------------------------*/

GLM_VAR( void*, GKarmaFramework, 0x102b73c0 )		// McdFrameworkID
GLM_VAR( void*, GKarmaSpace, 0x102b73c4 )			// McdSpaceID
GLM_VAR( void*, GKarmaBridge, 0x102b73c8 )			// MstBridgeID
GLM_VAR( void*, GKarmaWorld, 0x102b73cc )			// MdtWorldID
GLM_VAR( GlmUnsignedLong, GKarmaUsers, 0x102b73d0 )
GLM_VAR_INIT( int, GKarmaSortAxes, 0x10274fec, 7 )	// (name?) McdSpaceAxisSortCreate's axes (7 in the stock data: all three)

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
void* RKarmaSetupProp::operator new( size_t Size )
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
GlmUnsignedLong RKarmaSetupProp::StaticGetClassFlags()	{ return 0; }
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
void* RKarmaImpulseProp::operator new( size_t Size )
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
GlmUnsignedLong RKarmaImpulseProp::StaticGetClassFlags()	{ return 0; }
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
GlmUnsignedLong RKarmaEntityState::EventGetConstraintCount()				{ return mConstraints.mCount; }
// (Stock 0x101514c0.)
void* RKarmaEntityState::EventGetConstraint( GlmUnsignedLong Index )		{ return mConstraints.mData[Index]; }
// (Stock 0x101514d0.)
GlmUnsignedLong RKarmaEntityState::EventGetBodyCount()					{ return mParts.mCount; }
// (Stock 0x101514e0.)
void* RKarmaEntityState::EventGetBody( GlmUnsignedLong Index )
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
	for( GlmUnsignedLong i=0; i<mConstraints.mCount; i++ )
	{
		KarmaMdtConstraintDisable( mConstraints.mData[i] );
		KarmaMdtConstraintDestroy( mConstraints.mData[i] );
	}
	for( GlmUnsignedLong i=0; i<mParts.mCount; i++ )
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
	for( GlmUnsignedLong i=0; i<mParts.mCount; i++ )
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

// A point of the entity's world in the Karma world (mWorldCoords inverted; the stock's inline code, the same at
// each of its places).
static inline void KarmaWorldPoint( const float* WC, float X, float Y, float Z, float* Out )
{
	float DZ = Z - WC[11], DY = Y - WC[10], DX = X - WC[9];
	float KX = DZ*WC[2] + DY*WC[1] + DX*WC[0];
	float KY = DZ*WC[5] + DY*WC[4] + DX*WC[3];
	Out[0] = KX/WC[12];
	Out[1] = KY/WC[13];
	Out[2] = (DZ*WC[8] + DY*WC[7] + DX*WC[6])/WC[14];
}

// A direction of the entity's world in the Karma world.
static inline void KarmaWorldVector( const float* WC, float X, float Y, float Z, float* Out )
{
	Out[0] = Z*WC[2] + Y*WC[1] + X*WC[0];
	Out[1] = Z*WC[5] + Y*WC[4] + X*WC[3];
	Out[2] = Z*WC[8] + Y*WC[7] + X*WC[6];
}

//
// The ragdoll made from the ragdoll object the entity's attribute names: the Karma world the engine's
// "KarmaSetup" gives (with its memory interfaces and callback, told 0), or Golem's own with a ground plane; a body
// for each solid in its node's place (mass, orientation; the third row turned over when the world mirrors), its
// collision model (sphere, cylinder, capsule, box), the joints between the solids' bodies (ball, universal,
// hinge with limits, cone limit, skeletal), and the callback told 1. Every sum and product in the stock's order.
// (Stock 0x101522b0; thiscall, 7 arguments.)
//
bool RKarmaEntityState::StateSetup( REntEntity* Entity, const VCoords3& Ground, const char* RagdollAttribute, bool HasRootMotion,
	GlmUnsignedLong RotationMode, GlmUnsignedLong TranslationMode, GlmUnsignedLong ScaleMode )
{
	mEntity = Entity;
	if( !Entity || !RagdollAttribute )
		return false;
	mRagdoll = 0;
	if( Entity->EntityGetProps() )
	{
		IGemAttrTable* Props = mEntity->EntityGetProps();
		mRagdoll = GlmCast<RGemRagdoll>( Props->AttrGetObject( Props->AttrFind( RagdollAttribute, 0 ), 0 ) );
	}
	if( !mRagdoll )
		return false;
	RGemRagdollData* Data = GlmCast<RGemRagdollData>( mRagdoll->GemObjGetData( false ) );
	if( !Data )
		return false;
	if( HasRootMotion )
		Entity->EntitySetFlags( Entity->EntityGetFlags() | 2 );
	mBlendModes[2] = ScaleMode;
	mBlendModes[0] = RotationMode;
	mHasRootMotion = HasRootMotion;
	mBlendModes[1] = TranslationMode;
	mWorldCoords.s.x = 50.f;
	mWorldCoords.s.y = 50.f;
	mWorldCoords.s.z = 50.f;
	mWorldCoords.r.vX.x = 0.f;	mWorldCoords.r.vX.y = 0.f;	mWorldCoords.r.vX.z = 1.f;
	mWorldCoords.r.vY.x = -1.f;	mWorldCoords.r.vY.y = 0.f;	mWorldCoords.r.vY.z = 0.f;
	mWorldCoords.r.vZ.x = 0.f;	mWorldCoords.r.vZ.y = 1.f;	mWorldCoords.r.vZ.z = 0.f;
	void* Owner = 0;
	RKarmaSetupProp* Setup = 0;
	if( IEntProperty* Property = mEntity->EntityGetProperty( "KarmaSetup" ) )
		Setup = KarmaCastSetup( Property->PropertyGetObject() );
	const float* WC = (const float*)&mWorldCoords;
	if( Setup )
	{
		mFramework = *(void**)Setup->mFramework;
		mSpace = *(void**)Setup->mSpace;
		mBridge = *(void**)Setup->mBridge;
		mWorld = *(void**)Setup->mWorld;
		mCallback = Setup->mCallback;
		mCallbackOwner = Setup->mCallbackOwner;
#if U2_STOCK_ABI
		memcpy( KarmaMemoryApi(), Setup->mMemoryApi, 6*sizeof(void*) );
		memcpy( KarmaPoolApi(), Setup->mPoolApi, 7*sizeof(void*) );
#else
		// (One Karma for the engine and the library natively: the engine's interfaces are already this module's.)
		if( KarmaMemoryApi() != Setup->mMemoryApi )
			memcpy( KarmaMemoryApi(), Setup->mMemoryApi, 6*sizeof(void*) );
		if( KarmaPoolApi() != Setup->mPoolApi )
			memcpy( KarmaPoolApi(), Setup->mPoolApi, 7*sizeof(void*) );
#endif
		if( mCallback )
			mCallback( 0, this );
		Owner = Setup->mOwner;
		mWorldCoords = Setup->mWorldCoords;
		mOwnWorld = false;
	}
	else
	{
		KarmaWorldAddUser();
		mFramework = GKarmaFramework();
		mSpace = GKarmaSpace();
		mBridge = GKarmaBridge();
		mWorld = GKarmaWorld();
		mCallback = 0;
		mCallbackOwner = 0;
		mGroundGeometry = KarmaMcdPlaneCreate( mFramework );
		mGroundModel = KarmaMcdModelCreate( mGroundGeometry );
		KarmaMcdModelSetBody( mGroundModel, 0 );
		// The ground in the Karma world.
		const float* G = (const float*)&Ground;
		VCoords3 Plane;
		float DX = G[9] - WC[9], DY = G[10] - WC[10], DZ = G[11] - WC[11];
		float PX = DZ*WC[2] + DY*WC[1] + DX*WC[0];
		float PY = DZ*WC[5] + DY*WC[4] + DX*WC[3];
		float PZ = (DZ*WC[8] + DY*WC[7] + DX*WC[6])/WC[14];
		Plane.t.x = PX/WC[12];
		Plane.t.z = PZ;
		Plane.t.y = PY/WC[13];
		Plane.r.vZ.z = G[8]*WC[8] + G[7]*WC[7] + G[6]*WC[6];
		Plane.r.vZ.y = G[8]*WC[5] + G[7]*WC[4] + G[6]*WC[3];
		Plane.r.vZ.x = G[6]*WC[0] + G[7]*WC[1] + G[8]*WC[2];
		Plane.r.vY.z = G[5]*WC[8] + G[4]*WC[7] + G[3]*WC[6];
		Plane.r.vY.y = G[5]*WC[5] + G[4]*WC[4] + G[3]*WC[3];
		Plane.r.vY.x = G[3]*WC[0] + G[4]*WC[1] + G[5]*WC[2];
		Plane.r.vX.z = G[2]*WC[8] + G[1]*WC[7] + G[0]*WC[6];
		Plane.r.vX.y = G[2]*WC[5] + G[1]*WC[4] + G[0]*WC[3];
		Plane.r.vX.x = G[2]*WC[2] + G[1]*WC[1] + G[0]*WC[0];
		Plane.s = Ground.s;
		KarmaCoordsToTransform( Plane, mGroundTransform );
		KarmaMcdModelSetTransformPtr( mGroundModel, mGroundTransform );
		KarmaMcdSpaceInsertModel( mSpace, mGroundModel );
		KarmaMcdSpaceUpdateModel( mGroundModel );
		KarmaMcdSpaceFreezeModel( mGroundModel );
		mOwnWorld = true;
	}
	if( (WC[0]*WC[4] - WC[3]*WC[1])*WC[8] + (WC[3]*WC[2] - WC[0]*WC[5])*WC[7] + (WC[5]*WC[1] - WC[4]*WC[2])*WC[6]<0.f )
		mFlip = true;
	if( mEntity->EntityGetNodeCount() )
		((FScriptArray<SPart>&)mParts).AddZeroed( mEntity->EntityGetNodeCount() );

	// The model's root in the entity's root.
	REntNode* Root = mEntity->EntityGetNode( 0, false );
	REntNode* ModelRoot = mEntity->EntityGetNode( 0, true );
	if( Root )
	{
		VCoords3 RootCoords = Root->NodeGetCoords( true );
		VCoords3 ModelCoords = ModelRoot->NodeGetCoords( true );
		const float* A = (const float*)&RootCoords;
		const float* B = (const float*)&ModelCoords;
		float IAX = 1.f/A[12], IAY = 1.f/A[13], IAZ = 1.f/A[14];
		float NZ = -A[11], NY = -A[10], NX = -A[9];
		float T0 = NZ*A[2] + NY*A[1] + NX*A[0];
		float T1 = NZ*A[5] + NY*A[4] + NX*A[3];
		float TX = T0/A[12], TY = T1/A[13];
		float TZ = (NZ*A[8] + NY*A[7] + NX*A[6])/A[14];
		float A0 = A[0]*0.f;
		float IZX = A0 + A[1]*0.f + A[2];
		float IZY = (A[4] + A[3])*0.f + A[5];
		float IZZ = (A[7] + A[6])*0.f + A[8];
		float A2 = A[2]*0.f;
		float IYX = A2 + A0 + A[1];
		float IYY = (A[5] + A[3])*0.f + A[4];
		float IYZ = (A[8] + A[6])*0.f + A[7];
		float IXX = A2 + A[1]*0.f + A[0];
		float IXY = (A[5] + A[4])*0.f + A[3];
		float IXZ = (A[8] + A[7])*0.f + A[6];
		float SZ = IAZ*B[14];
		float BZ = TZ*B[14], BY = TY*B[13], BX = TX*B[12];
		float RTX = BZ*B[6] + BY*B[3] + BX*B[0];
		float RTY = BZ*B[7] + BX*B[1] + BY*B[4];
		float RTZ = BZ*B[8] + BX*B[2] + BY*B[5];
		float OutTZ = RTZ + B[11];
		float VZZ = IZZ*B[8] + IZX*B[2] + IZY*B[5];
		float VYX = IYZ*B[6] + IYY*B[3] + IYX*B[0];
		float VYY = IYZ*B[7] + IYX*B[1] + IYY*B[4];
		float VYZ = IYZ*B[8] + IYX*B[2] + IYY*B[5];
		float OutTX = RTX + B[9];
		float VXX = IXZ*B[6] + IXY*B[3] + IXX*B[0];
		float OutTY = RTY + B[10];
		float VXY = IXZ*B[7] + IXX*B[1] + IXY*B[4];
		float VXZ = IXZ*B[8] + IXX*B[2] + IXY*B[5];
		mRootCoords.r.vX.x = VXX;	mRootCoords.r.vX.y = VXY;	mRootCoords.r.vX.z = VXZ;
		mRootCoords.r.vY.x = VYX;	mRootCoords.r.vY.y = VYY;	mRootCoords.r.vY.z = VYZ;
		mRootCoords.r.vZ.x = IZZ*B[6] + IZY*B[3] + IZX*B[0];
		mRootCoords.r.vZ.y = IZZ*B[7] + IZX*B[1] + IZY*B[4];
		mRootCoords.r.vZ.z = VZZ;
		mRootCoords.t.z = OutTZ;
		mRootCoords.t.x = OutTX;
		mRootCoords.t.y = OutTY;
		mRootCoords.s.z = SZ;
		mRootCoords.s.x = IAX*B[12];
		mRootCoords.s.y = IAY*B[13];
	}

	// A body for each solid, where its node is.
	for( GlmUnsignedLong i=0; i<Data->mSolids.mCount; i++ )
	{
		RGemRagdollData::SSolid& Solid = Data->mSolids.mData[i];
		if( Solid.mRetailUnknown04 & 1 )
			continue;
		REntNode* Node = mEntity->EntityGetNodeNamed( *Solid.mName, false );
		if( !Node )
			continue;
		SPart& Part = mParts.mData[Node->NodeGetIndex()];
		float* P = (float*)&Part.mCoords;
		if( !Solid.mRetailUnknown00 )
			Part.mCoords = VCoords3();
		else
		{
			Part.mCoords = Solid.mCoords;
			if( Solid.mRetailUnknown00==2 || Solid.mRetailUnknown00==3 )
			{
				// A cylinder's or capsule's axis: each row (x, y, z) made (z, x, y) (the stock's inline code with
				// its constant 0).
				float Z7 = P[7]*0.f, Z6 = P[6]*0.f, Z8 = P[8]*0.f;
				float NZ2 = Z8 + Z6 + P[7];
				float NZ1 = Z8 + Z7 + P[6];
				float NZ0 = Z6 + Z7 + P[8];
				float Y4 = P[4]*0.f, Y3 = P[3]*0.f, Y5 = P[5]*0.f;
				float NY2 = Y5 + Y3 + P[4];
				float NY1 = Y5 + P[3] + Y4;
				float NY0 = Y3 + Y4 + P[5];
				float X1 = P[1]*0.f, X0 = P[0]*0.f, X2 = P[2]*0.f;
				float NX2 = X2 + X0 + P[1];
				float NX1 = X2 + P[0] + X1;
				float NX0 = X1 + X0 + P[2];
				P[0] = NX0;	P[1] = NX1;	P[2] = NX2;
				P[3] = NY0;	P[4] = NY1;	P[5] = NY2;
				P[6] = NZ0;	P[7] = NZ1;	P[8] = NZ2;
			}
		}
		VCoords3 OriginCoords = mEntity->EntityGetOriginCoords();
		VCoords3 NodeCoords = Node->NodeGetCoords( true );
		const float* E = (const float*)&OriginCoords;
		const float* N = (const float*)&NodeCoords;
		// The node in the world.
		float NEZ = N[14]*E[14];
		float T1 = N[9]*E[12], T2 = E[14]*N[11], T3 = E[13]*N[10];
		float OX = T1*E[0] + T2*E[6] + T3*E[3];
		float OY = T2*E[7] + T3*E[4] + T1*E[1];
		OX = OX + E[9];
		OY = OY + E[10];
		float OZ = T2*E[8] + T3*E[5] + T1*E[2] + E[11];
		float ZX = N[6]*E[0] + N[8]*E[6] + N[7]*E[3];
		float ZY = N[6]*E[1] + E[7]*N[8] + E[4]*N[7];
		float ZZ = N[6]*E[2] + E[8]*N[8] + E[5]*N[7];
		float YX = N[3]*E[0] + N[5]*E[6] + N[4]*E[3];
		float YY = E[7]*N[5] + E[4]*N[4] + E[1]*N[3];
		float YZ = E[8]*N[5] + E[5]*N[4] + E[2]*N[3];
		float XX = N[0]*E[0] + N[2]*E[6] + N[1]*E[3];
		float XY = E[7]*N[2] + E[4]*N[1] + E[1]*N[0];
		float XZ = E[8]*N[2] + E[5]*N[1] + E[2]*N[0];
		float NEX = N[12]*E[12];
		float SX = NEX*P[12];
		float NEY = N[13]*E[13];
		float SY = NEY*P[13];
		float SZ = NEZ*P[14];
		// The solid in the world: its position and rows.
		float PX = NEX*P[9], PY = NEY*P[10], PZ = NEZ*P[11];
		float BX = YX*PY + ZX*PZ + PX*XX;
		float BY = PX*XY + PY*YY + PZ*ZY;
		BX = BX + OX;
		BY = BY + OY;
		float BZ = PX*XZ + PY*YZ + PZ*ZZ + OZ;
		float RZX = YX*P[7] + ZX*P[8] + XX*P[6];
		float RZY = YY*P[7] + ZY*P[8] + XY*P[6];
		float RZZ = YZ*P[7] + ZZ*P[8] + XZ*P[6];
		float RYX = YX*P[4] + ZX*P[5] + XX*P[3];
		float RYY = YY*P[4] + ZY*P[5] + XY*P[3];
		float RYZ = YZ*P[4] + ZZ*P[5] + XZ*P[3];
		float RXX = ZX*P[2] + XX*P[0] + YX*P[1];
		float RXY = XY*P[0] + ZY*P[2] + YY*P[1];
		Part.mHasBody = true;
		float RXZ = XZ*P[0] + ZZ*P[2] + YZ*P[1];
		Part.mBody = KarmaMdtBodyCreate( mWorld );
		KarmaMdtBodyEnable( Part.mBody );
		float K[3];
		KarmaWorldPoint( WC, BX, BY, BZ, K );
		KarmaMdtBodySetPosition( Part.mBody, K[0], K[1], K[2] );
		VAxes3 M;
		KarmaWorldVector( WC, RXX, RXY, RXZ, &M.vX.x );
		KarmaWorldVector( WC, RYX, RYY, RYZ, &M.vY.x );
		KarmaWorldVector( WC, RZX, RZY, RZZ, &M.vZ.x );
		if( mFlip )
		{
			M.vZ.x = -M.vZ.x;
			M.vZ.y = -M.vZ.y;
			M.vZ.z = -M.vZ.z;
		}
		VAxes3 Rows;
		KarmaCopyAxes( M, Rows );
		KarmaMdtBodySetOrientation( Part.mBody, &Rows.vX.x );
		Part.mMass = Solid.mRetailUnknown48;
		KarmaMdtBodySetMass( Part.mBody, Part.mMass );
		Part.mScale.x = SX;
		Part.mScale.y = SY;
		Part.mScale.z = SZ;
	}

	// Their collision models (types 1 sphere, 2 cylinder, 3 capsule, 4 box; sizes in the Karma world).
	for( GlmUnsignedLong i=0; i<Data->mSolids.mCount; i++ )
	{
		RGemRagdollData::SSolid& Solid = Data->mSolids.mData[i];
		if( (Solid.mRetailUnknown04 & 1) || !Solid.mRetailUnknown00 )
			continue;
		REntNode* Node = mEntity->EntityGetNodeNamed( *Solid.mName, false );
		if( !Node )
			continue;
		SPart& Part = mParts.mData[Node->NodeGetIndex()];
		if( !Part.mHasBody )
			continue;
		float SX = Part.mScale.x/mWorldCoords.s.x;
		float SY = Part.mScale.y/mWorldCoords.s.y;
		float SZ = Part.mScale.z/mWorldCoords.s.z;
		const float* Size = &Solid.mRetailUnknown4c.x;
		Part.mGeometry = 0;
		switch( Solid.mRetailUnknown00 )
		{
			case 1:
				Part.mGeometry = KarmaMcdSphereCreate( mFramework, Size[0]*SX );
				break;
			case 2:
				Part.mGeometry = KarmaMcdCylinderCreate( mFramework, Size[0]*SX, (Size[1] + Size[1])*SX );
				break;
			case 3:
				Part.mGeometry = KarmaMcdSphylCreate( mFramework, Size[0]*SX, (Size[1] + Size[1])*SX );
				break;
			case 4:
			{
				float X2 = Size[0] + Size[0], Y2 = Size[1] + Size[1], Z2 = Size[2] + Size[2];
				Part.mGeometry = KarmaMcdBoxCreate( mFramework, SX*X2, Y2*SY, Z2*SZ );
				break;
			}
		}
		Part.mModel = KarmaMcdModelCreate( Part.mGeometry );
		KarmaMcdModelSetBody( Part.mModel, Part.mBody );
		KarmaMcdSpaceInsertModel( mSpace, Part.mModel );
		KarmaMcdModelSetMaterial( Part.mModel, 0 );
		Part.mHasModel = true;
		Part.mUserMass = Part.mMass;
		Part.mUserNode = Node;
		Part.mUserOwner = Owner;
#if U2_STOCK_ABI
		*(void**)( (char*)Part.mModel + 0x74 ) = &Part.mUserNode;	// (the McdModel's user data, written directly)
#else
		McdModelSetUserData( (McdModelID)Part.mModel, &Part.mUserNode );	// (the stock code writes the SDK's 32-bit layout: +0x74)
#endif
	}

	// The joints between the solids' bodies: where the joint's node is, its rows in the model's node.
	for( GlmUnsignedLong i=0; i<Data->mJoints.mCount; i++ )
	{
		RGemRagdollData::SJoint& Joint = Data->mJoints.mData[i];
		if( (Joint.mRetailUnknown04 & 1) || !Joint.mRetailUnknown00 )
			continue;
		REntNode* Node = mEntity->EntityGetNodeNamed( *Joint.mName, false );
		if( !Node )
			continue;
		REntNode* ModelNode = mEntity->EntityGetNode( Node->NodeGetIndex(), true );
		if( !ModelNode )
			continue;
		const float* JC = (const float*)&Joint.mCoords;
		VCoords3 OriginCoords = mEntity->EntityGetOriginCoords();
		VCoords3 NodeCoords = Node->NodeGetCoords( true );
		const float* E = (const float*)&OriginCoords;
		const float* N = (const float*)&NodeCoords;
		float NEZ = N[14]*E[14];
		float T1 = E[14]*N[11], T2 = E[13]*N[10], T3 = N[9]*E[12];
		float OX = T1*E[6] + T2*E[3] + T3*E[0];
		float OY = T1*E[7] + T2*E[4] + T3*E[1];
		OX = OX + E[9];
		OY = OY + E[10];
		float OZ = T1*E[8] + T2*E[5] + T3*E[2] + E[11];
		float ZX = N[6]*E[0] + N[8]*E[6] + N[7]*E[3];
		float ZY = E[1]*N[6] + E[7]*N[8] + E[4]*N[7];
		float ZZ = E[2]*N[6] + E[8]*N[8] + E[5]*N[7];
		float YX = N[3]*E[0] + N[5]*E[6] + N[4]*E[3];
		float YY = E[1]*N[3] + N[5]*E[7] + N[4]*E[4];
		float YZ = E[2]*N[3] + N[5]*E[8] + N[4]*E[5];
		float XX = N[0]*E[0] + N[2]*E[6] + N[1]*E[3];
		float XY = E[1]*N[0] + E[7]*N[2] + E[4]*N[1];
		float XZ = E[2]*N[0] + E[8]*N[2] + E[5]*N[1];
		float PX = E[12]*N[12]*JC[9];
		float PY = N[13]*E[13]*JC[10];
		float PZ = NEZ*JC[11];
		float JX = PX*XX + YX*PY + ZX*PZ;
		float JY = PY*YY + PZ*ZY + PX*XY;
		JX = JX + OX;
		JY = JY + OY;
		float JZ = PY*YZ + PZ*ZZ + PX*XZ + OZ;
		VCoords3 OriginCoords2 = mEntity->EntityGetOriginCoords();
		VCoords3 ModelCoords = ModelNode->NodeGetCoords( true );
		E = (const float*)&OriginCoords2;
		const float* M = (const float*)&ModelCoords;
		float MZZ = E[8]*M[8] + M[7]*E[5] + E[2]*M[6];
		float MYY = M[4]*E[4] + E[7]*M[5] + E[1]*M[3];
		float MYZ = M[4]*E[5] + E[8]*M[5] + E[2]*M[3];
		float MXY = M[1]*E[4] + E[1]*M[0] + E[7]*M[2];
		float MXZ = M[1]*E[5] + E[2]*M[0] + E[8]*M[2];
		float MYX = E[0]*M[3] + M[5]*E[6] + M[4]*E[3];
		float MZX = E[0]*M[6] + M[8]*E[6] + M[7]*E[3];
		float MXX = E[0]*M[0] + M[2]*E[6] + M[1]*E[3];
		float AZX = MYX*JC[7] + MZX*JC[8] + MXX*JC[6];
		float MZY = E[7]*M[8] + M[7]*E[4] + E[1]*M[6];
		float AZY = MXY*JC[6] + MYY*JC[7] + MZY*JC[8];
		float AZZ = MXZ*JC[6] + MYZ*JC[7] + MZZ*JC[8];
		float AYX = MXX*JC[3] + MYX*JC[4] + MZX*JC[5];
		float AYY = MXY*JC[3] + MYY*JC[4] + MZY*JC[5];
		float AYZ = MXZ*JC[3] + MYZ*JC[4] + MZZ*JC[5];
		float AXX = MXX*JC[0] + MYX*JC[1] + MZX*JC[2];
		float AXY = MXY*JC[0] + MYY*JC[1] + MZY*JC[2];
		float AXZ = MXZ*JC[0] + MYZ*JC[1] + MZZ*JC[2];
		// The solids' bodies.
		void* Body1 = 0;
		if( Joint.mSolids[0].mIndex )
			if( REntNode* SolidNode = mEntity->EntityGetNodeNamed( *Joint.mSolids[0], false ) )
			{
				SPart& Part = mParts.mData[SolidNode->NodeGetIndex()];
				if( Part.mHasBody )
					Body1 = Part.mBody;
			}
		void* Body2 = 0;
		if( Joint.mSolids[1].mIndex )
			if( REntNode* SolidNode = mEntity->EntityGetNodeNamed( *Joint.mSolids[1], false ) )
			{
				SPart& Part = mParts.mData[SolidNode->NodeGetIndex()];
				if( Part.mHasBody )
					Body2 = Part.mBody;
			}
		if( !Body1 || !Body2 )
			continue;
		// The axes: the joint's rows through unit vectors along y (the stock tests 1 < 1e-6 to pick x instead),
		// in each type's own order of the sums.
		float UY = 1.f, UX = 0.f;
		if( 1.f<0.000001f )
		{
			UY = 0.f;
			UX = 1.f;
		}
		float Inv = 1.f/sqrtf( UY*UY + UX*UX );
		float AUY = UY*Inv, AUZ = Inv*0.f, AUX = UX*Inv;
		float K[3], Axis1[3], Axis2[3];
		void* Constraint = 0;
		switch( Joint.mRetailUnknown00 )
		{
			case 1:
			{
				void* Ball = KarmaMdtBSJointCreate( mWorld );
				Constraint = KarmaMdtBSJointQuaConstraint( Ball );
				KarmaMdtConstraintSetBodies( Constraint, Body1, Body2 );
				KarmaWorldPoint( WC, JX, JY, JZ, K );
				KarmaMdtConstraintSetPosition( Constraint, K[0], K[1], K[2] );
				break;
			}
			case 2:
			{
				void* Universal = KarmaMdtUniversalCreate( mWorld );
				Constraint = KarmaMdtUniversalQuaConstraint( Universal );
				KarmaMdtConstraintSetBodies( Constraint, Body1, Body2 );
				KarmaWorldPoint( WC, JX, JY, JZ, K );
				KarmaMdtConstraintSetPosition( Constraint, K[0], K[1], K[2] );
				float V0 = AZX*AUX + AUY*AXX + AUZ*AYX;
				float V1 = AUY*AXY + AUZ*AYY + AUX*AZY;
				float V2 = AUY*AXZ + AUZ*AYZ + AUX*AZZ;
				KarmaWorldVector( WC, V0, V1, V2, Axis1 );
				V0 = AZX*AUX + AUZ*AXX + AUY*AYX;
				V1 = AUZ*AXY + AUY*AYY + AUX*AZY;
				V2 = AUZ*AXZ + AUY*AYZ + AUX*AZZ;
				KarmaWorldVector( WC, V0, V1, V2, Axis2 );
				KarmaMdtConstraintSetAxes( KarmaMdtUniversalQuaConstraint( Universal ), Axis1[0], Axis1[1], Axis1[2], Axis2[0], Axis2[1], Axis2[2] );
				break;
			}
			case 3:
			{
				void* Hinge = KarmaMdtHingeCreate( mWorld );
				Constraint = KarmaMdtHingeQuaConstraint( Hinge );
				KarmaMdtConstraintSetBodies( Constraint, Body1, Body2 );
				KarmaWorldPoint( WC, JX, JY, JZ, K );
				KarmaMdtConstraintSetPosition( Constraint, K[0], K[1], K[2] );
				float V0 = AZX*AUX + AUY*AXX + AUZ*AYX;
				float V1 = AUY*AXY + AUZ*AYY + AUX*AZY;
				float V2 = AUY*AXZ + AUZ*AYZ + AUX*AZZ;
				KarmaWorldVector( WC, V0, V1, V2, Axis1 );
				KarmaMdtConstraintSetAxis( KarmaMdtHingeQuaConstraint( Hinge ), Axis1[0], Axis1[1], Axis1[2] );
				float Range = Joint.mLimits[1] - Joint.mLimits[0];
				if( Range>5.f && Range<355.f )
				{
					void* Limit = KarmaMdtHingeGetLimit( Hinge );
					KarmaMdtSingleLimitSetStop( KarmaMdtLimitGetLowerLimit( Limit ), 3.1415925f*Joint.mLimits[0]*0.0055555557f );
					KarmaMdtSingleLimitSetStop( KarmaMdtLimitGetUpperLimit( Limit ), 3.1415925f*Joint.mLimits[1]*0.0055555557f );
					KarmaMdtSingleLimitSetStiffness( KarmaMdtLimitGetLowerLimit( Limit ), Joint.mRetailUnknown50[0] );
					KarmaMdtSingleLimitSetStiffness( KarmaMdtLimitGetUpperLimit( Limit ), Joint.mRetailUnknown50[1] );
					KarmaMdtSingleLimitSetRestitution( KarmaMdtLimitGetLowerLimit( Limit ), Joint.mRetailUnknown58[0] );
					KarmaMdtSingleLimitSetRestitution( KarmaMdtLimitGetUpperLimit( Limit ), Joint.mRetailUnknown58[1] );
					KarmaMdtLimitActivateLimits( Limit, KarmaMdtLimitIsActive( Limit )==0 );
				}
				break;
			}
			case 4:
			{
				void* Cone = KarmaMdtConeLimitCreate( mWorld );
				Constraint = KarmaMdtConeLimitQuaConstraint( Cone );
				KarmaMdtConstraintSetBodies( Constraint, Body1, Body2 );
				KarmaWorldPoint( WC, JX, JY, JZ, K );
				KarmaMdtConstraintSetPosition( Constraint, K[0], K[1], K[2] );
				float V0 = AZX*AUX + AUY*AXX + AUZ*AYX;
				float V1 = AUY*AXY + AUZ*AYY + AUX*AZY;
				float V2 = AUY*AXZ + AUZ*AYZ + AUX*AZZ;
				KarmaWorldVector( WC, V0, V1, V2, Axis1 );
				KarmaMdtConstraintSetAxis( KarmaMdtConeLimitQuaConstraint( Cone ), Axis1[0], Axis1[1], Axis1[2] );
				float Angle = fabsf( Joint.mLimits[0] );
				if( Angle>90.f )
					Angle = 90.f;
				KarmaMdtConeLimitSetConeHalfAngle( Cone, Angle*3.1415925f*0.0055555557f );
				KarmaMdtConeLimitSetStiffness( Cone, Joint.mRetailUnknown50[0] );
				KarmaMdtConeLimitSetDamping( Cone, Joint.mRetailUnknown58[2] );
				break;
			}
			case 5:
			{
				void* Skeletal = KarmaMdtSkeletalCreate( mWorld );
				Constraint = KarmaMdtSkeletalQuaConstraint( Skeletal );
				KarmaMdtConstraintSetBodies( Constraint, Body1, Body2 );
				KarmaWorldPoint( WC, JX, JY, JZ, K );
				KarmaMdtConstraintSetPosition( Constraint, K[0], K[1], K[2] );
				float V0 = AUY*AXX + AUZ*AYX + AUX*AZX;
				float V1 = AUY*AXY + AUZ*AYY + AUX*AZY;
				float V2 = AUY*AXZ + AUZ*AYZ + AUX*AZZ;
				KarmaWorldVector( WC, V0, V1, V2, Axis1 );
				V0 = AUZ*AXX + AUY*AYX + AUX*AZX;
				V1 = AUZ*AXY + AUY*AYY + AUX*AZY;
				V2 = AUZ*AXZ + AUY*AYZ + AUX*AZZ;
				KarmaWorldVector( WC, V0, V1, V2, Axis2 );
				KarmaMdtConstraintSetAxes( KarmaMdtSkeletalQuaConstraint( Skeletal ), Axis1[0], Axis1[1], Axis1[2], Axis2[0], Axis2[1], Axis2[2] );
				float Angle = fabsf( Joint.mLimits[0] );
				if( Angle>90.f )
					Angle = 90.f;
				KarmaMdtSkeletalSetConePrimaryLimitAngle( Skeletal, Angle*3.1415925f*0.0055555557f );
				Angle = fabsf( Joint.mLimits[1] );
				if( Angle>90.f )
					Angle = 90.f;
				KarmaMdtSkeletalSetConeSecondaryLimitAngle( Skeletal, Angle*3.1415925f*0.0055555557f );
				Angle = fabsf( Joint.mRetailUnknown58[0] );
				if( Angle>360.f )
					Angle = 360.f;
				else if( Angle<0.f )
					Angle = 0.f;
				KarmaMdtSkeletalSetTwistLimitAngle( Skeletal, Angle*3.1415925f*0.0055555557f );
				KarmaMdtSkeletalSetConeStiffness( Skeletal, Joint.mRetailUnknown50[0] );
				KarmaMdtSkeletalSetConeDamping( Skeletal, Joint.mRetailUnknown58[2] );
				KarmaMdtSkeletalSetTwistStiffness( Skeletal, Joint.mRetailUnknown50[1] );
				KarmaMdtSkeletalSetTwistDamping( Skeletal, Joint.mRetailUnknown58[3] );
				KarmaMdtSkeletalSetConeOption( Skeletal, 2 );
				KarmaMdtSkeletalSetTwistOption( Skeletal, 1 );
				break;
			}
			default:
				continue;
		}
		if( Constraint )
		{
			KarmaMdtConstraintEnable( Constraint );
			mConstraints.AddItem( Constraint );
		}
	}
	mSetupWorldCoords = mWorldCoords;
	if( mCallback )
		mCallback( 1, this );
	return true;
}
GLM_HOOK( 0x101522b0, RKarmaEntityState::StateSetup )

KARMA_FN( void, MdtBodyGetPosition, 0x101cc1f0, (void* Body, float* Position), (Body, Position) )
KARMA_FN( void, MdtBodyGetOrientation, 0x101cc250, (void* Body, float* Rows), (Body, Rows) )

// sin as the stock code has it inline (the x87 instruction; the argument is the product of two floats, exact in a
// double), and acos (the stock calls its C runtime's _CIacos on a float).
static inline double KarmaSin( double X )
{
#if U2_STOCK_ABI
	double R;
	__asm__( "fsin" : "=t"(R) : "0"(X) );
	return R;
#else
	return __builtin_sin( X );
#endif
}

// A quaternion (x, y, z, w) from the rows of a rotation (normalised), as the stock's inline code makes it (the
// index table: stock 0x1026f164).
static void KarmaRowsToQuat( float M[3][3], float* Q )
{
	static const int Next[3] = { 1, 2, 0 };
	float Trace = M[0][0] + M[2][2] + M[1][1];
	if( Trace>0.f )
	{
		float S = sqrtf( Trace + 1.f );
		Q[3] = 0.5f*S;
		S = 0.5f/S;
		Q[0] = (M[1][2] - M[2][1])*S;
		Q[1] = (M[2][0] - M[0][2])*S;
		Q[2] = (M[0][1] - M[1][0])*S;
	}
	else
	{
		int i = 0;
		if( M[1][1]>M[0][0] )
			i = 1;
		if( M[2][2]>M[i][i] )
			i = 2;
		int j = Next[i], k = Next[j];
		float S = sqrtf( M[i][i] - (M[k][k] + M[j][j]) + 1.f );
		Q[i] = 0.5f*S;
		if( S!=0.f )
			S = 0.5f/S;
		Q[3] = (M[j][k] - M[k][j])*S;
		Q[j] = (M[j][i] + M[i][j])*S;
		Q[k] = (M[i][k] + M[k][i])*S;
	}
}

//
// The nodes of the entity from the ragdoll's parts, the node and then its children (last first): each part's body
// (position and rows from Karma, the third row turned over when Flip) taken out of Base's frame put into the
// inverse of World's, out of Origin's and out of the part's own frame in its node; the result is the node's frame
// in the entity, set as it is when the node's blend times Blend is 1 or more, or blended with the node's own frame
// below that (rotations by quaternions, by the modes: 0 the node's own, 1 Karma's, 2 by the blend; translations
// and scales likewise). Every sum and product in the stock's order and association. (Stock 0x1014f250, cdecl.)
//
static void KarmaUpdateNodes( REntNode* Node, TDatArray<RKarmaEntityState::SPart>* Parts, const VCoords3* World,
	const VCoords3* Base, bool Flip, float Blend, const VCoords3* Origin, GlmUnsignedLong RotationMode,
	GlmUnsignedLong TranslationMode, GlmUnsignedLong ScaleMode )
{
	if( Node->NodeGetIndex()>=Parts->mCount )
		return;
	RKarmaEntityState::SPart& Part = Parts->mData[Node->NodeGetIndex()];
	if( Part.mHasBody )
	{
		const float* W = (const float*)World;
		const float* D = (const float*)Base;
		const float* O = (const float*)Origin;
		const float* P = (const float*)&Part.mCoords;
		VCoords3 Out;
		float Pos[3], Rot[9];
		KarmaMdtBodyGetPosition( Part.mBody, Pos );
		KarmaMdtBodyGetOrientation( Part.mBody, Rot );

		// The body in Base's frame: its position (Q), its rows (C, B, A).
		float SX = Pos[0]*D[12], SY = Pos[1]*D[13], SZ = Pos[2]*D[14];
		float QY = SZ*D[7] + SY*D[4] + SX*D[1];
		float QZ = SZ*D[8] + SY*D[5] + SX*D[2];
		float QX = SZ*D[6] + SY*D[3] + SX*D[0] + D[9];
		QY = QY + D[10];
		QZ = QZ + D[11];
		float Z6 = Rot[6], Z7 = Rot[7], Z8 = Rot[8];
		if( Flip )
		{
			Z6 = -Rot[6];
			Z7 = -Rot[7];
			Z8 = -Rot[8];
		}
		float AX = Z8*D[6] + Z7*D[3] + Z6*D[0];
		float AY = Z8*D[7] + Z7*D[4] + Z6*D[1];
		float AZ = Z8*D[8] + Z7*D[5] + Z6*D[2];
		float BX = Rot[3]*D[0] + Rot[5]*D[6] + Rot[4]*D[3];
		float BY = Rot[5]*D[7] + Rot[4]*D[4] + Rot[3]*D[1];
		float BZ = Rot[5]*D[8] + Rot[4]*D[5] + Rot[3]*D[2];
		float CX = Rot[0]*D[0] + Rot[2]*D[6] + Rot[1]*D[3];
		float CY = Rot[2]*D[7] + Rot[1]*D[4] + Rot[0]*D[1];
		float CZ = Rot[2]*D[8] + Rot[1]*D[5] + Rot[0]*D[2];

		// World's inverse: translation, and rows made from unit vectors through the axes (the stock's inline code
		// multiplies by its constant 0).
		float IWX = 1.f/W[12], IWY = 1.f/W[13], IWZ = 1.f/W[14];
		float NX = -W[9], NY = -W[10], NZ = -W[11];
		float IT0 = NZ*W[2] + NY*W[1] + NX*W[0];
		float IT1 = NZ*W[5] + NY*W[4] + NX*W[3];
		float IT2 = NZ*W[8] + NY*W[7] + NX*W[6];
		float ITX = IT0/W[12], ITY = IT1/W[13], ITZ = IT2/W[14];
		float W0 = W[0]*0.f, W1 = W[1]*0.f;
		float IZX = W0 + W1 + W[2];
		float IZY = (W[4] + W[3])*0.f + W[5];
		float IZZ = (W[7] + W[6])*0.f + W[8];
		float W2 = W[2]*0.f;
		float IYX = W2 + W0 + W[1];
		float IYY = (W[5] + W[3])*0.f + W[4];
		float IYZ = (W[8] + W[6])*0.f + W[7];
		float IXX = W2 + W1 + W[0];
		float IXY = (W[5] + W[4])*0.f + W[3];
		float IXZ = (W[8] + W[7])*0.f + W[6];

		// M: World's inverse, then Base.
		float MSX = IWX*D[12], MSY = IWY*D[13], MSZ = IWZ*D[14];
		float TX = ITX*D[12], TY = ITY*D[13], TZ = ITZ*D[14];
		float MTX = TZ*D[6] + TY*D[3] + TX*D[0];
		float MTY = TZ*D[7] + TY*D[4] + TX*D[1];
		float MTZ = TZ*D[8] + TY*D[5] + TX*D[2];
		MTX = MTX + D[9];
		MTY = MTY + D[10];
		MTZ = MTZ + D[11];
		float MZX = IZZ*D[6] + IZY*D[3] + IZX*D[0];
		float MZY = IZZ*D[7] + IZY*D[4] + IZX*D[1];
		float MZZ = IZZ*D[8] + IZY*D[5] + IZX*D[2];
		float MYX = IYZ*D[6] + IYY*D[3] + IYX*D[0];
		float MYY = IYZ*D[7] + IYY*D[4] + IYX*D[1];
		float MYZ = IYZ*D[8] + IYY*D[5] + IYX*D[2];
		float MXX = IXZ*D[6] + IXY*D[3] + IXX*D[0];
		float MXY = IXZ*D[7] + IXY*D[4] + IXX*D[1];
		float MXZ = IXZ*D[8] + IXY*D[5] + IXX*D[2];

		// The body out of M.
		float DX = QX - MTX, DY = QY - MTY, DZ = QZ - MTZ;
		float LX = DX*MXX + DZ*MXZ + DY*MXY;
		float LY = DX*MYX + DZ*MYZ + DY*MYY;
		float LZ = DX*MZX + DZ*MZZ + DY*MZY;
		LX = LX/MSX;
		LY = LY/MSY;
		LZ = LZ/MSZ;
		float A1X = MXZ*AZ + MXY*AY + MXX*AX;
		float A1Y = MYZ*AZ + MYY*AY + MYX*AX;
		float A1Z = MZZ*AZ + MZY*AY + MZX*AX;
		float B1X = MXZ*BZ + MXY*BY + MXX*BX;
		float B1Y = MYZ*BZ + MYY*BY + MYX*BX;
		float B1Z = MZZ*BZ + MZY*BY + MZX*BX;
		float C1X = MXZ*CZ + MXY*CY + MXX*CX;
		float C1Y = MYZ*CZ + MYY*CY + MYX*CX;
		float C1Z = MZZ*CZ + MZY*CY + MZX*CX;

		// Out of Origin.
		float EX = LX - O[9], EY = LY - O[10], EZ = LZ - O[11];
		float FX = EZ*O[2] + EY*O[1] + EX*O[0];
		float FY = EZ*O[5] + EY*O[4] + EX*O[3];
		float FZ = EZ*O[8] + EY*O[7] + EX*O[6];
		FX = FX/O[12];
		FY = FY/O[13];
		FZ = FZ/O[14];
		float A2X = A1Z*O[2] + A1Y*O[1] + A1X*O[0];
		float A2Y = A1Z*O[5] + A1Y*O[4] + A1X*O[3];
		float A2Z = A1Z*O[8] + A1Y*O[7] + A1X*O[6];
		float B2X = B1Z*O[2] + B1Y*O[1] + B1X*O[0];
		float B2Y = B1Z*O[5] + B1Y*O[4] + B1X*O[3];
		float B2Z = B1Z*O[8] + B1Y*O[7] + B1X*O[6];
		float C2X = C1Z*O[2] + C1Y*O[1] + C1X*O[0];
		float C2Y = C1Z*O[5] + C1Y*O[4] + C1X*O[3];
		float C2Z = C1Z*O[8] + C1Y*O[7] + C1X*O[6];

		// The part's frame in its node, inverted.
		float PIY = 1.f/P[13], PIZ = 1.f/P[14];
		float PIX = 1.f/P[12];
		float PNX = -P[9], PNY = -P[10], PNZ = -P[11];
		float PT0 = PNX*P[0] + PNZ*P[2] + PNY*P[1];
		float PT1 = PNZ*P[5] + PNY*P[4] + PNX*P[3];
		float PT2 = PNZ*P[8] + PNY*P[7] + PNX*P[6];
		float PTX = PT0/P[12], PTY = PT1/P[13], PTZ = PT2/P[14];
		float P0 = P[0]*0.f, P1 = P[1]*0.f;
		float PZX = P0 + P1 + P[2];
		float PZY = (P[4] + P[3])*0.f + P[5];
		float PZZ = (P[7] + P[6])*0.f + P[8];
		float P2 = P[2]*0.f;
		float PYX = P0 + P[1] + P2;
		float PYY = (P[5] + P[3])*0.f + P[4];
		float PYZ = (P[8] + P[6])*0.f + P[7];
		float PXX = P1 + P[0] + P2;
		float PXY = (P[5] + P[4])*0.f + P[3];
		float PXZ = (P[8] + P[7])*0.f + P[6];

		// The node: the body with the part's inverse.
		float OT0 = B2X*PTY + A2X*PTZ + C2X*PTX;
		float OT1 = A2Y*PTZ + B2Y*PTY + C2Y*PTX;
		float OT2 = A2Z*PTZ + B2Z*PTY + C2Z*PTX;
		Out.t.z = FZ + OT2;
		Out.r.vZ.z = PZY*B2Z + PZZ*A2Z + C2Z*PZX;
		Out.r.vY.z = PYY*B2Z + PYZ*A2Z + C2Z*PYX;
		Out.t.x = FX + OT0;
		Out.r.vX.x = C2X*PXX + PXY*B2X + PXZ*A2X;
		Out.s.x = PIX;
		Out.t.y = FY + OT1;
		Out.r.vX.y = PXY*B2Y + PXZ*A2Y + C2Y*PXX;
		Out.s.y = PIY;
		Out.r.vX.z = PXY*B2Z + PXZ*A2Z + C2Z*PXX;
		Out.r.vY.x = C2X*PYX + PYY*B2X + PYZ*A2X;
		Out.r.vY.y = PYY*B2Y + PYZ*A2Y + C2Y*PYX;
		Out.r.vZ.x = C2X*PZX + PZY*B2X + PZZ*A2X;
		Out.s.z = PIZ;
		Out.r.vZ.y = PZY*B2Y + PZZ*A2Y + C2Y*PZX;

		float Weight = Node->NodeGetBlend()*Blend;
		if( Weight>0.f )
		{
			if( !(Weight<1.f) )
				Node->NodeSetCoords( Out, true );
			else
			{
				VCoords3 Cur = Node->NodeGetCoords( false );
				Node->NodeSetCoords( Out, true );
				VCoords3 New = Node->NodeGetCoords( false );
				float Rest = 1.f - Weight;
				VCoords3 Res;
				if( RotationMode==0 )
					Res.r = Cur.r;
				else if( RotationMode==1 )
					Res.r = New.r;
				else if( RotationMode==2 )
				{
					// Each frame's rows normalised, made quaternions (x, y, z, w).
					float M[3][3], QN[4], QC[4];
					const float* N = (const float*)&New;
					float L0 = 1.f/sqrtf( N[0]*N[0] + N[2]*N[2] + N[1]*N[1] );
					M[0][0] = N[0]*L0;	M[0][1] = N[1]*L0;	M[0][2] = N[2]*L0;
					float L1 = 1.f/sqrtf( N[3]*N[3] + N[5]*N[5] + N[4]*N[4] );
					M[1][0] = N[3]*L1;	M[1][1] = N[4]*L1;	M[1][2] = N[5]*L1;
					float L2 = 1.f/sqrtf( N[6]*N[6] + N[8]*N[8] + N[7]*N[7] );
					M[2][0] = N[6]*L2;	M[2][1] = N[7]*L2;	M[2][2] = N[8]*L2;
					KarmaRowsToQuat( M, QN );
					const float* C = (const float*)&Cur;
					L0 = 1.f/sqrtf( C[0]*C[0] + C[2]*C[2] + C[1]*C[1] );
					M[0][0] = C[0]*L0;	M[0][1] = C[1]*L0;	M[0][2] = C[2]*L0;
					L1 = 1.f/sqrtf( C[5]*C[5] + C[4]*C[4] + C[3]*C[3] );
					M[1][0] = C[3]*L1;	M[1][1] = C[4]*L1;	M[1][2] = C[5]*L1;
					L2 = 1.f/sqrtf( C[8]*C[8] + C[7]*C[7] + C[6]*C[6] );
					M[2][0] = C[6]*L2;	M[2][1] = C[7]*L2;	M[2][2] = C[8]*L2;
					KarmaRowsToQuat( M, QC );

					// From the node's own (QC) to Karma's (QN) by the weight, unless they are as good as equal.
					float Q[4], Dw = QC[3] - QN[3], Dx = QC[0] - QN[0], Dy = QC[1] - QN[1], Dz = QC[2] - QN[2];
					if( !(fabsf( Dw )<=0.001f) || !(fabsf( Dx )<=0.001f) || !(fabsf( Dy )<=0.001f) || !(fabsf( Dz )<=0.001f) )
					{
						float To[4] = { QN[0], QN[1], QN[2], QN[3] };
						float Dot = QC[0]*QN[0] + QC[2]*QN[2] + QC[1]*QN[1] + QC[3]*QN[3];
						if( Dot<0.0 )
						{
							Dot = -Dot;
							To[0] = -QN[0];
							To[1] = -QN[1];
							To[2] = -QN[2];
							To[3] = -QN[3];
						}
						bool Slerp = false;
						if( 1.f - Dot>0.001f )
						{
							float Theta = (float)__builtin_acos( (double)Dot );
							if( !(Theta<0.001f) && !(3.1415925f - Theta<0.001f) && __builtin_isfinite( (double)Theta ) )
							{
								double Inv = 1.0/KarmaSin( Theta );
								double A = KarmaSin( (double)Theta*Rest )*Inv;
								double B = KarmaSin( (double)Theta*Weight )*Inv;
								Q[3] = (float)( To[3]*B + A*QC[3] );
								float T0 = (float)( To[0]*B ), T1 = (float)( To[1]*B ), T2 = (float)( B*To[2] );
								float F0 = (float)( QC[0]*A ), F1 = (float)( QC[1]*A );
								Q[2] = (float)( A*QC[2] + T2 );
								Q[0] = F0 + T0;
								Q[1] = F1 + T1;
								Slerp = true;
							}
						}
						if( !Slerp )
						{
							// Too near (or opposite) for the sines: in a line, normalised.
							float QW = To[3]*Weight + Rest*QC[3];
							float T0 = To[0]*Weight, T1 = Weight*To[1], T2 = Weight*To[2];
							float F0 = QC[0]*Rest, F1 = Rest*QC[1], F2 = Rest*QC[2];
							float X = F0 + T0, Y = F1 + T1, Z = F2 + T2;
							float Inv = 1.f/sqrtf( Z*Z + Y*Y + QW*QW + X*X );
							Q[0] = X*Inv;
							Q[1] = Inv*Y;
							Q[2] = Inv*Z;
							Q[3] = Inv*QW;
						}
					}
					else
					{
						Q[0] = QC[0];
						Q[1] = QC[1];
						Q[2] = QC[2];
						Q[3] = QC[3];
					}

					// The quaternion made rows (GlmAxisRotation's formula).
					float Y2 = Q[1] + Q[1], Z2 = Q[2] + Q[2], W2 = Q[3] + Q[3];
					float XX = (Q[0] + Q[0])*Q[0], YY = Y2*Q[1], ZZ = Z2*Q[2], XY = Y2*Q[0], XZ = Z2*Q[0], WX = W2*Q[0];
					float YZ = Z2*Q[1], WY = W2*Q[1], WZ = W2*Q[2];
					Res.r.vX.x = 1.f - (ZZ + YY);	Res.r.vX.y = WZ + XY;			Res.r.vX.z = XZ - WY;
					Res.r.vY.x = XY - WZ;			Res.r.vY.y = 1.f - (ZZ + XX);	Res.r.vY.z = YZ + WX;
					Res.r.vZ.x = WY + XZ;			Res.r.vZ.y = YZ - WX;			Res.r.vZ.z = 1.f - (YY + XX);
				}
				if( TranslationMode==0 )
					Res.t = Cur.t;
				else if( TranslationMode==1 )
					Res.t = New.t;
				else if( TranslationMode==2 )
				{
					float NY = New.t.y*Weight, NZ = New.t.z*Weight;
					float CY = Cur.t.y*Rest, CZ = Cur.t.z*Rest;
					Res.t.x = New.t.x*Weight + Cur.t.x*Rest;
					Res.t.y = CY + NY;
					Res.t.z = CZ + NZ;
				}
				if( ScaleMode==0 )
					Res.s = Cur.s;
				else if( ScaleMode==1 )
					Res.s = New.s;
				else if( ScaleMode==2 )
				{
					float NY = New.s.y*Weight, NZ = New.s.z*Weight;
					float CY = Cur.s.y*Rest, CZ = Cur.s.z*Rest;
					Res.s.x = New.s.x*Weight + Cur.s.x*Rest;
					Res.s.y = CY + NY;
					Res.s.z = CZ + NZ;
				}
				Node->NodeSetCoords( Res, false );
			}
		}
	}
	// The children, last first (the list's head has no object).
	TDatTreeItem<REntNode>* Link = static_cast<TDatTreeItem<REntNode>*>( Node )->ChildHead()->mPrev;
	TDatTreeItem<REntNode>* Prev = Link->mPrev;
	while( Link && Link->mObject )
	{
		KarmaUpdateNodes( Link->mObject, Parts, World, Base, Flip, Blend, Origin, RotationMode, TranslationMode, ScaleMode );
		Link = Prev;
		Prev = Prev->mPrev;
	}
}
GLM_HOOK( 0x1014f250, KarmaUpdateNodes )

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
			for( GlmUnsignedLong i=0; i<Impulses->mImpulses.mCount; i++ )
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
		KarmaUpdateNodes( Root, &mParts, &mWorldCoords, &mSetupWorldCoords, mFlip, Blend, &Origin,
			mBlendModes[0], mBlendModes[1], mBlendModes[2] );
	}
	for( GlmUnsignedLong i=0; i<mEntity->EntityGetNodeCount(); i++ )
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

// (Stock 0x1014eef0; every virtual function of the class is written, so it is put in place.)
AKarmaDriver::AKarmaDriver()
{}
GLM_HOOK_SYM( 0x1014eef0, "??0AKarmaDriver@GLM@@QAE@XZ" )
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
GlmUnsignedLong AKarmaDriver::StaticGetClassFlags()	{ return 0; }
// (Stock 0x1014d960.)
GlmUnsignedLong AKarmaImpulse::StaticGetClassFlags()	{ return 0; }

// (Stock 0x10151150: the constructor inline.)
AKarmaDriver* AKarmaDriver::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(AKarmaDriver) );
	memset( Memory, 0, sizeof(AKarmaDriver) );
	return Memory ? GlmConstruct<AKarmaDriver>( Memory ) : 0;
}
GLM_HOOK( 0x10151150, AKarmaDriver::StaticNew )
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
	mImpulseProp = 0;
	mStartTime = mThread->ThreadGetTime();
	mSetUp = false;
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
	if( mImpulseProp )
	{
		if( IEntProperty* Property = AbilityGetEntity()->EntityGetProperty( "KarmaImpulse" ) )
			Property->PropertyDestroy();
	}
	return Result;
}
GLM_HOOK_SYM( 0x1014e580, "?AbilityExit@AKarmaDriver@GLM@@UAE_NXZ" )


//
// The first time: unless another driver runs the entity's ragdoll (then this one's process waits, flag 0x10), the
// ragdoll is set up from the ragdoll object the attribute names, with the ground plane (editor) from the offset and
// normal parameters and the nodes in the first frame of the base script (put back afterwards); Karma's gravity is
// the parameter in the setup's frame, the entity gets the state ("KarmaState") and, if it has none, impulses
// ("KarmaImpulse"). Then, every time, the ragdoll steps by the thread's time (wrapped past the script's end) in
// seconds, blended by the process's blend. (Stock 0x101553d0.)
//
bool AKarmaDriver::AbilityEval()
{
	if( !mSetUp )
	{
		REntEntity* Entity = mThread->ThreadGetProcess()->ProcessGetEntity();
		if( !Entity )
			return false;
		if( Entity->EntityGetProperty( "KarmaState" ) )
		{
			if( IEntScriptProcess* Process = mThread->ThreadGetProcess() )
				Process->ProcessSetFlags( Process->ProcessGetFlags() | 0x10 );
			return false;
		}
		mSetUp = true;
		IEntScriptProcess* Process = mThread->ThreadGetProcess();
		if( Process )
			Process->ProcessSetFlags( Process->ProcessGetFlags() & ~0x10u );
		VCoords3 Ground;
		if( AClass::IParam* Param = mParams->FindParam( "GroundPlaneOffset" ) )
		{
			AClass::IParamValue* Z = Param->ParamGetValue( 2, true );
			AClass::IParamValue* Y = Param->ParamGetValue( 1, true );
			AClass::IParamValue* X = Param->ParamGetValue( 0, true );
			float ZValue = Z->ValueGetFloat();
			float YValue = Y->ValueGetFloat();
			Ground.t.x = X->ValueGetFloat();
			Ground.t.y = YValue;
			Ground.t.z = ZValue;
		}
		if( AClass::IParam* Param = mParams->FindParam( "GroundPlaneNormal" ) )
		{
			AClass::IParamValue* Z = Param->ParamGetValue( 2, true );
			AClass::IParamValue* Y = Param->ParamGetValue( 1, true );
			AClass::IParamValue* X = Param->ParamGetValue( 0, true );
			float ZValue = Z->ValueGetFloat();
			float YValue = Y->ValueGetFloat();
			float XValue = X->ValueGetFloat();
			// The axes of a camera at the origin looking along the normal (the stock's inline VCamera3 code: its
			// up (0,1,0), or (1,0,0) when the normal is nearly along that, crossed with the view, then the view
			// with that; a temporary camera, its frustum array made and freed).
			float NX = -XValue, NY = -YValue, NZ = -ZValue;
			float DZ = 0.f - NZ, DY = 0.f - NY, DX = 0.f - NX;
			float Inv = 1.f/sqrtf( DX*DX + DY*DY + DZ*DZ );
			float FX = Inv*DX, FY = DY*Inv, FZ = Inv*DZ;
			float FX0 = FX*0.f;
			float Dot = FZ*0.f + FX0 + FY;
			float UX = 0.f, UY = 1.f;
			if( 1.0 - (double)0.001f<(double)fabsf( Dot ) )
			{
				UX = 1.f;
				UY = 0.f;
			}
			float RZ = UX*FY - UY*FX;
			float RY = FX0 - UX*FZ;
			float RX = UY*FZ - FY*0.f;
			Inv = 1.f/sqrtf( RX*RX + RY*RY + RZ*RZ );
			float VXX = RX*Inv, VXY = RY*Inv, VXZ = RZ*Inv;
			float UpX = VXZ*FY - VXY*FZ;
			float UpY = VXX*FZ - VXZ*FX;
			float UpZ = VXY*FX - VXX*FY;
			Inv = 1.f/sqrtf( UpX*UpX + UpY*UpY + UpZ*UpZ );
			Ground.r.vX.x = VXX;		Ground.r.vX.y = VXY;		Ground.r.vX.z = VXZ;
			Ground.r.vY.x = Inv*UpX;	Ground.r.vY.y = Inv*UpY;	Ground.r.vY.z = Inv*UpZ;
			Ground.r.vZ.x = FX;			Ground.r.vZ.y = FY;			Ground.r.vZ.z = FZ;
		}
		{
			TDatArray<VCoords3> Frames( 0 );
			CDatString BaseName( mParams->FindParam( "BaseScript" )->ParamGetValue( 0, true )->ValueGetString() );
			IEntScript* BaseScript = 0;
			if( BaseName.mCount!=0 && BaseName.mCount!=1 )
				BaseScript = Entity->EntityGetAnimNamed( BaseName.mData ? BaseName.mData : "" );
			if( Process && (Process->ProcessGetFlags() & 0x40) )
				BaseScript = 0;
			else if( BaseScript )
			{
				((FScriptArray<VCoords3>&)Frames).AddNew( Entity->EntityGetNodeCount() );
				for( GlmUnsignedLong i=0; i<Frames.mCount; i++ )
					if( REntNode* Node = Entity->EntityGetNode( i, false ) )
						Frames.mData[i] = Node->NodeGetCoords( false );
				if( IEntScriptProcess* Base = BaseScript->EntScriptSpawnProcess( Entity ) )
				{
					Base->ProcessSetFrame( 0.f );
					Base->ProcessSetBlend( 1.f );
					Base->ProcessSetBlendTime( 0.f );
					Base->ProcessUpdate();
					Base->ProcessDestroy();
				}
			}
			void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RKarmaEntityState) );
			memset( Memory, 0, sizeof(RKarmaEntityState) );
			mState = Memory ? GlmConstruct<RKarmaEntityState>( Memory ) : 0;
			AClass::IParamValue* Scale = mParams->FindParam( "ScaleBlendMode" )->ParamGetValue( 0, true );
			AClass::IParamValue* Translation = mParams->FindParam( "TranslationBlendMode" )->ParamGetValue( 0, true );
			AClass::IParamValue* Rotation = mParams->FindParam( "RotationBlendMode" )->ParamGetValue( 0, true );
			AClass::IParamValue* RootMotion = mParams->FindParam( "HasRootMotion" )->ParamGetValue( 0, true );
			AClass::IParamValue* Attribute = mParams->FindParam( "RagdollAttribute" )->ParamGetValue( 0, true );
			GlmUnsignedLong ScaleMode = Scale->ValueGetInt();
			GlmUnsignedLong TranslationMode = Translation->ValueGetInt();
			GlmUnsignedLong RotationMode = Rotation->ValueGetInt();
			bool HasRootMotion = RootMotion->ValueGetInt()!=0;
			const char* AttributeName = Attribute->ValueGetString();
			if( !mState->StateSetup( Entity, Ground, AttributeName, HasRootMotion, RotationMode, TranslationMode, ScaleMode ) )
			{
				if( mState )
					delete mState;
				mState = 0;
			}
			if( BaseScript )
				for( GlmUnsignedLong i=0; i<Frames.mCount; i++ )
					if( REntNode* Node = Entity->EntityGetNode( i, false ) )
						Node->NodeSetCoords( Frames.mData[i], false );
			if( !mState )
				return false;
			if( AClass::IParam* Param = mParams->FindParam( "Gravity" ) )
			{
				AClass::IParamValue* Z = Param->ParamGetValue( 2, true );
				AClass::IParamValue* Y = Param->ParamGetValue( 1, true );
				AClass::IParamValue* X = Param->ParamGetValue( 0, true );
				float GZ = Z->ValueGetFloat();
				float GY = Y->ValueGetFloat();
				float GX = X->ValueGetFloat();
				const float* R = (const float*)&mState->mWorldCoords;
				float WZ = GY*R[7] + GZ*R[8] + GX*R[6];
				float WY = GY*R[4] + GZ*R[5] + GX*R[3];
				float WX = GY*R[1] + GZ*R[2] + GX*R[0];
				KarmaMdtWorldSetGravity( mState->mWorld, WX, WY, WZ );
			}
			Entity->EntitySetProperty( "KarmaState", mState, false );
			mImpulseProp = 0;
			if( !Entity->EntityGetProperty( "KarmaImpulse" ) )
			{
				void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RKarmaImpulseProp) );
				memset( Memory, 0, sizeof(RKarmaImpulseProp) );
				mImpulseProp = Memory ? GlmConstruct<RKarmaImpulseProp>( Memory ) : 0;
				Entity->EntitySetProperty( "KarmaImpulse", mImpulseProp, false );
			}
		}
	}
	if( !mState )
		return false;
	float FrameCount = mThread->ThreadGetProcess()->ProcessGetScript()->EntScriptGetFrameCount();
	float FrameRate = mThread->ThreadGetProcess()->ProcessGetScript()->EntScriptGetFrameRate();
	float Time = mThread->ThreadGetTime();
	while( Time<mStartTime )
		Time += FrameCount;
	float Delta = Time - mStartTime;
	mStartTime = Time;
	float Blend = mThread->ThreadGetProcess()->ProcessGetBlend();
	return mState->StateStep( Delta/FrameRate, Blend );
}
GLM_HOOK_SYM( 0x101553d0, "?AbilityEval@AKarmaDriver@GLM@@UAE_NXZ" )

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
	GlmUnsignedLong ImpulseIndex = Impulses->mImpulses.Add( 1 );	// (first: the array may move)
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
