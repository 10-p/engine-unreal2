/*=============================================================================
	GlmNodeAbilities1.cpp: what the stock module 10162800-10168000 has of
	the bone and node abilities (part 6a of the rewrite; the classes and the
	rest of their functions are part 6b's: GlmAbilities2.h): constructors,
	destructors, StaticNew, ANodeActivate, the AbilityInit of the bone
	rotators and translator, ANodeLook's angle helpers, and small helpers of
	AApplyBoneFrames. Each function names the stock function it is.

	A class's constructors and StaticNew are hooked only when every virtual
	function of the class is written (an object they make runs our table);
	which are is said at each.

	Hook groups (GLM_HOOKS pieces): one per class, its name.
=============================================================================*/

#include "GlmAbilities1Private.h"

namespace GLM
{

// pi as the stock code has it (0x1022e56c: one below the float nearest pi), and degrees to radians (0x1021a700).
static const float GAbilPi = 0x1.921fb4p+1f;
static const float GAbilDegree = 0x1.6c16c2p-8f;

// The x87's square root (clang calls the C runtime's sqrtf otherwise; natively the C library's).
#if U2_STOCK_ABI
inline float AbilSqrt( float X ) { float R; __asm__( "fsqrt" : "=t" (R) : "0" (X) ); return R; }
#else
inline float AbilSqrt( float X ) { return (float)__builtin_sqrt( (double)X ); }
#endif

// A new object of a class whose constructor the stock StaticNew has inline: the memory cleared first.
template<class T> static T* AbilNodeNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(T) );
	memset( Memory, 0, sizeof(T) );
	return Memory ? GlmConstruct<T>( Memory ) : 0;
}

/*-----------------------------------------------------------------------------
	Small helpers.
-----------------------------------------------------------------------------*/

// The object of a reference pointer, 0 when it has no link (stock 0x10164030, an out-of-line copy).
struct FAbilRef
{
	CRefPtrLink*	mLink;
	RObject* Get() { return mLink ? mLink->mObject : 0; }
};
GLM_HOOK( 0x10164030, FAbilRef::Get )

// Index wrapped into 0..Count-1, negative ones from the end (stock 0x10162940; AApplyBoneFrames' frames).
static GlmUnsignedLong AbilWrap( GlmLong Index, GlmUnsignedLong Count )
{
	if( Index>=0 )
		return (GlmUnsignedLong)Index % Count;
	return Count - (Count - (GlmUnsignedLong)Index - 1) % Count - 1;
}
GLM_HOOK( 0x10162940, AbilWrap )

// The children of a node as the stock code walks them: from the last link along mPrev, until a link without an
// object (the list's head, whose "object" is the node's mRetailUnknown18, 0).
template<class F> static void AbilForChildren( REntNode* Node, F Each )
{
	TDatTreeItem<REntNode>* Link = static_cast<TDatTreeItem<REntNode>*>( Node )->mChildPrev;
	TDatTreeItem<REntNode>* Next = Link->mPrev;
	while( Link && Link->mObject )
	{
		Each( Link->mObject );
		Link = Next;
		Next = Next->mPrev;
	}
}

// The node and all below it marked in Excluded (by node index; AApplyBoneFrames' exclusion filter). (Stock
// 0x101641d0.)
static void AbilExcludeTree( REntNode* Node, TDatArray<unsigned char>* Excluded )
{
	Excluded->mData[Node->NodeGetIndex()] = 1;
	AbilForChildren( Node, [Excluded]( REntNode* Child ) { AbilExcludeTree( Child, Excluded ); } );
}
GLM_HOOK( 0x101641d0, AbilExcludeTree )

//
// A packed unit vector (stock 0x101639d0, and the lip sync module's copy 0x10156cb0; register arguments in the stock
// code, so not hooked: our callers call this). The parts are whole numbers below 2048, so the sum of their squares is
// exact; the stock code multiplies x by the inverse length as the x87 holds it, y and z by the inverse stored.
//
VVec3 AbilUnpackNormal( GlmUnsignedLong Bits )
{
	GlmLong A = (Bits >> 11) & 0x3ff;
	GlmLong B = Bits & 0x7ff;
	if( A + B >= 0x7ff )
	{
		A = 0x7ff - A;
		B = 0x7ff - B;
	}
	double X = (double)A;
	double Y = (double)B;
	double Z = (double)(0x7fe - B - A);
	if( Bits & 0x800000 )
		X = -X;
	if( Bits & 0x400000 )
		Y = -Y;
	if( Bits & 0x200000 )
		Z = -Z;
	double Inv = 1.0 / AbilFsqrt( (Z*Z + Y*Y) + X*X );
	float InvR = (float)Inv;
	VVec3 Out;
	Out.x = (float)(X * Inv);
	Out.y = (float)(InvR * Y);
	Out.z = (float)(InvR * Z);
	return Out;
}

//
// A packed rotation as a quaternion (stock 0x10163ac0, and the lip sync module's copy 0x10156da0; register arguments,
// not hooked): the sine of the half angle as the x87 has it, the cosine of the half angle stored.
//
FAbilQuat AbilUnpackRotation( const unsigned char* Packed )
{
	VVec3 Axis = AbilUnpackNormal( GlmReadUnaligned<GlmUnsignedLong>( Packed ) & 0xffffff );
	GlmLong Angle = GlmReadUnaligned<unsigned short>( Packed + 3 );
	double Half = (double)Angle * (double)0x1.921fb4p-14f * (double)0.5f;		// (2 pi / 65536: stock 0x1022d218)
	float HalfR = (float)Half;
	float S = (float)AbilFsin( Half );
	FAbilQuat Q;
	Q.z = (float)(Axis.z * S);
	Q.w = (float)AbilFcos( HalfR );
	Q.x = (float)(Axis.x * S);
	Q.y = (float)(Axis.y * S);
	return Q;
}

// The bone arrays of AApplyBoneFrames (8-byte elements: stock 0x10163880 room, 0x10163920 fit, 0x10166360 destructor).
GLM_HOOK( 0x10163880, FScriptArray<AApplyBoneFrames::SBone>::Add )
GLM_HOOK( 0x10163920, FScriptArray<AApplyBoneFrames::SBone>::Fit )
GLM_HOOK( 0x10166360, FScriptArray<AApplyBoneFrames::SBone>::Destroy )

/*-----------------------------------------------------------------------------
	AApplyBoneFrames (its virtuals are all written: 6b's GetClass, AbilityInit,
	AbilityEval and the destructors here).
-----------------------------------------------------------------------------*/

// (Stock 0x101663f0.)
AApplyBoneFrames::AApplyBoneFrames()
:	mBoneFrames( 0 )
{}
GLM_HOOK_SYM( 0x101663f0, "??0AApplyBoneFrames@GLM@@QAE@XZ" )
// (Stock 0x101664a0.)
AApplyBoneFrames::~AApplyBoneFrames()
{}
GLM_HOOK_SYM( 0x101664a0, "??1AApplyBoneFrames@GLM@@UAE@XZ" )
GLM_HOOK( 0x10166600, FScriptDeleter<AApplyBoneFrames>::Delete )
// (Stock 0x101669f0.)
AApplyBoneFrames* AApplyBoneFrames::StaticNew()
{
	return AbilNodeNew<AApplyBoneFrames>();
}
GLM_HOOK( 0x101669f0, AApplyBoneFrames::StaticNew )

/*-----------------------------------------------------------------------------
	ANodeActivate (all its virtuals are here).
-----------------------------------------------------------------------------*/

// (Stock 0x10166660.)
ANodeActivate::ANodeActivate()
{}
GLM_HOOK_SYM( 0x10166660, "??0ANodeActivate@GLM@@QAE@XZ" )
// (Stock 0x101666b0.)
ANodeActivate::~ANodeActivate()
{}
GLM_HOOK_SYM( 0x101666b0, "??1ANodeActivate@GLM@@UAE@XZ" )
GLM_HOOK( 0x101667c0, FScriptDeleter<ANodeActivate>::Delete )
// (Stock 0x10166a50.)
ANodeActivate* ANodeActivate::StaticNew()
{
	return AbilNodeNew<ANodeActivate>();
}
GLM_HOOK( 0x10166a50, ANodeActivate::StaticNew )

