/*=============================================================================
	ADialogControllerDefault.cpp: the controller of a speaker that is not the
	player, from the stock U2Dialog.dll.
=============================================================================*/

#include "U2Dialog.h"

/*-----------------------------------------------------------------------------
	ADialogControllerDefault.
-----------------------------------------------------------------------------*/

// Ready once the level's time has passed ReadyTime; the script is told the first time (NotifyNPCReady).
bool ADialogControllerDefault::CheckReadyToStartDialog()
{
	if( Level->TimeSeconds > ReadyTime )
	{
		if( !bNPCIsReady )
		{
			eventNotifyNPCReady();
			bNPCIsReady = 1;
		}
		return true;
	}
	return false;
}

// Chooses among the nodes on offer while nobody is speaking: of the nodes whose mood is nearest to the
// controller's, the one of the highest priority; among equals, one of the tree the session is in wins.
void ADialogControllerDefault::MakeSelection( ADialogSession* Session )
{
	guard(ADialogControllerDefault::MakeSelection);
	check(Session);

	Selection = NULL;
	if( Session->WhoIsSpeaking() == TEXT("") && Nodes.Num() )
	{
		FLOAT BestDifference = 2.f;
		for( INT i=0; i<Nodes.Num(); i++ )
		{
			FLOAT Difference = Nodes(i)->Mood - Mood;
			if( Difference < 0.f )
				Difference = -Difference;
			if( i==0 || Difference < BestDifference )
				BestDifference = Difference;
		}

		INT BestPriority = -1;
		for( INT i=0; i<Nodes.Num(); i++ )
		{
			ADialogNode* Node = Nodes(i);
			FLOAT Difference = Node->Mood - Mood;
			if( Difference < 0.f )
				Difference = -Difference;
			if( Difference <= BestDifference )
			{
				if( Node->Priority > BestPriority
				||	(Node->Priority == BestPriority && Node->Tree == Session->GetCurrentTree()) )
				{
					Selection = Node;
					BestPriority = Node->Priority;
				}
			}
		}
	}
	unguard;
}
