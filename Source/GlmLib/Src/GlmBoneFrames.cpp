/*=============================================================================
	GlmBoneFrames.cpp: AApplyBoneFrames, the ability that plays a bone frames
	object on an entity's nodes: every animation of the game's characters
	(part 6b of the rewrite; stock 0x10175310-0x1017acc0).

	Its constructor, destructor and StaticNew lie in part 6a's range
	(0x101663f0, 0x101664a0, 0x101669f0); the constructor may be hooked once
	this file's virtuals are (GetClass, AbilityInit, AbilityEval: all of the
	class's own slots but the deleting destructor 0x10166600).
=============================================================================*/

#include "GlmAbilities2Private.h"
#include "GlmAbilities1Private.h"	// (AbilUnpackRotation, stock 0x10163ac0: a call in the stock code)

namespace GLM
{

/*-----------------------------------------------------------------------------
	The class.
-----------------------------------------------------------------------------*/

// (Stock 0x101765b0.)
AClass* AApplyBoneFrames::StaticGetClass()
{
	if( !sClass )
	{
		sClass = AClass::StaticNew();
		sClass->ClassInit( "AApplyBoneFrames", AAbility::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( AAbility::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x101765b0, AApplyBoneFrames::StaticGetClass )

// (Stock 0x10176980.)
RClass* AApplyBoneFrames::GetClass()		{ return StaticGetClass(); }
GLM_HOOK_SYM( 0x10176980, "?GetClass@AApplyBoneFrames@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x10175310.)
void AApplyBoneFrames::StaticClassInit()
{
	AClass* Class = StaticGetClass();
	Class->mNames[0] = "ApplyBoneFrames";
	Class->mNames[1] = "Apply Bone Frames";
	StaticGetClass()->AbilityClassSetCategoryName( "Node Abilities" );
	StaticGetClass()->mDescription = "Applies data from a bone frames object to the current bone state";
	StaticGetClass()->AbilityClassAddParamObject( "BoneFrames", 1, "Bone Frames object to apply" );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "RateMultiplier", 1, "Multiplies the script playrate by this amount to determine actual playrate" ), 1.f );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "StartFrame", 1, "Frame within the frames object from which to start playing" ), 0.f );
	StaticGetClass()->AbilityClassAddParamString( "Exclude", 0, "Exclude the given bones when animating" );
	StaticGetClass()->AbilityClassAddParamString( "ExcludeTree", 0, "Exclude the given bones and their children when animating" );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "BlendFactor", 1, "Maximum blending factor to use between 0.0 and 1.0,\n\teither set immediately or ramped via BlendIn/BlendOut parameters" ), 1.f );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "BlendInFrameCount", 1, "Number of frames used to blend in animation after ability start, or zero if blending is not used" ), 0.f );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "BlendOutStartFrame", 1, "Frame number at which to start blending out animation,\n\tused only if BlendOutFrameCount is not zero" ), 0.f );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "BlendOutFrameCount", 1, "Number of frames used to blend out animation after BlendOutStartFrame,\n\tor zero if blending is not used" ), 0.f );
	Abil2SetInt( StaticGetClass()->AbilityClassAddParamBoolean( "UseFilterAsExclusion", 1, "If true, uses current Node Filter settings for exclusion purposes only,\n\tnot as a full bone transformation filter" ), 0 );
}
GLM_HOOK( 0x10175310, AApplyBoneFrames::StaticClassInit )

/*-----------------------------------------------------------------------------
	Set-up.
-----------------------------------------------------------------------------*/

// A node and its children, all below, marked in Excluded (by node index). (Stock 0x101641d0, cdecl, part 6a's
// range: written here for this file's caller.)
static void AbfExcludeTree( REntNode* Node, TDatArray<unsigned char>* Excluded )
{
	Excluded->mData[Node->NodeGetIndex()] = 1;
	TDatTreeItem<REntNode>* Link = Abil2Tree( Node )->mChildPrev;
	TDatTreeItem<REntNode>* Next = Link->mPrev;
	while( Link && Link->mObject )
	{
		AbfExcludeTree( Link->mObject, Excluded );
		Link = Next;
		Next = Next->mPrev;
	}
}