// The blend of a node, and of the nodes below it when Children. (Stock 0x10164210.)
static void AbilActivateNode( ANodeActivate* Ability, REntNode* Node, float Blend, bool Children )
{
	if( !Node )
		return;
	Ability->mBlends.mData[Node->NodeGetIndex()] = Blend;
	if( Children )
		AbilForChildren( Node, [Ability, Blend]( REntNode* Child ) { AbilActivateNode( Ability, Child, Blend, true ); } );
}
GLM_HOOK( 0x10164210, AbilActivateNode )

//
// Every node's blend 1, then from each entry of NodeNames: "-Name" 0, "+Name" 1, "--Name"/"++Name" the node and
// those below it, "NN%Name" NN percent (kept within 0 and 1), "NN%%Name" with those below. (Stock 0x10166d90.)
//
bool ANodeActivate::AbilityInit()
{
	REntEntity* Entity = AbilEntity( mThread );
	if( Entity->EntityGetNodeCount() )
	{
		mBlends.AddUninitialized( Entity->EntityGetNodeCount() );		// (stock 0x100bcda0)
		for( GlmUnsignedLong i=0; i<mBlends.mCount; i++ )
			mBlends.mData[i] = 1.f;
	}
	AClass::IParam* Names = mParams->FindParam( "NodeNames" );
	for( GlmUnsignedLong i=0; i<Names->ParamGetValueCount(); i++ )
	{
		const char* Name = Names->ParamGetValue( i, true )->ValueGetString();
		if( Name[0]=='-' )
		{
			if( Name[1]=='-' )
				AbilActivateNode( this, Entity->EntityGetNodeNamed( Name + 2, false ), 0.f, true );
			else
				AbilActivateNode( this, Entity->EntityGetNodeNamed( Name + 1, false ), 0.f, false );
		}
		else if( Name[0]=='+' )
		{
			if( Name[1]=='+' )
				AbilActivateNode( this, Entity->EntityGetNodeNamed( Name + 2, false ), 1.f, true );
			else
				AbilActivateNode( this, Entity->EntityGetNodeNamed( Name + 1, false ), 1.f, false );
		}
		else
		{
			char Text[260];
			strcpy( Text, Name );
			char* Percent = strchr( Text, '%' );
			if( Percent )
			{
				*Percent++ = 0;
				float Blend = AbilRound( (float)(atof( Text ) * (double)0.00999999978f) );
				if( Blend < 0.f )
					Blend = 0.f;
				else if( Blend > 1.f )
					Blend = 1.f;
				bool Children = false;
				if( *Percent=='%' )
				{
					Children = true;
					Percent++;
				}
				AbilActivateNode( this, Entity->EntityGetNodeNamed( Percent, false ), Blend, Children );
			}
		}
	}
	return true;
}
GLM_HOOK_SYM( 0x10166d90, "?AbilityInit@ANodeActivate@GLM@@UAE_NXZ" )

// Each node's blend set (REntNode slot 14). (Stock 0x10163b50.)
bool ANodeActivate::AbilityEval()
{
	REntEntity* Entity = AbilEntity( mThread );
	for( GlmUnsignedLong i=0; i<mBlends.mCount; i++ )
		if( REntNode* Node = Entity->EntityGetNode( i, false ) )
			Node->NodeSetBlend( mBlends.mData[i] );
	return true;
}
GLM_HOOK_SYM( 0x10163b50, "?AbilityEval@ANodeActivate@GLM@@UAE_NXZ" )

// (Stock 0x10162890.)
bool ANodeActivate::AbilityExit()
{
	return true;
}
GLM_HOOK_SYM( 0x10162890, "?AbilityExit@ANodeActivate@GLM@@UAE_NXZ" )

/*-----------------------------------------------------------------------------
	The bone rotators and translator. Constructors and StaticNew are hooked
	when 6b has written the classes' AbilityEval (ABoneRotator's is here).
-----------------------------------------------------------------------------*/

// (Stock: inline in StaticNew 0x101654c0; the exported constructor 0x101642c0, not reached.)
ABoneRotator::ABoneRotator()
{
	mRotationOffset[0] = 0.f;
	mRotationOffset[1] = 0.f;
	mRotationOffset[2] = 0.f;
}
GLM_HOOK_SYM( 0x101642c0, "??0ABoneRotator@GLM@@QAE@XZ" )
// (Stock 0x101642f0.)
ABoneRotator::~ABoneRotator()
{}
GLM_HOOK_SYM( 0x101642f0, "??1ABoneRotator@GLM@@UAE@XZ" )
GLM_HOOK( 0x10164440, FScriptDeleter<ABoneRotator>::Delete )
// (Stock 0x101654c0; hooked: every virtual of the class is written.)
ABoneRotator* ABoneRotator::StaticNew()
{
	return AbilNodeNew<ABoneRotator>();
}
GLM_HOOK( 0x101654c0, ABoneRotator::StaticNew )

// (Stock 0x10166f80: angles in degrees made radians.)
bool ABoneRotator::AbilityInit()
{
	mRotationOffset[0] = AbilParam( mParams, "RotationOffset", 0 )->ValueGetFloat() * GAbilPi * GAbilDegree;
	mRotationOffset[1] = AbilParam( mParams, "RotationOffset", 1 )->ValueGetFloat() * GAbilPi * GAbilDegree;
	mRotationOffset[2] = AbilParam( mParams, "RotationOffset", 2 )->ValueGetFloat() * GAbilPi * GAbilDegree;
	mDurationStart[0] = AbilParam( mParams, "DurationStart", 0 )->ValueGetFloat();
	mDurationStart[1] = AbilParam( mParams, "DurationStart", 1 )->ValueGetFloat();
	mDurationStart[2] = AbilParam( mParams, "DurationStart", 2 )->ValueGetFloat();
	mDurationEnd[0] = AbilParam( mParams, "DurationEnd", 0 )->ValueGetFloat();
	mDurationEnd[1] = AbilParam( mParams, "DurationEnd", 1 )->ValueGetFloat();
	mDurationEnd[2] = AbilParam( mParams, "DurationEnd", 2 )->ValueGetFloat();
	mFrameCount = AbilParam( mParams, "FrameCount" )->ValueGetFloat();
	mBlendRotationOffset = AbilParam( mParams, "BlendRotationOffset" )->ValueGetInt()!=0;
	return true;
}
GLM_HOOK_SYM( 0x10166f80, "?AbilityInit@ABoneRotator@GLM@@UAE_NXZ" )

// The rate keys of the rotator and translator: (0, 0, StartRate) and (1, 1, EndRate), in exactly two elements.
static void AbilRateKeys( TDatArray<VVec3>& Keys, float StartRate, float EndRate )
{
	Keys.SetCountExact( 2 );
	Keys.mData[0].x = 0.f;
	Keys.mData[0].y = 0.f;
	Keys.mData[0].z = StartRate;
	Keys.mData[1].x = 1.f;
	Keys.mData[1].y = 1.f;
	Keys.mData[1].z = EndRate;
}

// (Stock 0x10166ab0.)
ABoneRotator2::ABoneRotator2()
{
	mStartRotation[0] = 0.f;
	mStartRotation[1] = 0.f;
	mStartRotation[2] = 0.f;
	mEndRotation[0] = 0.f;
	mEndRotation[1] = 0.f;
	mEndRotation[2] = 0.f;
}
GLM_HOOK_SYM( 0x10166ab0, "??0ABoneRotator2@GLM@@QAE@XZ" )		// (every virtual is written: 6b's AbilityEval)
// (Stock 0x10166b30.)
ABoneRotator2::~ABoneRotator2()
{}
GLM_HOOK_SYM( 0x10166b30, "??1ABoneRotator2@GLM@@UAE@XZ" )
GLM_HOOK( 0x10166c90, FScriptDeleter<ABoneRotator2>::Delete )
// (Stock 0x10167ba0.)
ABoneRotator2* ABoneRotator2::StaticNew()
{
	return AbilNodeNew<ABoneRotator2>();
}
GLM_HOOK( 0x10167ba0, ABoneRotator2::StaticNew )

