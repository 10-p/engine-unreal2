/*=============================================================================
	UScriptControllerBase.h: the C++ part of UScriptControllerBase, as the stock
	U2AI.dll exports it (the retail source kept it in a file of this name).
=============================================================================*/

	// UObject interface.
	void Constructed();
	void Destroy();

	// UScriptControllerBase interface.
	void DeleteData();
	INT FindLabel( const TArray<INT>& Labels, const TCHAR* LabelName );
	INT AppendLabelIndex( FStringNoInit& CommandString, TCHAR** Text, const TArray<INT>& Labels );
	INT ExtractCommandsAndPatchLabels( FString& Text );
	void DumpCommands( const TCHAR* From );
	void DumpLabels( const TCHAR* From, const TArray<INT>& Labels );
