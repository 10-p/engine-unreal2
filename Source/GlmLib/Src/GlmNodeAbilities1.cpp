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

// The x87's square root (clang calls the C runtime's sqrtf otherwise).
inline float AbilSqrt( float X ) { float R; __asm__( "fsqrt" : "=t" (R) : "0" (X) ); return R; }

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
static unsigned long AbilWrap( long Index, unsigned long Count )
{
	if( Index>=0 )
		return (unsigned long)Index % Count;
	return Count - (Count - (unsigned long)Index - 1) % Count - 1;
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
VVec3 AbilUnpackNormal( unsigned long Bits )
{
	long A = (Bits >> 11) & 0x3ff;
	long B = Bits & 0x7ff;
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
	VVec3 Axis = AbilUnpackNormal( *(const unsigned long*)Packed & 0xffffff );
	long Angle = *(const unsigned short*)(Packed + 3);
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
		for( unsigned long i=0; i<mBlends.mCount; i++ )
			mBlends.mData[i] = 1.f;
	}
	AClass::IParam* Names = mParams->FindParam( "NodeNames" );
	for( unsigned long i=0; i<Names->ParamGetValueCount(); i++ )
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
	for( unsigned long i=0; i<mBlends.mCount; i++ )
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

// (Stock: inline in StaticNew 0x101654c0; the exported constructor 0x101642c0 is not reached.)
ABoneRotator::ABoneRotator()
{
	mRotationOffset[0] = 0.f;
	mRotationOffset[1] = 0.f;
	mRotationOffset[2] = 0.f;
}
// (Stock 0x101642f0.)
ABoneRotator::~ABoneRotator()
{}
GLM_HOOK_SYM( 0x101642f0, "??1ABoneRotator@GLM@@UAE@XZ" )
GLM_HOOK( 0x10164440, FScriptDeleter<ABoneRotator>::Delete )
// (Stock 0x101654c0.) Not hooked: AbilityEval (0x10167130) is not written yet.
ABoneRotator* ABoneRotator::StaticNew()
{
	return AbilNodeNew<ABoneRotator>();
}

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
// (Stock 0x10166b30.)
ABoneRotator2::~ABoneRotator2()
{}
GLM_HOOK_SYM( 0x10166b30, "??1ABoneRotator2@GLM@@UAE@XZ" )
GLM_HOOK( 0x10166c90, FScriptDeleter<ABoneRotator2>::Delete )
// (Stock 0x10167ba0.) Not hooked, nor the constructor: AbilityEval (0x10173690, 6b) is to be written.
ABoneRotator2* ABoneRotator2::StaticNew()
{
	return AbilNodeNew<ABoneRotator2>();
}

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

// (Stock 0x10164560, 0x10164660; StaticNew 0x101655a0.)
ABoneOscillatorTest::ABoneOscillatorTest() {}
ABIL_NODE_CLASS( ABoneOscillatorTest )
GLM_HOOK_SYM( 0x10164560, "??1ABoneOscillatorTest@GLM@@UAE@XZ" )
GLM_HOOK( 0x10164660, FScriptDeleter<ABoneOscillatorTest>::Delete )
// (Stock 0x10164720, 0x10164800; StaticNew 0x101655e0.)
ABoneNoiseTest::ABoneNoiseTest() {}
ABIL_NODE_CLASS( ABoneNoiseTest )
GLM_HOOK_SYM( 0x10164720, "??1ABoneNoiseTest@GLM@@UAE@XZ" )
GLM_HOOK( 0x10164800, FScriptDeleter<ABoneNoiseTest>::Delete )
// (Stock 0x10164880, 0x10164950; StaticNew 0x10166200.)
ANodeScale::ANodeScale() {}
ABIL_NODE_CLASS( ANodeScale )
GLM_HOOK_SYM( 0x10164880, "??1ANodeScale@GLM@@UAE@XZ" )
GLM_HOOK( 0x10164950, FScriptDeleter<ANodeScale>::Delete )
GLM_HOOK( 0x10166200, ANodeScale::StaticNew )		// (every virtual of ANodeScale is written: 6b's)
// (Stock 0x10164b10, 0x10164bc0; StaticNew 0x10166280.)
ANodeReach::ANodeReach() {}
ABIL_NODE_CLASS( ANodeReach )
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

// The x87's arc tangent of Y/X (fpatan), and the C runtime's x87 arc sine (_CIasin: the stock DLL's import of it in
// the hybrid build, so that the very same code runs; argument and result on the x87 stack).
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
