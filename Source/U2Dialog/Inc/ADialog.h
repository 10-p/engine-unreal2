/*=============================================================================
	ADialog.h: the C++ part of ADialog, as the stock U2Dialog.dll exports it.
=============================================================================*/

	ADialog() {}

	// ADialog interface.
	// Reads the object's variables from a section of a dialog file (ImportDialog.cpp).
	virtual void Import( SectionData Section );
	// "File.Node" is a node of another dialog file: the part in front of the dot, and the part after it.
	FString GetScope( FString ScopedName );
	FString GetUnScoped( FString ScopedName );
