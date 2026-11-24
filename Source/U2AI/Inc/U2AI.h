/*=============================================================================
	U2AI.h: the retail Unreal II's AI script package (U2AI.dll).

	The retail game ships U2AI.dll without source. This is a rewrite: the
	classes' declarations (U2AIClasses.h) were written by the retail game's own
	header exporter from the script source its U2AI.u carries, and the code in
	Src/U2AI.cpp was read from the stock DLL with Ghidra
	(tools/re/decomp.sh U2AI.dll ...).
=============================================================================*/
#ifndef _INC_U2AI
#define _INC_U2AI

#ifndef U2AI_API
	#define U2AI_API DLL_IMPORT
#endif

#include "Core.h"
#include "Engine.h"

class AU2NPCControllerScriptable;
class AU2Pawn;

#include "U2AIClasses.h"

#endif
