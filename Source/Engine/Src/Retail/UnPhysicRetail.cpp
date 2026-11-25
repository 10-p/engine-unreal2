/*=============================================================================
	UnPhysicRetail.cpp: the actor physics the retail Unreal II has and XMP's
	source has not (Legend's additions to UnPhysic.cpp of build 829), written
	from the stock Engine.dll. Each function names its stock address.
=============================================================================*/

#include "EnginePrivate.h"
#include "FLineManager.h"

/*-----------------------------------------------------------------------------
	Stances.
-----------------------------------------------------------------------------*/

// Stock 0x103df380.
UBOOL APawn::IsStanding()
{
	return Stance == 1;
}

// Stock 0x103df390.
UBOOL APawn::IsCrouching()
{
	return Stance == 2;
}

// Stock 0x103df3a0.
UBOOL APawn::IsProne()
{
	return Stance == 3;
}

// Stock 0x103df890: walking, or in a low stance that is not a silent crouch.
UBOOL APawn::IsPawnWalking()
{
	if( !bIsWalking && (IsStanding() || bSilentCrouch) )
		return 0;
	return 1;
}

// Stock 0x103df990.
void APawn::MovedOffLadder( FLOAT RemainingTime, INT Iterations )
{
	setPhysics( PhysicsVolume->bWaterVolume ? PHYS_Swimming : PHYS_Walking );
	startNewPhysics( RemainingTime, Iterations );
}

/*-----------------------------------------------------------------------------
	Debug lines of the moves.
-----------------------------------------------------------------------------*/

// Stock 0x103df6a0.
void AActor::DrawMove( const FVector& Start, const FVector& End, const FPlane& Color )
{
	if( !(Start == End) )
		FLineManager::GetInstance()->AddLine( 0, Start, End, Color );
}

// Stock 0x103df6e0: the colour tells the controller's tactical move and whether the pawn smooths its turns.
void APawn::DrawMove( const FVector& Start, const FVector& End )
{
	if( bIsRealPlayer )
		return;
	if( Start == Location )
		return;

	FPlane Color(1.f,0.f,0.f,0.f);
	if( Controller )
	{
		BYTE Move = Controller->TacticalMoveType;
		if( !bSmoothTurns )
		{
			if( Move==2 )		Color = FPlane(1.f,0.f,0.f,0.f);
			else if( Move==1 )	Color = FPlane(1.f,0.5f,0.f,0.f);
			else				Color = FPlane(1.f,1.f,1.f,0.f);
		}
		else
		{
			if( Move==2 )		Color = FPlane(0.f,1.f,0.f,0.f);
			else if( Move==1 )	Color = FPlane(0.f,0.f,1.f,0.f);
			else				Color = FPlane(0.f,1.f,1.f,0.f);
		}
	}
	if( !(Start == Location) )
		FLineManager::GetInstance()->AddLine( 0, Start, Location, Color );
}

/*-----------------------------------------------------------------------------
	Rotation.
-----------------------------------------------------------------------------*/

// Stock 0x103deff0: the rotation that keeps the heading of InRotation with its up axis along the floor normal.
FRotator AActor::GetAdjustedRotation( const FRotator& InRotation, const FVector& FloorNormal ) const
{
	FCoords Coords( FVector(0.f,0.f,0.f) );
	Coords.ZAxis = -FloorNormal;
	FVector Dir = InRotation.Vector();
	Coords.YAxis = Dir ^ Coords.ZAxis;
	Coords.XAxis = Coords.ZAxis ^ Coords.YAxis;
	FRotator Result = Coords.OrthoRotation();
	Result.Roll = 65536 - Result.Roll;
	return Result;
}

// Stock 0x103e08f0: AmbientRotationRate turns the actor all the time, in place of the ordinary rotation physics.
void AActor::performAmbientRotation( FLOAT DeltaSeconds )
{
	FRotator Delta = AmbientRotationRate * DeltaSeconds;
	FRotator NewRotation;
	NewRotation.Pitch = (Rotation.Pitch + Delta.Pitch) & 65535;
	NewRotation.Yaw   = (Rotation.Yaw   + Delta.Yaw  ) & 65535;
	NewRotation.Roll  = (Rotation.Roll  + Delta.Roll ) & 65535;
	if( NewRotation != Rotation )
	{
		FCheckResult Hit(1.f);
		GetLevel()->MoveActor( this, FVector(0,0,0), NewRotation, Hit );
	}
}

/*-----------------------------------------------------------------------------
	Falling.
-----------------------------------------------------------------------------*/

