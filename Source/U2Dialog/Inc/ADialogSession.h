/*=============================================================================
	ADialogSession.h: the C++ part of ADialogSession, as the stock U2Dialog.dll
	exports it.
=============================================================================*/

	ADialogSession() {}

	// AActor interface.
	UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );

	// ADialogSession interface.
	void AddDialog( ADialogTree* NewTree );
	void AssignNode( ADialogNode* Node );
	void UnAssignNode( ADialogNode* Node );
	void NodeCompleted();
	void UpdateLocation();
	INT Contains( FString SpeakerName );
	INT IsTooFarAway( ADialogController* DC );
	INT NodeIsValid( ADialogNode* NewNode, bool bIgnoreSpokenCount );
	bool NodeIsPending( ADialogNode* NewNode );
	FString WhoIsSpeaking();
	FLOAT TimeSinceLastSpoken() { return TimeElapsed; }
	ADialogNode* GetCurrentNode() { return CurNode; }
	ADialogTree* GetCurrentTree();
