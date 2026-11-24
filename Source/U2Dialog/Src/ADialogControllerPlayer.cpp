/*=============================================================================
	ADialogControllerPlayer.cpp: the player's controller, from the stock
	U2Dialog.dll. The nodes on offer are shown as numbered choices (the script
	draws them: AddChoice, RemoveChoice) and a number key picks one.
=============================================================================*/

#include "U2Dialog.h"

// The UI console (declared in the UI's ImportUI.h, exported by UI.dll).
UI_API UUIConsole*& GetGConsole();

/*-----------------------------------------------------------------------------
	ADialogControllerPlayer.
-----------------------------------------------------------------------------*/

// A key press: the digit keys and the digits of the number pad choose the node of that number (1 is the
// first). Returns whether the key was one of them (0 too, which chooses nothing).
// (The stock function's guard is named "KeyPressed".)
INT ADialogControllerPlayer::ProcessKey( EInputKey Key, EInputAction Action, FLOAT Delta )
{
	guard(ADialogControllerPlayer::KeyPressed);
	INT Number;
	if( Key >= IK_0 && Key < IK_9 )			// (the stock code leaves 9 out here)
		Number = Key - IK_0;
	else if( Key >= IK_NumPad0 && Key <= IK_NumPad9 )
		Number = Key - IK_NumPad0;
	else
		return 0;
	if( Number < 0 || Number > 9 )
		return 0;
	if( Number > 0 && Number <= Nodes.Num() )
		Selection = Nodes(Number-1);
	return 1;
	unguard;
}

// The UI console's key press notification (ListenToKeyboard).
void ADialogControllerPlayer::KeyEventCallback( void* Parms )
{
	guard(ADialogControllerPlayer::KeyEventCallback);
	KeyEventParms* P = (KeyEventParms*)Parms;
	if( P )
		P->bHandled = ProcessKey( P->Key, P->Action, P->Delta );
	unguard;
}

void ADialogControllerPlayer::ListenToKeyboard()
{
	guard(ADialogControllerPlayer::ListenToKeyboard);
	if( GetGConsole() )
		GetGConsole()->AddInputActionListener( IST_Press, GetGConsole()->Root, UI_NATIVE_CALLBACK(None,(UComponent*)this,ADialogControllerPlayer,KeyEventCallback) );
	else
		debugf( NAME_DevSpam, TEXT("Warning: ADialogControllerPlayer::ListenToKeyboard - can't get console") );
	unguard;
}

// (As in the UI's own code, the listener is found again by an equal one made for the purpose, which is not freed.)
void ADialogControllerPlayer::UnlistenToKeyboard()
{
	guard(ADialogControllerPlayer::UnlistenToKeyboard);
	if( GetGConsole() )
		GetGConsole()->RemoveInputActionListener( IST_Press, GetGConsole()->Root, UI_NATIVE_CALLBACK(None,(UComponent*)this,ADialogControllerPlayer,KeyEventCallback) );
	else
		debugf( NAME_DevSpam, TEXT("Warning: ADialogControllerPlayer::UnlistenToKeyboard - can't get console") );
	unguard;
}

// The player's choice is made by ProcessKey; this keeps the choices on screen in step with the nodes on offer.
// A node that hides the choices (HideChoices) is chosen at once.
void ADialogControllerPlayer::MakeSelection( ADialogSession* Session )
{
	guard(ADialogControllerPlayer::MakeSelection);
	if( Selection == Session->CurNode )
		Selection = NULL;

	for( INT i=0; i<Nodes.Num(); i++ )
		if( Nodes(i)->bHideChoices )
			Selection = Nodes(i);

	INT NumShown = 0;
	for( DWORD i=0; i<ARRAY_COUNT(bShown); i++ )
		if( bShown[i] )
			NumShown++;

	// Offer every node while nothing is chosen. (No node hides the choices here: one that did was chosen above.
	// The stock loop does not step over such a node either.)
	INT NumChoices = 0;
	if( !Selection )
	{
		while( NumChoices < Nodes.Num() )
		{
			ADialogNode* Node = Nodes(NumChoices);
			if( Node->bHideChoices )
				continue;
			eventAddChoice( NumChoices, Node->ShortText );
			NumChoices++;
		}
	}

	// Listen to the number keys from the first choice shown until the last is gone.
	if( NumShown == 0 )
	{
		if( NumChoices > 0 )
			ListenToKeyboard();
	}
	else if( NumChoices == 0 )
		UnlistenToKeyboard();

	for( DWORD i=NumChoices; i<ARRAY_COUNT(bShown); i++ )
		eventRemoveChoice( i );
	unguard;
}

void ADialogControllerPlayer::Destroy()
{
	guard(ADialogControllerPlayer::Destroy);
	for( INT i=0; i<ARRAY_COUNT(Text); i++ )
		Text[i] = FString();
	if( GetGConsole() )
		GetGConsole()->SendEvent( TEXT("DialogHide") );
	UnlistenToKeyboard();
	Super::Destroy();
	unguard;
}

// native function ListenToKeyboard();
void ADialogControllerPlayer::execListenToKeyboard( FFrame& Stack, RESULT_DECL )
{
	guard(ADialogControllerPlayer::execListenToKeyboard);
	P_FINISH;
	ListenToKeyboard();
	unguard;
}

// native function UnlistenToKeyboard();
void ADialogControllerPlayer::execUnlistenToKeyboard( FFrame& Stack, RESULT_DECL )
{
	guard(ADialogControllerPlayer::execUnlistenToKeyboard);
	P_FINISH;
	UnlistenToKeyboard();
	unguard;
}
