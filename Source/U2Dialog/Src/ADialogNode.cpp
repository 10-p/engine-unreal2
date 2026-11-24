/*=============================================================================
	ADialogNode.cpp: one line of dialog, from the stock U2Dialog.dll.

	A node is what one speaker says (ShortText as the player's choice,
	LongText as the subtitle, the voice file), who says it and when it may be
	said (enabled, not spoken too often, the speaker in the session and in the
	right attitude and tone, its condition true), what happens around it
	(animations, events, mood changes, nodes it enables) and which nodes may
	follow (NextNodes). The Add functions are what the importer calls for the
	lines of a dialog file.
=============================================================================*/

#include "U2Dialog.h"

/*-----------------------------------------------------------------------------
	ADialogNode.
-----------------------------------------------------------------------------*/

// The name the importer gives the node: its Tag, and its short text when the file gave none.
void ADialogNode::Init( FString NodeName )
{
	guard(ADialogNode::Init);
	Tag = FName( *NodeName, FNAME_Add );
	if( ShortText == TEXT("") )
		ShortText = NodeName;
	unguard;
}

// Whether the node may be spoken. With a session: only if its speaker takes part in the session, has the
// attitude the node asks for (the first attitude, Dislike, asks for none) and the session is in the node's tone.
INT ADialogNode::IsValid( ADialogSession* Session, bool bIgnoreSpokenCount )
{
	guard(ADialogNode::IsValid);
	bool bCondition = true;
	if( Condition )
		Condition->Evaluate( this, bCondition );

	bool bEnabledNow = bEnabled && (SpokenMax==0 || bIgnoreSpokenCount || SpokenCount < SpokenMax);

	bool bSpeaker = true;
	if( Session )
	{
		ADialogController* DC = ADialogEngine::StringToDC( this, Speaker );
		bSpeaker = DC && DC->Actor && Session->Contains( DC->Actor->Speaker )
			&& (Attitude==0 || Attitude==DC->Attitude)
			&& Session->Tone==Tone;
	}

	return bEnabledNow && bCondition && bSpeaker;
	unguard;
}

// native function bool IsValid( optional DialogSession Session, optional bool bIgnoreSpokenCount );
void ADialogNode::execIsValid( FFrame& Stack, RESULT_DECL )
{
	guard(ADialogNode::execIsValid);
	P_GET_OBJECT_OPTX(ADialogSession,Session,NULL);
	P_GET_UBOOL_OPTX(bIgnoreSpokenCount,0);
	P_FINISH;
	*(UBOOL*)Result = IsValid( Session, bIgnoreSpokenCount!=0 );
	unguard;
}

static inline FName DialogName( const FString& S )
{
	return S != TEXT("") ? FName( *S, FNAME_Add ) : FName( NAME_None );
}

// "Animation=Name,Target,Percent": an animation for Target, started when that part of the line has been spoken.
void ADialogNode::AddAnimation( FString AnimName, FString Target, FLOAT PercentDelay )
{
	guard(ADialogNode::AddAnimation);
	if( AnimName != TEXT("") )
	{
		INT i = NodeAnims.Add();
		NodeAnims(i).AnimName = DialogName( AnimName );
		NodeAnims(i).Target = DialogName( Target );
		NodeAnims(i).PercentDelay = PercentDelay;
		NodeAnims(i).bPending = 0;
	}
	unguard;
}

// "Event=Name,Target,Percent": an event sent while the line is spoken.
void ADialogNode::AddNodeEvent( FString EventName, FString Target, FLOAT PercentDelay )
{
	guard(ADialogNode::AddNodeEvent);
	if( EventName != TEXT("") )
	{
		INT i = NodeEvents.Add();
		NodeEvents(i).EventName = DialogName( EventName );
		NodeEvents(i).Target = DialogName( Target );
		NodeEvents(i).PercentDelay = PercentDelay;
		NodeEvents(i).bPending = 0;
	}
	unguard;
}

// "ExitEvent=Name,Target": an event sent when the session ends.
void ADialogNode::AddExitEvent( FString EventName, FString Target )
{
	guard(ADialogNode::AddExitEvent);
	if( EventName != TEXT("") )
	{
		INT i = ExitEvents.Add();
		ExitEvents(i).Target = DialogName( Target );
		ExitEvents(i).EventName = DialogName( EventName );
	}
	unguard;
}

