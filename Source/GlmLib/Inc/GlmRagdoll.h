/*=============================================================================
	GlmRagdoll.h: Golem's Karma ragdolls (part 5 of the rewrite): the ability
	that turns an entity into a ragdoll (AKarmaDriver) and the one that pushes
	a ragdoll (AKarmaImpulse), the properties through which the engine gives
	an entity its Karma world (RKarmaSetupProp) and its impulses
	(RKarmaImpulseProp), and the ragdoll's state (RKarmaEntityState). Karma
	itself is MathEngine's SDK, linked (in the hybrid build: the stock DLL's
	copy, called by address; GlmRagdoll.cpp). The ragdoll's description is
	RGemRagdollData (part 4, GlmModel.h). Engine's view of the properties and
	of IEntKarmaEvent: Engine/Inc/Retail/GlmLib.h.
=============================================================================*/

#ifndef _INC_GLMRAGDOLL
#define _INC_GLMRAGDOLL

namespace GLM
{

class RKarmaEntityState;

// The callback of a ragdoll's events (RKarmaSetupProp::mCallback): 0 set up, 2 (name?) state taken, 3 stepped,
// 4 torn down, 5 gone (Engine's LegendKarmaEvent says what each means to it).
typedef void (__cdecl* FKarmaEventCallback)( int Event, class IEntKarmaEvent* Info );

//
// What the events of a ragdoll are about: the state's second base (at 0x14; stock table 0x1022cab8). Names are
// Engine's (GlmLib.h).
//
class IEntKarmaEvent
{
public:
	virtual REntEntity* EventGetEntity() = 0;						// 0 (stock 0x10151480)
	virtual void* EventGetOwner() = 0;								// 1 (0x10151490) the setup's mCallbackOwner
	virtual bool EventHasRootMotion() = 0;							// 2 (0x101514a0)
	virtual GlmUnsignedLong EventGetConstraintCount() = 0;			// 3 (0x101514b0)
	virtual void* EventGetConstraint( GlmUnsignedLong Index ) = 0;	// 4 (0x101514c0) an MdtConstraintID
	virtual GlmUnsignedLong EventGetBodyCount() = 0;					// 5 (0x101514d0) the ragdoll's parts
	virtual void* EventGetBody( GlmUnsignedLong Index ) = 0;			// 6 (0x101514e0) the part's MdtBodyID, 0 without one
};

//
// The property "KarmaSetup" (0x74 bytes): what the engine gives an entity that may become a ragdoll. The Karma
// handles are pointers to the engine's (an McdFrameworkID*, ...). (Stock constructor 0x1014ec50.)
//
class GLM_API RKarmaSetupProp : public REntPropertyObject
{
public:
	VCoords3				mWorldCoords;	// 0x14: where the ragdoll puts the Karma world in the entity (identity)
	void*					mOwner;			// 0x50: the engine's actor
	void*					mFramework;		// 0x54: McdFrameworkID*
	void*					mSpace;			// 0x58: McdSpaceID*
	void*					mBridge;		// 0x5c: MstBridgeID*
	void*					mWorld;			// 0x60: MdtWorldID*
	void*					mMemoryApi;		// 0x64: the engine's MeMemoryAPI
	void*					mPoolApi;		// 0x68: the engine's MePoolAPI
	FKarmaEventCallback		mCallback;		// 0x6c
	void*					mCallbackOwner;	// 0x70

	RKarmaSetupProp( const RKarmaSetupProp& );
	RKarmaSetupProp();
	virtual ~RKarmaSetupProp();
	virtual RClass* GetClass();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RKarmaSetupProp& operator=( const RKarmaSetupProp& );
	static void StaticClassInit();
	static RClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RKarmaSetupProp* StaticNew();
private:
	GLM_DATA static RClass* sClass;
};

//
// The property "KarmaImpulse" (0x24 bytes): impulses waiting for the ragdoll (AKarmaImpulse adds them; the driver
// applies them at its next step). (Stock constructor 0x10151af0.)
//
class GLM_API RKarmaImpulseProp : public REntPropertyObject
{
public:
	struct SImpulse
	{
		CGemRefString	mNode;				// 0x00
		float			mImpulse[3];		// 0x04
		bool			mAdjustForMass;		// 0x10: mImpulse is a velocity (times the part's mass)
	};
	TDatArray<SImpulse>		mImpulses;		// 0x14

