/*=============================================================================
	ADialogController.cpp: a participant of conversations, from the stock
	U2Dialog.dll.

	A controller stands for one speaker (DCSpeaker, the name the dialog files
	use; Actor is who speaks). Besides the nodes the session offers it each
	tick (Nodes) and its choice among them (Selection), it keeps which dialog
	to start when a conversation with some other speaker was broken off
	(the abort maps) and which to take it up again with (the resume maps):
	"Default" as the controller's file says, "Current" as the dialog running
	set it.
=============================================================================*/

#include "U2Dialog.h"

/*-----------------------------------------------------------------------------
	ADialogController.
-----------------------------------------------------------------------------*/

// The base controller chooses nothing. (The stock function is a bare return.)
void ADialogController::MakeSelection( ADialogSession* Session )
{
}

// The base controller is always ready. (The stock function returns true and nothing else.)
bool ADialogController::CheckReadyToStartDialog()
{
	return true;
}

// Sets the node the current dialog wants started when the conversation with OtherSpeaker ends by Ending.
// An entry for that speaker and ending is changed; with DIALOGENDING_AllAborts every entry of the speaker
// that is not for the normal ending is changed too. When no entry had exactly that ending, one is added.
void ADialogController::SetAbortNodeCurrent( FName NodeName, FString OtherSpeaker, EDialogEnding Ending )
{
	guard(ADialogController::SetAbortNodeCurrent);
	bool bFound = false;
	for( INT i=0; i<AbortMapCurrent.Num(); i++ )
	{
		if( AbortMapCurrent(i).Speaker == OtherSpeaker )
		{
			if( AbortMapCurrent(i).Ending == Ending )
				bFound = true;
			else if( !bFound && (Ending != DIALOGENDING_AllAborts || AbortMapCurrent(i).Ending == DIALOGENDING_Normal) )
				continue;	// (once the exact entry was seen, the stock code changes every later entry of the speaker)
			AbortMapCurrent(i).AbortNodeName = FName( *NodeName, FNAME_Add );
		}
	}
	if( !bFound )
	{
		FAbortMapT Entry;
		Entry.Speaker = OtherSpeaker;
		Entry.Ending = Ending;
		Entry.AbortNodeName = FName( *NodeName, FNAME_Add );
		new(AbortMapCurrent)FAbortMapT(Entry);
	}
	unguard;
}

// The same for the node to resume with.
void ADialogController::SetResumeNodeCurrent( FName NodeName, FString OtherSpeaker, EDialogEnding Ending )
{
	guard(ADialogController::SetResumeNodeCurrent);
	bool bFound = false;
	for( INT i=0; i<ResumeMapCurrent.Num(); i++ )
	{
		if( ResumeMapCurrent(i).Speaker == OtherSpeaker )
		{
			if( ResumeMapCurrent(i).Ending == Ending )
				bFound = true;
			else if( !bFound && (Ending != DIALOGENDING_AllAborts || ResumeMapCurrent(i).Ending == DIALOGENDING_Normal) )
				continue;
			ResumeMapCurrent(i).ResumeNodeName = FName( *NodeName, FNAME_Add );
		}
	}
	if( !bFound )
	{
		FResumeMapT Entry;
		Entry.Speaker = OtherSpeaker;
		Entry.Ending = Ending;
		Entry.ResumeNodeName = FName( *NodeName, FNAME_Add );
		new(ResumeMapCurrent)FResumeMapT(Entry);
	}
	unguard;
}

// Sets the node the controller's own file names for the end of a conversation with OtherSpeaker by Ending:
// the entry for exactly that speaker and ending, or a new one.
void ADialogController::SetAbortNodeDefault( FString NodeName, FString OtherSpeaker, EDialogEnding Ending )
{
	guard(ADialogController::SetAbortNodeDefault);
	for( INT i=0; i<AbortMapDefault.Num(); i++ )
	{
		if( AbortMapDefault(i).Speaker == OtherSpeaker && AbortMapDefault(i).Ending == Ending )
		{
			AbortMapDefault(i).AbortNodeName = FName( *NodeName, FNAME_Add );
			return;
		}
	}
	FAbortMapT Entry;
	Entry.Speaker = OtherSpeaker;
	Entry.Ending = Ending;
	Entry.AbortNodeName = FName( *NodeName, FNAME_Add );
	new(AbortMapDefault)FAbortMapT(Entry);
	unguard;
}

void ADialogController::SetResumeNodeDefault( FString NodeName, FString OtherSpeaker, EDialogEnding Ending )
{
	guard(ADialogController::SetResumeNodeDefault);
	for( INT i=0; i<ResumeMapDefault.Num(); i++ )
	{
		if( ResumeMapDefault(i).Speaker == OtherSpeaker && ResumeMapDefault(i).Ending == Ending )
		{
			ResumeMapDefault(i).ResumeNodeName = FName( *NodeName, FNAME_Add );
			return;
		}
	}
	FResumeMapT Entry;
	Entry.Speaker = OtherSpeaker;
	Entry.Ending = Ending;
	Entry.ResumeNodeName = FName( *NodeName, FNAME_Add );
	new(ResumeMapDefault)FResumeMapT(Entry);
	unguard;
}

// native function SetAbortTopic( AbortMapT AbortMapEntry );
// (The stock code takes the struct by reference although the script does not declare it "out".)
void ADialogController::execSetAbortTopic( FFrame& Stack, RESULT_DECL )
{
	guard(ADialogController::execSetAbortTopic);
	P_GET_STRUCT_REF(FAbortMapT,AbortMapEntry);
	P_FINISH;

	if( AbortMapEntry )
		SetAbortNodeCurrent( AbortMapEntry->AbortNodeName, AbortMapEntry->Speaker, AbortMapEntry->Ending );
	else
		debugf( NAME_Warning, TEXT("(%s)ADialogController::execSetAbortTopic -- bad abort map entry"), GetFullName() );
	unguard;
}

// native function SetResumeTopic( ResumeMapT ResumeMapEntry );
void ADialogController::execSetResumeTopic( FFrame& Stack, RESULT_DECL )
{
	guard(ADialogController::execSetResumeTopic);
	P_GET_STRUCT_REF(FResumeMapT,ResumeMapEntry);
	P_FINISH;

	if( ResumeMapEntry )
		SetResumeNodeCurrent( ResumeMapEntry->ResumeNodeName, ResumeMapEntry->Speaker, ResumeMapEntry->Ending );
	else
		debugf( NAME_Warning, TEXT("(%s)ADialogController::execSetResumeTopic -- bad resume map entry"), GetFullName() );
	unguard;
}