// (Stock 0x10167c00.)
bool ABoneRotator2::AbilityInit()
{
	mStartRotation[0] = AbilParam( mParams, "StartRotation", 0 )->ValueGetFloat() * GAbilPi * GAbilDegree;
	mStartRotation[1] = AbilParam( mParams, "StartRotation", 1 )->ValueGetFloat() * GAbilPi * GAbilDegree;
	mStartRotation[2] = AbilParam( mParams, "StartRotation", 2 )->ValueGetFloat() * GAbilPi * GAbilDegree;
	mEndRotation[0] = AbilParam( mParams, "EndRotation", 0 )->ValueGetFloat() * GAbilPi * GAbilDegree;
	mEndRotation[1] = AbilParam( mParams, "EndRotation", 1 )->ValueGetFloat() * GAbilPi * GAbilDegree;
	mEndRotation[2] = AbilParam( mParams, "EndRotation", 2 )->ValueGetFloat() * GAbilPi * GAbilDegree;
	mStartRate = AbilParam( mParams, "StartRate" )->ValueGetFloat();
	mEndRate = AbilParam( mParams, "EndRate" )->ValueGetFloat();
	mFrameCount = AbilParam( mParams, "FrameCount" )->ValueGetFloat();
	AbilRateKeys( mRate.mKeys, mStartRate, mEndRate );
	return true;
}
GLM_HOOK_SYM( 0x10167c00, "?AbilityInit@ABoneRotator2@GLM@@UAE_NXZ" )

// (Stock 0x10166cf0: the positions are not cleared.) Hooked: every virtual is written (6b's GetClass, AbilityEval).
ABoneTranslator::ABoneTranslator()
{
}
GLM_HOOK_SYM( 0x10166cf0, "??0ABoneTranslator@GLM@@QAE@XZ" )
// (Stock 0x10166820.)
ABoneTranslator::~ABoneTranslator()
{}
GLM_HOOK_SYM( 0x10166820, "??1ABoneTranslator@GLM@@UAE@XZ" )
GLM_HOOK( 0x10166990, FScriptDeleter<ABoneTranslator>::Delete )
// (Stock 0x10167e10.)
ABoneTranslator* ABoneTranslator::StaticNew()
{
	return AbilNodeNew<ABoneTranslator>();
}
GLM_HOOK( 0x10167e10, ABoneTranslator::StaticNew )

// (Stock 0x10167e70.)
bool ABoneTranslator::AbilityInit()
{
	mStartPosition[0] = AbilParam( mParams, "StartPosition", 0 )->ValueGetFloat();
	mStartPosition[1] = AbilParam( mParams, "StartPosition", 1 )->ValueGetFloat();
	mStartPosition[2] = AbilParam( mParams, "StartPosition", 2 )->ValueGetFloat();
	mEndPosition[0] = AbilParam( mParams, "EndPosition", 0 )->ValueGetFloat();
	mEndPosition[1] = AbilParam( mParams, "EndPosition", 1 )->ValueGetFloat();
	mEndPosition[2] = AbilParam( mParams, "EndPosition", 2 )->ValueGetFloat();
	mStartRate = AbilParam( mParams, "StartRate" )->ValueGetFloat();
	mEndRate = AbilParam( mParams, "EndRate" )->ValueGetFloat();
	mFrameCount = AbilParam( mParams, "FrameCount" )->ValueGetFloat();
	mIsRelative = AbilParam( mParams, "IsRelative" )->ValueGetInt()!=0;
	AbilRateKeys( mRate.mKeys, mStartRate, mEndRate );
	return true;
}
GLM_HOOK_SYM( 0x10167e70, "?AbilityInit@ABoneTranslator@GLM@@UAE_NXZ" )

/*-----------------------------------------------------------------------------
	The other classes' destructors and StaticNew (constructors inline there).
	StaticNew waits for the classes' virtuals (6b's AbilityInit/AbilityEval).
-----------------------------------------------------------------------------*/

#define ABIL_NODE_CLASS(Class) \
	Class::~Class() {} \
	Class* Class::StaticNew() { return AbilNodeNew<Class>(); }

// (Stock 0x10164560, 0x10164660; StaticNew 0x101655a0 and the exported constructor 0x10164540 (not reached) hooked:
// every virtual is written, 6b's AbilityEval.)
ABoneOscillatorTest::ABoneOscillatorTest() {}
GLM_HOOK_SYM( 0x10164540, "??0ABoneOscillatorTest@GLM@@QAE@XZ" )
ABIL_NODE_CLASS( ABoneOscillatorTest )
GLM_HOOK( 0x101655a0, ABoneOscillatorTest::StaticNew )
GLM_HOOK_SYM( 0x10164560, "??1ABoneOscillatorTest@GLM@@UAE@XZ" )
GLM_HOOK( 0x10164660, FScriptDeleter<ABoneOscillatorTest>::Delete )
// (Stock 0x10164720, 0x10164800; StaticNew 0x101655e0 and the exported constructor 0x10164700 (not reached)
// hooked: every virtual is written.)
ABoneNoiseTest::ABoneNoiseTest() {}
GLM_HOOK_SYM( 0x10164700, "??0ABoneNoiseTest@GLM@@QAE@XZ" )
ABIL_NODE_CLASS( ABoneNoiseTest )
GLM_HOOK( 0x101655e0, ABoneNoiseTest::StaticNew )
GLM_HOOK_SYM( 0x10164720, "??1ABoneNoiseTest@GLM@@UAE@XZ" )
GLM_HOOK( 0x10164800, FScriptDeleter<ABoneNoiseTest>::Delete )
// (Stock 0x10164880, 0x10164950; StaticNew 0x10166200.)
ANodeScale::ANodeScale() {}
ABIL_NODE_CLASS( ANodeScale )
GLM_HOOK_SYM( 0x10164880, "??1ANodeScale@GLM@@UAE@XZ" )
GLM_HOOK( 0x10164950, FScriptDeleter<ANodeScale>::Delete )
GLM_HOOK( 0x10166200, ANodeScale::StaticNew )		// (every virtual of ANodeScale is written: 6b's)
// (Stock 0x10164b10, 0x10164bc0; StaticNew 0x10166280 and the exported constructor 0x10164af0 (not reached) hooked:
// every virtual is written, 6b's AbilityInit and AbilityEval.)
ANodeReach::ANodeReach() {}
GLM_HOOK_SYM( 0x10164af0, "??0ANodeReach@GLM@@QAE@XZ" )
ABIL_NODE_CLASS( ANodeReach )
GLM_HOOK( 0x10166280, ANodeReach::StaticNew )
GLM_HOOK_SYM( 0x10164b10, "??1ANodeReach@GLM@@UAE@XZ" )
GLM_HOOK( 0x10164bc0, FScriptDeleter<ANodeReach>::Delete )
// (Stock 0x10164c50, 0x10164d80; StaticNew 0x101662c0: the first three words cleared.)
ANodeLook::ANodeLook()
{
	mRetailUnknown1c[0] = 0;
	mRetailUnknown1c[1] = 0;
	mRetailUnknown1c[2] = 0;
}
ABIL_NODE_CLASS( ANodeLook )
GLM_HOOK_SYM( 0x10164c50, "??1ANodeLook@GLM@@UAE@XZ" )
GLM_HOOK( 0x10164d80, FScriptDeleter<ANodeLook>::Delete )
// (Stock 0x10165250, 0x10165380; StaticNew 0x10166310.)
ANodeLook2::ANodeLook2()
{
	mRetailUnknown1c[0] = 0;
	mRetailUnknown1c[1] = 0;
	mRetailUnknown1c[2] = 0;
}
ABIL_NODE_CLASS( ANodeLook2 )
GLM_HOOK_SYM( 0x10165250, "??1ANodeLook2@GLM@@UAE@XZ" )
GLM_HOOK( 0x10165380, FScriptDeleter<ANodeLook2>::Delete )

/*-----------------------------------------------------------------------------
	ABoneRotator::AbilityEval.
-----------------------------------------------------------------------------*/

