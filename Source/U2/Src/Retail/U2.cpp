/*=============================================================================
	U2.cpp: the retail Unreal II's game package, rewritten from the stock
	U2.dll.

	The retail game ships U2.dll without source, and it is another package than
	XMP's U2 (Source/U2/Src/*.cpp, not built for retail): the retail game keeps
	its pawns and player controller in script, and its native code is the
	weapon's tick (AU2Weapon.cpp), the handlers of what a shot does to the
	surface it hits and their decals (UImpactHandler.cpp), the tables of voice
	sounds (USoundTable.cpp) and the weapon panel of the HUD (UWeaponPanel.cpp).

	This is a rewrite. The classes' declarations are the retail game's own
	header exporter's (Inc/Retail/U2Classes.h, with the C++ parts of the
	classes in headers of their names). The code was read from the stock DLL
	with Ghidra (tools/re/decomp.sh U2.dll ...) and, where the decompiler loses
	the order or the arguments, from its disassembly (tools/msvcabi/disasm.py),
	with the script versions that U2Weapon.uc keeps in comments beside it.
	Every function follows the stock function of the same name; the address it
	was read at is in its comment.

	The files are the stock DLL's, as far as it tells: an assertion names
	Src\AU2Weapon.cpp, and the order of its code and of its class registrations
	is the order of these files.
=============================================================================*/

#include "U2.h"

/*-----------------------------------------------------------------------------
	Package.
-----------------------------------------------------------------------------*/

// Register names and the script's native functions (the stock DLL registers them in the header's order).
#define NAMES_ONLY
#define AUTOGENERATE_NAME(name) U2_API FName U2_##name;
#define AUTOGENERATE_FUNCTION(cls,idx,name) IMPLEMENT_FUNCTION(cls,idx,name)
#include "Retail/U2Classes.h"
#undef AUTOGENERATE_FUNCTION
#undef AUTOGENERATE_NAME
#undef NAMES_ONLY

// Decompiled (0x10002060): the four names of the script events the C++ code calls.
IMPLEMENT_PACKAGE_EX(U2)
{
	#define NAMES_ONLY
	#define AUTOGENERATE_NAME(name) U2_##name = FName(TEXT(#name),FNAME_Intrinsic);
	#define AUTOGENERATE_FUNCTION(cls,idx,name)
	#include "Retail/U2Classes.h"
	#undef AUTOGENERATE_FUNCTION
	#undef AUTOGENERATE_NAME
	#undef NAMES_ONLY
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
