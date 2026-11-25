/*=============================================================================
	GlmPointAbilities.cpp: the abilities that move an entity's points while
	its vertices are worked out (AbilityVertexEval): gravity well, shock
	wave, ripples, flattening, plumping (part 6b; stock 0x1017adc0-
	0x1017d970). Their classes' registrations are in GlmAbilities2.cpp.
	Every function of these classes lies in 6b's range.
=============================================================================*/

#include "GlmAbilities2Private.h"

namespace GLM
{

/*-----------------------------------------------------------------------------
	Making and destroying (the constructors are inline in StaticNew; the
	destructors are RObject's, inline).
-----------------------------------------------------------------------------*/

// (Stock 0x1017b670, 0x1017b7d0, 0x1017b920, 0x1017ba80, 0x1017bbe0: not reached, inline in StaticNew.)
APointGravity::APointGravity()		{}
APointShockwave::APointShockwave()	{}
APointRippler::APointRippler()		{}
APointFlattener::APointFlattener()	{}
APointPlumper::APointPlumper()		{}

// (Stock 0x1017b6a0, 0x1017b7f0, 0x1017b940, 0x1017baa0, 0x1017bc00: each a jump to RObject's destructor.)
APointGravity::~APointGravity()		{}
APointShockwave::~APointShockwave()	{}
APointRippler::~APointRippler()		{}
APointFlattener::~APointFlattener()	{}
APointPlumper::~APointPlumper()		{}
GLM_HOOK_SYM( 0x1017b6a0, "??1APointGravity@GLM@@UAE@XZ" )
GLM_HOOK_SYM( 0x1017b7f0, "??1APointShockwave@GLM@@UAE@XZ" )
GLM_HOOK_SYM( 0x1017b940, "??1APointRippler@GLM@@UAE@XZ" )
GLM_HOOK_SYM( 0x1017baa0, "??1APointFlattener@GLM@@UAE@XZ" )
GLM_HOOK_SYM( 0x1017bc00, "??1APointPlumper@GLM@@UAE@XZ" )

// The deleting destructors (slot 2; the array form is never used).
GLM_HOOK( 0x1017b770, FScriptDeleter<APointGravity>::Delete )
GLM_HOOK( 0x1017b8c0, FScriptDeleter<APointShockwave>::Delete )
GLM_HOOK( 0x1017ba20, FScriptDeleter<APointRippler>::Delete )
GLM_HOOK( 0x1017bb80, FScriptDeleter<APointFlattener>::Delete )
GLM_HOOK( 0x1017bcc0, FScriptDeleter<APointPlumper>::Delete )

// The memory cleared, then the constructor (inline in the stock). (Stock 0x1017bd20, 0x1017bd70, 0x1017bdb0,
// 0x1017bdf0, 0x1017be30.)
template<class T> static T* Abil2StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(T) );
	memset( Memory, 0, sizeof(T) );
	return Memory ? GlmConstruct<T>( Memory ) : 0;
}
APointGravity* APointGravity::StaticNew()		{ return Abil2StaticNew<APointGravity>(); }
APointShockwave* APointShockwave::StaticNew()	{ return Abil2StaticNew<APointShockwave>(); }
APointRippler* APointRippler::StaticNew()		{ return Abil2StaticNew<APointRippler>(); }
APointFlattener* APointFlattener::StaticNew()	{ return Abil2StaticNew<APointFlattener>(); }
APointPlumper* APointPlumper::StaticNew()		{ return Abil2StaticNew<APointPlumper>(); }
// (Hooked: every virtual function of these five is written here.)
GLM_HOOK( 0x1017bd20, APointGravity::StaticNew )
GLM_HOOK( 0x1017bd70, APointShockwave::StaticNew )
GLM_HOOK( 0x1017bdb0, APointRippler::StaticNew )
GLM_HOOK( 0x1017bdf0, APointFlattener::StaticNew )
GLM_HOOK( 0x1017be30, APointPlumper::StaticNew )

/*-----------------------------------------------------------------------------
	What each changes.
-----------------------------------------------------------------------------*/

