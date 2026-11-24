/*=============================================================================
	ADialogSession.cpp: a running conversation, from the stock U2Dialog.dll.

	Each tick the session offers every participant's controller the nodes that
	may be spoken next (the nodes following each tree's bookmark that are
	valid for the session, AssignNode), lets the controllers choose
	(MakeSelection), and starts the chosen node of the highest priority
	(the script event Talk plays it). When nothing is on offer, nothing is
	being spoken and nothing is about to become available, the session is
	finished; what follows then depends on how it was running (DialogStatus).
=============================================================================*/

#include "U2Dialog.h"

/*-----------------------------------------------------------------------------
	ADialogSession.
-----------------------------------------------------------------------------*/

ADialogTree* ADialogSession::GetCurrentTree()
{
	return CurNode ? CurNode->Tree : NULL;
}

// The speaker of the node whose audio is playing; empty when none is.
FString ADialogSession::WhoIsSpeaking()
{
	guard(ADialogSession::WhoIsSpeaking);
	return (bAudioPlaying && CurNode) ? FString(CurNode->Speaker) : FString();
	unguard;
}

// Whether a valid node has to wait: the current node may not be interrupted, or the pause between the two
// (the current node's delay after it, counted from the end of its audio, and the new node's delay before it)
// is not over. Nothing is pending before the first node.
bool ADialogSession::NodeIsPending( ADialogNode* NewNode )
{
	guard(ADialogSession::NodeIsPending);
	check(NewNode);
	if( !CurNode )
		return false;
	if( bCantInterrupt )
		return true;
	return TimeSinceLastSpoken() - CurNode->PostDelay <= NewNode->PreDelay;
	unguard;
}

// The session sits in the middle of its participants.
void ADialogSession::UpdateLocation()
{
	guard(ADialogSession::UpdateLocation);
	FVector Sum(0,0,0);
	INT Count = 0;
	for( INT i=0; i<DControllers.Num(); i++ )
	{
		if( DControllers(i) && DControllers(i)->Actor )
		{
			Sum += DControllers(i)->Actor->Location;
			Count++;
		}
	}
	if( Count > 0 )
	{
		Sum /= Count;
		SetLocation( Sum );
	}
	unguard;
}

// The current node has been spoken: count it, enable and disable the nodes it names, and move its tree's
// bookmark to it (to nothing, when no node follows it).
void ADialogSession::NodeCompleted()
{
	guard(ADialogSession::NodeCompleted);
	if( !CurNode )
	{
		debugf( NAME_Warning, TEXT("NodeCompleted: No current node") );
		return;
	}

	CurNode->SpokenCount++;

	for( INT i=0; i<CurNode->NodeEnables.Num(); i++ )
	{
		ADialogNode* Node = ADialogEngine::GetNode( this, CurNode->NodeEnables(i).Node );
		if( Node )
		{
			Node->bEnabled = CurNode->NodeEnables(i).bEnable;
			debugf( TEXT("%sabling node (%s)"), CurNode->NodeEnables(i).bEnable ? TEXT("En") : TEXT("Dis"), *CurNode->NodeEnables(i).Node );
		}
		else
			debugf( TEXT("Couldn't find node for: %sabling node (%s)"), CurNode->NodeEnables(i).bEnable ? TEXT("En") : TEXT("Dis"), *CurNode->NodeEnables(i).Node );
	}

	if( CurNode->NextNodes.Num() > 0 )
		CurNode->Tree->Bookmark = CurNode;
	else
		CurNode->Tree->Bookmark = NULL;
	unguard;
}

// Whether an actor that speaks under that name (AActor::Speaker) takes part.
INT ADialogSession::Contains( FString SpeakerName )
{
	guard(ADialogSession::Contains);
	if( SpeakerName )
		for( INT i=0; i<DControllers.Num(); i++ )
			if( DControllers(i) && DControllers(i)->Actor && DControllers(i)->Actor->Speaker == SpeakerName )
				return 1;
	return 0;
	unguard;
}

// Whether the node may be spoken in this session now: valid in itself, its speaker here, in the session's
// tone and the speaker's attitude. (The stock function repeats what ADialogNode::IsValid tests with a session.)
INT ADialogSession::NodeIsValid( ADialogNode* NewNode, bool bIgnoreSpokenCount )
{
	guard(ADialogSession::NodeIsValid);
	check(NewNode);
	if( !NewNode->IsValid( this, bIgnoreSpokenCount ) )
		return 0;
	ADialogController* DC = ADialogEngine::StringToDC( this, NewNode->Speaker );
	if( DC && DC->Actor && Contains( DC->Actor->Speaker )
	&&	NewNode->Tone==Tone
	&&	(NewNode->Attitude==0 || NewNode->Attitude==DC->Attitude) )
		return 1;
	return 0;
	unguard;
}

