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
// (Hooked: every virtual function of these three is written here. APointFlattener's and APointPlumper's
// AbilityVertexEval are not written yet: their StaticNew stay the stock's, 0x1017bdf0 and 0x1017be30.)
GLM_HOOK( 0x1017bd20, APointGravity::StaticNew )
GLM_HOOK( 0x1017bd70, APointShockwave::StaticNew )
GLM_HOOK( 0x1017bdb0, APointRippler::StaticNew )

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
	for( unsigned long i=0; i<Entity->EntityGetAttachmentCount(); i++ )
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
	for( unsigned long i=0; i<Entity->EntityGetAttachmentCount(); i++ )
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
	for( unsigned long i=Eval.mPoints.mFirst; i<Eval.mPoints.mFirst+Eval.mPoints.mCount; i++ )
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
	for( unsigned long i=Eval.mPoints.mFirst; i<Eval.mPoints.mFirst+Eval.mPoints.mCount; i++ )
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
	for( unsigned long i=Eval.mPoints.mFirst; i<Eval.mPoints.mFirst+Eval.mPoints.mCount; i++ )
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

} // namespace GLM