// The points (stock 0x1017adc0, 0x1017ae50, 0x1017af20, 0x1017af80); the rippler the normals too (0x1017aeb0).
EEntVertexEvalBufferUse APointGravity::AbilityVertexEvalGetUse( EEntVertexEvalBuffer Buffer )	{ return (EEntVertexEvalBufferUse)(Buffer==ENTVEB_Points); }
EEntVertexEvalBufferUse APointShockwave::AbilityVertexEvalGetUse( EEntVertexEvalBuffer Buffer )	{ return (EEntVertexEvalBufferUse)(Buffer==ENTVEB_Points); }
EEntVertexEvalBufferUse APointFlattener::AbilityVertexEvalGetUse( EEntVertexEvalBuffer Buffer )	{ return (EEntVertexEvalBufferUse)(Buffer==ENTVEB_Points); }
EEntVertexEvalBufferUse APointPlumper::AbilityVertexEvalGetUse( EEntVertexEvalBuffer Buffer )	{ return (EEntVertexEvalBufferUse)(Buffer==ENTVEB_Points); }
EEntVertexEvalBufferUse APointRippler::AbilityVertexEvalGetUse( EEntVertexEvalBuffer Buffer )
{
	if( Buffer!=ENTVEB_Points && Buffer!=ENTVEB_Normals )
		return ENTVEBU_None;
	return ENTVEBU_Modify;
}
GLM_HOOK_SYM( 0x1017adc0, "?AbilityVertexEvalGetUse@APointGravity@GLM@@UAE?AW4EEntVertexEvalBufferUse@2@W4EEntVertexEvalBuffer@2@@Z" )
GLM_HOOK_SYM( 0x1017ae50, "?AbilityVertexEvalGetUse@APointShockwave@GLM@@UAE?AW4EEntVertexEvalBufferUse@2@W4EEntVertexEvalBuffer@2@@Z" )
GLM_HOOK_SYM( 0x1017aeb0, "?AbilityVertexEvalGetUse@APointRippler@GLM@@UAE?AW4EEntVertexEvalBufferUse@2@W4EEntVertexEvalBuffer@2@@Z" )
GLM_HOOK_SYM( 0x1017af20, "?AbilityVertexEvalGetUse@APointFlattener@GLM@@UAE?AW4EEntVertexEvalBufferUse@2@W4EEntVertexEvalBuffer@2@@Z" )
GLM_HOOK_SYM( 0x1017af80, "?AbilityVertexEvalGetUse@APointPlumper@GLM@@UAE?AW4EEntVertexEvalBufferUse@2@W4EEntVertexEvalBuffer@2@@Z" )

/*-----------------------------------------------------------------------------
	Parameters.
-----------------------------------------------------------------------------*/

// (Stock 0x1017cbc0.)
bool APointShockwave::AbilityInit()
{
	mRadius = Abil2Param( mParams, "Radius" )->ValueGetFloat();
	mShockFrameCount = Abil2Param( mParams, "ShockFrameCount" )->ValueGetFloat();
	mThickness = Abil2Param( mParams, "Thickness" )->ValueGetFloat();
	mStrength = Abil2Param( mParams, "Strength" )->ValueGetFloat();
	return true;
}
GLM_HOOK_SYM( 0x1017cbc0, "?AbilityInit@APointShockwave@GLM@@UAE_NXZ" )

// (Stock 0x1017ce40.)
bool APointRippler::AbilityInit()
{
	mRadius = Abil2Param( mParams, "Radius" )->ValueGetFloat();
	mRippleFrameCount = Abil2Param( mParams, "RippleFrameCount" )->ValueGetFloat();
	mThickness = Abil2Param( mParams, "Thickness" )->ValueGetFloat();
	mStrength = Abil2Param( mParams, "Strength" )->ValueGetFloat();
	mNormalWarpFactor = Abil2Param( mParams, "NormalWarpFactor" )->ValueGetFloat();
	return true;
}
GLM_HOOK_SYM( 0x1017ce40, "?AbilityInit@APointRippler@GLM@@UAE_NXZ" )

// (Stock 0x1017d360: false when FlattenFrameCount or VertHeight is 0.)
bool APointFlattener::AbilityInit()
{
	mVertOffset = Abil2Param( mParams, "VertOffset" )->ValueGetFloat();
	mVertHeight = Abil2Param( mParams, "VertHeight" )->ValueGetFloat();
	mVertThickness = Abil2Param( mParams, "VertThickness" )->ValueGetFloat();
	mFlattenFrameCount = Abil2Param( mParams, "FlattenFrameCount" )->ValueGetFloat();
	mVertAxis = Abil2Param( mParams, "VertAxis" )->ValueGetInt();
	mUseRootAdjust = Abil2Param( mParams, "UseRootAdjust" )->ValueGetInt()!=0;
	return mFlattenFrameCount!=0.f && mVertHeight!=0.f;
}
GLM_HOOK_SYM( 0x1017d360, "?AbilityInit@APointFlattener@GLM@@UAE_NXZ" )

