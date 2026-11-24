/*=============================================================================
	ADialogController.h: the C++ part of ADialogController, as the stock
	U2Dialog.dll exports it. The virtual functions are in the order of the
	stock DLL's table (slots 94 to 100).
=============================================================================*/

	ADialogController() {}

	// ADialog interface.
	void Import( SectionData Section );

	// ADialogController interface.
	virtual void MakeSelection( ADialogSession* Session );
	virtual void SetAbortNodeDefault( FString NodeName, FString OtherSpeaker, EDialogEnding Ending );
	virtual void SetResumeNodeDefault( FString NodeName, FString OtherSpeaker, EDialogEnding Ending );
	virtual void SetAbortNodeCurrent( FName NodeName, FString OtherSpeaker, EDialogEnding Ending );
	virtual void SetResumeNodeCurrent( FName NodeName, FString OtherSpeaker, EDialogEnding Ending );
	virtual bool CheckReadyToStartDialog();
