/*=============================================================================
	GlmAbilities2.h: Golem's abilities on bones, nodes and points (part 6 of
	the rewrite, its second half: stock range 10168000-1017de60): playing a
	bone frames object on an entity's nodes (AApplyBoneFrames: every
	animation of the game's characters), turning nodes to look at a target
	(ANodeLook, ANodeLook2), reaching (ANodeReach), scaling (ANodeScale),
	blending nodes in and out (ANodeActivate), rotating and moving bones
	(ABoneRotator, ABoneRotator2, ABoneTranslator), two test abilities, and
	the abilities that move an entity's points (APoint*).

	An ability is an AAbility (GlmScripts.h) of a class made by its
	StaticGetClass, with the parameters its StaticClassInit defines; the
	thread of a script makes it, AbilityInit reads the parameters, then
	AbilityEval runs at every update.

	Layouts are the stock DLL's (the constructors, StaticNew, AbilityInit),
	checked by the static_asserts at the end. Member names are the
	parameters' names where a member holds one; others are mine, "(name?)"
	where the meaning is not settled. Several functions of these classes lie
	in the first half's range (10158000-10168000: constructors, destructors,
	StaticNew, some AbilityInit/Eval, ANodeLook's static helpers): that half
	writes them, with these declarations.
=============================================================================*/

#ifndef _INC_GLMABILITIES2
#define _INC_GLMABILITIES2

namespace GLM
{

//
// Three angles in radians (12 bytes; no exports of its own; ANodeLook's helpers take and return it). Names mine:
// the stock code keeps each within (-pi, pi] by turns of 2 pi (ANodeLook::StaticEulerNormalized, stock 0x10162c60).
//
class VEulers3
{
public:
	float	y, p, r;
};

/*-----------------------------------------------------------------------------
	Playing a bone frames object (RGemBoneFrames, GlmModel.h).
-----------------------------------------------------------------------------*/

//
// Plays a bone frames object on the entity's nodes (0x4c bytes): every update the frame (thread time times
// RateMultiplier plus StartFrame) is taken from the two frames around it, each bone's frame put in its model node's
// frame, the two blended (rotations by quaternions), and the result blended with the node's frame by the weight
// (BlendFactor, ramped by BlendIn/BlendOut, times the process's blend). Nodes whose own blend (REntNode slot 15:
// the engine's node filter) is below 1 are blended back towards their frame before the update. (Stock constructor
// 0x101663f0, destructor 0x101664a0.)
//
class GLM_API AApplyBoneFrames : public AAbility
{
public:
	// The node a bone of the frames object moves (8 bytes; stock array helpers 0x10163880, 0x10163920, 0x10166360).
	struct SBone
	{
		long		mNode;			// 0x00: the entity's node index; -1 none (not found, or excluded)
		float		mWeight;		// 0x04: 1 when found (not read again)
	};

	CRefPtr					mBoneFrames;			// 0x1c: RGemBoneFrames ("BoneFrames")
	float					mStartFrame;			// 0x20
	float					mRateMultiplier;		// 0x24
	TDatArray<SBone>		mBones;					// 0x28: by bone of the frames data
	float					mBlendFactor;			// 0x38
	float					mBlendInFrameCount;		// 0x3c
	float					mBlendOutStartFrame;	// 0x40
	float					mBlendOutFrameCount;	// 0x44
	bool					mUseFilterAsExclusion;	// 0x48

	AApplyBoneFrames( const AApplyBoneFrames& );
	AApplyBoneFrames();
	virtual ~AApplyBoneFrames();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	AApplyBoneFrames& operator=( const AApplyBoneFrames& );
	virtual bool AbilityEval();
	virtual bool AbilityInit();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static AApplyBoneFrames* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

/*-----------------------------------------------------------------------------
	Abilities on nodes.
-----------------------------------------------------------------------------*/

//
// Sets the blend of named nodes (0x2c bytes): "NodeNames" entries "-Name"/"+Name" (0 or 1), "--Name"/"++Name" (and
// the children), "NN%Name" (NN percent), "NN%%Name". (Stock constructor 0x10166660, destructor 0x101666b0.)
//
class GLM_API ANodeActivate : public AAbility
{
public:
	TDatArray<float>		mBlends;				// 0x1c: by node (name?)

