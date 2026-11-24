/*=============================================================================
	ADialogNode.h: the C++ part of ADialogNode, as the stock U2Dialog.dll
	exports it.
=============================================================================*/

	// The expression that says when this node may be spoken; NULL when there is none.
	// (Script: "var private const native noexport int Condition".)
	DialogCondition* Condition;

	ADialogNode() {}

	// UObject interface.
	void Destroy();
	void Serialize( FArchive& Ar );

	// ADialog interface.
	void Import( SectionData Section );

	// ADialogNode interface.
	void Init( FString NodeName );
	INT IsValid( ADialogSession* Session, bool bIgnoreSpokenCount );
	bool IsNextNode( ADialogNode* Node );
	void AddNextNode( FString NodeName, ADialogNode* Node );
	void AddAnimation( FString AnimName, FString Target, FLOAT PercentDelay );
	void AddNodeEvent( FString EventName, FString Target, FLOAT PercentDelay );
	void AddExitEvent( FString EventName, FString Target );
	void AddMoodChange( FLOAT Amount, FString Who );
	void AddEnable( FString NodeName, INT bEnable, INT bOnExit );
	void AddSatellite( FString Target, FString Tracker, FLOAT PercentDelay );
	void AddNPCControl( INT bPauseNPC, FString Target, FLOAT PercentDelay );
	void AddGestures( INT bUseGestures, FString Target, FLOAT PercentDelay );
	void SetAbortNode( FString NodeName, FString OtherSpeaker, EDialogEnding Ending );
	void SetResumeNode( FString NodeName, FString OtherSpeaker, EDialogEnding Ending );