//
// The node "NodeName" turned about its three axes: each angle grows by 2 pi per duration (DurationStart blended to
// DurationEnd over FrameCount frames, looping; 0 when the duration is 0), times the process's blend and the
// thread's time, plus RotationOffset (times the process's blend with BlendRotationOffset); the three made
// rotations (the stock's inline axis-and-angle quaternions, zero terms kept), multiplied, and the node's rows
// multiplied by the result. Floating point as the stock's x87 code has it (held values doubles, stored ones floats;
// the rotations generated from the disassembly, the stock's temporaries numbered). (Stock 0x10167130.)
//
bool ABoneRotator::AbilityEval()
{
	REntEntity* Entity = AbilEntity( mThread );
	if( !Entity )
		return false;
	REntNode* Node = Entity->EntityGetNodeNamed( AbilParam( mParams, "NodeName" )->ValueGetString(), false );
	if( !Node )
		return false;
	float Time = mThread->ThreadGetTime();
	float Blend = mThread->ThreadGetProcess()->ProcessGetBlend();

	// The durations.
	float D0 = mDurationEnd[0], D1 = mDurationEnd[1];
	double D2 = mDurationEnd[2];
	if( mFrameCount > 0.f )
	{
		double F = AbilFmod( (double)Time / mFrameCount, 1.0 );
		double K = 1.0 - F;
		D0 = (float)(K*mDurationStart[0] + F*mDurationEnd[0]);
		D1 = (float)(K*mDurationStart[1] + F*mDurationEnd[1]);
		D2 = K*mDurationStart[2] + F*mDurationEnd[2];
	}

	// The angles.
	float A0 = 0.f, A1 = 0.f;
	double A2H = 0.f;
	if( !(D0==0.f) )
	{
		double A = (((double)GAbilPi / D0) * Blend) * Time;
		A0 = (float)(A + A);
	}
	if( !(D1==0.f) )
	{
		double A = (((double)GAbilPi / D1) * Blend) * Time;
		A1 = (float)(A + A);
	}
	if( !(D2==0.0) )
	{
		double A = (((double)GAbilPi / D2) * Blend) * Time;
		A2H = A + A;
	}
	float A2;
	if( mBlendRotationOffset )
	{
		A0 = (float)((double)Blend*mRotationOffset[0] + A0);
		A1 = (float)((double)Blend*mRotationOffset[1] + A1);
		A2 = (float)((double)Blend*mRotationOffset[2] + A2H);
	}
	else
	{
		A0 = (float)((double)A0 + mRotationOffset[0]);
		A1 = (float)((double)A1 + mRotationOffset[1]);
		A2 = (float)(A2H + mRotationOffset[2]);
	}

	// The rotations, multiplied into the node's rows.
	VCoords3 C = Node->NodeGetCoords( false );
		double t2 = 1.0 / (AbilFsqrt(1.0));
		double t3 = 0.0 * t2;
		float f4 = (float)(t3);
		float f5 = (float)(t2);
		double t6 = (double)A0 * 0.5f;
		float f7 = (float)(t6);
		double t8 = AbilFsin(t6);
		float f9 = (float)(t8);
		float f11 = (float)(t8 * f4);
		double t12 = t3 * f9;
		double t13 = (double)f5 * f9;
		double t14 = AbilFcos(f7);
		double t15 = t12 + t12;
		float f17 = (float)(t13 + t13);
		float f19 = (float)(t14 + t14);
		float f22 = (float)(((double)f11 + f11) * f11);
		float f24 = (float)(t12 * t15);
		float f26 = (float)(t13 * f17);
		float f28 = (float)(t15 * f11);
		float f30 = (float)((double)f17 * f11);
		float f32 = (float)((double)f19 * f11);
		float f34 = (float)(t12 * f17);
		float f36 = (float)(t12 * f19);
		double t37 = t13 * f19;
		double t39 = 1.0 - ((double)f26 + f24);
		float f41 = (float)(t37 + f28);
		float f43 = (float)((double)f30 - f36);
		double t44 = (double)f28 - t37;
		double t46 = 1.0 - ((double)f26 + f22);
		float f48 = (float)((double)f34 + f32);
		double t49 = (double)f36 + f30;
		double t50 = (double)f34 - f32;
		float f53 = (float)(1.0 - ((double)f24 + f22));
		float f55 = (float)(t44 * 0.f);
		double t56 = t39 * 0.f;
		float f57 = (float)(t56);
		float f60 = (float)((t56 + f55) + t49);
		float f62 = (float)(t46 * 0.f);
		double t63 = (double)f41 * 0.f;
		float f64 = (float)(t63);
		float f67 = (float)((t63 + f62) + t50);
		float f69 = (float)((double)f48 * 0.f);
		double t70 = (double)f43 * 0.f;
		float f71 = (float)(t70);
		float f74 = (float)((t70 + f69) + f53);
		float f76 = (float)(t49 * 0.f);
		float f79 = (float)(((double)f57 + t44) + f76);
		float f81 = (float)(t50 * 0.f);
		float f84 = (float)(((double)f64 + t46) + f81);
		float f86 = (float)((double)f53 * 0.f);
		float f89 = (float)(((double)f71 + f48) + f86);
		double t91 = ((double)f55 + t39) + f76;
		double t93 = ((double)f62 + f41) + f81;
		double t95 = ((double)f69 + f43) + f86;
		float f96 = (float)(t2);
		double t97 = t2 * 0.f;
		float f98 = (float)(t97);
		double t99 = (double)A1 * 0.5f;
		float f100 = (float)(t99);
		double t101 = AbilFsin(t99);
		float f102 = (float)(t101);
		float f104 = (float)(t101 * f96);
		double t105 = t97 * f102;
		double t106 = (double)f98 * f102;
		double t107 = AbilFcos(f100);
		float f109 = (float)(t105 + t105);
		float f111 = (float)(t106 + t106);
		float f113 = (float)(t107 + t107);
		float f116 = (float)(((double)f104 + f104) * f104);
		float f118 = (float)(t105 * f109);
		float f120 = (float)((double)f111 * t106);
		float f122 = (float)((double)f109 * f104);
		float f124 = (float)((double)f111 * f104);
		float f126 = (float)((double)f113 * f104);
		float f128 = (float)(t105 * f111);
		float f130 = (float)(t105 * f113);
		double t131 = t106 * f113;
		double t133 = 1.0 - ((double)f120 + f118);
		float f135 = (float)(t131 + f122);
		float f137 = (float)((double)f124 - f130);
		float f139 = (float)((double)f122 - t131);
		float f142 = (float)(1.0 - ((double)f120 + f116));
		float f144 = (float)((double)f128 + f126);
		float f146 = (float)((double)f130 + f124);
		float f148 = (float)((double)f128 - f126);
		float f151 = (float)(1.0 - ((double)f118 + f116));
		float f157 = (float)((((double)f60 * t133) + ((double)f74 * f146)) + ((double)f67 * f139));
		float f163 = (float)((((double)f148 * f74) + ((double)f142 * f67)) + ((double)f135 * f60));
		float f169 = (float)((((double)f151 * f74) + ((double)f144 * f67)) + ((double)f137 * f60));
		float f175 = (float)((((double)f79 * t133) + ((double)f89 * f146)) + ((double)f84 * f139));
		float f181 = (float)((((double)f135 * f79) + ((double)f148 * f89)) + ((double)f142 * f84));
		float f187 = (float)((((double)f137 * f79) + ((double)f151 * f89)) + ((double)f144 * f84));
		float f193 = (float)(((t133 * t91) + (t95 * f146)) + (t93 * f139));
		float f199 = (float)((((double)f135 * t91) + ((double)f148 * t95)) + ((double)f142 * t93));
		float f205 = (float)((((double)f137 * t91) + ((double)f151 * t95)) + ((double)f144 * t93));
		double t206 = 0.0 * t2;
		float f207 = (float)(t206);
		float f208 = (float)(t2);
		double t209 = (double)A2 * 0.5f;
		double t210 = AbilFsin(t209);
		float f212 = (float)((double)f207 * t210);
		float f214 = (float)((double)f208 * t210);
		float f216 = (float)(t206 * t210);
		double t217 = AbilFcos(t209);
		double t218 = (double)f214 + f214;
		float f220 = (float)((double)f216 + f216);
		float f222 = (float)(t217 + t217);
		float f225 = (float)(((double)f212 + f212) * f212);
		float f227 = (float)((double)f214 * t218);
		float f229 = (float)((double)f216 * f220);
		double t230 = t218 * f212;
		double t231 = (double)f220 * f212;
		float f233 = (float)((double)f222 * f212);
		float f235 = (float)((double)f214 * f220);
		double t236 = (double)f214 * f222;
		double t237 = (double)f216 * f222;
		float f240 = (float)(1.0 - ((double)f229 + f227));
		float f242 = (float)(t237 + t230);
		float f244 = (float)(t231 - t236);
		float f246 = (float)(t230 - t237);
		float f249 = (float)(1.0 - ((double)f229 + f225));
		float f251 = (float)((double)f235 + f233);
		double t252 = t236 + t231;
		double t253 = (double)f235 - f233;
		float f256 = (float)(1.0 - ((double)f227 + f225));
		float f262 = (float)((((double)f169 * t252) + ((double)f163 * f246)) + ((double)f240 * f157));
		float f268 = (float)((((double)f242 * f157) + (t253 * f169)) + ((double)f249 * f163));
		float f274 = (float)((((double)f244 * f157) + ((double)f256 * f169)) + ((double)f251 * f163));
		float f280 = (float)((((double)f187 * t252) + ((double)f181 * f246)) + ((double)f240 * f175));
		float f286 = (float)((((double)f242 * f175) + (t253 * f187)) + ((double)f249 * f181));
		float f292 = (float)((((double)f244 * f175) + ((double)f256 * f187)) + ((double)f251 * f181));
		float f298 = (float)((((double)f205 * t252) + ((double)f199 * f246)) + ((double)f240 * f193));
		float f304 = (float)((((double)f242 * f193) + (t253 * f205)) + ((double)f249 * f199));
		float f310 = (float)((((double)f244 * f193) + ((double)f256 * f205)) + ((double)f251 * f199));
		float f326 = (float)((((double)C.r.vZ.x * f310) + ((double)C.r.vZ.y * f292)) + ((double)C.r.vZ.z * f274));
		float f342 = (float)((((double)C.r.vY.x * f310) + ((double)C.r.vY.y * f292)) + ((double)C.r.vY.z * f274));
		float f358 = (float)((((double)C.r.vX.y * f292) + ((double)C.r.vX.z * f274)) + ((double)f310 * C.r.vX.x));
		float f359 = (float)((((double)C.r.vX.y * f280) + ((double)C.r.vX.z * f262)) + ((double)C.r.vX.x * f298));
		float f360 = (float)((((double)C.r.vX.y * f286) + ((double)C.r.vX.z * f268)) + ((double)f304 * C.r.vX.x));
		float f361 = (float)((((double)C.r.vY.x * f298) + ((double)C.r.vY.y * f280)) + ((double)C.r.vY.z * f262));
		float f362 = (float)((((double)C.r.vY.x * f304) + ((double)C.r.vY.y * f286)) + ((double)C.r.vY.z * f268));
		float f363 = (float)((((double)C.r.vZ.x * f298) + ((double)C.r.vZ.y * f280)) + ((double)C.r.vZ.z * f262));
		float f364 = (float)((((double)C.r.vZ.x * f304) + ((double)C.r.vZ.y * f286)) + ((double)C.r.vZ.z * f268));
	C.r.vX.x = f359;
	C.r.vX.y = f360;
	C.r.vX.z = f358;
	C.r.vY.x = f361;
	C.r.vY.y = f362;
	C.r.vY.z = f342;
	C.r.vZ.x = f363;
	C.r.vZ.y = f364;
	C.r.vZ.z = f326;
	Node->NodeSetCoords( C, false );
	return true;
}
GLM_HOOK_SYM( 0x10167130, "?AbilityEval@ABoneRotator@GLM@@UAE_NXZ" )

