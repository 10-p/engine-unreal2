/*=============================================================================
	GlmAbilities1.h: the abilities of the stock module 10158000-10162800
	(part 6a of the rewrite, <work folder>/analysis/glmlib/MAP.md): lip sync
	(AApplyLipsyncCurve and the data of a lip sync curve), child scripts,
	hiding an entity, sounds (editor only), material fades, and the surface
	walkers (an ability and the attachment class it drives). Abilities are
	what the threads of a script run (AAbility, GlmScripts.h).

	Layouts are the stock DLL's, checked by the static_asserts at the end;
	where a member is read is said with the stock address of the code that
	shows it. Member names are mine, "(name?)" where the meaning is not
	settled.
=============================================================================*/

#ifndef _INC_GLMABILITIES1
#define _INC_GLMABILITIES1

namespace GLM
{

class RGemBoneFrames;

/*-----------------------------------------------------------------------------
	Lip sync.
-----------------------------------------------------------------------------*/

//
// The data of a lip sync curve (0x60 bytes): the curve's source text (the object's attribute TextLength says how
// long it is) and, read from it, a curve of weights for each of the 16 visemes. (Stock constructor 0x1015a750.)
//
class GLM_API RGemLipsyncCurveData : public RGemObjectData
{
public:
	// A cubic piece of a curve between two keys: the Newton coefficients of the Hermite cubic (stock 0x10158670).
	struct SPiece
	{
		float			mCoefs[4];		// 0x00
	};
	//
	// A curve through keys (frame, value, slope), a cubic Hermite piece between each two keys (0x24 bytes; the
	// pieces are made at the first evaluation).
	//
	struct SSpline
	{
		TDatArray<VVec3>	mKeys;		// 0x00
		TDatArray<SPiece>	mPieces;	// 0x10: one fewer than the keys
		bool				mBuilt;		// 0x20
		SSpline() : mBuilt( false ) {}
		SSpline( const SSpline& Other );									// (stock 0x101580f0)
		SSpline& operator=( const SSpline& Other )
		{
			mKeys = Other.mKeys;		// (stock 0x10157000)
			mPieces = Other.mPieces;	// (stock 0x101570c0)
			mBuilt = Other.mBuilt;
			return *this;
		}
		~SSpline() {}														// (stock 0x10158950: the pieces, then the keys)
		bool SplineBuild();													// (stock 0x101593a0)
		float SplineEval( float X );										// (stock 0x101594a0): 0 when it cannot be made
		float PieceEval( float X, const VVec3* Keys, const SPiece* Piece );	// (stock 0x10158150)
		void PieceBuild( const VVec3* Keys, SPiece* Piece );				// (stock 0x10158670)
	};
	// A viseme's curve (0x2c bytes; constructed inline: stock 0x10159060).
	struct SCurve
	{
		float				mMin;		// 0x00: of the keys' frames (FLT_MAX when there are none)
		float				mMax;		// 0x04 (-FLT_MAX)
		SSpline				mSpline;	// 0x08
		SCurve() {}
	};
	// The curves, by viseme: what the weights of a frame are taken from (`this` of the stock functions).
	class CCurves : public TDatArray<SCurve>
	{
	public:
		VCoords3* CurvesBlend( VCoords3* Result, float Frame, const VCoords3* Frames );	// (stock 0x101595e0)
	};

	CDatString				mText;		// 0x38: the source text
	CCurves					mCurves;	// 0x48: by viseme (16; 0, silence, has no keys)
	float					mFrameRate;	// 0x58
	float					mFrameCount;// 0x5c

	RGemLipsyncCurveData( const RGemLipsyncCurveData& );
	RGemLipsyncCurveData();
	virtual ~RGemLipsyncCurveData();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	RGemLipsyncCurveData& operator=( const RGemLipsyncCurveData& );
	virtual bool GemObjDataLoad( IFileRead* File, unsigned long Version );
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectDataClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static RGemLipsyncCurveData* StaticNew();
	bool LoadText( const char* Text, bool Functions );		// (stock 0x101589a0: "LoadVisemeText")
private:
	GLM_DATA static RGemObjectDataClass* sClass;
};

//
// The lip sync ability (0x3c bytes): moves the nodes of the viseme bone frames by the weights of a lip sync curve.
// (Stock constructor 0x101582d0.)
//
class GLM_API AApplyLipsyncCurve : public AAbility
{
public:
	// A node the visemes move (0x3c8 bytes; stock constructor 0x10157300): its frame in each of the 16 viseme poses.
	struct SBoneFrames
	{
		unsigned long	mNode;			// 0x00: index of the entity's node; -1 none (not made by the constructor)
		float			mWeight;		// 0x04: 1 (not made by the constructor)
		VCoords3		mCoords[16];	// 0x08
		SBoneFrames() {}
	};