// "ChangeMood=Amount,Who".
void ADialogNode::AddMoodChange( FLOAT Amount, FString Who )
{
	guard(ADialogNode::AddMoodChange);
	INT i = MoodChanges.Add();
	MoodChanges(i).Who = DialogName( Who );
	MoodChanges(i).Amount = Amount;
	unguard;
}

// "EnableNode=", "DisableNode=", "EnableNodeOnExit=", "DisableNodeOnExit=": a node to enable or disable once
// this one has been spoken, or when the session ends.
void ADialogNode::AddEnable( FString NodeName, INT bEnable, INT bOnExit )
{
	guard(ADialogNode::AddEnable);
	INT i = NodeEnables.Add();
	NodeEnables(i).Node = FName( *NodeName, FNAME_Add );
	NodeEnables(i).bEnable = bEnable;
	NodeEnables(i).bOnExit = bOnExit;
	unguard;
}

// "Satellite=Target,Tracker,Percent": who turns to whom.
void ADialogNode::AddSatellite( FString Target, FString Tracker, FLOAT PercentDelay )
{
	guard(ADialogNode::AddSatellite);
	INT i = Satellites.Add();
	Satellites(i).Tracker = DialogName( Tracker );
	Satellites(i).Target = DialogName( Target );
	Satellites(i).PercentDelay = PercentDelay;
	Satellites(i).bPending = 0;
	unguard;
}

// "PauseNPC=Target,Percent" and "UnPauseNPC=".
// (The stock code stores the whole word of the flag, over the padding behind the byte; so does this.)
void ADialogNode::AddNPCControl( INT bPauseNPC, FString Target, FLOAT PercentDelay )
{
	guard(ADialogNode::AddNPCControl);
	INT i = NPCControls.Add();
	*(INT*)&NPCControls(i).bPauseNPC = bPauseNPC;
	NPCControls(i).Target = DialogName( Target );
	NPCControls(i).PercentDelay = PercentDelay;
	NPCControls(i).bPending = 0;
	unguard;
}

// "UseGestures=True,Target,Percent".
void ADialogNode::AddGestures( INT bUseGestures, FString Target, FLOAT PercentDelay )
{
	guard(ADialogNode::AddGestures);
	INT i = Gestures.Add();
	*(INT*)&Gestures(i).bUseGestures = bUseGestures;
	Gestures(i).Target = DialogName( Target );
	Gestures(i).PercentDelay = PercentDelay;
	Gestures(i).bPending = 0;
	unguard;
}

// "AbortNode=Node,Speaker,Ending": the dialog to start when the conversation with OtherSpeaker is broken off
// while this node's dialog runs.
// (The stock code assigns the speaker's name into the new entry as FArray::Add left it; the entry is zeroed
// here first, which is what that needs to work.)
void ADialogNode::SetAbortNode( FString NodeName, FString OtherSpeaker, EDialogEnding Ending )
{
	guard(ADialogNode::SetAbortNode);
	INT i = AbortMap.AddZeroed();
	AbortMap(i).AbortNodeName = DialogName( NodeName );
	AbortMap(i).Ending = Ending;
	AbortMap(i).Speaker = OtherSpeaker;
	unguard;
}

// "ResumeNode=Node,Speaker,Ending".
void ADialogNode::SetResumeNode( FString NodeName, FString OtherSpeaker, EDialogEnding Ending )
{
	guard(ADialogNode::SetResumeNode);
	INT i = ResumeMap.AddZeroed();
	ResumeMap(i).ResumeNodeName = DialogName( NodeName );
	ResumeMap(i).Ending = Ending;
	ResumeMap(i).Speaker = OtherSpeaker;
	unguard;
}

bool ADialogNode::IsNextNode( ADialogNode* Node )
{
	guard(ADialogNode::IsNextNode);
	for( INT i=0; i<NextNodes.Num(); i++ )
		if( NextNodes(i) == Node )
			return true;
	return false;
	unguard;
}

// "NextNode=Name": a node that may follow this one.
void ADialogNode::AddNextNode( FString NodeName, ADialogNode* Node )
{
	guard(ADialogNode::AddNextNode);
	if( Node )
	{
		Node->Init( NodeName );
		NextNodes.AddUniqueItem( Node );
	}
	unguard;
}

void ADialogNode::Destroy()
{
	guard(ADialogNode::Destroy);
	if( Condition )
	{
		delete Condition;
		Condition = NULL;
	}
	Super::Destroy();
	unguard;
}
