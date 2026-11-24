/*=============================================================================
	UMotionBlurRI.cpp: the retail Legend package's MotionBlurRI, rewritten
	from the stock Legend.dll (see Legend.cpp).

	Draws its actor with a trail: a copy of the actor is taken in every frame
	it is drawn in, the last MaxItems copies are kept, and all of them are
	handed out, the older the fainter.
=============================================================================*/

#include "Legend.h"

IMPLEMENT_CLASS(UMotionBlurRI);

// Decompiled (0x10006830).
bool UMotionBlurRI::IsDone()
{
	return CurrentNode==NULL;
}

// Decompiled (0x10006840).
void UMotionBlurRI::Next()
{
	CurrentNode = CurrentNode->NextNode;
}

// Decompiled (0x10006850).
AActor* UMotionBlurRI::CurrentItem()
{
	return (AActor*)CurrentNode;
}

// Decompiled (0x10006860).
UMotionBlurRI::UMotionBlurRI()
:	FirstNode( NULL )
,	CurrentNode( NULL )
,	NumNodes( 0 )
{
	guard(UMotionBlurRI::UMotionBlurRI);

	// Make sure the script's variables and ours are the same.
	check(sizeof(UMotionBlurRI)==UMotionBlurRI::StaticClass()->GetPropertiesSize());

	unguard;
}

// Decompiled (0x10006910).
void UMotionBlurRI::Destroy()
{
	guard(UMotionBlurRI::Destroy);
	if( FirstNode )
	{
		delete FirstNode;
		FirstNode = NULL;
		CurrentNode = NULL;
	}
	Super::Destroy();
	unguard;
}

// Decompiled (0x100069b0): the copies are thrown away whenever the object is serialized, as ULineRI's are.
// (NumNodes is left as it is, as in the stock function.)
void UMotionBlurRI::Serialize( FArchive& Ar )
{
	guard(UMotionBlurRI::Serialize);
	if( FirstNode )
	{
		delete FirstNode;
		FirstNode = NULL;
		CurrentNode = NULL;
	}
	Super::Serialize( Ar );
	unguard;
}

// Decompiled (0x10006a50).
FActorNode* UMotionBlurRI::MakeCopy( AActor* Actor )
{
	guard(UMotionBlurRI::MakeCopy);
	FActorNode* Node = new FActorNode;
	appMemcpy( Node, Actor, sizeof(AActor) );
	return Node;
	unguard;
}

// Decompiled (0x10006b10, with its disassembly for the loop): a new copy at the head of the list, and the others'
// glow from the new one's: copy i of NumNodes gets (1 - i/NumNodes) of it. The list is cut after the last copy
// that counts.
//
// UNCERTAIN, and kept as the stock code has it: Serialize throws the copies away and leaves NumNodes as it is, so
// the next call here walks NumNodes-1 nodes of a list that has one node. The stock loop does not test for the end
// of the list either (0x10006b9f to 0x10006bf3 write through the node without a test).
void UMotionBlurRI::UpdateCopies()
{
	guard(UMotionBlurRI::UpdateCopies);

	if( NumNodes < MaxItems )
		NumNodes++;

	// The copy that was the actor itself until now becomes a part of the trail.
	if( FirstNode )
		FirstNode->GetActor()->Style = STY_Alpha;

	FActorNode* Node = MakeCopy( (AActor*)GetOuter() );
	Node->NextNode = FirstNode;
	FirstNode = Node;

	if( NumNodes > 1 )
	{
		FLOAT Glow = Node->GetActor()->ScaleGlow;
		Node = Node->NextNode;
		for( INT i=1; i<NumNodes; i++ )
		{
			Node->GetActor()->ScaleGlow = (1.0 - (FLOAT)i / (FLOAT)NumNodes) * Glow;
			if( i+1>=NumNodes && Node->NextNode )
			{
				delete Node->NextNode;
				Node->NextNode = NULL;
			}
			Node = Node->NextNode;
		}
	}

	unguard;
}

// Decompiled (0x10006c40).
void UMotionBlurRI::First()
{
	guard(UMotionBlurRI::First);
	UpdateCopies();
	CurrentNode = FirstNode;
	unguard;
}