// (Stock 0x1017d460: false when PlumpFrameCount is 0.)
bool APointPlumper::AbilityInit()
{
	mRadius = Abil2Param( mParams, "Radius" )->ValueGetFloat();
	mPlumpFrameCount = Abil2Param( mParams, "PlumpFrameCount" )->ValueGetFloat();
	return !(mPlumpFrameCount==0.f);
}
GLM_HOOK_SYM( 0x1017d460, "?AbilityInit@APointPlumper@GLM@@UAE_NXZ" )

//
// The parameters; the ability becomes a modifier of every attachment of the entity (its attached entities follow
// the well: ModifierUpdateCoords). (Stock 0x1017c1c0.)
//
bool APointGravity::AbilityInit()
{
	REntEntity* Entity = Abil2Entity( mThread );
	if( !Entity )
		return false;
	mRadius = Abil2Param( mParams, "Radius" )->ValueGetFloat();
	mStrength = Abil2Param( mParams, "Strength" )->ValueGetFloat();
	for( GlmUnsignedLong i=0; i<Entity->EntityGetAttachmentCount(); i++ )
		if( REntAttachment* Attachment = Entity->EntityGetAttachmentIndexed( i ) )
			Attachment->AttachmentAddModifier( static_cast<IEntAttachmentModifier*>( this ) );
	return true;
}
GLM_HOOK_SYM( 0x1017c1c0, "?AbilityInit@APointGravity@GLM@@UAE_NXZ" )

// No longer a modifier of the attachments. (Stock 0x1017afc0.)
bool APointGravity::AbilityExit()
{
	REntEntity* Entity = Abil2Entity( mThread );
	if( !Entity )
		return false;
	for( GlmUnsignedLong i=0; i<Entity->EntityGetAttachmentCount(); i++ )
		if( REntAttachment* Attachment = Entity->EntityGetAttachmentIndexed( i ) )
			Attachment->AttachmentRemoveModifier( static_cast<IEntAttachmentModifier*>( this ) );
	return true;
}
GLM_HOOK_SYM( 0x1017afc0, "?AbilityExit@APointGravity@GLM@@UAE_NXZ" )

/*-----------------------------------------------------------------------------
	The effects.
-----------------------------------------------------------------------------*/

// The node named by the item's parameter Param, as the effects take it (the entity's node; 0 when none).
static REntNode* Abil2ParamNode( IEntScriptThread* Thread, AClass::CParamList* Params, const char* Param )
{
	REntEntity* Entity = Abil2Entity( Thread );
	if( !Entity )
		return 0;
	return Entity->EntityGetNodeNamed( Abil2Param( Params, Param )->ValueGetString(), false );
}

//
// A spherical wave from the node "ShockNode" growing to Radius over ShockFrameCount frames: points within
// Thickness of the wave's front are pushed outwards, less the farther they are from the front and from the node.
// (Stock 0x1017cc50.)
//
bool APointShockwave::AbilityVertexEval( CEntVertexEval& Eval )
{
	if( !(Eval.mPoints.mFlags & 1) )
		return false;
	REntNode* Node = Abil2ParamNode( mThread, mParams, "ShockNode" );
	if( !Node )
		return false;
	VCoords3 Center = Node->NodeGetCoords( true );
	float CX = Center.t.x, CY = Center.t.y, CZ = Center.t.z;
	double Done = (double)mThread->ThreadGetTime() / (double)mShockFrameCount;
	if( Done > 1.0 )
		return false;
	float Front = (float)(Done * mRadius);
	VVec3* Points = (VVec3*)Eval.mPoints.mData;
	for( GlmUnsignedLong i=Eval.mPoints.mFirst; i<Eval.mPoints.mFirst+Eval.mPoints.mCount; i++ )
	{
		VVec3& P = Points[i];
		float DX = P.x - CX, DY = P.y - CY, DZ = P.z - CZ;
		float Length = Abil2Sqrt( (DZ*DZ + DY*DY) + DX*DX );
		float Inv = 1.f / Length;
		float UX = DX*Inv, UY = DY*Inv, UZ = DZ*Inv;
		float Off = Abil2Abs( (Length - Front) / mThickness );
		if( !(Off <= 1.f) )
			continue;
		float Push = 1.f - Length / mRadius;
		if( Push < 0.f )
			Push = 0.f;
		Push = Push * mStrength;
		float Keep = 1.f - Off;
		P.x = (UX*Push)*Keep + P.x;
		P.y = (UY*Push)*Keep + P.y;
		P.z = (UZ*Push)*Keep + P.z;
	}
	return true;
}
GLM_HOOK_SYM( 0x1017cc50, "?AbilityVertexEval@APointShockwave@GLM@@UAE_NAAVCEntVertexEval@2@@Z" )

