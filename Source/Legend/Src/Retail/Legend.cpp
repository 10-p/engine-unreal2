/*=============================================================================
	Legend.cpp: the retail Unreal II's Legend package, rewritten from the stock
	Legend.dll.

	The retail game ships Legend.dll without source, and it is another package
	than XMP's Legend (Source/Legend/Src/Legend.cpp, not built for retail): a
	handful of effect actors and the render iterators they are drawn through.
	This is a rewrite. The classes' declarations are the retail game's own
	header exporter's (Inc/Retail/LegendClasses.h, with the C++ parts of four
	classes in headers of their names) and, for the "noexport" render
	iterators, written by hand (Inc/Retail/LegendRenderIterators.h). The code
	was read from the stock DLL with Ghidra (tools/re/decomp.sh Legend.dll ...)
	and, where the decompiler loses the order or the arguments, from its
	disassembly (tools/msvcabi/disasm.py). Every function follows the stock
	function of the same name; the address it was read at is in its comment.

	The files are the stock DLL's, as far as it tells: its assertions name
	U<Class>RI.cpp for the render iterators, and the order of its code and of
	its class registrations is the order of these files.

	Nothing here has been run: the checks are static ones against the stock
	DLL (exports, tables, layouts, texts).
=============================================================================*/

#include "Legend.h"

/*-----------------------------------------------------------------------------
	Package.
-----------------------------------------------------------------------------*/

// Register the script's native functions (the stock DLL registers them in the header's order).
#define NAMES_ONLY
#define AUTOGENERATE_NAME(name) LEGEND_API FName LEGEND_##name;
#define AUTOGENERATE_FUNCTION(cls,idx,name) IMPLEMENT_FUNCTION(cls,idx,name)
#include "Retail/LegendClasses.h"
#undef AUTOGENERATE_FUNCTION
#undef AUTOGENERATE_NAME
#undef NAMES_ONLY

// Decompiled (0x100047f0): the stock PackageInit does nothing (the package has no names of its own).
IMPLEMENT_PACKAGE_EX(Legend)
{
}

IMPLEMENT_CLASS(ULegendObjectComponent);
IMPLEMENT_CLASS(ALegendActorComponent);
IMPLEMENT_CLASS(ALine);
