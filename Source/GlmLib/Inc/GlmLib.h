/*=============================================================================
	GlmLib.h: Golem, the retail Unreal II's mesh and animation library
	(GlmLib.dll), being rewritten from the stock DLL. There is no source of
	it; the map of the stock DLL, the class inventory and the plan of the
	rewrite are in <work folder>/analysis/glmlib (MAP.md, CLASSES.md).

	Two ways to build it:

	GLM_HYBRID (the build.py entry's define, until the rewrite is complete)
		Our GlmLib.dll exports nothing of its own: every name is forwarded
		to the stock DLL, renamed GlmStock.dll (GlmForward.cpp). What we have
		written is put in place function by function: at load, a jump to our
		function is written at the stock function's address (GlmHook.h), so
		the stock code and the game both run ours; everything our functions
		call that is not written yet is the stock DLL's (its exports through
		the import library, the rest by address, GlmStock()). There is one
		copy of every object and every variable, the stock DLL's: our classes
		must have the stock layout, which is the point of the exercise.

	otherwise (the goal)
		The classes are exported from this DLL and nothing of the stock DLL
		is used.
=============================================================================*/

#ifndef _INC_GLMLIB
#define _INC_GLMLIB

#ifndef GLMLIB_API
#define GLMLIB_API __declspec(dllimport)
#endif

#if GLM_HYBRID
	#define GLM_API								// (nothing is exported from here: the names are forwarded)
	#define GLM_DATA __declspec(dllimport)		// static data stays the stock DLL's
#else
	#define GLM_API GLMLIB_API
	#define GLM_DATA
#endif

#include "GlmHook.h"
#include "GlmCore.h"			// the library core, written (part 1)
#include "GlmVector.h"			// vector types (part 1)
#include "GlmGem.h"			// gem objects, files and the workspace (part 2)
#include "GlmGemNode.h"		// entity nodes and materials as the library makes them (part 2)
#include "GlmClasses.h"		// the other classes the running game can make (generated from the stock DLL)

#endif