//
// Ripples from the node "RippleNode" spreading to Radius over RippleFrameCount frames, fading as they go: the
// points within the ripples move up and down (y) by a sine of their distance behind the front; when the normals are
// evaluated too, each is turned about the horizontal line across its direction from the node, by the slope of the
// ripple there. (Stock 0x1017cf00.)
//
bool APointRippler::AbilityVertexEval( CEntVertexEval& Eval )
{
	if( !(Eval.mPoints.mFlags & 1) )
		return false;
	REntNode* Node = Abil2ParamNode( mThread, mParams, "RippleNode" );
	if( !Node )
		return false;
	VCoords3 Center = Node->NodeGetCoords( true );
	float CX = Center.t.x, CY = Center.t.y, CZ = Center.t.z;
	double Done = (double)mThread->ThreadGetTime() / (double)mRippleFrameCount;
	if( Done > 1.0 )
		return false;
	float Fade = (float)(1.0 - Done);
	float Front = (float)(Done * mRadius);
	float Warp = (ABIL2_PI * mNormalWarpFactor) * 0.125f;
	VVec3* Normals = (Eval.mNormals.mFlags & 1) ? (VVec3*)Eval.mNormals.mData : 0;
	VVec3* Points = (VVec3*)Eval.mPoints.mData;
	for( GlmUnsignedLong i=Eval.mPoints.mFirst; i<Eval.mPoints.mFirst+Eval.mPoints.mCount; i++ )
	{
		VVec3& P = Points[i];
		float DX = P.x - CX, DY = P.y - CY, DZ = P.z - CZ;
		float Length = Abil2Sqrt( (DZ*DZ + DY*DY) + DX*DX );
		float Inv = 1.f / Length;
		float UX = DX*Inv, UY = DY*Inv, UZ = DZ*Inv;
		float Behind = Front - Length;
		float Weight;
		if( !(Behind < 0.f) )
			Weight = (Front - Behind) / Front;
		else
		{
			if( -mThickness > Behind )
				continue;
			Weight = 1.f - -(Behind / mThickness);
		}
		if( Weight < 0.f )
			Weight = 0.f;
		double Phase = (double)(ABIL2_PI / mThickness) * (double)Behind;
		float PhaseF = (float)Phase;
		P.y = (float)(((Abil2Fsin( Phase ) * mStrength) * Weight) * Fade + P.y);
		if( !Normals )
			continue;
		if( !(((UZ*UZ + UY*UY) + UX*UX) > 9.9999997e-07f) )		// (the float 0x358637bd)
			continue;
		// The axis: the direction across up (0, 1, 0).
		float AX = UY*0.f - UZ;
		float AY = UZ*0.f - UX*0.f;
		float AZ = UX - UY*0.f;
		double Angle = ((-Abil2Fcos( PhaseF ) * Weight) * Warp) * Fade;
		double AInv = 1.0 / Abil2Sqrt( (AZ*AZ + AY*AY) + AX*AX );
		float NX = (float)(AX*AInv), NY = (float)(AY*AInv);
		double NZ = AZ*AInv;
		double Half = Angle * 0.5;
		float HalfF = (float)Half;
		double S = Abil2Fsin( Half );
		FAbil2Quat Q;
		Q.x = (float)(NX*S);
		Q.y = (float)(NY*S);
		Q.z = (float)(S*NZ);
		Q.w = (float)Abil2Fcos( HalfF );
		VAxes3 R;
		Abil2QuatAxes( Q, R );
		VVec3& N = Normals[i];
		float X = (R.vZ.x*N.z + R.vY.x*N.y) + R.vX.x*N.x;
		float Y = (R.vZ.y*N.z + R.vX.y*N.x) + R.vY.y*N.y;
		float Z = (R.vZ.z*N.z + R.vX.z*N.x) + R.vY.z*N.y;
		N.x = X;
		N.y = Y;
		N.z = Z;
	}
	return true;
}
GLM_HOOK_SYM( 0x1017cf00, "?AbilityVertexEval@APointRippler@GLM@@UAE_NAAVCEntVertexEval@2@@Z" )

