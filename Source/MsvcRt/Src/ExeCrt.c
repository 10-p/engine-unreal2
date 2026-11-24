/*=============================================================================
	ExeCrt.c: the C runtime's part of a program of the Visual C++ ABI build:
	the entry points Visual C++ links from its own runtime library (crtexe).
	They run the initializers of the program's C++ statics, then main or
	WinMain; the exit list is msvcrt.dll's own (atexit).
=============================================================================*/

#include <windows.h>
#include <stdlib.h>

typedef void (__cdecl *_PVFV)(void);
extern _PVFV __xi_a[], __xi_z[], __xc_a[], __xc_z[];	// CrtCommon.c

__declspec(dllimport) void __cdecl _initterm( _PVFV* First, _PVFV* Last );
__declspec(dllimport) void __cdecl __set_app_type( int Type );
__declspec(dllimport) int __cdecl __getmainargs( int* Argc, char*** Argv, char*** Env, int Wildcards, int* NewMode );

// The part every program's entry point shares.
void VcStartup( int AppType, int* Argc, char*** Argv, char*** Env )
{
	int NewMode = 0;
	__set_app_type( AppType );
	__getmainargs( Argc, Argv, Env, 0, &NewMode );
	_initterm( __xi_a, __xi_z );
	_initterm( __xc_a, __xc_z );
}
