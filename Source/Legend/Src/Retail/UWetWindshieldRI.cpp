/*=============================================================================
	UWetWindshieldRI.cpp: the retail Legend package's WetWindshieldRI,
	rewritten from the stock Legend.dll (see Legend.cpp).

	Turns its actor such that its Z axis points at the viewer and its Y axis
	lies across the view.
=============================================================================*/

#include "Legend.h"

IMPLEMENT_CLASS(UWetWindshieldRI);

// Decompiled (0x10006cc0).
AActor* UWetWindshieldRI::CurrentItem()
{
	guard(UWetWindshieldRI::CurrentItem);

	AActor* Parent = (AActor*)GetOuter();
	FSceneNode* Node = Frame;

	FCoords Coords = GMath.UnitCoords / Parent->Rotation;
	FVector Dir = Parent->Location - Node->ViewOrigin;
	Coords.ZAxis = -Dir.SafeNormal();
	FPlane ViewDir = Node->CameraToWorld.TransformFPlane( FPlane(0,0,1,0) );
	Coords.YAxis = ((FVector)ViewDir ^ Dir).SafeNormal();
	Coords.XAxis = -(Coords.ZAxis ^ Coords.YAxis);
	Parent->Rotation = Coords.OrthoRotation();

	return Parent;

	unguard;
}

// Decompiled (0x10006f70).
UWetWindshieldRI::UWetWindshieldRI()
{
	guard(UWetWindshieldRI::UWetWindshieldRI);

	MaxItems = 1;

	// Make sure the script's variables and ours are the same.
	check(sizeof(UWetWindshieldRI)==UWetWindshieldRI::StaticClass()->GetPropertiesSize());

	unguard;
}