// The process's blend kept within 0 and 1 (the gravity well's weight).
static float Abil2ProcessBlend01( IEntScriptThread* Thread )
{
	float Blend = Thread->ThreadGetProcess()->ProcessGetBlend();
	if( Blend < 0.f )
		Blend = 0.f;
	else if( Blend > 1.f )
		Blend = 1.f;
	return Blend;
}

// The node "GravityNode"'s position in the entity's origin frame (the node's frame put in the origin's: only the
// translation is used; the stock sums of each copy).
static void Abil2GravityCenter( const VCoords3& O, const VCoords3& G, float& X, float& Y, float& Z, bool Modifier )
{
	float TX = O.s.x*G.t.x, TY = O.s.y*G.t.y, TZ = O.s.z*G.t.z;
	if( !Modifier )
	{
		X = O.t.x + Abil2Dot3( TZ, O.r.vZ.x, TY, O.r.vY.x, TX, O.r.vX.x );
		Y = O.t.y + Abil2Dot3( TZ, O.r.vZ.y, TY, O.r.vY.y, TX, O.r.vX.y );
		Z = O.t.z + Abil2Dot3( TZ, O.r.vZ.z, TY, O.r.vY.z, TX, O.r.vX.z );
	}
	else
	{
		X = O.t.x + Abil2Dot3( O.r.vX.x, TX, O.r.vZ.x, TZ, O.r.vY.x, TY );
		Y = O.t.y + Abil2Dot3( O.r.vX.y, TX, O.r.vZ.y, TZ, O.r.vY.y, TY );
		Z = O.t.z + Abil2Dot3( TX, O.r.vX.z, O.r.vZ.z, TZ, O.r.vY.z, TY );
	}
}

//
// The points within Radius of the node "GravityNode" (and not within 1e-3 of it) pulled towards it, by
// ((Radius/d)^2 - 1) * Strength * the process's blend, at most the whole way. (Stock 0x1017c260.)
//
bool APointGravity::AbilityVertexEval( CEntVertexEval& Eval )
{
	if( !(Eval.mPoints.mFlags & 1) )
		return false;
	REntEntity* Entity = Abil2Entity( mThread );
	if( !Entity )
		return false;
	REntNode* Node = Entity->EntityGetNodeNamed( Abil2Param( mParams, "GravityNode" )->ValueGetString(), false );
	if( !Node )
		return false;
	float Blend = Abil2ProcessBlend01( mThread );
	VCoords3 Origin = Entity->EntityGetOriginCoords();
	VCoords3 Center = Node->NodeGetCoords( true );
	float CX, CY, CZ;
	Abil2GravityCenter( Origin, Center, CX, CY, CZ, false );
	VVec3* Points = (VVec3*)Eval.mPoints.mData;
	for( GlmUnsignedLong i=Eval.mPoints.mFirst; i<Eval.mPoints.mFirst+Eval.mPoints.mCount; i++ )
	{
		VVec3& P = Points[i];
		float DX = CX - P.x, DY = CY - P.y, DZ = CZ - P.z;
		float Length = Abil2Sqrt( (DX*DX + DZ*DZ) + DY*DY );
		if( Length > mRadius || Length < 0.001f )
			continue;
		float F = mRadius / Length;
		float Move = ((F*mStrength)*F - mStrength) * Blend;
		if( Move < 0.f )
			continue;
		if( Move > Length )
			Move = Length;
		float Inv = 1.f / Abil2Sqrt( (DX*DX + DZ*DZ) + DY*DY );
		float UX = DX*Inv, UY = DY*Inv, UZ = DZ*Inv;
		P.x = UX*Move + P.x;
		P.y = UY*Move + P.y;
		P.z = UZ*Move + P.z;
	}
	return true;
}
GLM_HOOK_SYM( 0x1017c260, "?AbilityVertexEval@APointGravity@GLM@@UAE_NAAVCEntVertexEval@2@@Z" )