//
// The parameters; the node of each bone of the frames data, found by name, unless it is excluded ("Exclude",
// "ExcludeTree": names of nodes). The array grows by the data's bone count at each call, as the stock's does.
// (Stock 0x10176990.)
//
bool AApplyBoneFrames::AbilityInit()
{
	mBoneFrames.Set( GlmCast<RGemBoneFrames>( Abil2Param( mParams, "BoneFrames" )->ValueGetObject() ) );
	mRateMultiplier = Abil2Param( mParams, "RateMultiplier" )->ValueGetFloat();
	mStartFrame = Abil2Param( mParams, "StartFrame" )->ValueGetFloat();
	mBlendFactor = Abil2Param( mParams, "BlendFactor" )->ValueGetFloat();
	mBlendInFrameCount = Abil2Param( mParams, "BlendInFrameCount" )->ValueGetFloat();
	mBlendOutStartFrame = Abil2Param( mParams, "BlendOutStartFrame" )->ValueGetFloat();
	mBlendOutFrameCount = Abil2Param( mParams, "BlendOutFrameCount" )->ValueGetFloat();
	mUseFilterAsExclusion = Abil2Param( mParams, "UseFilterAsExclusion" )->ValueGetInt()!=0;
	if( !GlmCast<RGemBoneFrames>( mBoneFrames.mLink->mObject ) )
		return false;
	if( !Abil2Entity( mThread ) )
		return false;

	// The nodes excluded, by index.
	TDatArray<unsigned char> Excluded;
	GlmUnsignedLong NodeCount = Abil2Entity( mThread )->EntityGetNodeCount();
	GlmUnsignedLong First = Excluded.AddUninitialized( NodeCount );	// (stock 0x10003cf0)
	memset( Excluded.mData + First, 0, NodeCount );
	AClass::IParam* Exclude = mParams->FindParam( "Exclude" );
	for( GlmUnsignedLong i=0; i<Exclude->ParamGetValueCount(); i++ )
	{
		const char* Text = Exclude->ParamGetValue( i, true )->ValueGetString();
		CDatString Name;
		Name = Text;
		if( Name.mCount && Name.mCount-1 )
		{
			REntNode* Node = Abil2Entity( mThread )->EntityGetNodeNamed( *Name, false );
			if( Node )
				Excluded.mData[Node->NodeGetIndex()] = 1;
		}
	}
	AClass::IParam* ExcludeTree = mParams->FindParam( "ExcludeTree" );
	for( GlmUnsignedLong i=0; i<ExcludeTree->ParamGetValueCount(); i++ )
	{
		const char* Text = ExcludeTree->ParamGetValue( i, true )->ValueGetString();
		CDatString Name;
		Name = Text;
		if( Name.mCount && Name.mCount-1 )
		{
			REntNode* Node = Abil2Entity( mThread )->EntityGetNodeNamed( *Name, false );
			if( Node )
				AbfExcludeTree( Node, &Excluded );
		}
	}

	// The bones' nodes.
	RGemBoneFramesData* Data = GlmCast<RGemBoneFramesData>( GlmCast<RGemBoneFrames>( mBoneFrames.mLink->mObject )->GemObjGetData( false ) );
	if( !Data )
		return false;
	mBones.AddUninitialized( Data->mBones.mCount );		// (stock 0x10163880)
	for( GlmUnsignedLong i=0; i<mBones.mCount; i++ )
	{
		mBones.mData[i].mNode = -1;
		REntEntity* Entity = Abil2Entity( mThread );
		REntNode* Node = Entity->EntityGetNodeNamed( ScriptRefText( Data->mBones.mData[i].mIndex ), false );
		if( Node && !Excluded.mData[Node->NodeGetIndex()] )
		{
			SBone& Bone = mBones.mData[i];
			Bone.mNode = Node->NodeGetIndex();
			mBones.mData[i].mWeight = 1.f;
		}
	}
	return true;
}
GLM_HOOK_SYM( 0x10176990, "?AbilityInit@AApplyBoneFrames@GLM@@UAE_NXZ" )

/*-----------------------------------------------------------------------------
	Playing.
-----------------------------------------------------------------------------*/

// The modulo the frames wrap by, for negative frames too (stock 0x10162940, cdecl, part 6a's range).
static GlmUnsignedLong AbfWrap( GlmUnsignedLong Index, GlmUnsignedLong Count )
{
	if( (GlmLong)Index >= 0 )
		return Index % Count;
	return (Count - ((Count - Index) - 1) % Count) - 1;
}

