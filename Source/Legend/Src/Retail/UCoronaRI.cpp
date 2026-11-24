/*=============================================================================
	UCoronaRI.cpp: the retail Legend package's CoronaRI, rewritten from the
	stock Legend.dll (see Legend.cpp).

	Draws a sprite copy of its actor in place of the actor: a corona. The
	sprite's glow follows a timer that rises while nothing in the world is
	between the actor and the viewer and falls otherwise, and fades with the
	actor's depth in the view.
=============================================================================*/

#include "Legend.h"

IMPLEMENT_CLASS(UCoronaRI);

// Decompiled (0x10005610): nothing to draw once the corona has faded out.
bool UCoronaRI::IsDone()
{
	guard(UCoronaRI::IsDone);
	return Super::IsDone() || FadeTimer<=0.f;
	unguard;
}

// Decompiled (0x100056c0).
AActor* UCoronaRI::CurrentItem()
{
	return (AActor*)&SpriteActor;
}

// Decompiled (0x10005700).
UCoronaRI::UCoronaRI()
:	FadeTimer( 0.f )
{
	guard(UCoronaRI::UCoronaRI);

	MaxItems = 1;

	// Make sure the script's variables and ours are the same.
	check(sizeof(UCoronaRI)==UCoronaRI::StaticClass()->GetPropertiesSize());

	unguard;
}

// Decompiled (0x100057c0, with its disassembly for the arguments). It does not call URenderIterator::First, as
// the stock function does not.
//
// UNCERTAIN, and kept as the stock code has it: the sprite's place. The actor's place in the camera's space has
// its depth replaced by 10 and is handed to FSceneNode::Deproject with a W of 0. Deproject scales the point by W
// and so answers the zero vector, which CameraToWorld then turns into the viewer's own place. The pushed
// constants are plain in the disassembly (0x41200000 and 0 at 0x10005a40); whether the sprite is then drawn at
// all with the retail renderer was not tried.
void UCoronaRI::First()
{
	guard(UCoronaRI::First);

	FSceneNode* Node = Frame;

	FLOAT DeltaTime = Node->Viewport->CurrentTime - LastRenderTime;
	LastRenderTime = Node->Viewport->CurrentTime;
	FadeTimer -= DeltaTime;

	AActor* Parent = (AActor*)GetOuter();

	// In sight: fade in, twice as fast as out.
	FCheckResult Hit;
	if( Parent->GetLevel()->SingleLineCheck( Hit, NULL, Parent->Location, Node->ViewOrigin, TRACE_World, FVector(0,0,0) ) )
		FadeTimer = Min( DeltaTime + DeltaTime + FadeTimer, 1.f );

	if( FadeTimer > 0.f )
	{
		// The actor in the camera's space; its depth against the distance it is seen to.
		FPlane CameraLocation = Node->WorldToCamera.TransformFPlane( FPlane(Parent->Location,1.f) );
		FLOAT Radius = Parent->VisibilityRadius!=0.f ? Parent->VisibilityRadius : Parent->LightRadius * 32.f;
		if( CameraLocation.Z<=1.f || CameraLocation.Z>=Radius )
		{
			FadeTimer = 0.f;
			return;
		}
		FadeTimer *= Min( (Radius - CameraLocation.Z) / Radius * 2.f, 1.f );

		// The sprite.
		appMemcpy( &SpriteActor, Parent, sizeof(AActor) );
		AActor* Sprite = (AActor*)&SpriteActor;
		Sprite->DrawType = DT_Sprite;
		Sprite->ScaleGlow *= FadeTimer;
		FVector Near = Frame->Deproject( FPlane(CameraLocation.X,CameraLocation.Y,10.f,0.f) );
		Sprite->Location = Node->CameraToWorld.TransformFPlane( FPlane(Near,1.f) );
	}

	unguard;
}
