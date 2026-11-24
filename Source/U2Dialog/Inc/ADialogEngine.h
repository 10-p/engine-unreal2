/*=============================================================================
	ADialogEngine.h: the C++ part of ADialogEngine, as the stock U2Dialog.dll
	exports it.
=============================================================================*/

	ADialogEngine() {}

	// ADialog interface.
	void Import( SectionData Section );

	// ADialogEngine interface.
	void AddDialogTree( FString TreeName, ADialogNode* RootNode, bool bSpecialEvent );
	void FindDialogFiles( FString Directory, TArray<FString>& Files );
	void LoadDialogFiles( FString Directory, FString File );
	ADialogTree* GetDialogByTopic( FName Topic );
	INT GetDialogByParticipants( TArray<ADialogController*> Participants, TArray<ADialogTree*>& FoundTrees );
	UFont* LoadSubtitleFont( FString FontStr );

	// The level's dialog engine (its game info keeps it), and what it knows by name. Helper is any actor of the level.
	static ADialogEngine* GetInstance( AActor* Helper );
	static ADialogNode* GetNode( AActor* Helper, FName Which );
	static AActor* NameToActor( AActor* Helper, FName Who );
	static AActor* StringToActor( AActor* Helper, FString Who );
	static ADialogController* NameToDC( AActor* Helper, FName Who );
	static ADialogController* StringToDC( AActor* Helper, FString Who );