// Whether a participant has left the talk radius. With the player in the session only the player can walk
// away. Not while the session is being aborted.
INT ADialogSession::IsTooFarAway( ADialogController* DC )
{
	guard(ADialogSession::IsTooFarAway);
	if( DC && DC->Actor && TalkRadius > 0.f && DialogStatus != DIALOGSTATUS_Aborting )
	{
		FLOAT Distance = (DC->Actor->Location - Location).Size();
		if( Distance > TalkRadius )
		{
			if( Contains( TEXT("PLAYER") ) && appStricmp( *DC->DCSpeaker, TEXT("PLAYER") ) != 0 )
				return 0;
			return 1;
		}
	}
	return 0;
	unguard;
}

// Adds a tree to the session. The tree's bookmark (where the last conversation about it stopped) is kept only
// if every node from it up to the root is still valid; otherwise the tree starts at its root again.
void ADialogSession::AddDialog( ADialogTree* NewTree )
{
	guard(ADialogSession::AddDialog);
	check(NewTree);
	if( NewTree->Bookmark )
	{
		ADialogNode* Node = NewTree->Bookmark;
		while( Node && Node != NewTree )
		{
			if( !NodeIsValid( Node, true ) )
			{
				NewTree->Bookmark = NULL;
				break;
			}
			Node = NewTree->GetParentNode( Node );
		}
	}
	if( !NewTree->Bookmark )
		NewTree->Bookmark = NewTree;
	Trees.AddUniqueItem( NewTree );
	unguard;
}

// Offers a node to the controller of its speaker.
void ADialogSession::AssignNode( ADialogNode* Node )
{
	guard(ADialogSession::AssignNode);
	check(Node);
	for( INT i=0; i<DControllers.Num(); i++ )
		if( DControllers(i)->DCSpeaker == Node->Speaker )
			DControllers(i)->Nodes.AddUniqueItem( Node );
	unguard;
}

void ADialogSession::UnAssignNode( ADialogNode* Node )
{
	guard(ADialogSession::UnAssignNode);
	check(Node);
	for( INT i=0; i<DControllers.Num(); i++ )
		if( DControllers(i)->DCSpeaker == Node->Speaker )
			DControllers(i)->Nodes.RemoveItem( Node );
	unguard;
}