	ANodeActivate( const ANodeActivate& );
	ANodeActivate();
	virtual ~ANodeActivate();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	ANodeActivate& operator=( const ANodeActivate& );
	virtual bool AbilityEval();
	virtual bool AbilityExit();
	virtual bool AbilityInit();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static ANodeActivate* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

// Scales a node (0x2c bytes). (Stock constructor 0x10164860.)
class GLM_API ANodeScale : public AAbility
{
public:
	float					mScaleStart;			// 0x1c
	float					mScaleEnd;				// 0x20
	float					mFrameCount;			// 0x24
	bool					mUseProcessBlend;		// 0x28

	ANodeScale( const ANodeScale& );
	ANodeScale();
	virtual ~ANodeScale();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	ANodeScale& operator=( const ANodeScale& );
	virtual bool AbilityEval();
	virtual bool AbilityExit();
	virtual bool AbilityInit();
	bool ApplyScale( float Scale, float Blend );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static ANodeScale* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

// Pulls nodes towards a point (0x24 bytes). Registered, but no model file names it. (Stock constructor 0x101649b0.)
class GLM_API ANodeGravity : public AAbility
{
public:
	float					mRadius;				// 0x1c
	float					mStrength;				// 0x20

	ANodeGravity( const ANodeGravity& );
	ANodeGravity();
	virtual ~ANodeGravity();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	ANodeGravity& operator=( const ANodeGravity& );
	virtual bool AbilityEval();
	virtual bool AbilityInit();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static ANodeGravity* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

// Turns a chain of nodes so that its end reaches a target (0x20 bytes). (Stock constructor 0x10164af0.)
class GLM_API ANodeReach : public AAbility
{
public:
	long					mIterations;			// 0x1c

	ANodeReach( const ANodeReach& );
	ANodeReach();
	virtual ~ANodeReach();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	ANodeReach& operator=( const ANodeReach& );
	virtual bool AbilityEval();
	virtual bool AbilityInit();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static ANodeReach* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

// Turns a node to look at a target (0x34 bytes). (Stock constructor 0x10164c20.)
class GLM_API ANodeLook : public AAbility
{
public:
	union
	{
		unsigned long		mRetailUnknown1c[4];	// 0x1c (the constructor clears the first three)
		struct
		{
			float			mEulers[3];				// 0x1c: the angles the node is turned by now (AbilityEval keeps them)
			float			mLastTime;				// 0x28: the thread's time at the last evaluation (AbilityInit clears it)
		};
	};
	bool					mIsRelative;			// 0x2c
	bool					mAffectChildren;		// 0x2d
	bool					mLocalOrigin;			// 0x2e
	bool					mUseDefault;			// 0x2f
	bool					mUseProcessBlend;		// 0x30

	ANodeLook( const ANodeLook& );
	ANodeLook();
	virtual ~ANodeLook();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	ANodeLook& operator=( const ANodeLook& );
	virtual bool AbilityEval();
	virtual bool AbilityInit();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static VEulers3 StaticEulerNormalized( const VEulers3& Eulers );
	static float StaticFixedTurn( float From, float To, float Max );
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static ANodeLook* StaticNew();
	static VAxes3 StaticVectorToAxes( const VVec3& Dir );
private:
	GLM_DATA static AClass* sClass;
};

// The second version of ANodeLook (0x34 bytes). (Stock constructor 0x10165220.)
class GLM_API ANodeLook2 : public AAbility
{
public:
	union
	{
		unsigned long		mRetailUnknown1c[4];	// 0x1c (the constructor clears the first three)
		struct
		{
			float			mEulers[3];				// 0x1c: the angles the node is turned by now (AbilityEval keeps them)
			float			mLastTime;				// 0x28: the thread's time over the script's frame rate at the last evaluation
		};
	};
	bool					mIsRelative;			// 0x2c
	bool					mAffectChildren;		// 0x2d
	bool					mLocalOrigin;			// 0x2e
	bool					mUseDefault;			// 0x2f
	bool					mUseProcessBlend;		// 0x30