//
// An attached entity's frame pulled towards the well as the points are, and shrunk by the share of the way it
// moved (the attachment's modifier; `this` is the ability's second base). (Stock 0x1017c700.)
//
VCoords3 APointGravity::ModifierUpdateCoords( const VCoords3& Coords )
{
	REntEntity* Entity = Abil2Entity( mThread );
	if( !Entity )
		return Coords;
	REntNode* Node = Entity->EntityGetNodeNamed( Abil2Param( mParams, "GravityNode" )->ValueGetString(), false );
	if( !Node )
		return Coords;
	float Blend = Abil2ProcessBlend01( mThread );
	VCoords3 Origin = Entity->EntityGetOriginCoords();
	VCoords3 Center = Node->NodeGetCoords( true );
	float CX, CY, CZ;
	Abil2GravityCenter( Origin, Center, CX, CY, CZ, true );
	VCoords3 Out = Coords;
	float DX = CX - Out.t.x, DY = CY - Out.t.y, DZ = CZ - Out.t.z;
	float Length = Abil2Sqrt( (DX*DX + DZ*DZ) + DY*DY );
	if( Length > mRadius || Length < 0.001f )
		return Out;
	float F = 1.f / Length;
	float FR = F*mRadius;
	float Move = ((FR*mStrength)*FR - mStrength) * Blend;
	if( Move < 0.f )
		return Out;
	if( Move > Length )
		Move = Length;
	float Inv = 1.f / Abil2Sqrt( (DZ*DZ + DY*DY) + DX*DX );
	float UX = DX*Inv, UY = DY*Inv, UZ = DZ*Inv;
	Out.t.x = UX*Move + Out.t.x;
	Out.t.y = UY*Move + Out.t.y;
	Out.t.z = UZ*Move + Out.t.z;
	float Shrink = 1.f - F*Move;
	Out.s.x = Out.s.x*Shrink;
	Out.s.y = Out.s.y*Shrink;
	Out.s.z = Out.s.z*Shrink;
	return Out;
}
GLM_HOOK_SYM( 0x1017c700, "?ModifierUpdateCoords@APointGravity@GLM@@UAE?AVVCoords3@2@ABV32@@Z" )