	RKarmaImpulseProp( const RKarmaImpulseProp& );
	RKarmaImpulseProp();
	virtual ~RKarmaImpulseProp();
	virtual RClass* GetClass();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RKarmaImpulseProp& operator=( const RKarmaImpulseProp& );
	static void StaticClassInit();
	static RClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RKarmaImpulseProp* StaticNew();
private:
	GLM_DATA static RClass* sClass;
};

//
// A ragdoll at run time: the property "KarmaState" the driver gives the entity (0x168 bytes). Not exported;
// registered as "RKarmaEntityState" (stock StaticGetClass 0x10152150, StaticNew 0x10151500, constructor
// 0x101512f0, tables 0x1022cad4 and 0x1022cab8).
//
class RKarmaEntityState : public REntPropertyObject, public IEntKarmaEvent
{
public:
	// A part of the ragdoll (0x6c bytes): a node with its body and its collision model.
	struct SPart
	{
		VCoords3		mCoords;				// 0x00 (identity): the solid's frame in its node (axes turned for
												// cylinders and capsules)
		VVec3			mScale;					// 0x3c: the node's scale in the world times the solid's
		float			mMass;					// 0x48: an impulse's velocity is scaled by it (AdjustForMass)
		bool			mHasBody;				// 0x4c
		void*			mBody;					// 0x50: MdtBodyID
		bool			mHasModel;				// 0x54
		void*			mModel;					// 0x58: McdModelID
		void*			mGeometry;				// 0x5c: McdGeometryID
		// The collision model's user data (the McdModel's at +0x74 points here; for the engine's contacts).
		REntNode*		mUserNode;				// 0x60
		float			mUserMass;				// 0x64
		void*			mUserOwner;				// 0x68: the setup's mOwner (0: Golem's own world)
		SPart() {}								// (only the frame: the array's constructor 0x1014e920)
	};

	void*					mFramework;			// 0x18: McdFrameworkID
	void*					mSpace;				// 0x1c: McdSpaceID
	void*					mBridge;			// 0x20: MstBridgeID
	void*					mWorld;				// 0x24: MdtWorldID
	REntEntity*				mEntity;			// 0x28
	RGemRagdoll*			mRagdoll;			// 0x2c: the ragdoll object the driver's attribute names
	TDatArray<SPart>		mParts;				// 0x30: by node index
	TDatArray<void*>		mConstraints;		// 0x40: MdtConstraintIDs
	void*					mGroundGeometry;	// 0x50: (Golem's own world) McdGeometryID of the ground plane
	void*					mGroundModel;		// 0x54: its McdModelID
	float					mGroundTransform[16];	// 0x58: its transform (Karma's 4x4)
	VCoords3				mWorldCoords;		// 0x98: the Karma world in the entity's: the setup's (copied after
												// the engine's events 0 and 2), or y up scaled by 50
	VCoords3				mSetupWorldCoords;	// 0xd4: mWorldCoords at the set-up (the node update's base)
	bool					mFlip;				// 0x110: mWorldCoords mirrors (its rows' determinant is negative)
	bool					mOwnWorld;			// 0x111: Golem's own Karma world (no "KarmaSetup")
	unsigned char			mRetailUnknown112[2];	// 0x112
	VCoords3				mRootCoords;		// 0x114: the model's root node in the entity's root node, at the set-up
	FKarmaEventCallback		mCallback;			// 0x150: the setup's
	void*					mCallbackOwner;		// 0x154: the setup's
	bool					mHasRootMotion;		// 0x158: the driver's "HasRootMotion"
	unsigned char			mRetailUnknown159[3];	// 0x159
	GlmUnsignedLong			mBlendModes[3];		// 0x15c: the driver's RotationBlendMode, TranslationBlendMode, ScaleBlendMode