	ANodeLook2( const ANodeLook2& );
	ANodeLook2();
	virtual ~ANodeLook2();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	ANodeLook2& operator=( const ANodeLook2& );
	virtual bool AbilityEval();
	virtual bool AbilityInit();
	virtual RClass* GetClass();
	static VEulers3 StaticClampEulersNoRoll( const VEulers3& Eulers, float MaxYaw, float MaxPitch, const VEulers3& Center );
	static void StaticClassInit();
	static VEulers3 StaticEulerNormalized( const VEulers3& Eulers );
	static float StaticFixedTurn( float From, float To, float Max );
	static float StaticFixedTurnCrippled( float From, float To, float Max, REntNode* Node );
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static ANodeLook2* StaticNew();
	static VAxes3 StaticNodeDeltaAxes( REntNode* Node, REntNode* Other );
	static VCoords3 StaticRepairCoords( const VCoords3& Coords );
	static VAxes3 StaticVectorToAxes( const VVec3& Dir );
	static VEulers3 StaticVectorToEulersNoRoll( const VVec3& Dir, float Roll );
private:
	GLM_DATA static AClass* sClass;
};

/*-----------------------------------------------------------------------------
	Abilities on bones (nodes by name).
-----------------------------------------------------------------------------*/

// Rotates bones by an offset over the frames (0x48 bytes; angles in radians). (Stock constructor 0x101642c0.)
class GLM_API ABoneRotator : public AAbility
{
public:
	float					mFrameCount;			// 0x1c
	float					mRotationOffset[3];		// 0x20: radians
	float					mDurationStart[3];		// 0x2c
	float					mDurationEnd[3];		// 0x38
	bool					mBlendRotationOffset;	// 0x44

	ABoneRotator( const ABoneRotator& );
	ABoneRotator();
	virtual ~ABoneRotator();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	ABoneRotator& operator=( const ABoneRotator& );
	virtual bool AbilityEval();
	virtual bool AbilityInit();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static ABoneRotator* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

// Rotates bones from a start to an end rotation along a rate curve (0x64 bytes; the curve is part 6a's spline,
// GlmAbilities1.h). (Stock constructor 0x10166ab0.)
class GLM_API ABoneRotator2 : public AAbility
{
public:
	float					mFrameCount;			// 0x1c
	float					mStartRotation[3];		// 0x20: radians
	float					mEndRotation[3];		// 0x2c: radians
	float					mStartRate;				// 0x38
	float					mEndRate;				// 0x3c
	RGemLipsyncCurveData::SSpline	mRate;			// 0x40: keys (0, 0, StartRate), (1, 1, EndRate): the share of the way

	ABoneRotator2( const ABoneRotator2& );
	ABoneRotator2();
	virtual ~ABoneRotator2();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	ABoneRotator2& operator=( const ABoneRotator2& );
	virtual bool AbilityEval();
	virtual bool AbilityInit();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static ABoneRotator2* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

// Moves bones from a start to an end position with a rate curve (0x68 bytes). (Stock constructor 0x10166cf0.)
class GLM_API ABoneTranslator : public AAbility
{
public:
	float					mFrameCount;			// 0x1c
	float					mStartPosition[3];		// 0x20
	float					mEndPosition[3];		// 0x2c
	float					mStartRate;				// 0x38
	float					mEndRate;				// 0x3c
	bool					mIsRelative;			// 0x40
	RGemLipsyncCurveData::SSpline	mRate;			// 0x44: keys (0, 0, StartRate), (1, 1, EndRate): the share of the way

	ABoneTranslator( const ABoneTranslator& );
	ABoneTranslator();
	virtual ~ABoneTranslator();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	ABoneTranslator& operator=( const ABoneTranslator& );
	virtual bool AbilityEval();
	virtual bool AbilityInit();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static ABoneTranslator* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

// A test: rotates bones back and forth (0x3c bytes). (Stock constructor 0x10164540.)
class GLM_API ABoneOscillatorTest : public AAbility
{
public:
	float					mRepeatFrameCount;		// 0x1c
	float					mAngleDegreeLimits[3];	// 0x20
	float					mAngleRateMultipliers[3];	// 0x2c
	bool					mUseProcessBlend;		// 0x38