/*-----------------------------------------------------------------------------
	ABoneNoiseTest.
-----------------------------------------------------------------------------*/

//
// Every node with a parent and a blend above 0 turned by noise: three angles, each a product of a sine and cosines of
// a phase (the node's index times 5, 13 or 17 plus the thread's time in seconds, times the rate multiplier and 2 pi),
// times the angle's limit in degrees and the node's blend times the process's; made rotations about the axes (the
// stock's inline axis-and-angle quaternions, their zero terms kept) and multiplied; each node's rows multiplied by the
// result. False when there is no entity or the process's blend is not above 0. Floating point as the stock's x87
// code has it (held values doubles, stored ones floats; generated from the disassembly, the stock's temporaries
// numbered). (Stock 0x10165620.)
//
bool ABoneNoiseTest::AbilityEval()
{
	REntEntity* Entity = AbilEntity( mThread );
	if( !Entity )
		return false;
	float Blend = mThread->ThreadGetProcess()->ProcessGetBlend();
	if( Blend <= 0.f )
		return false;
	float T = (float)((double)mThread->ThreadGetTime() * 0x1.111112p-5f);		// (1/30: stock 0x1022e6a8)
	for( GlmUnsignedLong i=0; i<Entity->EntityGetNodeCount(); i++ )
	{
		REntNode* Node = Entity->EntityGetNode( i, false );
		if( !Node || !static_cast<TDatTreeItem<REntNode>*>( Node )->mParent || !(Node->NodeGetBlend() > 0.f) )
			continue;
		double Fi = (double)i;
		double NB = (double)Node->NodeGetBlend() * Blend;
		double t6 = (((5.0 * Fi) + T) * mAngleRateMultipliers[0]) * GAbilPi;
		double t7 = t6 + t6;
		double t11 = (((Fi * 13.f) + T) * mAngleRateMultipliers[1]) * GAbilPi;
		float f13 = (float)(t11 + t11);
		double t17 = (((Fi * 17.f) + T) * mAngleRateMultipliers[2]) * GAbilPi;
		float f19 = (float)(t17 + t17);
		float f34 = (float)((((((((AbilFcos(((double)0x1.446f86p-7f * t7))) * (AbilFsin((t7 * 0x1.e1e1e2p-5f)))) * (AbilFcos((t7 * 0.5f)))) * (AbilFsin(t7))) * mAngleDegreeLimits[0]) * GAbilPi) * GAbilDegree) * NB);
		float f49 = (float)((((((((AbilFcos(((double)f13 * 0x1.446f86p-7f))) * (AbilFsin(((double)f13 * 0x1.e1e1e2p-5f)))) * (AbilFcos(((double)f13 * 0.5f)))) * (AbilFsin(f13))) * mAngleDegreeLimits[1]) * GAbilPi) * GAbilDegree) * NB);
		double t65 = 1.0 / (AbilFsqrt(1.0));
		double t66 = 0.0 * t65;
		float f67 = (float)(t66);
		float f68 = (float)(t65);
		double t69 = (double)f34 * 0.5f;
		float f70 = (float)(t69);
		double t71 = AbilFsin(t69);
		float f72 = (float)(t71);
		float f74 = (float)(t71 * f67);
		double t75 = t66 * f72;
		double t76 = (double)f68 * f72;
		double t77 = AbilFcos(f70);
		double t78 = t75 + t75;
		float f80 = (float)(t76 + t76);
		float f82 = (float)(t77 + t77);
		float f85 = (float)(((double)f74 + f74) * f74);
		float f87 = (float)(t75 * t78);
		float f89 = (float)(t76 * f80);
		float f91 = (float)(t78 * f74);
		float f93 = (float)((double)f80 * f74);
		float f95 = (float)((double)f82 * f74);
		float f97 = (float)(t75 * f80);
		float f99 = (float)(t75 * f82);
		double t100 = t76 * f82;
		double t102 = 1.0 - ((double)f89 + f87);
		float f104 = (float)(t100 + f91);
		float f106 = (float)((double)f93 - f99);
		double t107 = (double)f91 - t100;
		double t109 = 1.0 - ((double)f89 + f85);
		float f111 = (float)((double)f97 + f95);
		double t112 = (double)f99 + f93;
		float f114 = (float)((double)f97 - f95);
		float f117 = (float)(1.0 - ((double)f87 + f85));
		float f119 = (float)(t107 * 0.f);
		double t120 = t102 * 0.f;
		float f121 = (float)(t120);
		float f124 = (float)((t120 + t112) + f119);
		float f126 = (float)(t109 * 0.f);
		float f128 = (float)((double)f104 * 0.f);
		float f131 = (float)(((double)f114 + f128) + f126);
		float f133 = (float)((double)f111 * 0.f);
		float f135 = (float)((double)f106 * 0.f);
		float f138 = (float)(((double)f117 + f135) + f133);
		float f140 = (float)(t112 * 0.f);
		float f143 = (float)((t107 + f140) + f121);
		float f145 = (float)((double)f114 * 0.f);
		float f148 = (float)((t109 + f145) + f128);
		float f150 = (float)((double)f117 * 0.f);
		float f153 = (float)(((double)f111 + f150) + f135);
		double t155 = (t102 + f140) + f119;
		double t157 = ((double)f104 + f145) + f126;
		double t159 = ((double)f106 + f150) + f133;
		float f160 = (float)(t65);
		double t161 = t65 * 0.f;
		float f162 = (float)(t161);
		double t163 = (double)f49 * 0.5f;
		float f164 = (float)(t163);
		double t165 = AbilFsin(t163);
		float f166 = (float)(t165);
		float f168 = (float)(t165 * f160);
		float f170 = (float)(t161 * f166);
		double t171 = (double)f162 * f166;
		double t172 = AbilFcos(f164);
		float f174 = (float)((double)f170 + f170);
		float f176 = (float)(t171 + t171);
		float f178 = (float)(t172 + t172);
		double t180 = ((double)f168 + f168) * f168;
		float f182 = (float)((double)f170 * f174);
		float f184 = (float)(t171 * f176);
		float f186 = (float)((double)f174 * f168);
		float f188 = (float)((double)f176 * f168);
		float f190 = (float)((double)f178 * f168);
		float f192 = (float)((double)f170 * f176);
		float f194 = (float)((double)f170 * f178);
		float f196 = (float)(t171 * f178);
		float f199 = (float)(1.0 - ((double)f184 + f182));
		float f201 = (float)((double)f196 + f186);
		float f203 = (float)((double)f188 - f194);
		float f205 = (float)((double)f186 - f196);
		float f208 = (float)(1.0 - ((double)f184 + t180));
		float f210 = (float)((double)f192 + f190);
		float f212 = (float)((double)f194 + f188);
		float f214 = (float)((double)f192 - f190);
		float f217 = (float)(1.0 - ((double)f182 + t180));
		float f223 = (float)((((double)f199 * f124) + ((double)f138 * f212)) + ((double)f131 * f205));
		float f229 = (float)((((double)f214 * f138) + ((double)f208 * f131)) + ((double)f201 * f124));
		float f235 = (float)((((double)f217 * f138) + ((double)f210 * f131)) + ((double)f203 * f124));
		float f241 = (float)((((double)f153 * f212) + ((double)f148 * f205)) + ((double)f199 * f143));
		float f247 = (float)((((double)f201 * f143) + ((double)f214 * f153)) + ((double)f208 * f148));
		float f253 = (float)((((double)f203 * f143) + ((double)f217 * f153)) + ((double)f210 * f148));
		float f259 = (float)((((double)f212 * t159) + (t157 * f205)) + ((double)f199 * t155));
		float f265 = (float)((((double)f201 * t155) + ((double)f214 * t159)) + ((double)f208 * t157));
		float f271 = (float)((((double)f203 * t155) + ((double)f217 * t159)) + ((double)f210 * t157));
		double t272 = 0.0 * t65;
		float f273 = (float)(t272);
		float f274 = (float)(t65);
		double t275 = (NB * (((((((AbilFcos(((double)f19 * 0x1.446f86p-7f))) * (AbilFsin(((double)f19 * 0x1.e1e1e2p-5f)))) * (AbilFcos(((double)f19 * 0.5f)))) * (AbilFsin(f19))) * mAngleDegreeLimits[2]) * GAbilPi) * GAbilDegree)) * 0.5f;
		float f276 = (float)(t275);
		double t277 = AbilFsin(t275);
		float f279 = (float)((double)f273 * t277);
		float f281 = (float)((double)f274 * t277);
		double t282 = t272 * t277;
		double t283 = AbilFcos(f276);
		double t284 = (double)f281 + f281;
		float f286 = (float)(t282 + t282);
		float f288 = (float)(t283 + t283);
		float f291 = (float)(((double)f279 + f279) * f279);
		float f293 = (float)((double)f281 * t284);
		float f295 = (float)(t282 * f286);
		double t296 = t284 * f279;
		float f298 = (float)((double)f286 * f279);
		float f300 = (float)((double)f288 * f279);
		float f302 = (float)((double)f281 * f286);
		float f304 = (float)((double)f281 * f288);
		double t305 = t282 * f288;
		float f308 = (float)(1.0 - ((double)f295 + f293));
		float f310 = (float)(t305 + t296);
		float f312 = (float)((double)f298 - f304);
		double t313 = t296 - t305;
		double t315 = 1.0 - ((double)f295 + f291);
		float f317 = (float)((double)f302 + f300);
		double t318 = (double)f304 + f298;
		float f320 = (float)((double)f302 - f300);
		float f323 = (float)(1.0 - ((double)f293 + f291));
		float f329 = (float)((((double)f235 * t318) + ((double)f229 * t313)) + ((double)f308 * f223));
		float f335 = (float)((((double)f310 * f223) + ((double)f320 * f235)) + (t315 * f229));
		float f341 = (float)((((double)f312 * f223) + ((double)f323 * f235)) + ((double)f317 * f229));
		float f347 = (float)((((double)f253 * t318) + ((double)f247 * t313)) + ((double)f308 * f241));
		float f353 = (float)((((double)f310 * f241) + ((double)f320 * f253)) + (t315 * f247));
		float f359 = (float)((((double)f312 * f241) + ((double)f323 * f253)) + ((double)f317 * f247));
		float f365 = (float)((((double)f271 * t318) + ((double)f265 * t313)) + ((double)f308 * f259));
		float f371 = (float)((((double)f310 * f259) + ((double)f320 * f271)) + (t315 * f265));
		float f377 = (float)((((double)f312 * f259) + ((double)f323 * f271)) + ((double)f317 * f265));
		VCoords3 C = Node->NodeGetCoords( false );
		float f393 = (float)((((double)C.r.vZ.x * f377) + ((double)C.r.vZ.y * f359)) + ((double)C.r.vZ.z * f341));
		float f409 = (float)((((double)C.r.vY.x * f377) + ((double)C.r.vY.y * f359)) + ((double)C.r.vY.z * f341));
		float f425 = (float)((((double)C.r.vX.y * f359) + ((double)C.r.vX.z * f341)) + ((double)f377 * C.r.vX.x));
		float f426 = (float)((((double)C.r.vX.y * f347) + ((double)C.r.vX.z * f329)) + ((double)C.r.vX.x * f365));
		float f427 = (float)((((double)C.r.vX.y * f353) + ((double)C.r.vX.z * f335)) + ((double)f371 * C.r.vX.x));
		float f428 = (float)((((double)C.r.vY.x * f365) + ((double)C.r.vY.y * f347)) + ((double)C.r.vY.z * f329));
		float f429 = (float)((((double)C.r.vY.x * f371) + ((double)C.r.vY.y * f353)) + ((double)C.r.vY.z * f335));
		float f430 = (float)((((double)C.r.vZ.x * f365) + ((double)C.r.vZ.y * f347)) + ((double)C.r.vZ.z * f329));
		float f431 = (float)((((double)C.r.vZ.x * f371) + ((double)C.r.vZ.y * f353)) + ((double)C.r.vZ.z * f335));
		C.r.vX.x = f426;
		C.r.vX.y = f427;
		C.r.vX.z = f425;
		C.r.vY.x = f428;
		C.r.vY.y = f429;
		C.r.vY.z = f409;
		C.r.vZ.x = f430;
		C.r.vZ.y = f431;
		C.r.vZ.z = f393;
		Node->NodeSetCoords( C, false );
	}
	return true;
}
GLM_HOOK_SYM( 0x10165620, "?AbilityEval@ABoneNoiseTest@GLM@@UAE_NXZ" )