// The stock's function statics (0x102bfa78 backupCoords, 0x102bbe78 childBackupCoords: 256 frames each, not
// bounds-checked): the frames, in the entity, of the nodes whose blend is below 1 and of their children, before the
// update. (Its frameACoords/frameBCoords/frameZCoords statics are made afresh for every bone: locals here.)
static VCoords3 GAbfBackup[256];
static VCoords3 GAbfChildBackup[256];

// The frame of one bone at one frame of the data: the frame-0 values (Base) with the frame's own where it has them.
// The cursors move past what is read.
struct FAbfFrameCursor
{
	const unsigned char*	mTranslateBits;
	const unsigned char*	mRotateBits;
	const unsigned char*	mScaleBits;
	const VVec3*			mTranslations;
	const unsigned char*	mRotations;
	const VVec3*			mScales;

	void Start( RGemBoneFramesData* Data, GlmUnsignedLong Frame, GlmUnsignedLong BytesPerFrame )
	{
		GlmUnsignedLong Offset = BytesPerFrame * Frame;
		mTranslateBits = Data->mTranslateBits.mData + Offset;
		mRotateBits = Data->mRotateBits.mData + Offset;
		mScaleBits = Data->mScaleBits.mData + Offset;
		const FAbil2FrameRecord& Record = ((const FAbil2FrameRecord*)Data->mFrames.mData)[Frame];
		mTranslations = Data->mTranslations.mData + Record.mTranslation;
		mRotations = Data->mRotations.mData + Record.mRotation*5;
		mScales = Data->mScales.mData + Record.mScale;
	}
	void Apply( VCoords3& C, GlmUnsignedLong Byte, unsigned char Mask )
	{
		if( mTranslateBits[Byte] & Mask )
			C.t = *mTranslations++;
		if( mRotateBits[Byte] & Mask )
		{
			FAbilQuat P = AbilUnpackRotation( mRotations );	// (the stock calls 0x10163ac0)
			FAbil2Quat Q = { P.x, P.y, P.z, P.w };
			Abil2QuatAxes( Q, C.r );
			mRotations += 5;
		}
		if( mScaleBits[Byte] & Mask )
			C.s = *mScales++;
	}
};