// Stock 0x103e3360: FallingMaxVelocityZ below zero caps the fall down, above zero the fall up, zero stops both;
// FallingMaxVelocityXY caps the drift. Returns whether the drift was capped.
UBOOL AActor::CapFallingVelocity( FVector& InVelocity ) const
{
	if( FallingMaxVelocityZ > 0.f )
	{
		if( InVelocity.Z > 0.f )
			InVelocity.Z = Min( InVelocity.Z, FallingMaxVelocityZ );
	}
	else
	{
		if( InVelocity.Z < 0.f )
			InVelocity.Z = Max( InVelocity.Z, FallingMaxVelocityZ );
	}

	if( InVelocity.SizeSquared2D() > FallingMaxVelocityXY * FallingMaxVelocityXY )
	{
		FLOAT OldZ = InVelocity.Z;
		InVelocity.Z = 0.f;
		InVelocity = InVelocity.UnsafeNormal();
		InVelocity.X *= FallingMaxVelocityXY;
		InVelocity.Y *= FallingMaxVelocityXY;
		InVelocity.Z = OldZ;
		return 1;
	}
	return 0;
}

/*-----------------------------------------------------------------------------
	Swinging (PHYS_Swinging): a pendulum around SwingPivot.
-----------------------------------------------------------------------------*/

// Stock 0x103e58b0. Written from a decompile whose vector temporaries overlap: the order of the cross products
// (the swing direction) is the reading that makes the weight swing down towards SwingGravDir.
void AActor::physSwinging( FLOAT DeltaTime )
{
	FVector ToPivot = SwingPivot - Location;
	FVector Axis    = ToPivot ^ SwingGravDir;
	FVector Tangent = (Axis ^ ToPivot).SafeNormal();
	FVector RopeDir = -ToPivot.SafeNormal();
	FVector GravDir = SwingGravDir.SafeNormal();

	FLOAT CosAngle  = RopeDir | GravDir;
	FLOAT SinAngle  = appSqrt( 1.f - CosAngle*CosAngle );
	FLOAT Speed     = Velocity.Size();
	FLOAT GravAccel = -(SinAngle * Region.Zone->PhysicsVolume->Gravity.Z);

	if( (Tangent | Velocity) <= 0.f )
		Velocity = Tangent * ((GravAccel + Speed*SwingFriction) * DeltaTime - Speed);
	else
		Velocity = Tangent * ((GravAccel - Speed*SwingFriction) * DeltaTime + Speed);

	FVector Delta = Velocity * DeltaTime;
	FCheckResult Hit(1.f);
	if( SwingLength != 0.f )
	{
		// keep the actor at the rope's length from the pivot
		FVector NewLocation = SwingPivot + SwingLength * (Location + Delta - SwingPivot).SafeNormal();
		Delta = NewLocation - Location;
	}
	GetLevel()->MoveActor( this, Delta, Rotation, Hit );
	Velocity *= Hit.Time;
}

/*-----------------------------------------------------------------------------
	Mounting: an actor that follows a node of another actor's mesh.
-----------------------------------------------------------------------------*/

// Stock 0x103e14b0.
void AActor::physicsMounting()
{
	clock(GetLevel()->Engine->Stats->Mesh_MountingCycles);
	FVector NewLocation;
	FRotator NewRotation;
	if( GetMountBase( NewLocation, NewRotation ) )
	{
		// What moved the actor since the last time becomes part of its place on the mount.
		MountOrgLocation += Location - MountOldLocation;
		MountOrgRotation += Rotation - MountOldRotation;

		moveSmooth( NewLocation - Location );
		FCheckResult Hit(1.f);
		GetLevel()->MoveActor( this, FVector(0,0,0), NewRotation, Hit );

		MountOldLocation = Location;
		MountOldRotation = Rotation;
	}
	unclock(GetLevel()->Engine->Stats->Mesh_MountingCycles);
}

// Stock 0x103e5c60.
void AActor::execUpdateMountPhysics( FFrame& Stack, RESULT_DECL )
{
	guard(AActor::execUpdateMountPhysics);
	P_FINISH;
	physicsMounting();
	unguardexec;
}

/*-----------------------------------------------------------------------------
	Mesh alignment to the floor.
-----------------------------------------------------------------------------*/

// Stock 0x105c93b8: the line list of the debug arrows (shared with AActor::GetAverageSurfaceNormal).
INT GRetailAlignMeshLineList = -1;

