/*=============================================================================
	ADialogGameInfo.cpp: the game info that owns the level's dialog engine,
	from the stock U2Dialog.dll.
=============================================================================*/

#include "U2Dialog.h"

/*-----------------------------------------------------------------------------
	ADialogGameInfo.
-----------------------------------------------------------------------------*/

// The engine the script spawned (DialogGameInfo.uc); there must be one.
ADialogEngine* ADialogGameInfo::GetDialogEngine()
{
	guard(ADialogGameInfo::GetDialogEngine);
	check(DE);
	return DE;
	unguard;
}
