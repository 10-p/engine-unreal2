/*=============================================================================
	UDistanceFadeRI.cpp: the retail Legend package's DistanceFadeRI, rewritten
	from the stock Legend.dll (see Legend.cpp).

	Hands out a fainter copy of its actor when the viewer is within
	FadeDistance of the end of the actor's visibility radius or height, so the
	actor fades out instead of vanishing there.
=============================================================================*/

#include "Legend.h"

IMPLEMENT_CLASS(UDistanceFadeRI);

// Decompiled (0x10005bc0).
UDistanceFadeRI::UDistanceFadeRI()
{
	guard(UDistanceFadeRI::UDistanceFadeRI);

	MaxItems = 1;

	// Make sure the script's variables and ours are the same.
	check(sizeof(UDistanceFadeRI)==UDistanceFadeRI::StaticClass()->GetPropertiesSize());

	unguard;
}

// Decompiled (0x10005c80, with its disassembly for the comparisons).
//
// UNCERTAIN, and kept as the stock code has it: the copy's glow is scaled by the LARGER of the two margins over
// FadeDistance. When the height's margin is the one within FadeDistance and the radius's is not (or the actor has
// no visibility radius and the margin is 0), that is not the fade one would expect.
AActor* UDistanceFadeRI::CurrentItem()
{
	guard(UDistanceFadeRI::CurrentItem);

	AActor* Parent = (AActor*)GetOuter();
	FSceneNode* Node = Frame;

	// What is left to the end of the visibility radius and of the visibility height.
	FLOAT RadiusLeft = 0.f;
	FLOAT HeightLeft = 0.f;
	UBOOL bFade = 0;
	if( Parent->VisibilityRadius!=0.0 )
	{
		FVector Delta = Parent->Location - Node->ViewOrigin;
		RadiusLeft = Parent->VisibilityRadius - appSqrt( Delta.SizeSquared2D() );
		bFade = RadiusLeft < FadeDistance;
	}
	if( !bFade && Parent->VisibilityHeight!=0.0 )
	{
		HeightLeft = Parent->VisibilityHeight - Abs( Parent->Location.Z - Node->ViewOrigin.Z );
		bFade = HeightLeft < FadeDistance;
	}
	if( !bFade )
		return Super::CurrentItem();

	appMemcpy( &FadedVersion, Parent, sizeof(AActor) );
	AActor* Faded = (AActor*)&FadedVersion;
	if( Faded->Style==STY_None || Faded->Style==STY_Normal )
		Faded->Style = STY_Alpha;
	Faded->ScaleGlow *= Max( RadiusLeft, HeightLeft ) / FadeDistance;
	return Faded;

	unguard;
}