	CRefPtr					mCurve;		// 0x1c: the RGemLipsyncCurve
	CRefPtr					mBoneFrames;// 0x20: the RGemBoneFrames of the viseme poses
	TDatArray<SBoneFrames>	mNodes;		// 0x24
	float					mStartFrame;// 0x34
	float					mRate;		// 0x38: RateMultiplier

	AApplyLipsyncCurve( const AApplyLipsyncCurve& );
	AApplyLipsyncCurve();
	virtual ~AApplyLipsyncCurve();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	AApplyLipsyncCurve& operator=( const AApplyLipsyncCurve& );
	virtual bool AbilityEval();
	virtual bool AbilityInit();
protected:
	bool BoneFramesEval( float Frame, TDatArray<VCoords3>& Coords );
public:
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static AApplyLipsyncCurve* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

/*-----------------------------------------------------------------------------
	General abilities.
-----------------------------------------------------------------------------*/

//
// Runs another script of the entity as a child process of the thread (0x28 bytes). (Stock StaticNew 0x1015f280:
// the constructor inline.)
//
class GLM_API AExecChildScript : public AAbility
{
public:
	IEntScriptProcess*		mProcess;	// 0x1c: the child's
	float					mRate;		// 0x20: RateMultiplier
	float					mStartFrame;// 0x24

	AExecChildScript( const AExecChildScript& );
	AExecChildScript();
	virtual ~AExecChildScript();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	AExecChildScript& operator=( const AExecChildScript& );
	virtual bool AbilityEval();
	virtual bool AbilityExit();
	virtual bool AbilityInit();
	virtual bool AbilityVertexEval( CEntVertexEval& Eval );
	virtual EEntVertexEvalBufferUse AbilityVertexEvalGetUse( EEntVertexEvalBuffer Buffer );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static AExecChildScript* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

//
// How many hide abilities run on an entity: its property "HideEntityRefCount" (0x18 bytes). (Stock StaticNew
// 0x1015f2c0: the constructor inline.)
//
class GLM_API RAbilHideEntityProp : public REntPropertyObject
{
public:
	unsigned long			mCount;		// 0x14

	RAbilHideEntityProp( const RAbilHideEntityProp& );
	RAbilHideEntityProp();
	virtual ~RAbilHideEntityProp();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	RAbilHideEntityProp& operator=( const RAbilHideEntityProp& );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static RAbilHideEntityProp* StaticNew();
private:
	GLM_DATA static RClass* sClass;
};

// Sets the entity's hidden flag while it runs (0x1c bytes: nothing of its own). (Stock StaticNew 0x1015f310.)
class GLM_API AHideEntity : public AAbility
{
public:
	AHideEntity( const AHideEntity& );
	AHideEntity();
	virtual ~AHideEntity();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	AHideEntity& operator=( const AHideEntity& );
	virtual bool AbilityEval();
	virtual bool AbilityExit();
	virtual bool AbilityInit();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static AHideEntity* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

// Plays a sound file, in the editor only (0x30 bytes). (Stock constructor 0x1015f640.)
class GLM_API APlaySound : public AAbility
{
public:
	CDatString				mFileName;	// 0x1c
	bool					mPlayed;	// 0x2c: or not to be played (not the editor)

	APlaySound( const APlaySound& );
	APlaySound();
	virtual ~APlaySound();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	APlaySound& operator=( const APlaySound& );
	virtual bool AbilityEval();
	virtual bool AbilityInit();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static APlaySound* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

/*-----------------------------------------------------------------------------
	Material abilities.
-----------------------------------------------------------------------------*/

// Fades the alpha of the constant colour of the entity's materials (0x2c bytes). (Stock StaticNew 0x1015f390.)
class GLM_API AMaterialAlphaFader : public AAbility
{
public:
	float					mFadeFrames;	// 0x1c: FadeFrameCount (negative: a fade in)
	unsigned char			mRetailUnknown20[8];	// 0x20
	bool					mNoDepthWrite;	// 0x28: UseNoDepthWrite

