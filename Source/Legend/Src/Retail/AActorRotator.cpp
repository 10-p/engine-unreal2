/*=============================================================================
	AActorRotator.cpp: the retail Legend package's ActorRotator, rewritten from
	the stock Legend.dll (see Legend.cpp).

	An ActorRotator carries an actor (or, with bLongDistance, up to 256 of
	them, each around the place it started at) in a circle around the
	rotator's X axis: the rotator rolls, and the actor sits CurrentHeight along
	its X axis and CurrentRadius along its Y axis. Radius, height and the speed
	of the roll drift between a minimum and a maximum. The script once did all
	of this in Tick; what is here is what ActorRotator.uc marks "Moved to C++",
	and the script in those comments is what the stock functions do.
=============================================================================*/

#include "Legend.h"

IMPLEMENT_CLASS(AActorRotator);

/*-----------------------------------------------------------------------------
	The next value a modifier drifts to.
-----------------------------------------------------------------------------*/

// Decompiled (0x100033c0).
void AActorRotator::CalcNextRadius()
{
	guard(AActorRotator::CalcNextRadius);
	if( bBounceRadius )
	{
		if( NextRadius==MinRadius )	NextRadius = MaxRadius;
		else						NextRadius = MinRadius;
	}
	else
	{
		NextRadius = RandRange( MinRadius, MaxRadius );
	}
	unguard;
}

// Decompiled (0x100034b0).
void AActorRotator::CalcNextRotationRate()
{
	guard(AActorRotator::CalcNextRotationRate);
	if( bBounceRotationRate )
	{
		if( NextRotationRate==MinRotationRate )	NextRotationRate = MaxRotationRate;
		else									NextRotationRate = MinRotationRate;
	}
	else
	{
		NextRotationRate = RandRange( MinRotationRate, MaxRotationRate );
	}
	unguard;
}

// Decompiled (0x100035a0).
void AActorRotator::CalcNextHeight()
{
	guard(AActorRotator::CalcNextHeight);
	if( bBounceHeight )
	{
		if( NextHeight==MinHeight )	NextHeight = MaxHeight;
		else						NextHeight = MinHeight;
	}
	else
	{
		NextHeight = RandRange( MinHeight, MaxHeight );
	}
	unguard;
}

// Decompiled (0x10003700, 0x10003760, 0x100037c0).
void AActorRotator::execCalcNextRadius( FFrame& Stack, RESULT_DECL )
{
	P_FINISH;
	CalcNextRadius();
}
void AActorRotator::execCalcNextRotationRate( FFrame& Stack, RESULT_DECL )
{
	P_FINISH;
	CalcNextRotationRate();
}
void AActorRotator::execCalcNextHeight( FFrame& Stack, RESULT_DECL )
{
	P_FINISH;
	CalcNextHeight();
}

/*-----------------------------------------------------------------------------
	A modifier's drift.
-----------------------------------------------------------------------------*/

// Decompiled (0x10003820).
void AActorRotator::UpdateRadius( FLOAT DeltaTime )
{
	guard(AActorRotator::UpdateRadius);
	if( CurrentRadius < NextRadius )
	{
		CurrentRadius += RadiusShiftRate * DeltaTime;
		if( CurrentRadius >= NextRadius )
			CalcNextRadius();
	}
	else
	{
		CurrentRadius -= RadiusShiftRate * DeltaTime;
		if( CurrentRadius <= NextRadius )
			CalcNextRadius();
	}
	unguard;
}

// Decompiled (0x100038f0).
void AActorRotator::UpdateRotationRate( FLOAT DeltaTime )
{
	guard(AActorRotator::UpdateRotationRate);
	if( CurrentRotationRate < NextRotationRate )
	{
		CurrentRotationRate += RotationShiftRate * DeltaTime;
		if( CurrentRotationRate >= NextRotationRate )
			CalcNextRotationRate();
	}
	else
	{
		CurrentRotationRate -= RotationShiftRate * DeltaTime;
		if( CurrentRotationRate <= NextRotationRate )
			CalcNextRotationRate();
	}
	unguard;
}

// Decompiled (0x100039c0).
void AActorRotator::UpdateHeight( FLOAT DeltaTime )
{
	guard(AActorRotator::UpdateHeight);
	if( CurrentHeight < NextHeight )
	{
		CurrentHeight += HeightShiftRate * DeltaTime;
		if( CurrentHeight >= NextHeight )
			CalcNextHeight();
	}
	else
	{
		CurrentHeight -= HeightShiftRate * DeltaTime;
		if( CurrentHeight <= NextHeight )
			CalcNextHeight();
	}
	unguard;
}