	ABoneOscillatorTest( const ABoneOscillatorTest& );
	ABoneOscillatorTest();
	virtual ~ABoneOscillatorTest();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	ABoneOscillatorTest& operator=( const ABoneOscillatorTest& );
	virtual bool AbilityEval();
	virtual bool AbilityInit();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static ABoneOscillatorTest* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

// A test: rotates bones by noise (0x34 bytes). (Stock constructor 0x10164700.)
class GLM_API ABoneNoiseTest : public AAbility
{
public:
	float					mAngleDegreeLimits[3];	// 0x1c
	float					mAngleRateMultipliers[3];	// 0x28

	ABoneNoiseTest( const ABoneNoiseTest& );
	ABoneNoiseTest();
	virtual ~ABoneNoiseTest();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	ABoneNoiseTest& operator=( const ABoneNoiseTest& );
	virtual bool AbilityEval();
	virtual bool AbilityInit();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static ABoneNoiseTest* StaticNew();
	static float StaticNoise( float X );
private:
	GLM_DATA static AClass* sClass;
};

/*-----------------------------------------------------------------------------
	Abilities on an entity's points (vertex evaluation: AbilityVertexEval).
-----------------------------------------------------------------------------*/

// Pulls the points towards a point (0x28 bytes); also a modifier of the entity's attachments. (Stock
// constructor 0x1017b670.)
class GLM_API APointGravity : public AAbility, public IEntAttachmentModifier
{
public:
	float					mRadius;				// 0x20
	float					mStrength;				// 0x24

	APointGravity( const APointGravity& );
	APointGravity();
	virtual ~APointGravity();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	APointGravity& operator=( const APointGravity& );
	virtual bool AbilityExit();
	virtual bool AbilityInit();
	virtual bool AbilityVertexEval( CEntVertexEval& Eval );
	virtual EEntVertexEvalBufferUse AbilityVertexEvalGetUse( EEntVertexEvalBuffer Buffer );
	virtual RClass* GetClass();
	virtual VCoords3 ModifierUpdateCoords( const VCoords3& Coords );
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static APointGravity* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

// A shock wave through the points (0x2c bytes). (Stock constructor 0x1017b7d0.)
class GLM_API APointShockwave : public AAbility
{
public:
	float					mRadius;				// 0x1c
	float					mShockFrameCount;		// 0x20
	float					mThickness;				// 0x24
	float					mStrength;				// 0x28

	APointShockwave( const APointShockwave& );
	APointShockwave();
	virtual ~APointShockwave();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	APointShockwave& operator=( const APointShockwave& );
	virtual bool AbilityInit();
	virtual bool AbilityVertexEval( CEntVertexEval& Eval );
	virtual EEntVertexEvalBufferUse AbilityVertexEvalGetUse( EEntVertexEvalBuffer Buffer );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static APointShockwave* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

// Ripples through the points (0x30 bytes). (Stock constructor 0x1017b920.)
class GLM_API APointRippler : public AAbility
{
public:
	float					mRadius;				// 0x1c
	float					mRippleFrameCount;		// 0x20
	float					mThickness;				// 0x24
	float					mStrength;				// 0x28
	float					mNormalWarpFactor;		// 0x2c

	APointRippler( const APointRippler& );
	APointRippler();
	virtual ~APointRippler();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	APointRippler& operator=( const APointRippler& );
	virtual bool AbilityInit();
	virtual bool AbilityVertexEval( CEntVertexEval& Eval );
	virtual EEntVertexEvalBufferUse AbilityVertexEvalGetUse( EEntVertexEvalBuffer Buffer );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static APointRippler* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

// Flattens the points onto a plane (0x34 bytes). (Stock constructor 0x1017ba80.)
class GLM_API APointFlattener : public AAbility
{
public:
	float					mVertOffset;			// 0x1c
	float					mVertHeight;			// 0x20
	float					mVertThickness;			// 0x24
	float					mFlattenFrameCount;		// 0x28
	long					mVertAxis;				// 0x2c
	bool					mUseRootAdjust;			// 0x30