	AMaterialAlphaFader( const AMaterialAlphaFader& );
	AMaterialAlphaFader();
	virtual ~AMaterialAlphaFader();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	AMaterialAlphaFader& operator=( const AMaterialAlphaFader& );
	virtual bool AbilityEval();
	virtual bool AbilityExit();
	virtual bool AbilityInit();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static AMaterialAlphaFader* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

//
// An experiment: a hue warp of a material's constant colour (0x20 bytes). The game never makes one; only its class
// is registered (StaticGetClass, StaticClassInit), the rest is the stock's.
//
class GLM_API AMaterialColorTest : public AAbility
{
public:
	unsigned char			mRetailUnknown1c[4];	// 0x1c

	AMaterialColorTest( const AMaterialColorTest& );
	AMaterialColorTest();
	virtual ~AMaterialColorTest();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	AMaterialColorTest& operator=( const AMaterialColorTest& );
	virtual bool AbilityEval();
	virtual bool AbilityExit();
	virtual bool AbilityInit();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static AMaterialColorTest* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

/*-----------------------------------------------------------------------------
	Surface walkers.
-----------------------------------------------------------------------------*/

//
// An attachment that is a set of walkers: copies of the attached entity that walk along the edges of the
// triangles of the entity's model (0x64 bytes; table 0x1022dce0, constructor 0x1015f9d0, destructor 0x101621a0).
// Not exported; registered as "RSurfaceWalkerAttachment" (stock 0x10161c90, StaticNew 0x10161680) and made by that
// name from a blueprint's AttachClass attribute. ASurfaceWalkers drives it.
//
class RSurfaceWalkerAttachment : public REntAttachment
{
public:
	// A walker (0x50 bytes; constructed inline: stock 0x1015e890, 0x1015eab0).
	struct SWalker
	{
		unsigned long	mEdge;			// 0x00: the edge (an index of the model's triangle links) it is on; -1: to be placed
		float			mEdgePos;		// 0x04: where on the edge, 0 to 1
		float			mDistance;		// 0x08: still to walk
		float			mResetDistance;	// 0x0c: what it walks before it is placed anew (0: never)
		VCoords3		mCoords;		// 0x10: the walker's frame (offset and scale from the ability)
		unsigned long	mFirstEdge;		// 0x4c: where it was placed (name?)
		SWalker()
		:	mEdge( (unsigned long)-1 ), mEdgePos( 0.f ), mDistance( 0.f ), mResetDistance( 0.f ), mFirstEdge( (unsigned long)-1 )
		{}
	};

	CRefPtr					mOwner;			// 0x14: the entity it is attached to
	unsigned long			mIndex;			// 0x18
	CGemRefString			mName;			// 0x1c
	CRefPtr					mNode;			// 0x20
	CRefPtr					mEntity;		// 0x24: the walkers' entity (deleted with the attachment)
	TDatArray<VCoords3>		mCoords;		// 0x28
	unsigned long			mFlags;			// 0x38: 2 always (name?)
	CRefPtr					mBlueprint;		// 0x3c: AttachBlueprint
	CGemRefString			mScript;		// 0x40: AttachScript
	TDatArray<SWalker>		mWalkers;		// 0x44
	VVec3					mEmitPoint;		// 0x54: where walkers come from (ASurfaceWalkers' EmitNodeName)
	float					mEmitBlend;		// 0x60: 1 on the surface, less on the way from mEmitPoint

	RSurfaceWalkerAttachment();				// (stock 0x1015f9d0)
	virtual ~RSurfaceWalkerAttachment();	// (stock 0x101621a0)
	virtual RClass* GetClass();
	virtual bool AttachmentSetEntity( REntEntity* Entity );
	virtual REntEntity* AttachmentGetOwner();
	virtual bool AttachmentSetIndex( unsigned long Index );
	virtual unsigned long AttachmentGetIndex();
	virtual bool AttachmentSetName( const char* Name );
	virtual const char* AttachmentGetName();
	virtual bool AttachmentSetNode( REntNode* Node );
	virtual REntNode* AttachmentGetNode();
	virtual bool AttachmentSetAttached( REntEntity* Entity );
	virtual REntEntity* AttachmentGetEntity();
	virtual unsigned long AttachmentGetCoordsCount();
	virtual bool AttachmentSetCoords( unsigned long Index, const VCoords3& Coords );
	virtual VCoords3 AttachmentGetCoords( unsigned long Index );
	virtual bool AttachmentSetFlags( unsigned long Flags );
	virtual unsigned long AttachmentGetFlags();
	virtual bool AttachmentInit( REntEntity* Entity, IGemAttrTable* Attributes, unsigned long Index );
	virtual void AttachmentVertexUpdate( CEntVertexEval* Eval );

