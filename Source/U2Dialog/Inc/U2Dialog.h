/*=============================================================================
	U2Dialog.h: the retail Unreal II's dialogue package (U2Dialog.dll).

	The retail game ships U2Dialog.dll without source. This is a rewrite: the
	classes' declarations (U2DialogClasses.h) were written by the retail game's
	own header exporter from the script source its U2Dialog.u carries, and the
	code in Src was read from the stock DLL (Ghidra's decompilation and the
	disassembly, function by function).

	What the exporter cannot give is declared by hand, in files of the names
	the exporter's convention uses: the C++ part of each class (ADialog.h,
	ADialogNode.h, ...), the three script structs the script does not mark
	native (U2DialogStructs.h), the conditions of dialog nodes
	(DialogCondition.h, DialogFeastNodes.h). The dialog file importer is all in
	Src/ImportDialog.cpp.
=============================================================================*/
#ifndef _INC_U2DIALOG
#define _INC_U2DIALOG

#ifndef U2DIALOG_API
	#define U2DIALOG_API DLL_IMPORT
#endif

#include "Core.h"
#include "Engine.h"
#include "UI.h"				// the console (key listeners, events) and SectionData.

class ADialogTrigger;		// script only (U2Dialog.DialogTrigger).
class ADialogNode;
class ADialogTree;
class ADialogSession;
class ADialogEngine;
class ADialogController;
class DialogCondition;

#include "U2DialogClasses.h"
#include "DialogCondition.h"

#endif
