/*=============================================================================
	UAlwaysFace2RI.cpp: the retail Legend package's AlwaysFace2RI, rewritten
	from the stock Legend.dll (see Legend.cpp).

	AlwaysFaceRI with a second item: a sprite copy of the actor, for the look
	of the actor when it is seen head-on (a flat strip seen from its end is
	nothing). The sprite sits where the actor's axis passes the plane through
	the viewer across the view, moved 6.3 units along the axis.
=============================================================================*/

#include "Legend.h"

IMPLEMENT_CLASS(UAlwaysFace2RI);

// Decompiled (0x10004c90).
UAlwaysFace2RI::UAlwaysFace2RI()
{
	guard(UAlwaysFace2RI::UAlwaysFace2RI);

	MaxItems = 2;

	// Make sure the script's variables and ours are the same.
	check(sizeof(UAlwaysFace2RI)==UAlwaysFace2RI::StaticClass()->GetPropertiesSize());

	unguard;
}

// Decompiled (0x10004d50). The first item is the actor, turned as AlwaysFaceRI turns it; the sprite is made then
// and handed out as the second.
AActor* UAlwaysFace2RI::CurrentItem()
{
	guard(UAlwaysFace2RI::CurrentItem);

	if( Index==1 )
		return (AActor*)&SpriteActor;

	AActor* Parent = (AActor*)GetOuter();
	FSceneNode* Node = Frame;

	FCoords Coords = GMath.UnitCoords / Parent->Rotation;
	Coords.YAxis = -(Coords.XAxis ^ (Node->ViewOrigin - Parent->Location));
	Coords.ZAxis = Coords.XAxis ^ Coords.YAxis;
	Parent->Rotation = Coords.OrthoRotation();

	// The sprite.
	appMemcpy( &SpriteActor, Parent, sizeof(AActor) );
	AActor* Sprite = (AActor*)&SpriteActor;
	Sprite->DrawType = DT_Sprite;

	// Where the actor's axis meets the plane through the viewer that faces along the view.
	FVector Dir = Parent->Rotation.Vector();
	FPlane ViewDir = Node->CameraToWorld.TransformFPlane( FPlane(0,0,1,0) );
	FVector Intersection = FLinePlaneIntersection( Parent->Location + Dir, Parent->Location - Dir, Node->ViewOrigin, ViewDir );
	if( ((FVector)ViewDir | Dir) > 0.f )
		Sprite->Location = Intersection + Dir * 6.3f;
	else
		Sprite->Location = Intersection - Dir * 6.3f;

	return Parent;

	unguard;
}
