/*=============================================================================
	ADialogControllerPlayer.h: the C++ part of ADialogControllerPlayer, as the
	stock U2Dialog.dll exports it.
=============================================================================*/

	ADialogControllerPlayer() {}

	// UObject interface.
	void Destroy();

	// ADialogController interface.
	void MakeSelection( ADialogSession* Session );

	// ADialogControllerPlayer interface.
	// The number keys choose among the lines offered: the controller listens to the UI console's key presses.
	void ListenToKeyboard();
	void UnlistenToKeyboard();
	void UI_CALLBACK KeyEventCallback( void* Parms );	// (called by the UI's NativeFunctionCaller, Parms is a KeyEventParms)
	INT ProcessKey( EInputKey Key, EInputAction Action, FLOAT Delta );