	APointFlattener( const APointFlattener& );
	APointFlattener();
	virtual ~APointFlattener();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	APointFlattener& operator=( const APointFlattener& );
	virtual bool AbilityInit();
	virtual bool AbilityVertexEval( CEntVertexEval& Eval );
	virtual EEntVertexEvalBufferUse AbilityVertexEvalGetUse( EEntVertexEvalBuffer Buffer );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static APointFlattener* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

// Plumps the points out along their normals (0x24 bytes). (Stock constructor 0x1017bbe0.)
class GLM_API APointPlumper : public AAbility
{
public:
	float					mRadius;				// 0x1c
	float					mPlumpFrameCount;		// 0x20

	APointPlumper( const APointPlumper& );
	APointPlumper();
	virtual ~APointPlumper();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	APointPlumper& operator=( const APointPlumper& );
	virtual bool AbilityInit();
	virtual bool AbilityVertexEval( CEntVertexEval& Eval );
	virtual EEntVertexEvalBufferUse AbilityVertexEvalGetUse( EEntVertexEvalBuffer Buffer );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static APointPlumper* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

/*-----------------------------------------------------------------------------
	The layouts, as the stock code has them.
-----------------------------------------------------------------------------*/

GLM_LAYOUT( sizeof(VEulers3)==12 && sizeof(AApplyBoneFrames::SBone)==8 );
GLM_LAYOUT( sizeof(AApplyBoneFrames)==0x4c && __builtin_offsetof(AApplyBoneFrames,mBoneFrames)==0x1c && __builtin_offsetof(AApplyBoneFrames,mBones)==0x28 );
GLM_LAYOUT( __builtin_offsetof(AApplyBoneFrames,mBlendFactor)==0x38 && __builtin_offsetof(AApplyBoneFrames,mUseFilterAsExclusion)==0x48 );
GLM_LAYOUT( sizeof(ANodeActivate)==0x2c && sizeof(ANodeScale)==0x2c && __builtin_offsetof(ANodeScale,mUseProcessBlend)==0x28 );
GLM_LAYOUT( sizeof(ANodeGravity)==0x24 && sizeof(ANodeReach)==0x20 );
GLM_LAYOUT( sizeof(ANodeLook)==0x34 && __builtin_offsetof(ANodeLook,mIsRelative)==0x2c && __builtin_offsetof(ANodeLook,mUseProcessBlend)==0x30 );
GLM_LAYOUT( sizeof(ANodeLook2)==0x34 && __builtin_offsetof(ANodeLook2,mIsRelative)==0x2c && __builtin_offsetof(ANodeLook2,mUseProcessBlend)==0x30 );
GLM_LAYOUT( __builtin_offsetof(ANodeLook,mLastTime)==0x28 && __builtin_offsetof(ANodeLook2,mEulers)==0x1c && __builtin_offsetof(ANodeLook2,mLastTime)==0x28 );
GLM_LAYOUT( sizeof(ABoneRotator)==0x48 && __builtin_offsetof(ABoneRotator,mBlendRotationOffset)==0x44 );
GLM_LAYOUT( sizeof(ABoneRotator2)==0x64 && __builtin_offsetof(ABoneRotator2,mRate)==0x40 );
GLM_LAYOUT( sizeof(ABoneTranslator)==0x68 && __builtin_offsetof(ABoneTranslator,mRate)==0x44 );
GLM_LAYOUT( sizeof(ABoneOscillatorTest)==0x3c && __builtin_offsetof(ABoneOscillatorTest,mUseProcessBlend)==0x38 && sizeof(ABoneNoiseTest)==0x34 );
GLM_LAYOUT( sizeof(APointGravity)==0x28 && __builtin_offsetof(APointGravity,mRadius)==0x20 );
GLM_LAYOUT( sizeof(APointShockwave)==0x2c && sizeof(APointRippler)==0x30 && sizeof(APointFlattener)==0x34 && sizeof(APointPlumper)==0x24 );
GLM_LAYOUT( __builtin_offsetof(APointFlattener,mVertAxis)==0x2c && __builtin_offsetof(APointFlattener,mUseRootAdjust)==0x30 );

} // namespace GLM

#endif