// Decompiled (0x10003a90, 0x10003b40, 0x10003bf0).
void AActorRotator::execUpdateRadius( FFrame& Stack, RESULT_DECL )
{
	P_GET_FLOAT(DeltaTime);
	P_FINISH;
	UpdateRadius( DeltaTime );
}
void AActorRotator::execUpdateRotationRate( FFrame& Stack, RESULT_DECL )
{
	P_GET_FLOAT(DeltaTime);
	P_FINISH;
	UpdateRotationRate( DeltaTime );
}
void AActorRotator::execUpdateHeight( FFrame& Stack, RESULT_DECL )
{
	P_GET_FLOAT(DeltaTime);
	P_FINISH;
	UpdateHeight( DeltaTime );
}

/*-----------------------------------------------------------------------------
	A frame's work.
-----------------------------------------------------------------------------*/

// Decompiled (0x10003ca0); the script's old Tick (ActorRotator.uc), with SetLocation and SetRotation replaced by
// the level's moves (MoveActor and RotateActor, AActorRotator.h) and with the loops over MyActors the script has
// only for the location and for bUpdateActorRotation done for bFaceIn and bFaceOut too.
void AActorRotator::Update( FLOAT DeltaTime )
{
	guard(AActorRotator::Update);

	FRotator Rot;

	// Fail if we don't have an Actor to work with.
	if( MyActor==NULL && !bLongDistance )
		return;

	// Update modifiers.
	UpdateRadius( DeltaTime );
	UpdateRotationRate( DeltaTime );
	UpdateHeight( DeltaTime );

	// Update rotation.
	Rot = Rotation;
	FRoll += CurrentRotationRate * DeltaTime;
	Rot.Roll = (INT)FRoll & 0xFFFF;		// Keep in range.
	RotateActor( this, Rot );

	// Update MyActor's position.
	FCoords Coords = GMath.UnitCoords / Rotation;
	FVector X = Coords.XAxis;
	FVector Z = Coords.ZAxis;
	FVector Offset = X * CurrentHeight + Coords.YAxis * CurrentRadius;
	if( !bLongDistance )
	{
		MoveActor( MyActor, Location + Offset );
	}
	else
	{
		for( INT i=0; i<ARRAY_COUNT(MyActors) && MyActors[i]!=NULL; i++ )
			MoveActor( MyActors[i], ActorOrigins[i] + Offset );
	}

	// Update MyActor's orientation.
	if( bFaceIn )
	{
		if( !bLongDistance )
		{
			RotateActor( MyActor, ((Location + X * CurrentHeight) - MyActor->Location).Rotation() );
		}
		else
		{
			for( INT i=0; i<ARRAY_COUNT(MyActors) && MyActors[i]!=NULL; i++ )
				RotateActor( MyActors[i], ((ActorOrigins[i] + X * CurrentHeight) - MyActors[i]->Location).Rotation() );
		}
	}
	else if( bFaceOut )
	{
		if( !bLongDistance )
		{
			RotateActor( MyActor, (MyActor->Location - (Location + X * CurrentHeight)).Rotation() );
		}
		else
		{
			for( INT i=0; i<ARRAY_COUNT(MyActors) && MyActors[i]!=NULL; i++ )
				RotateActor( MyActors[i], (MyActors[i]->Location - (ActorOrigins[i] + X * CurrentHeight)).Rotation() );
		}
	}
	else if( bUpdateActorRotation )
	{
		if( CurrentRotationRate > 0.f )	Rot = (-Z).Rotation() + ActorRotationOffset;
		else							Rot = Z.Rotation() + ActorRotationOffset;

		if( !bLongDistance )
		{
			RotateActor( MyActor, Rot );
		}
		else
		{
			for( INT i=0; i<ARRAY_COUNT(MyActors) && MyActors[i]!=NULL; i++ )
				RotateActor( MyActors[i], Rot );
		}
	}

	unguard;
}

// Decompiled (0x10004290).
void AActorRotator::execUpdate( FFrame& Stack, RESULT_DECL )
{
	P_GET_FLOAT(DeltaTime);
	P_FINISH;
	Update( DeltaTime );
}