	RKarmaEntityState();						// (stock 0x101512f0)
	virtual ~RKarmaEntityState();				// (stock 0x10151590)
	virtual RClass* GetClass();					// (stock 0x101522a0)
	REntEntity* EventGetEntity();
	void* EventGetOwner();
	bool EventHasRootMotion();
	GlmUnsignedLong EventGetConstraintCount();
	void* EventGetConstraint( GlmUnsignedLong Index );
	GlmUnsignedLong EventGetBodyCount();
	void* EventGetBody( GlmUnsignedLong Index );
	bool StateSetup( REntEntity* Entity, const VCoords3& Ground, const char* RagdollAttribute, bool HasRootMotion,
		GlmUnsignedLong RotationMode, GlmUnsignedLong TranslationMode, GlmUnsignedLong ScaleMode );	// (stock 0x101522b0)
	bool StateTeardown();						// (stock 0x1014e3a0)
	bool StateStep( float Delta, float Blend );	// (stock 0x10154f00)
	static RClass* StaticGetClass();			// (stock 0x10152150)
	static RObject* StaticNew();				// (stock 0x10151500)
	static void operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
};

//
// The ability that runs an entity as a Karma ragdoll (0x2c bytes): sets the ragdoll up from the entity's ragdoll
// object (the blueprint attribute "RagdollAttribute" names) and steps it. (Stock StaticNew 0x10151150.)
//
class GLM_API AKarmaDriver : public AAbility
{
public:
	RKarmaEntityState*		mState;				// 0x1c
	RKarmaImpulseProp*		mImpulseProp;		// 0x20: the "KarmaImpulse" the driver gave the entity (0: it had one)
	float					mStartTime;			// 0x24: the thread's time at AbilityInit, then at the last step
	bool					mSetUp;				// 0x28: the ragdoll was set up (or tried) at the first AbilityEval

	AKarmaDriver( const AKarmaDriver& );
	AKarmaDriver();
	virtual ~AKarmaDriver();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	AKarmaDriver& operator=( const AKarmaDriver& );
	virtual bool AbilityEval();
	virtual bool AbilityExit();
	virtual bool AbilityInit();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static AKarmaDriver* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

// The ability that pushes a ragdoll once (0x1c bytes: nothing of its own). (Stock StaticNew 0x10151190.)
class GLM_API AKarmaImpulse : public AAbility
{
public:
	AKarmaImpulse( const AKarmaImpulse& );
	AKarmaImpulse();
	virtual ~AKarmaImpulse();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	AKarmaImpulse& operator=( const AKarmaImpulse& );
	virtual bool AbilityEval();
	virtual bool AbilityExit();
	virtual bool AbilityInit();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static AKarmaImpulse* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

GLM_LAYOUT( sizeof(RKarmaSetupProp)==0x74 && __builtin_offsetof(RKarmaSetupProp,mWorldCoords)==0x14 );
GLM_LAYOUT( __builtin_offsetof(RKarmaSetupProp,mOwner)==0x50 && __builtin_offsetof(RKarmaSetupProp,mCallback)==0x6c );
GLM_LAYOUT( sizeof(RKarmaImpulseProp::SImpulse)==0x14 && sizeof(RKarmaImpulseProp)==0x24 );
GLM_LAYOUT( sizeof(RKarmaEntityState::SPart)==0x6c && __builtin_offsetof(RKarmaEntityState::SPart,mBody)==0x50 );
GLM_LAYOUT( sizeof(RKarmaEntityState)==0x168 && __builtin_offsetof(RKarmaEntityState,mEntity)==0x28 );
GLM_LAYOUT( __builtin_offsetof(RKarmaEntityState,mParts)==0x30 && __builtin_offsetof(RKarmaEntityState,mConstraints)==0x40 );
GLM_LAYOUT( __builtin_offsetof(RKarmaEntityState,mWorldCoords)==0x98 && __builtin_offsetof(RKarmaEntityState,mOwnWorld)==0x111 );
GLM_LAYOUT( __builtin_offsetof(RKarmaEntityState,mCallback)==0x150 && __builtin_offsetof(RKarmaEntityState,mHasRootMotion)==0x158 );
GLM_LAYOUT( sizeof(AKarmaDriver)==0x2c && __builtin_offsetof(AKarmaDriver,mStartTime)==0x24 && sizeof(AKarmaImpulse)==0x1c );

} // namespace GLM

#endif