//
// The points flattened along the axis VertAxis (PosX, NegX, PosY, ...; with UseRootAdjust in the frame of the
// entity's first node): over FlattenFrameCount frames (repeating; a negative count runs backwards) a band from
// VertOffset + VertHeight * share to VertThickness above it sweeps along the axis; points beyond its far side (below it
// for a positive axis... as the stock: the side the axis's sign gives) are put on it with their other two coordinates
// 0, points within it have those scaled by their place in it. The math in double as the 53-bit x87 (stores to
// floats where the stock stores). (Stock 0x1017b020.)
//
bool APointFlattener::AbilityVertexEval( CEntVertexEval& Eval )
{
	if( !(Eval.mPoints.mFlags & 1) )
		return false;
	REntEntity* Entity = Abil2Entity( mThread );
	if( !Entity )
		return false;
	const double Share = (double)mThread->ThreadGetTime() / mFlattenFrameCount;
	const bool Negative = Share < 0.0;
	double Place = fmod( (double)Abil2Abs( (float)Share ), 1.0 );	// (_CIfmod)
	if( !Negative )
		Place = 1.0 - Place;
	const double Base = Place * mVertHeight + mVertOffset;
	const double Lo = (float)Base;
	const double Hi = (float)(Base + mVertThickness);
	double R[9] = { 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0 };
	bool Rotated = false;
	if( mUseRootAdjust && Entity->EntityGetNodeCount() )
		if( REntNode* Root = Entity->EntityGetNode( 0, false ) )
		{
			VCoords3 C = Root->NodeGetCoords( true );
			const float* F = &C.r.vX.x;
			for( int i=0; i<9; i++ )
				R[i] = F[i];
			Rotated = true;
		}
	const GlmUnsignedLong Axis = (GlmUnsignedLong)mVertAxis;
	const GlmUnsignedLong A = Axis >> 1, B = (A + 1) % 3, C = (A + 2) % 3;
	float* Points = (float*)Eval.mPoints.mData;
	for( GlmUnsignedLong i=Eval.mPoints.mFirst; i<Eval.mPoints.mFirst+Eval.mPoints.mCount; i++ )
	{
		float* P = Points + 3*i;
		if( Rotated )
		{
			// Into the root's frame (the copies sum the first row in two orders).
			const double X = P[0], Y = P[1], Z = P[2];
			const double V0 = (Axis & 1) ? ((R[2]*Z) + (R[0]*X)) + (R[1]*Y) : ((R[0]*X) + (R[1]*Y)) + (R[2]*Z);
			const double V1 = ((R[3]*X) + (R[4]*Y)) + (R[5]*Z);
			const double V2 = ((R[6]*X) + (R[7]*Y)) + (R[8]*Z);
			P[0] = (float)V0;
			P[2] = (float)V2;
			P[1] = (float)V1;
		}
		if( Axis & 1 )
		{
			if( P[A] < Lo )
			{
				P[A] = (float)Lo;
				P[C] = 0.f;
				P[B] = 0.f;
			}
			else if( P[A] < Hi )
			{
				const double K = ((double)P[A] - Lo) / (Hi - Lo);
				P[B] = (float)(K * P[B]);
				P[C] = (float)(K * P[C]);
			}
		}
		else
		{
			if( P[A] > Hi )
			{
				P[A] = (float)Hi;
				P[C] = 0.f;
				P[B] = 0.f;
			}
			else if( P[A] > Lo )
			{
				const double K = 1.0 - ((double)P[A] - Lo) / (Hi - Lo);
				P[B] = (float)(K * P[B]);
				P[C] = (float)(K * P[C]);
			}
		}
		if( Rotated )
		{
			// Back (the transposed rows).
			const double X = P[0], Y = P[1], Z = P[2];
			const double V0 = ((R[0]*X) + (R[3]*Y)) + (R[6]*Z);
			const double V1 = ((R[1]*X) + (R[4]*Y)) + (R[7]*Z);
			const double V2 = ((R[2]*X) + (R[5]*Y)) + (R[8]*Z);
			P[0] = (float)V0;
			P[2] = (float)V2;
			P[1] = (float)V1;
		}
	}
	return true;
}
GLM_HOOK_SYM( 0x1017b020, "?AbilityVertexEval@APointFlattener@GLM@@UAE_NAAVCEntVertexEval@2@@Z" )

//
// The normal of a point of the model (Point: its record of the level's links; Points: the points as evaluated now):
// the sum of the unit normals of the triangles around it, made unit. A record of the links (SEntModelLinksPoint) has
// its triangle count in the short at 2 and the first of its triangles in the connections at 8; a triangle
// (SEntModelLinksTri) its three edges, an edge (SEntModelLinksEdge) its first point. (Stock 0x1017b490, cdecl.)
//
static void Abil2PointNormal( VVec3* Out, IEntModelLinks* Links, SEntModelLinksPoint* Point, const VVec3* Points )
{
	const unsigned short* Connects = Links->LinksGetConnects() + ((GlmUnsignedLong*)Point)[2];
	double SX = 0.0, SY = 0.0, SZ = 0.0;
	const GlmUnsignedLong Count = ((unsigned short*)Point)[1];
	if( Count )
	{
		GlmUnsignedLong k = 0;
		do
		{
			const unsigned short* Tri = (const unsigned short*)( Links->LinksGetTris() + Connects[k] );
			VVec3 V[3];
			for( GlmUnsignedLong v=0; v<3; v++ )
			{
				const SEntModelLinksEdge* Edges = Links->LinksGetEdges();
				V[v] = Points[*(const unsigned short*)( Edges + Tri[v] )];
			}
			k++;
			const double A = (double)V[0].x - V[1].x, B = (double)V[0].y - V[1].y, C = (double)V[0].z - V[1].z;
			const double D = (float)((double)V[2].x - V[1].x);
			const double F = (float)((double)V[2].y - V[1].y);
			const double G = (double)V[2].z - V[1].z;
			const double NX = (float)((G * B) - (F * C));
			const double NY = (float)((C * D) - (G * A));
			const double NZ = (A * F) - (B * D);
			const double Inv = 1.0 / Abil2SqrtD( ((NZ * NZ) + (NY * NY)) + (NX * NX) );
			const double UX = (float)(NX * Inv);
			const double UY = (float)(NY * Inv);
			SX = (float)(UX + SX);
			SY = (float)(UY + SY);
			SZ = (float)((NZ * Inv) + SZ);
		}
		while( k < Count );
	}
	const double Inv = 1.0 / Abil2SqrtD( ((SZ * SZ) + (SY * SY)) + (SX * SX) );
	const double InvF = (float)Inv;
	Out->x = (float)(Inv * SX);
	Out->y = (float)(SY * InvF);
	Out->z = (float)(SZ * InvF);
}
GLM_HOOK( 0x1017b490, Abil2PointNormal )