// Stock 0x103e0170.
UBOOL AActor::MaybeSetAlignMeshNormal( FLOAT DeltaSeconds )
{
	if( DebugAlignMeshLevel > 0 && GRetailAlignMeshLineList == -1 )
		GRetailAlignMeshLineList = FLineManager::GetInstance()->AllocateLineList( 1, 0, 0 );

	UBOOL bResult = 0;
	if( !AlignMeshTraceVector.IsNearlyZero() )
	{
		bResult = GetAverageSurfaceNormal( DeltaSeconds, AlignMeshTraceVector, AlignMeshTraceOffset1, AlignMeshTraceOffset2, AlignMeshTraceOffset3, &AlignMeshNormal );
		if( bResult && DebugAlignMeshLevel > 0 )
		{
			FCheckResult Hit(1.f);
			FVector Start = Location - FVector(0.f,0.f,CollisionHeight);
			GetLevel()->SingleLineCheck( Hit, NULL, Start + AlignMeshTraceVector, Start, TRACE_World, FVector(0.f,0.f,0.f) );
			FLineManager::GetInstance()->AddArrow( GRetailAlignMeshLineList, Hit.Location, Hit.Location + AlignMeshNormal * 32.f, FPlane(1.f,0.f,0.f,0.f), FPlane(1.f,0.f,0.f,0.f), 0.f, 2.f, 8.f );
			// (At debug level 2 the stock code also works out the angle of the normal, appAcos(AlignMeshNormal.Z);
			// what it does with it is not in the decompile.)
		}
	}
	return bResult;
}

/*-----------------------------------------------------------------------------
	Falls imagined by the path code and the scripts.
-----------------------------------------------------------------------------*/

// Stock 0x103dbe70: XMP's APawn::jumpLanding moved to the actor; a fall faster than MaxFallSpeed (unless it is
// about zero) ends at the start.
ETestMoveResult AActor::FallLanding( FVector FallVelocity, FLOAT MaxFallSpeed, INT bMoveActor )
{
	guard(AActor::FallLanding);

	FVector OriginalPos = Location;
	INT landed = 0;
	INT ticks = 0;
	FLOAT tickTime = 0.1f;
	while( !landed )
	{
		FLOAT NetFluidFriction = PhysicsVolume->bWaterVolume ? PhysicsVolume->FluidFriction : 0.f;
		FallVelocity = FallVelocity * (1 - NetFluidFriction * tickTime) + PhysicsVolume->Gravity * tickTime;
		FVector Adjusted = (FallVelocity + PhysicsVolume->ZoneVelocity) * tickTime;
		FCheckResult Hit(1.f);
		GetLevel()->MoveActor( this, Adjusted, Rotation, Hit, 1, 1 );
		if( PhysicsVolume->bWaterVolume )
			landed = 1;
		else if( (Abs(MaxFallSpeed) > 0.001f) && (FallVelocity.Z < -1.f * MaxFallSpeed) )
		{
			landed = 1;
			GetLevel()->FarMoveActor( this, OriginalPos, 1, 1 ); //move actor back to starting point
		}
		else if( Hit.Time < 1.f )
		{
			if( Hit.Normal.Z >= UCONST_MINFLOORZ )
				landed = 1;
			else
			{
				FVector OldHitNormal = Hit.Normal;
				FVector Delta = (Adjusted - Hit.Normal * (Adjusted | Hit.Normal)) * (1.f - Hit.Time);
				if( (Delta | Adjusted) >= 0 )
				{
					GetLevel()->MoveActor( this, Delta, Rotation, Hit, 1, 1 );
					if( Hit.Time < 1.f ) //hit second wall
					{
						if( Hit.Normal.Z >= UCONST_MINFLOORZ )
							landed = 1;
						FVector DesiredDir = Adjusted.SafeNormal();
						TwoWallAdjust( DesiredDir, Delta, Hit.Normal, OldHitNormal, Hit.Time );
						GetLevel()->MoveActor( this, Delta, Rotation, Hit, 1, 1 );
						if( Hit.Normal.Z >= UCONST_MINFLOORZ )
							landed = 1;
					}
				}
			}
		}
		ticks++;
		if( (Region.ZoneNumber == 0) || (ticks > 35) )
		{
			GetLevel()->FarMoveActor( this, OriginalPos, 1, 1 ); //move actor back to starting point
			landed = 1;
		}
	}

	if( IsA(AScout::StaticClass()) )
		((AScout*)this)->MaxLandingVelocity = ::Max( -1.f * FallVelocity.Z, ((AScout*)this)->MaxLandingVelocity );
	FVector Landing = Location;
	if( !bMoveActor )
		GetLevel()->FarMoveActor( this, OriginalPos, 1, 1 ); //move actor back to starting point

	return (Landing != OriginalPos) ? TESTMOVE_Moved : TESTMOVE_Stopped;
	unguard;
}

// Stock 0x103dc400: where a fall from TestLocation with TestVelocity ends; the actor stays where it was.
void AActor::execFallLanding( FFrame& Stack, RESULT_DECL )
{
	guard(AActor::execFallLanding);
	P_GET_VECTOR(TestLocation);
	P_GET_VECTOR(TestVelocity);
	P_FINISH;

	FVector OldLocation = Location;
	if( Location != TestLocation )
		GetLevel()->FarMoveActor( this, TestLocation, 1, 1 );
	FallLanding( TestVelocity, 0.f, 1 );
	*(FVector*)Result = Location;
	if( Location != OldLocation )
		GetLevel()->FarMoveActor( this, OldLocation, 1, 1 );
	unguardexec;
}
