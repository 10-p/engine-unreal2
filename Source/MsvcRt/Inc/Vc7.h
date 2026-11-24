/*=============================================================================
	Vc7.h: included ahead of every source file of the Visual C++ ABI build
	(clang as Visual C++ 7, tools/msvcabi/build.py).

	The game's DLLs were built by Visual C++ 7.0 without /Zc:wchar_t: wchar_t
	is unsigned short there, and every exported name with a TCHAR in it is
	mangled that way (PBG, not PB_W). clang gets -fno-wchar for the same
	result; the type's name then comes from here.
=============================================================================*/

#ifndef _INC_VC7
#define _INC_VC7

#ifdef __cplusplus
typedef unsigned short wchar_t;
#endif
#define _WCHAR_T_DEFINED

/* Ahead of the engine's headers: UnFile.h defines clock(Timer) as a macro, and a time.h that came later would
   declare the C function clock() through it. */
#include <time.h>

#endif
