/*=============================================================================
	ADialogControllerDefault.h: the C++ part of ADialogControllerDefault, as
	the stock U2Dialog.dll exports it.
=============================================================================*/

	ADialogControllerDefault() {}

	// ADialog interface.
	void Import( SectionData Section );

	// ADialogController interface.
	void MakeSelection( ADialogSession* Session );
	bool CheckReadyToStartDialog();
