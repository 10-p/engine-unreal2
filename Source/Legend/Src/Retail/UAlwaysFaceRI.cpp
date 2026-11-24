/*=============================================================================
	UAlwaysFaceRI.cpp: the retail Legend package's AlwaysFaceRI, rewritten
	from the stock Legend.dll (see Legend.cpp).

	Rolls its actor about the actor's X axis such that its +Z axis faces the
	viewer: for beams and other things modelled as a flat strip.
=============================================================================*/

#include "Legend.h"

IMPLEMENT_CLASS(UAlwaysFaceRI);

// Decompiled (0x10005120). The axes are not normalized before the rotation is taken from them, as in the stock
// function.
AActor* UAlwaysFaceRI::CurrentItem()
{
	guard(UAlwaysFaceRI::CurrentItem);

	AActor* Parent = (AActor*)GetOuter();

	FCoords Coords = GMath.UnitCoords / Parent->Rotation;
	Coords.YAxis = -(Coords.XAxis ^ (Frame->ViewOrigin - Parent->Location));
	Coords.ZAxis = Coords.XAxis ^ Coords.YAxis;
	Parent->Rotation = Coords.OrthoRotation();

	return Parent;

	unguard;
}

// Decompiled (0x100052a0).
UAlwaysFaceRI::UAlwaysFaceRI()
{
	guard(UAlwaysFaceRI::UAlwaysFaceRI);

	MaxItems = 1;

	// Make sure the script's variables and ours are the same.
	check(sizeof(UAlwaysFaceRI)==UAlwaysFaceRI::StaticClass()->GetPropertiesSize());

	unguard;
}