/*-----------------------------------------------------------------------------
	ANodeLook's and ANodeLook2's angle helpers.
-----------------------------------------------------------------------------*/

// Each angle below pi (turns of 2 pi taken off; nothing done to angles below -pi). (Stock 0x10162c60, 0x10163040.)
static VEulers3 AbilEulerNormalized( const VEulers3& Eulers )
{
	float Y = Eulers.y, P = Eulers.p, R = Eulers.r;
	while( Y >= GAbilPi )
		Y = Y - (GAbilPi + GAbilPi);
	while( P >= GAbilPi )
		P = P - (GAbilPi + GAbilPi);
	while( R >= GAbilPi )
		R = R - (GAbilPi + GAbilPi);
	VEulers3 Result;
	Result.y = Y;
	Result.p = P;
	Result.r = R;
	return Result;
}
VEulers3 ANodeLook::StaticEulerNormalized( const VEulers3& Eulers )		{ return AbilEulerNormalized( Eulers ); }
VEulers3 ANodeLook2::StaticEulerNormalized( const VEulers3& Eulers )	{ return AbilEulerNormalized( Eulers ); }
GLM_HOOK( 0x10162c60, ANodeLook::StaticEulerNormalized )
GLM_HOOK( 0x10163040, ANodeLook2::StaticEulerNormalized )

