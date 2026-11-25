/*=============================================================================
	UActorRotatorRI.cpp: the retail Legend package's ActorRotatorRI, rewritten
	from the stock Legend.dll (see Legend.cpp).

	The render iterator of an ActorRotator: being asked for the rotator's
	first item is what moves the rotator's actors, so they move only while the
	rotator is drawn.
=============================================================================*/

#include "Legend.h"

IMPLEMENT_CLASS(UActorRotatorRI);
#if U2_STOCK_ABI
// The stock code reads the level's time at 0xd0.
static_assert( __builtin_offsetof(ULevel,TimeSeconds)==0xd0, "the stock ULevel" );
#endif
// Decompiled (0x10004820).
UActorRotatorRI::UActorRotatorRI()
:	LastTimeSeconds( 0.f )
{
	guard(UActorRotatorRI::UActorRotatorRI);

	check(GetOuter()->IsA( AActorRotator::StaticClass() ));

	// Make sure the script's variables and ours are the same.
	check(sizeof(UActorRotatorRI)==UActorRotatorRI::StaticClass()->GetPropertiesSize());

	MaxItems = 0;

	unguard;
}

// Decompiled (0x10004900): the time since the rotator was last drawn, half a second at most.
void UActorRotatorRI::First()
{
	guard(UActorRotatorRI::First);

	Super::First();

	AActorRotator* Parent = (AActorRotator*)GetOuter();
	FLOAT DeltaTime = Parent->GetLevel()->TimeSeconds - LastTimeSeconds;
	if( DeltaTime > 0.5f )
		DeltaTime = 0.5f;
	Parent->Update( DeltaTime );
	LastTimeSeconds = Parent->GetLevel()->TimeSeconds;

	unguard;
}