	bool WalkersSetActive( bool Active );		// (stock 0x101620a0) the walkers' entity made or deleted (name?)
	static RClass* StaticGetClass();			// (stock 0x10161c90)
	static RObject* StaticNew();				// (stock 0x10161680)
	static void operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
};

//
// Makes the walkers of a surface walker attachment walk (0x44 bytes). (Stock constructor 0x1015f460.)
//
class GLM_API ASurfaceWalkers : public AAbility
{
public:
	CDatString				mAttachName;	// 0x1c
	float					mMoveDistance;	// 0x2c
	float					mMoveFrames;	// 0x30: MoveFrameCount
	float					mResetMin;		// 0x34: ResetDistance[0]
	float					mResetMax;		// 0x38: ResetDistance[1]
	float					mWalked;		// 0x3c: the distance at the last evaluation
	float					mEmitFrames;	// 0x40: EmitFrameCount (0 once the walkers are on the surface)

	ASurfaceWalkers( const ASurfaceWalkers& );
	ASurfaceWalkers();
	virtual ~ASurfaceWalkers();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	ASurfaceWalkers& operator=( const ASurfaceWalkers& );
	virtual bool AbilityEval();
	virtual bool AbilityExit();
	virtual bool AbilityInit();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static ASurfaceWalkers* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

/*-----------------------------------------------------------------------------
	The layouts, as the stock code has them.
-----------------------------------------------------------------------------*/

GLM_LAYOUT( sizeof(RGemLipsyncCurveData::SSpline)==0x24 && __builtin_offsetof(RGemLipsyncCurveData::SSpline,mBuilt)==0x20 );
GLM_LAYOUT( sizeof(RGemLipsyncCurveData::SCurve)==0x2c && __builtin_offsetof(RGemLipsyncCurveData::SCurve,mSpline)==8 );
GLM_LAYOUT( sizeof(RGemLipsyncCurveData::SPiece)==0x10 && sizeof(RGemLipsyncCurveData::CCurves)==0x10 );
GLM_LAYOUT( sizeof(RGemLipsyncCurveData)==0x60 && __builtin_offsetof(RGemLipsyncCurveData,mText)==0x38 );
GLM_LAYOUT( __builtin_offsetof(RGemLipsyncCurveData,mCurves)==0x48 && __builtin_offsetof(RGemLipsyncCurveData,mFrameCount)==0x5c );
GLM_LAYOUT( sizeof(AApplyLipsyncCurve::SBoneFrames)==0x3c8 && __builtin_offsetof(AApplyLipsyncCurve::SBoneFrames,mCoords)==8 );
GLM_LAYOUT( sizeof(AApplyLipsyncCurve)==0x3c && __builtin_offsetof(AApplyLipsyncCurve,mNodes)==0x24 );
GLM_LAYOUT( __builtin_offsetof(AApplyLipsyncCurve,mStartFrame)==0x34 && __builtin_offsetof(AApplyLipsyncCurve,mRate)==0x38 );
GLM_LAYOUT( sizeof(AExecChildScript)==0x28 && __builtin_offsetof(AExecChildScript,mStartFrame)==0x24 );
GLM_LAYOUT( sizeof(RAbilHideEntityProp)==0x18 && sizeof(AHideEntity)==0x1c );
GLM_LAYOUT( sizeof(APlaySound)==0x30 && __builtin_offsetof(APlaySound,mPlayed)==0x2c );
GLM_LAYOUT( sizeof(AMaterialAlphaFader)==0x2c && __builtin_offsetof(AMaterialAlphaFader,mNoDepthWrite)==0x28 );
GLM_LAYOUT( sizeof(AMaterialColorTest)==0x20 );
GLM_LAYOUT( sizeof(RSurfaceWalkerAttachment::SWalker)==0x50 && __builtin_offsetof(RSurfaceWalkerAttachment::SWalker,mFirstEdge)==0x4c );
GLM_LAYOUT( sizeof(RSurfaceWalkerAttachment)==0x64 && __builtin_offsetof(RSurfaceWalkerAttachment,mCoords)==0x28 );
GLM_LAYOUT( __builtin_offsetof(RSurfaceWalkerAttachment,mWalkers)==0x44 && __builtin_offsetof(RSurfaceWalkerAttachment,mEmitBlend)==0x60 );
GLM_LAYOUT( sizeof(ASurfaceWalkers)==0x44 && __builtin_offsetof(ASurfaceWalkers,mWalked)==0x3c );

} // namespace GLM

#endif