//
// From turned towards To by at most Max, the short way round (both made below pi first; To as a float). (Stock
// 0x10162d10.)
//
float ANodeLook::StaticFixedTurn( float From, float To, float Max )
{
	while( From >= GAbilPi )
		From = From - (GAbilPi + GAbilPi);
	while( To >= GAbilPi )
		To = AbilRound( To - (GAbilPi + GAbilPi) );
	float Limit = __builtin_fabsf( Max );
	if( Limit < 0.00000099999999f )
		return From;
	if( From > To )
	{
		float Turn = From - To;
		if( Turn < GAbilPi )
			return From - (Turn < Limit ? Turn : Limit);
		Turn = (GAbilPi + GAbilPi + To) - From;
		return From + (Turn < Limit ? Turn : Limit);
	}
	float Turn = To - From;
	if( Turn < GAbilPi )
		return From + (Turn < Limit ? Turn : Limit);
	Turn = (GAbilPi + GAbilPi + From) - To;
	return From - (Turn < Limit ? Turn : Limit);
}
GLM_HOOK( 0x10162d10, ANodeLook::StaticFixedTurn )

// The same without the way round (Node is not used). (Stock 0x10163200.)
float ANodeLook2::StaticFixedTurnCrippled( float From, float To, float Max, REntNode* Node )
{
	while( From >= GAbilPi )
		From = From - (GAbilPi + GAbilPi);
	while( To >= GAbilPi )
		To = To - (GAbilPi + GAbilPi);
	float Limit = __builtin_fabsf( Max );
	if( Limit < 0.00000099999999f )
		return From;
	if( From > To )
	{
		float Turn = From - To;
		return From - (Turn < Limit ? Turn : Limit);
	}
	float Turn = To - From;
	return From + (Turn < Limit ? Turn : Limit);
}
GLM_HOOK( 0x10163200, ANodeLook2::StaticFixedTurnCrippled )

//
// Pitch and roll of Eulers kept within MaxPitch and MaxRoll degrees of Center's (MaxPitch at most 85); the yaw is
// Center's. (Stock 0x101635a0.)
//
VEulers3 ANodeLook2::StaticClampEulersNoRoll( const VEulers3& Eulers, float MaxA, float MaxB, const VEulers3& Center )
{
	if( MaxA > 85.f )
		MaxA = 85.f;
	float LimitA = AbilRound( GAbilPi * MaxA * GAbilDegree );
	float LimitB = AbilRound( GAbilPi * MaxB * GAbilDegree );
	float NegA = AbilRound( -LimitA );
	float NegB = AbilRound( -LimitB );
	float A = AbilRound( Eulers.p - Center.p );
	float B = Eulers.r - Center.r;
	if( A < NegA )
		A = NegA;
	if( B < NegB )
		B = NegB;
	if( A > LimitA )
		A = LimitA;
	if( B > LimitB )
		B = LimitB;
	VEulers3 Result;
	Result.p = A + Center.p;
	Result.r = B + Center.r;
	Result.y = Center.y;
	return Result;
}
GLM_HOOK( 0x101635a0, ANodeLook2::StaticClampEulersNoRoll )

//
// Axes looking along Dir: the third row Dir made unit, the first the cross product of an up vector (0, 1, 0), or
// (1, 0, 0) when Dir is near it, and the third row, the second the third row's cross product with the first. The
// stores of the stock code (rounded values it uses again) are kept. (Stock 0x10162e20.)
//
VAxes3 ANodeLook::StaticVectorToAxes( const VVec3& Dir )
{
	float X = Dir.x, Y = Dir.y, Z = Dir.z;
	float Inv = AbilRound( 1.f / AbilSqrt( Z*Z + Y*Y + X*X ) );
	float Xn = X * Inv;
	float Yn = Y * Inv;
	float Zn = AbilRound( Z * Inv );
	float A = 0.f, B = 1.f;
	float X0 = AbilRound( Xn * 0.f );
	float Up = AbilRound( Zn * 0.f + X0 + Yn );
	if( (double)1.f - (double)0.00100000005f < (double)__builtin_fabsf( Up ) )
	{
		A = 1.f;
		B = 0.f;
	}
	float R0 = AbilRound( Zn*B - Yn*0.f );
	float R1 = AbilRound( X0 - Zn*A );
	float R2 = AbilRound( Yn*A - B*Xn );
	float L = AbilRound( 1.f / AbilSqrt( R2*R2 + R1*R1 + R0*R0 ) );
	float R0n = R0 * L;
	float R1n = R1 * L;
	float R2n = R2 * L;
	float U0 = Yn*R2n - Zn*R1n;
	float U1 = AbilRound( Zn*R0n - R2n*Xn );
	float U2 = R1n*Xn - Yn*R0n;
	float U2r = AbilRound( U2 );
	float M = 1.f / AbilSqrt( U2*U2r + U1*U1 + U0*U0 );
	VAxes3 Result;
	Result.vX.x = R0n;
	Result.vX.y = R1n;
	Result.vX.z = R2n;
	Result.vY.x = U0 * M;
	Result.vY.y = U1 * M;
	Result.vY.z = U2r * M;
	Result.vZ.x = Xn;
	Result.vZ.y = Yn;
	Result.vZ.z = Zn;
	return Result;
}
GLM_HOOK( 0x10162e20, ANodeLook::StaticVectorToAxes )

//
// The frame made orthonormal again: the first row made unit (its x by the unrounded inverse length, y and z by the
// stored one, as the stock code), the third the first's cross product with the second made unit, the second the
// third's with the first; origin and scale kept. (Stock 0x101636a0.)
//
VCoords3 ANodeLook2::StaticRepairCoords( const VCoords3& Coords )
{
	float x0 = Coords.r.vX.x, y0 = Coords.r.vX.y, z0 = Coords.r.vX.z;
	float InvU = 1.f / AbilSqrt( z0*z0 + y0*y0 + x0*x0 );
	float InvR = AbilRound( InvU );
	float X0 = InvU * x0;
	float X1 = y0 * InvR;
	float X2 = z0 * InvR;
	float Inv2 = 1.f / AbilSqrt( Coords.r.vY.z*Coords.r.vY.z + Coords.r.vY.y*Coords.r.vY.y + Coords.r.vY.x*Coords.r.vY.x );
	float Y0 = AbilRound( Coords.r.vY.x * Inv2 );
	float Y1 = AbilRound( Coords.r.vY.y * Inv2 );
	float Y2 = Inv2 * Coords.r.vY.z;
	float Z0 = AbilRound( Y2*X1 - Y1*X2 );
	float Z1 = AbilRound( X2*Y0 - Y2*X0 );
	float Z2 = AbilRound( Y1*X0 - X1*Y0 );
	VCoords3 Result;
	Result.r.vX.x = X0;
	Result.r.vX.y = X1;
	Result.r.vX.z = X2;
	Result.r.vY.x = Z1*X2 - Z2*X1;
	Result.r.vY.y = Z2*X0 - X2*Z0;
	Result.r.vY.z = Z0*X1 - Z1*X0;
	Result.r.vZ.x = Z0;
	Result.r.vZ.y = Z1;
	Result.r.vZ.z = Z2;
	Result.t = Coords.t;
	Result.s = Coords.s;
	return Result;
}
GLM_HOOK( 0x101636a0, ANodeLook2::StaticRepairCoords )

