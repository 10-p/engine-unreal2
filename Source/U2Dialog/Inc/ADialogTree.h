/*=============================================================================
	ADialogTree.h: the C++ part of ADialogTree, as the stock U2Dialog.dll
	exports it.
=============================================================================*/

	ADialogTree() {}

	// ADialogTree interface.
	void Init( FString TreeName, ADialogNode* NewRootNode );
	void InitRecursive( ADialogNode* Node );
	ADialogNode* GetNode( FName NodeName );
	ADialogNode* GetNodeRecursive( FName NodeName, ADialogNode* Node );
	ADialogNode* GetParentNode( ADialogNode* Node );
	bool HasSpeaker( FString SpeakerName );
