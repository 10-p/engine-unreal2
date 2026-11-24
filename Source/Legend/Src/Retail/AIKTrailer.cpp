/*=============================================================================
	AIKTrailer.cpp: the retail Legend package's IKTrailer, rewritten from the
	stock Legend.dll (see Legend.cpp).

	A chain of IKTrailers follows an actor like the links of a tail: each link
	keeps its distance (Dist) to the one before it and bends away from that
	one's direction by no more than AngleExt degrees. The functions are the
	ones IKTrailer.uc marks "Moved to C++", and the script in those comments is
	what the stock functions do.
=============================================================================*/

#include "Legend.h"

IMPLEMENT_CLASS(AIKTrailer);

// Decompiled (0x10004340). Brings DeltaAngle to within AngleExt degrees of NormalAngle, on the side it is on.
// Precondition (script): the angles are within 0 to 65535.
void AIKTrailer::AdjustAngle( INT& DeltaAngle, INT NormalAngle )
{
	INT k = 1;
	INT Diff = DeltaAngle - NormalAngle;
	if( Diff < -32768 )			// -180 degrees
	{
		Diff = 65536 + Diff;	// 360 degrees
	}
	else if( Diff > 32768 )		// 180 degrees
	{
		Diff = 65536 - Diff;	// 360 degrees
		k = -1;
	}
	else if( Diff < 0 )
	{
		Diff = -Diff;
		k = -1;
	}

	// This is where the _real_ check takes place.
	// All previous checks were simply to allow this check to work.
	INT Ang = (INT)(AngleExt * UCONST_UnrealDegreesFactor);	// Converts the Angle into rotator units.
	if( Diff > Ang )
		DeltaAngle = NormalAngle + Ang * k;

	// Bring back into range. (0 to 360 degrees).
	DeltaAngle = DeltaAngle & 0xFFFF;
}

// Decompiled (0x100043b0). The script's SetLocation and SetRotation are the level's moves here, as in
// AActorRotator: a far move with the defaults, and a move by nothing to the new rotation.
void AIKTrailer::AngleExtents2( AActor* Parent )
{
	guard(AIKTrailer::AngleExtents2);

	FRotator DeltaRotation, NormalRotation;
	FVector NormalVector;

	// Adjust Location.
	DeltaRotation = (Location - Parent->Location).Rotation();

	// Get the inverse of the Parent's rotation.
	NormalVector = Parent->Rotation.Vector() * -1.f;
	NormalRotation = NormalVector.Rotation();

	AdjustAngle( DeltaRotation.Pitch, NormalRotation.Pitch );
	AdjustAngle( DeltaRotation.Yaw, NormalRotation.Yaw );
	// Don't worry about the Roll.  It doesn't effect position.

	GetLevel()->FarMoveActor( this, Parent->Location + DeltaRotation.Vector() * dist );

	// Adjust Rotation: face our Parent.
	DeltaRotation = (Parent->Location - Location).Rotation();

	// Adjust the Roll.
	DeltaRotation.Roll = Rotation.Roll;
	AdjustAngle( DeltaRotation.Roll, Parent->Rotation.Roll );

	FCheckResult Hit(1.f);
	GetLevel()->MoveActor( this, FVector(0,0,0), DeltaRotation, Hit );

	unguard;
}

// Decompiled (0x10004670).
void AIKTrailer::Reposition( AActor* Parent )
{
	guard(AIKTrailer::Reposition);
	AngleExtents2( Parent );
	if( ChildTrailer!=NULL )	// To break infinite recursion.
		ChildTrailer->Reposition( this );
	unguardobj;
}

// Decompiled (0x10004720).
void AIKTrailer::execReposition( FFrame& Stack, RESULT_DECL )
{
	P_GET_ACTOR(Parent);
	P_FINISH;
	Reposition( Parent );
}
