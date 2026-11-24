/*=============================================================================
	ADialogTree.cpp: a dialog about one topic, from the stock U2Dialog.dll.

	The tree is itself a node: its only next node is the root of the dialog.
	Bookmark is where the conversation about the topic stands (the node spoken
	last; the tree itself at the start). The nodes form a graph, not a tree
	(a node may lead back to an earlier one), so every walk over them keeps a
	list of the nodes it has been to.
=============================================================================*/

#include "U2Dialog.h"

// The nodes a walk has visited. (One list for all walks, emptied at the end of each, as in the stock DLL.)
static TArray<ADialogNode*> GVisitedNodes;

/*-----------------------------------------------------------------------------
	ADialogTree.
-----------------------------------------------------------------------------*/

bool ADialogTree::HasSpeaker( FString SpeakerName )
{
	guard(ADialogTree::HasSpeaker);
	return Speakers.FindItemIndex( SpeakerName ) != INDEX_NONE;
	unguard;
}

// A node that leads to Node, searched breadth first from the node's tree; NULL when there is none.
ADialogNode* ADialogTree::GetParentNode( ADialogNode* Node )
{
	guard(ADialogTree::GetParentNode);
	check(Node);
	check(Node->Tree);

	ADialogNode* Parent = NULL;
	TArray<ADialogNode*> Queue;
	Queue.AddUniqueItem( Node->Tree );
	GVisitedNodes.AddUniqueItem( Node->Tree );
	while( !Parent && Queue.Num() > 0 )
	{
		ADialogNode* VisitedNode = Queue(0);
		check(VisitedNode);
		for( INT i=0; i<VisitedNode->NextNodes.Num(); i++ )
			if( VisitedNode->NextNodes(i) == Node )
				Parent = VisitedNode;
		Queue.Remove( 0 );
		for( INT i=0; i<VisitedNode->NextNodes.Num(); i++ )
		{
			if( GVisitedNodes.FindItemIndex( VisitedNode->NextNodes(i) ) == INDEX_NONE )
			{
				Queue.AddUniqueItem( VisitedNode->NextNodes(i) );
				GVisitedNodes.AddUniqueItem( VisitedNode->NextNodes(i) );
			}
		}
	}
	GVisitedNodes.Empty();
	return Parent;
	unguard;
}

// Makes Node and everything it leads to part of this tree: the nodes point to the tree, their speakers are
// the tree's speakers, and a node takes the tone, bookmark use, turning and talk radius it does not set
// itself from the node before it.
void ADialogTree::InitRecursive( ADialogNode* Node )
{
	guard(ADialogTree::InitRecursive);
	if( !Node || GVisitedNodes.FindItemIndex( Node ) != INDEX_NONE )
		return;
	GVisitedNodes.AddUniqueItem( Node );

	Node->Tree = this;
	if( Speakers.FindItemIndex( Node->Speaker ) == INDEX_NONE )
		new(Speakers)FString( Node->Speaker );

	for( INT i=0; i<Node->NextNodes.Num(); i++ )
	{
		ADialogNode* Next = Node->NextNodes(i);
		if( Next->Tone == 0 )
			Next->Tone = Node->Tone;
		if( Next->UseBookmark == 0 )
			Next->UseBookmark = Node->UseBookmark;
		if( Next->TurnToSpeaker == 0 )
			Next->TurnToSpeaker = Node->TurnToSpeaker;
		if( Next->TalkRadius == 0.f )
			Next->TalkRadius = Node->TalkRadius;
		InitRecursive( Next );
	}
	unguard;
}

ADialogNode* ADialogTree::GetNodeRecursive( FName NodeName, ADialogNode* Node )
{
	guard(ADialogTree::GetNodeRecursive);
	if( !Node || GVisitedNodes.FindItemIndex( Node ) != INDEX_NONE )
		return NULL;
	GVisitedNodes.AddUniqueItem( Node );

	if( Node->Tag == NodeName )
		return Node;
	for( INT i=0; i<Node->NextNodes.Num(); i++ )
	{
		ADialogNode* Found = GetNodeRecursive( NodeName, Node->NextNodes(i) );
		if( Found )
			return Found;
	}
	return NULL;
	unguard;
}

// The node of that name (its Tag) in this tree.
ADialogNode* ADialogTree::GetNode( FName NodeName )
{
	guard(ADialogTree::GetNode);
	ADialogNode* Node = NULL;
	if( NextNodes.Num() )
	{
		Node = GetNodeRecursive( NodeName, NextNodes(0) );
		GVisitedNodes.Empty();
	}
	return Node;
	unguard;
}

// Makes the tree of a root node read from a dialog file. The topic is the root's name.
void ADialogTree::Init( FString TreeName, ADialogNode* NewRootNode )
{
	guard(ADialogTree::Init);
	check(NewRootNode);

	Topic = FName( *TreeName, FNAME_Add );
	NewRootNode->Tag = Topic;
	Bookmark = this;
	if( NewRootNode->ShortText == TEXT("") )
		NewRootNode->ShortText = TreeName;

	// What the root does not set comes from the tree's defaults.
	if( NewRootNode->UseBookmark == 0 )
		NewRootNode->UseBookmark = UseBookmark;
	if( NewRootNode->TurnToSpeaker == 0 )
		NewRootNode->TurnToSpeaker = TurnToSpeaker;
	if( NewRootNode->TalkRadius == 0.f )
		NewRootNode->TalkRadius = TalkRadius;

	InitRecursive( NewRootNode );

	// The root's satellites (who turns to whom during the dialog). A satellite line without names
	// ("Satellite=") stands for all: its list is replaced by one entry per speaker other than the player,
	// tracking that speaker. Otherwise every such speaker the list does not have as a tracker is added,
	// with the speaker as its own target.
	UBOOL bAllSpeakers = 0;
	for( INT i=0; i<NewRootNode->Satellites.Num(); i++ )
	{
		if( NewRootNode->Satellites(i).Tracker == NAME_None && NewRootNode->Satellites(i).Target == NAME_None )
		{
			bAllSpeakers = 1;
			break;
		}
	}
	if( bAllSpeakers )
	{
		NewRootNode->Satellites.Empty();
		for( INT i=0; i<Speakers.Num(); i++ )
			if( Speakers(i) != TEXT("PLAYER") )
				NewRootNode->AddSatellite( TEXT(""), Speakers(i), 0.f );
	}
	else
	{
		for( INT i=0; i<Speakers.Num(); i++ )
		{
			if( Speakers(i) != TEXT("PLAYER") )
			{
				UBOOL bListed = 0;
				for( INT j=0; j<NewRootNode->Satellites.Num(); j++ )
				{
					if( NewRootNode->Satellites(j).Tracker == FName( *Speakers(i), FNAME_Add ) )
					{
						bListed = 1;
						break;
					}
				}
				if( !bListed )
					NewRootNode->AddSatellite( Speakers(i), Speakers(i), 0.f );
			}
		}
	}

	GVisitedNodes.Empty();
	NextNodes.AddUniqueItem( NewRootNode );
	unguard;
}