//
// The points plumped out along their normals (from the model's first level's links) by Radius over PlumpFrameCount
// frames (then kept), divided by the mean depth in the node hierarchy of the bones the point's skin weights name
// (plus one for each weight): points near the root move the most. (Stock 0x1017be70.)
//
bool APointPlumper::AbilityVertexEval( CEntVertexEval& Eval )
{
	if( !(Eval.mPoints.mFlags & 1) )
		return false;
	REntEntity* Entity = Abil2Entity( mThread );
	if( !Entity )
		return false;
	IEntModel* Model = Entity->EntityGetModel();
	if( !Model )
		return false;
	IEntModelLevel* Level = Model->ModelGetLevel( 0 );
	if( !Level )
		return false;
	IEntModelLinks* Links = Level->LevelGetLinks();
	if( !Links || !Links->LinksGetPointCount() || !Links->LinksGetEdgeCount() )
		return false;
	IEntModelSkin* Skin = Model->ModelGetSkin();
	if( !Skin )
		return false;
	SEntModelSkinPoint* SkinPoints = Skin->SkinGetPoints();
	if( !SkinPoints )
		return false;

	// The depth of each bone of the skin (its node's number of ancestors).
	TDatArray<GlmUnsignedLong> Depths;
	Depths.AddZeroed( Skin->SkinGetNodeCount() );
	for( GlmUnsignedLong i=0; i<Depths.mCount; i++ )
	{
		REntNode* Node = Entity->EntityGetNodeNamed( Skin->SkinGetNodeName( i ), false );
		if( !Node )
			continue;
		for( REntNode* Up=Abil2Tree( Node )->mParent; Up; Up=Abil2Tree( Up )->mParent )
			Depths.mData[i]++;
	}

	double Share = (double)mThread->ThreadGetTime() / mPlumpFrameCount;
	if( Share > 1.0 )
		Share = 1.0;
	const double Amount = (float)(Share * mRadius);
	VVec3* Points = (VVec3*)Eval.mPoints.mData;
	for( GlmUnsignedLong i=Eval.mPoints.mFirst; i<Eval.mPoints.mFirst+Eval.mPoints.mCount; i++ )
	{
		if( i >= Links->LinksGetPointCount() || i >= Skin->SkinGetPointCount() )
			continue;
		VVec3 N;
		Abil2PointNormal( &N, Links, Links->LinksGetPoints() + i, Points );
		if( !_finite( Abil2SqrtD( (((double)N.z * N.z) + ((double)N.y * N.y)) + ((double)N.x * N.x) ) ) )
			continue;
		const TDatArray<SEntModelSkinWeight>& Weights = SkinPoints[i].mWeights;
		double Depth = 0.0;
		if( Weights.mCount )
		{
			for( GlmUnsignedLong j=0; j<Weights.mCount; j++ )
				Depth = (Depth + (double)Depths.mData[Weights.mData[j].mBone]) + 1.0;
			if( Depth > 0.0 )
				Depth = Depth / (double)Weights.mCount;
		}
		const double Z = (double)N.z * Amount;
		const double TY = (float)((double)N.y * Amount);
		const double TX = (float)((double)N.x * Amount);
		const double Inv = 1.0 / Depth;
		const double InvF = (float)Inv;
		Points[i].x = (float)((InvF * TX) + Points[i].x);
		Points[i].y = (float)((InvF * TY) + Points[i].y);
		Points[i].z = (float)((Inv * Z) + Points[i].z);
	}
	return true;
}
GLM_HOOK_SYM( 0x1017be70, "?AbilityVertexEval@APointPlumper@GLM@@UAE_NAAVCEntVertexEval@2@@Z" )

} // namespace GLM
