/*=============================================================================
	U2Dialog.cpp: the retail Unreal II's dialogue package, rewritten from the
	stock U2Dialog.dll (see U2Dialog.h).

	The package runs the game's conversations. A conversation is a graph of
	dialog nodes (ADialogNode: one spoken line, with the lines that may follow
	it), entered through a tree (ADialogTree: a topic and its root). The nodes
	are read from text files (Dialog\<map>\*.dlg, ImportDialog.cpp). A session
	(ADialogSession) holds the participants' controllers (ADialogController:
	the player's offers the lines as choices, an NPC's picks by mood and
	priority) and, each tick, hands every controller the nodes it may speak
	now and starts the one chosen. The engine (ADialogEngine) keeps all trees
	and controllers of the level. Most of the logic around it (starting and
	aborting sessions, playing the audio, subtitles) is script.

	This file: the package itself.
=============================================================================*/

#include "U2Dialog.h"

/*-----------------------------------------------------------------------------
	Package.
-----------------------------------------------------------------------------*/

// The names of the script functions the C++ code calls, and the native functions' registration.
#define NAMES_ONLY
#define AUTOGENERATE_NAME(name) U2DIALOG_API FName U2DIALOG_##name;
#define AUTOGENERATE_FUNCTION(cls,idx,name) IMPLEMENT_FUNCTION(cls,idx,name)
#include "U2DialogClasses.h"
#undef AUTOGENERATE_FUNCTION
#undef AUTOGENERATE_NAME
#undef NAMES_ONLY

IMPLEMENT_PACKAGE_EX(U2Dialog)
{
	#define NAMES_ONLY
	#define AUTOGENERATE_NAME(name) U2DIALOG_##name = FName(TEXT(#name),FNAME_Intrinsic);
	#define AUTOGENERATE_FUNCTION(cls,idx,name)
	#include "U2DialogClasses.h"
	#undef AUTOGENERATE_FUNCTION
	#undef AUTOGENERATE_NAME
	#undef NAMES_ONLY
}

IMPLEMENT_CLASS(ADialog);
IMPLEMENT_CLASS(ADialogNode);
IMPLEMENT_CLASS(ADialogTree);
IMPLEMENT_CLASS(ADialogSession);
IMPLEMENT_CLASS(ADialogEngine);
IMPLEMENT_CLASS(ADialogController);
IMPLEMENT_CLASS(ADialogControllerPlayer);
IMPLEMENT_CLASS(ADialogControllerDefault);
IMPLEMENT_CLASS(ADialogGameInfo);
IMPLEMENT_CLASS(ADialogGameInfoLocal);
