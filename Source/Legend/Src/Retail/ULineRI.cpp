/*=============================================================================
	ULineRI.cpp: the retail Legend package's LineRI, rewritten from the stock
	Legend.dll (see Legend.cpp).

	The render iterator of a Line: draws the line as copies of the Line actor
	itself, one every SegmentLength from the line's start towards its end, each
	turned along the line. The copies are kept in a list that only grows; the
	ones a shorter line does not need are hidden, and the list ends at the
	first hidden one.
=============================================================================*/

#include "Legend.h"

IMPLEMENT_CLASS(ULineRI);
#if U2_STOCK_ABI
// The stock code reads the client's particle density by way of the level's engine: Engine at 0x40 of the level,
// Client at 0x40 of the engine, ParticleDensity at 0x74 of the client.
static_assert( __builtin_offsetof(ULevel,Engine)==0x40, "the stock ULevel" );
static_assert( __builtin_offsetof(UEngine,Client)==0x40, "the stock UEngine" );
static_assert( __builtin_offsetof(UClient,ParticleDensity)==0x74, "the stock UClient" );
#endif
// Decompiled (0x10005e30): the list ends at its last node, which is always a spare one, or at a hidden segment.
bool ULineRI::IsDone()
{
	return !( CurrentNode && CurrentNode->NextNode && !CurrentNode->GetActor()->bHidden );
}

// Decompiled (0x10005e60).
void ULineRI::Next()
{
	CurrentNode = CurrentNode->NextNode;
}

// Decompiled (0x10005e70): a segment, with the line's present texture and glow. The line's length grows by every
// segment handed out.
AActor* ULineRI::CurrentItem()
{
	guard(ULineRI::CurrentItem);

	AActor* Segment = CurrentNode->GetActor();
	ALine* Parent = (ALine*)GetOuter();
	Parent->CurrentLength += Parent->SegmentLength;
	Segment->Texture = Parent->Texture;
	Segment->ScaleGlow = Parent->ScaleGlow;
	return Segment;

	unguard;
}

// Decompiled (0x10005f10): hides all segments and starts over at the first.
void ULineRI::ResetSegments()
{
	for( FActorNode* Node=FirstNode; Node; Node=Node->NextNode )
		Node->GetActor()->bHidden = 1;
	CurrentNode = FirstNode;
}

// Decompiled (0x10005fa0).
ULineRI::ULineRI()
:	FirstNode( NULL )
,	CurrentNode( NULL )
,	PrevStart( 0,0,0 )
,	PrevEnd( 0,0,0 )
,	PrevDensity( 0.f )
{
	guard(ULineRI::ULineRI);

	check(GetOuter()->IsA( ALine::StaticClass() ));

	// Make sure the script's variables and ours are the same.
	check(sizeof(ULineRI)==ULineRI::StaticClass()->GetPropertiesSize());

	unguard;
}

// Decompiled (0x10006090).
void ULineRI::Destroy()
{
	guard(ULineRI::Destroy);
	if( FirstNode )
	{
		delete FirstNode;
		FirstNode = NULL;
		CurrentNode = NULL;
	}
	Super::Destroy();
	unguard;
}

// Decompiled (0x10006130): the segments are thrown away whenever the object is serialized (they are plain copies
// of an actor, references and all, that no archive knows of).
//
// UNCERTAIN, and kept as the stock code has it: PrevStart, PrevEnd and PrevDensity stay, so CreateLine lays the
// segments out again only once the line's ends or the density change; until then the line has no segments.
void ULineRI::Serialize( FArchive& Ar )
{
	guard(ULineRI::Serialize);
	if( FirstNode )
	{
		delete FirstNode;
		FirstNode = NULL;
		CurrentNode = NULL;
	}
	Super::Serialize( Ar );
	unguard;
}

// Decompiled (0x100061d0): the next segment to use, a copy of the Line taken when the list first needed it.
// CurrentNode is left on the node after it, which is made if the list ends there: the list always has one node
// more than the segments in use.
FActorNode* ULineRI::GetSegment()
{
	guard(ULineRI::GetSegment);

	FActorNode* Node;
	if( !FirstNode )
	{
		FirstNode = new FActorNode;
		appMemcpy( FirstNode, GetOuter(), sizeof(AActor) );
		CurrentNode = new FActorNode;
		appMemcpy( CurrentNode, GetOuter(), sizeof(AActor) );
		FirstNode->NextNode = CurrentNode;
		Node = FirstNode;
	}
	else
	{
		Node = CurrentNode;
		CurrentNode = Node->NextNode;
		if( !CurrentNode )
		{
			CurrentNode = new FActorNode;
			appMemcpy( CurrentNode, GetOuter(), sizeof(AActor) );
			Node->NextNode = CurrentNode;
		}
	}
	return Node;

	unguard;
}

// Decompiled (0x10006370): places segments from Start towards End and returns where the next one would go. With
// a Density below 1 the segments are that much further apart; with none, there are no segments.
FVector ULineRI::ConnectPoints( FVector Start, FVector End, FLOAT Density )
{
	guard(ULineRI::ConnectPoints);

	FRotator Rot;

	ResetSegments();

	Density = Clamp( Density, 0.f, 1.f );
	if( Density==0.f )
		return End;

	FLOAT Length = ((ALine*)GetOuter())->SegmentLength;
	if( Density < 1.f )
	{
		FLOAT Dist = (Start - End).Size();
		Length = Dist / ((Dist / Length) * Density);
	}

	FVector Diff = End - Start;
	FVector Step = Diff.SafeNormal() * Length;
	Rot = Diff.Rotation();

	FVector Loc = Start;
	while( (End - Loc).Size() > Length )
	{
		AActor* Segment = GetSegment()->GetActor();
		Segment->Location = Loc;
		Segment->Rotation = Rot;
		Segment->bHidden = 0;
		Loc += Step;
	}
	return Loc;

	unguard;
}

// Decompiled (0x10006600): lays the segments out again when the line's ends or the density have changed since it
// was last drawn.
void ULineRI::CreateLine()
{
	guard(ULineRI::CreateLine);

	ALine* Parent = (ALine*)GetOuter();

	FVector Start = Parent->StartActor ? Parent->StartActor->Location : Parent->Start;
	FVector End = Parent->EndActor ? Parent->EndActor->Location : Parent->End;

	FLOAT Density = 1.f;
	if( Parent->bParticleDensityScaled )
		Density = Parent->GetLevel()->Engine->Client->ParticleDensity * (1.f/255.f);

	if( Start!=PrevStart || End!=PrevEnd || Density!=PrevDensity )
	{
		if( Start!=End )
			ConnectPoints( Start, End, Density );
	}

	PrevStart = Start;
	PrevEnd = End;
	PrevDensity = Density;

	unguard;
}

// Decompiled (0x100067a0).
void ULineRI::First()
{
	guard(ULineRI::First);
	CreateLine();
	CurrentNode = FirstNode;
	((ALine*)GetOuter())->CurrentLength = 0.f;
	unguard;
}