//
// The update. For every bone: its frame at the frames before and after the current one (the frame-0 values where a
// frame has none), each put in the frame of the bone's model node (rotation, then translation scaled and rotated;
// the scale is dropped), blended (translations straight, rotations by slerp), and the result blended with the
// node's frame by the weight. Then the nodes whose blend is below 1 are turned back towards their frame before the
// update, by their blend, their children keeping their rotation in the entity. Floating point in the stock's
// order; the sums of each inline copy are written out where they differ. (Stock 0x10176e10.)
//
bool AApplyBoneFrames::AbilityEval()
{
	// The weight: the blend in or out, the factor, the process's blend.
	float Time = mThread->ThreadGetTime();
	float Ramp = 1.f;
	if( mBlendInFrameCount > 0.f && Time < mBlendInFrameCount )
		Ramp = Time / mBlendInFrameCount;
	else if( mBlendOutFrameCount > 0.f && Time > mBlendOutStartFrame )
	{
		Ramp = 1.f - (Time - mBlendOutStartFrame) / mBlendOutFrameCount;
		if( Ramp < 0.f )
			Ramp = 0.f;
	}
	float Weight = Ramp * mBlendFactor;
	Weight = mThread->ThreadGetProcess()->ProcessGetBlend() * Weight;
	if( Weight <= 0.f )
		return true;

	REntEntity* Entity = mThread->ThreadGetProcess()->ProcessGetEntity();
	if( !Entity || !GlmCast<RGemBoneFrames>( mBoneFrames.mLink->mObject ) )
		return false;
	RGemBoneFramesData* Data = GlmCast<RGemBoneFramesData>( GlmCast<RGemBoneFrames>( mBoneFrames.mLink->mObject )->GemObjGetData( false ) );
	if( !Data )
		return false;
	GlmUnsignedLong FrameCount = Data->mFrames.mCount;
	if( !FrameCount )
		return true;

	// The two frames and their weights.
	float Frame = Time * mRateMultiplier + mStartFrame;
	GlmLong Whole = (GlmLong)Frame;
	GlmUnsignedLong FrameA = AbfWrap( (GlmUnsignedLong)Whole, FrameCount );
	GlmUnsignedLong FrameB = AbfWrap( (GlmUnsignedLong)(Whole + 1), FrameCount );
	float WeightB = Frame - (float)Whole;
	float WeightA = 1.f - WeightB;
	GlmUnsignedLong BoneCount = mBones.mCount;
	if( !BoneCount )
		return true;
	GlmUnsignedLong BytesPerFrame = ((BoneCount - 1) >> 3) + 1;
	FAbfFrameCursor CursorA, CursorB, Cursor0;
	CursorA.Start( Data, FrameA, BytesPerFrame );
	CursorB.Start( Data, FrameB, BytesPerFrame );
	Cursor0.Start( Data, 0, BytesPerFrame );

	// The frames, in the entity, of the nodes that are blended back afterwards.
	if( !mUseFilterAsExclusion )
	{
		for( GlmUnsignedLong i=0; i<Entity->EntityGetNodeCount(); i++ )
		{
			REntNode* Node = Entity->EntityGetNode( i, false );
			if( Node && !(Node->NodeGetBlend() >= 1.f) )
				GAbfBackup[i] = Node->NodeGetCoords( true );
		}
	}

	for( GlmUnsignedLong Bone=0; Bone<BoneCount; Bone++ )
	{
		GlmUnsignedLong Byte = Bone >> 3;
		unsigned char Mask = (unsigned char)(1 << (Bone & 7));

		// The bone's frame at frame 0, and at the two frames.
		VCoords3 Z;
		Abil2Identity( Z );
		Cursor0.Apply( Z, Byte, Mask );
		VCoords3 A = Z;
		CursorA.Apply( A, Byte, Mask );
		VCoords3 B = Z;
		CursorB.Apply( B, Byte, Mask );

		GlmLong NodeIndex = mBones.mData[Bone].mNode;
		if( NodeIndex==-1 )
			continue;
		REntNode* Node = Entity->EntityGetNode( NodeIndex, false );
		if( !Node )
			continue;
		if( mUseFilterAsExclusion && Node->NodeGetBlend() <= 0.f )
			continue;
		REntNode* ModelNode = Entity->EntityGetNode( NodeIndex, true );
		if( !ModelNode )
			continue;
		VCoords3 M = ModelNode->NodeGetCoords( false );

		// A in the model node's frame.
		{
			float SZ = M.s.z*A.s.z, SY = M.s.y*A.s.y, SX = M.s.x*A.s.x;
			float TZ = M.s.z*A.t.z, TY = M.s.y*A.t.y, TX = M.s.x*A.t.x;
			float PZ = Abil2Dot3( TZ, M.r.vZ.z, TX, M.r.vX.z, TY, M.r.vY.z );
			float PY = Abil2Dot3( TZ, M.r.vZ.y, TX, M.r.vX.y, TY, M.r.vY.y );
			float PX = Abil2Dot3( TZ, M.r.vZ.x, TY, M.r.vY.x, TX, M.r.vX.x );
			float NZ = M.t.z + PZ;
			float NY = M.t.y + PY;
			float NX = M.t.x + PX;
			VAxes3 R;
			R.vZ.z = Abil2Dot3( A.r.vZ.z, M.r.vZ.z, A.r.vZ.y, M.r.vY.z, A.r.vZ.x, M.r.vX.z );
			R.vZ.y = Abil2Dot3( A.r.vZ.z, M.r.vZ.y, A.r.vZ.y, M.r.vY.y, A.r.vZ.x, M.r.vX.y );
			R.vZ.x = Abil2Dot3( A.r.vZ.x, M.r.vX.x, A.r.vZ.z, M.r.vZ.x, A.r.vZ.y, M.r.vY.x );
			R.vY.z = Abil2Dot3( A.r.vY.z, M.r.vZ.z, A.r.vY.y, M.r.vY.z, A.r.vY.x, M.r.vX.z );
			R.vY.y = Abil2Dot3( A.r.vY.z, M.r.vZ.y, A.r.vY.y, M.r.vY.y, A.r.vY.x, M.r.vX.y );
			R.vY.x = Abil2Dot3( A.r.vY.x, M.r.vX.x, A.r.vY.z, M.r.vZ.x, A.r.vY.y, M.r.vY.x );
			R.vX.z = Abil2Dot3( A.r.vX.x, M.r.vX.z, A.r.vX.z, M.r.vZ.z, A.r.vX.y, M.r.vY.z );
			R.vX.y = Abil2Dot3( A.r.vX.x, M.r.vX.y, A.r.vX.z, M.r.vZ.y, A.r.vX.y, M.r.vY.y );
			R.vX.x = Abil2Dot3( A.r.vX.x, M.r.vX.x, A.r.vX.z, M.r.vZ.x, A.r.vX.y, M.r.vY.x );
			A.r = R;
			A.t.x = NX; A.t.y = NY; A.t.z = NZ;
			A.s.x = SX; A.s.y = SY; A.s.z = SZ;
		}
		// B likewise (the stock's copy sums in other orders).
		{
			float SZ = M.s.z*B.s.z, SY = M.s.y*B.s.y, SX = M.s.x*B.s.x;
			float TZ = M.s.z*B.t.z, TY = M.s.y*B.t.y, TX = M.s.x*B.t.x;
			float PZ = Abil2Dot3( TZ, M.r.vZ.z, TY, M.r.vY.z, TX, M.r.vX.z );
			float PY = Abil2Dot3( TZ, M.r.vZ.y, TY, M.r.vY.y, TX, M.r.vX.y );
			float PX = Abil2Dot3( TX, M.r.vX.x, TZ, M.r.vZ.x, TY, M.r.vY.x );
			float NZ = PZ + M.t.z;
			float NY = PY + M.t.y;
			float NX = PX + M.t.x;
			VAxes3 R;
			R.vZ.z = Abil2Dot3( B.r.vZ.y, M.r.vY.z, B.r.vZ.x, M.r.vX.z, B.r.vZ.z, M.r.vZ.z );
			R.vZ.y = Abil2Dot3( B.r.vZ.y, M.r.vY.y, B.r.vZ.x, M.r.vX.y, B.r.vZ.z, M.r.vZ.y );
			R.vZ.x = Abil2Dot3( B.r.vZ.x, M.r.vX.x, B.r.vZ.y, M.r.vY.x, B.r.vZ.z, M.r.vZ.x );
			R.vY.z = Abil2Dot3( B.r.vY.z, M.r.vZ.z, B.r.vY.y, M.r.vY.z, B.r.vY.x, M.r.vX.z );
			R.vY.y = Abil2Dot3( B.r.vY.z, M.r.vZ.y, B.r.vY.y, M.r.vY.y, B.r.vY.x, M.r.vX.y );
			R.vY.x = Abil2Dot3( B.r.vY.x, M.r.vX.x, B.r.vY.z, M.r.vZ.x, B.r.vY.y, M.r.vY.x );
			R.vX.z = Abil2Dot3( B.r.vX.x, M.r.vX.z, B.r.vX.z, M.r.vZ.z, B.r.vX.y, M.r.vY.z );
			R.vX.y = Abil2Dot3( B.r.vX.x, M.r.vX.y, B.r.vX.z, M.r.vZ.y, B.r.vX.y, M.r.vY.y );
			R.vX.x = Abil2Dot3( B.r.vX.x, M.r.vX.x, B.r.vX.z, M.r.vZ.x, B.r.vX.y, M.r.vY.x );
			B.r = R;
			B.t.x = NX; B.t.y = NY; B.t.z = NZ;
			B.s.x = SX; B.s.y = SY; B.s.z = SZ;
		}

		// The blend of the two: translations straight, rotations by slerp, scale 1.
		VCoords3 Out;
		Abil2Identity( Out );
		Out.t.x = A.t.x*WeightA + B.t.x*WeightB;
		Out.t.y = A.t.y*WeightA + B.t.y*WeightB;
		Out.t.z = A.t.z*WeightA + B.t.z*WeightB;
		FAbil2Quat QB = Abil2AxesQuat( B.r, ROWSUMS_XYZ );
		FAbil2Quat QA = Abil2AxesQuat( A.r, ROWSUMS_XYZ );
		Abil2QuatAxes( Abil2Slerp( QA, QB, WeightA, WeightB, SLERPSUMS_XZYW ), Out.r );

		if( Weight >= 1.f )
		{
			Node->NodeSetCoords( Out, false );
			continue;
		}

		// Blended with the node's frame by the weight.
		float Keep = 1.f - Weight;
		VCoords3 C = Node->NodeGetCoords( false );
		VCoords3 D;
		Abil2Identity( D );
		D.s.z = Out.s.z*Weight + C.s.z*Keep;
		D.s.y = Out.s.y*Weight + C.s.y*Keep;
		D.s.x = Out.s.x*Weight + C.s.x*Keep;
		D.t.z = Out.t.z*Weight + C.t.z*Keep;
		D.t.y = Out.t.y*Weight + C.t.y*Keep;
		D.t.x = Out.t.x*Weight + C.t.x*Keep;
		FAbil2Quat QOut = Abil2AxesQuat( Out.r, ROWSUMS_XZY_ZYX );
		FAbil2Quat QC = Abil2AxesQuat( C.r, ROWSUMS_XZY_ZYX );
		Abil2QuatAxes( Abil2Slerp( QC, QOut, Keep, Weight, SLERPSUMS_XZYW ), D.r );
		Node->NodeSetCoords( D, false );
	}

	if( mUseFilterAsExclusion )
		return true;

	// The nodes whose blend is below 1, turned back towards their frame before the update by their blend.
	for( GlmUnsignedLong i=0; i<Entity->EntityGetNodeCount(); i++ )
	{
		REntNode* Node = Entity->EntityGetNode( i, false );
		if( !Node || Node->NodeGetBlend() >= 1.f )
			continue;

		// The children's frames in the entity, now.
		VCoords3* ChildBackup = GAbfChildBackup;
		TDatTreeItem<REntNode>* Link = Abil2Tree( Node )->mChildPrev;
		TDatTreeItem<REntNode>* Next = Link->mPrev;
		while( Link && Link->mObject )
		{
			*ChildBackup++ = Link->mObject->NodeGetCoords( true );
			Link = Next;
			Next = Next->mPrev;
		}

		VCoords3 N = Node->NodeGetCoords( true );
		float Blend = Node->NodeGetBlend();
		VCoords3& Backup = GAbfBackup[i];
		if( !(Blend <= 0.f) )
		{
			// The rotation slerped from the one before the update (weight 1 - blend) to the new one; translation and
			// scale as before.
			float Keep = 1.f - Blend;
			FAbil2Quat QN = Abil2AxesQuat( N.r, ROWSUMS_XZY_ZYX );
			FAbil2Quat QK = Abil2AxesQuat( Backup.r, ROWSUMS_XZY_ZYX );
			VAxes3 R;
			Abil2QuatAxes( Abil2Slerp( QK, QN, Keep, Blend, SLERPSUMS_ZYXW ), R );
			N.r.vX = R.vX;
			N.r.vY = R.vY;
			N.t = Backup.t;
			N.s = Backup.s;
		}
		else
			N = Backup;

		// The rows made orthonormal again from the first two.
		{
			VVec3& X = N.r.vX;
			VVec3& Y = N.r.vY;
			VVec3& Z = N.r.vZ;
			float Inv = 1.f / Abil2Sqrt( (X.x*X.x + X.z*X.z) + X.y*X.y );
			X.x = X.x*Inv;
			X.y = X.y*Inv;
			X.z = X.z*Inv;
			float InvY = 1.f / Abil2Sqrt( (Y.z*Y.z + Y.y*Y.y) + Y.x*Y.x );
			float YX = Y.x*InvY, YY = Y.y*InvY, YZ = Y.z*InvY;
			Z.x = X.y*YZ - YY*X.z;
			Z.y = X.z*YX - X.x*YZ;
			Z.z = X.x*YY - X.y*YX;
			Y.x = Z.y*X.z - Z.z*X.y;
			Y.y = X.x*Z.z - X.z*Z.x;
			Y.z = X.y*Z.x - X.x*Z.y;
		}
		Node->NodeSetCoords( N, true );

		// The children keep their rotations in the entity (their translations and scales are as they are now).
		ChildBackup = GAbfChildBackup;
		Link = Abil2Tree( Node )->mChildPrev;
		Next = Link->mPrev;
		while( Link && Link->mObject )
		{
			VCoords3 Child = Link->mObject->NodeGetCoords( true );
			Child.r = ChildBackup->r;
			Link->mObject->NodeSetCoords( Child, true );
			ChildBackup++;
			Link = Next;
			Next = Next->mPrev;
		}
	}
	return true;
}
GLM_HOOK_SYM( 0x10176e10, "?AbilityEval@AApplyBoneFrames@GLM@@UAE_NXZ" )

} // namespace GLM