//
// Node's axes against Other's in the entity: Node's own axes (in its parent's frame), put through the axes of Other's
// parent in the entity when Other has a parent, then multiplied with Other's axes in the entity transposed (the
// identity's zero terms kept as the stock computes them). Floating point as the stock's x87 code has it (held values
// doubles, stored ones floats; the stock's temporaries numbered). (Stock 0x10164de0.)
//
VAxes3 ANodeLook2::StaticNodeDeltaAxes( REntNode* Node, REntNode* Other )
{
	VCoords3 OtherCoords = Other->NodeGetCoords( true );
	const float A[9] =
	{
		OtherCoords.r.vX.x, OtherCoords.r.vX.y, OtherCoords.r.vX.z,
		OtherCoords.r.vY.x, OtherCoords.r.vY.y, OtherCoords.r.vY.z,
		OtherCoords.r.vZ.x, OtherCoords.r.vZ.y, OtherCoords.r.vZ.z,
	};
	VCoords3 NodeCoords = Node->NodeGetCoords( false );
	float B[9] =
	{
		NodeCoords.r.vX.x, NodeCoords.r.vX.y, NodeCoords.r.vX.z,
		NodeCoords.r.vY.x, NodeCoords.r.vY.y, NodeCoords.r.vY.z,
		NodeCoords.r.vZ.x, NodeCoords.r.vZ.y, NodeCoords.r.vZ.z,
	};
	double B7 = B[7];
	if( REntNode* Parent = static_cast<TDatTreeItem<REntNode>*>( Other )->mParent )
	{
		VCoords3 PC = Parent->NodeGetCoords( true );
		const float P[9] = { PC.r.vX.x, PC.r.vX.y, PC.r.vX.z, PC.r.vY.x, PC.r.vY.y, PC.r.vY.z, PC.r.vZ.x, PC.r.vZ.y, PC.r.vZ.z };
		float N[9];
		N[8] = (float)(((double)B[6]*P[2] + (double)B[8]*P[8]) + (double)B[7]*P[5]);
		N[5] = (float)(((double)B[4]*P[5] + (double)B[3]*P[2]) + (double)B[5]*P[8]);
		N[2] = (float)(((double)B[2]*P[8] + (double)B[1]*P[5]) + (double)B[0]*P[2]);
		N[0] = (float)(((double)B[0]*P[0] + (double)B[1]*P[3]) + (double)B[2]*P[6]);
		N[1] = (float)(((double)B[2]*P[7] + (double)B[1]*P[4]) + (double)B[0]*P[1]);
		N[3] = (float)(((double)B[5]*P[6] + (double)B[4]*P[3]) + (double)B[3]*P[0]);
		N[4] = (float)(((double)B[4]*P[4] + (double)B[3]*P[1]) + (double)B[5]*P[7]);
		N[6] = (float)(((double)B[8]*P[6] + (double)B[6]*P[0]) + (double)B[7]*P[3]);
		B7 = ((double)B[6]*P[1] + (double)B[8]*P[7]) + (double)B[7]*P[4];	// (held, not stored)
		for( int i=0; i<9; i++ )
			if( i!=7 )
				B[i] = N[i];
	}
	double t1 = (double)B[1] * 0.f;
	double t2 = (double)B[0] * 0.f;
	float f5 = (float)((t2 + t1) + B[2]);
	float f7 = (float)((double)B[4] * 0.f);
	double t8 = (double)B[3] * 0.f;
	float f11 = (float)(((double)B[5] + t8) + f7);
	float f13 = (float)((double)B7 * 0.f);
	float f15 = (float)((double)B[6] * 0.f);
	float f18 = (float)(((double)B[8] + f15) + f13);
	double t19 = (double)B[2] * 0.f;
	float f20 = (float)(t19);
	float f23 = (float)((t19 + t2) + B[1]);
	double t24 = (double)B[5] * 0.f;
	float f25 = (float)(t24);
	float f28 = (float)((t24 + t8) + B[4]);
	double t29 = (double)B[8] * 0.f;
	float f32 = (float)((t29 + B7) + f15);
	float f35 = (float)(((double)f20 + t1) + B[0]);
	float f38 = (float)(((double)f25 + f7) + B[3]);
	float f41 = (float)((t29 + B[6]) + f13);
	float f57 = (float)((((double)A[2] * f5) + ((double)A[8] * f18)) + ((double)A[5] * f11));
	float f73 = (float)((((double)A[2] * f23) + ((double)A[8] * f32)) + ((double)A[5] * f28));
	float f89 = (float)((((double)f35 * A[0]) + ((double)A[6] * f41)) + ((double)A[3] * f38));
	float f90 = (float)((((double)f35 * A[1]) + ((double)A[7] * f41)) + ((double)A[4] * f38));
	float f91 = (float)((((double)A[2] * f35) + ((double)A[8] * f41)) + ((double)A[5] * f38));
	float f92 = (float)((((double)f23 * A[0]) + ((double)A[6] * f32)) + ((double)A[3] * f28));
	float f93 = (float)((((double)f23 * A[1]) + ((double)A[7] * f32)) + ((double)A[4] * f28));
	float f94 = (float)((((double)f5 * A[0]) + ((double)A[6] * f18)) + ((double)A[3] * f11));
	float f95 = (float)((((double)f5 * A[1]) + ((double)A[7] * f18)) + ((double)A[4] * f11));
	VAxes3 Result;
	Result.vX.x = f89;
	Result.vX.y = f90;
	Result.vX.z = f91;
	Result.vY.x = f92;
	Result.vY.y = f93;
	Result.vY.z = f73;
	Result.vZ.x = f94;
	Result.vZ.y = f95;
	Result.vZ.z = f57;
	return Result;
}
GLM_HOOK( 0x10164de0, ANodeLook2::StaticNodeDeltaAxes )

// The x87's arc tangent of Y/X (fpatan), and the C runtime's x87 arc sine (_CIasin: the stock DLL's import of it in
// the hybrid build, so that the very same code runs; argument and result on the x87 stack).
#if !U2_STOCK_ABI
// (Natively the C library's, in double.)
inline double AbilAtan2( double Y, double X ) { return __builtin_atan2( Y, X ); }
inline double AbilAsin( double X ) { return __builtin_asin( X ); }
#else
inline double AbilAtan2( double Y, double X )
{
	double R;
	__asm__( "fpatan" : "=t" (R) : "0" (X), "u" (Y) : "st(1)" );
	return R;
}
#if !GLM_HYBRID
extern "C" void _CIasin();
#endif
inline double AbilAsin( double X )
{
#if GLM_HYBRID
	void* Function = GlmStock( 0x1017e2ec );
#else
	void* Function = (void*)&_CIasin;
#endif
	double R;
	__asm__ volatile( "call *%2" : "=t" (R) : "0" (X), "S" (Function) : "eax", "ecx", "edx", "memory", "cc" );
	return R;
}
#endif

//
// The yaw (0) and pitch of a direction, its roll from the sideways part (Roll when the direction is nearly up or
// down). (Stock 0x101634a0.)
//
VEulers3 ANodeLook2::StaticVectorToEulersNoRoll( const VVec3& Dir, float Roll )
{
	float X = Dir.x, Y = Dir.y, Z = Dir.z;
	float InvU = 1.f / AbilSqrt( Y*Y + Z*Z + X*X );
	float InvR = AbilRound( InvU );
	float Xr = AbilRound( InvU * X );
	float Yr = AbilRound( InvR * Y );
	float Zn = InvR * Z;
	float Pitch, Turn;
	if( __builtin_fabsf( Xr ) < 0.00100000005f && __builtin_fabsf( AbilRound( Zn ) ) < 0.00100000005f )
	{
		Pitch = GAbilPi * 0.5f;
		if( Yr > 0.f )
			Pitch = Pitch * -1.f;
		Turn = Roll;
	}
	else
	{
		Turn = (float)AbilAtan2( Xr, Zn );
		Pitch = (float)AbilAsin( -Yr );
	}
	VEulers3 Result;
	Result.p = Pitch;
	Result.y = 0.f;
	Result.r = Turn;
	return Result;
}
GLM_HOOK( 0x101634a0, ANodeLook2::StaticVectorToEulersNoRoll )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