UBOOL ADialogSession::Tick( FLOAT DeltaTime, ELevelTick TickType )
{
	guard(ADialogSession::Tick);
	TimeElapsed += DeltaTime;

	if( !bInitialized )
	{
		// The session starts once every participant is ready.
		bInitialized = 1;
		for( INT i=0; i<DControllers.Num(); i++ )
			if( !DControllers(i)->CheckReadyToStartDialog() )
				bInitialized = 0;
	}
	else if( !bSessionFinished )
	{
		bool bNodePending = false;

		// Participants who walked away.
		if( TalkRadius > 0.f && DialogStatus != DIALOGSTATUS_Aborting )
			for( INT i=0; i<DControllers.Num(); i++ )
				if( IsTooFarAway( DControllers(i) ) )
					eventNotifyDialogWalkedAway( DControllers(i)->Actor );

		UpdateLocation();

		// Take back the nodes on offer that may not be spoken any more, have to wait, or are being spoken.
		// (As in the stock code, RemoveItem is handed the array's own element. TArray::RemoveItem compares
		// against that slot as it goes, so it takes away every node from this one to the end of the list,
		// examined or not. The next loop offers again what is still valid.)
		for( INT i=0; i<DControllers.Num(); i++ )
		{
			ADialogController* DC = DControllers(i);
			for( INT j=0; j<DC->Nodes.Num(); j++ )
			{
				if( DC && DC->Nodes(j)
				&&	(!NodeIsValid( DC->Nodes(j), false ) || NodeIsPending( DC->Nodes(j) ) || DC->Nodes(j)==CurNode) )
					DC->Nodes.RemoveItem( DC->Nodes(j) );
			}
		}

		// Offer the nodes that follow each tree's bookmark.
		for( INT i=0; i<Trees.Num(); i++ )
		{
			ADialogTree* Tree = Trees(i);
			if( Tree && Tree->Bookmark )
			{
				for( INT j=0; j<Tree->Bookmark->NextNodes.Num(); j++ )
				{
					ADialogNode* Node = Tree->Bookmark->NextNodes(j);
					if( Node && NodeIsValid( Node, false ) && !NodeIsPending( Node ) && Node != CurNode )
						AssignNode( Node );
					else if( NodeIsPending( Node ) )
						bNodePending = true;
				}
			}
		}

		// The controllers choose; the choice of the highest priority is spoken.
		for( INT i=0; i<DControllers.Num(); i++ )
			if( DControllers(i) )
				DControllers(i)->MakeSelection( this );

		INT BestPriority = -1;
		ADialogNode* Selected = NULL;
		for( INT i=0; i<DControllers.Num(); i++ )
		{
			if( DControllers(i) && DControllers(i)->Selection && DControllers(i)->Selection->Priority > BestPriority )
			{
				BestPriority = DControllers(i)->Selection->Priority;
				Selected = DControllers(i)->Selection;
			}
		}

		if( Selected )
		{
			if( bAudioPlaying )
				debugf( TEXT("Node selection (%s) while audio is playing (%s)"), *Selected->Tag, CurNode ? *CurNode->Tag : TEXT("None") );
			CurNode = Selected;

			// The other nodes that could have followed the bookmark are off the table now.
			if( CurNode->Tree && CurNode->Tree->Bookmark )
			{
				for( INT i=0; i<CurNode->Tree->Bookmark->NextNodes.Num(); i++ )
				{
					if( !CurNode->IsNextNode( CurNode->Tree->Bookmark->NextNodes(i) ) )
						UnAssignNode( CurNode->Tree->Bookmark->NextNodes(i) );
					else
						UnAssignNode( CurNode );
				}
			}
			eventTalk();
		}
		else if( !bAudioPlaying && !bCantInterrupt && !bNodePending )
		{
			// Nothing was chosen and nothing is going on: finished, unless a controller still has nodes on offer.
			bSessionFinished = 1;
			for( INT i=0; i<DControllers.Num(); i++ )
			{
				if( DControllers(i) && DControllers(i)->Nodes.Num() > 0 )
				{
					bSessionFinished = 0;
					break;
				}
			}
		}
	}

	// A finished session that was something other than a plain conversation goes on with the next stage:
	// a request to interrupt is followed by the response, the response by the walking away, and after that,
	// or after resuming, the normal dialog is tried. The script starts each stage.
	if( bSessionFinished )
	{
		switch( DialogStatus )
		{
		case DIALOGSTATUS_Resuming:
		case DIALOGSTATUS_InterruptWalkAway:
			debugf( TEXT("EventTryNormalDialog") );
			bSessionFinished = 0;
			eventTryNormalDialog();
			break;
		case DIALOGSTATUS_InterruptRequest:
			debugf( TEXT("EventTryInterruptResponseDialog") );
			bSessionFinished = 0;
			eventTryInterruptResponseDialog();
			break;
		case DIALOGSTATUS_InterruptResponse:
			debugf( TEXT("EventTryInterruptWalkAwayDialog") );
			bSessionFinished = 0;
			eventTryInterruptWalkAwayDialog();
			break;
		}
	}

	return Super::Tick( DeltaTime, TickType );
	unguard;
}

/*-----------------------------------------------------------------------------
	Script interface.
-----------------------------------------------------------------------------*/

// native function string WhoIsSpeaking();
void ADialogSession::execWhoIsSpeaking( FFrame& Stack, RESULT_DECL )
{
	guard(ADialogSession::execWhoIsSpeaking);
	P_FINISH;
	*(FString*)Result = WhoIsSpeaking();
	unguard;
}

// native function float TimeSinceLastSpoken();
void ADialogSession::execTimeSinceLastSpoken( FFrame& Stack, RESULT_DECL )
{
	guard(ADialogSession::execTimeSinceLastSpoken);
	P_FINISH;
	*(FLOAT*)Result = TimeSinceLastSpoken();
	unguard;
}

// native function bool Contains( string Speaker );
void ADialogSession::execContains( FFrame& Stack, RESULT_DECL )
{
	guard(ADialogSession::execContains);
	P_GET_STR(SpeakerName);
	P_FINISH;
	*(UBOOL*)Result = Contains( SpeakerName );
	unguard;
}

// native function NodeCompleted();
void ADialogSession::execNodeCompleted( FFrame& Stack, RESULT_DECL )
{
	guard(ADialogSession::execNodeCompleted);
	P_FINISH;
	NodeCompleted();
	unguard;
}

// native function AddDialog(DialogTree NewTree );
void ADialogSession::execAddDialog( FFrame& Stack, RESULT_DECL )
{
	guard(ADialogSession::execAddDialog);
	P_GET_OBJECT(ADialogTree,NewTree);
	P_FINISH;
	AddDialog( NewTree );
	unguard;
}
