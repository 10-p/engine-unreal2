/*=============================================================================
	DllCrt.c: the C runtime's part of a DLL of the Visual C++ ABI build.

	Visual C++ links this from its own runtime library (dllcrt0): the DLL's
	entry point, which runs the initializers of the DLL's C++ statics before
	DllMain and their destructors after it. The build has no Visual C++
	runtime library, only msvcrt.dll, so the entry point is here.
=============================================================================*/

#include <windows.h>
#include <stdlib.h>

typedef void (__cdecl *_PVFV)(void);
extern _PVFV __xi_a[], __xi_z[], __xc_a[], __xc_z[];	// CrtCommon.c

__declspec(dllimport) void __cdecl _initterm( _PVFV* First, _PVFV* Last );
__declspec(dllimport) _onexit_t __cdecl __dllonexit( _onexit_t Func, _PVFV** Begin, _PVFV** End );

// This DLL's own exit list (the destructors of its statics), run when it unloads.
static _PVFV* OnExitBegin;
static _PVFV* OnExitEnd;

int __cdecl atexit( _PVFV Func )
{
	return __dllonexit( (_onexit_t)Func, &OnExitBegin, &OnExitEnd ) ? 0 : -1;
}

BOOL WINAPI DllMain( HINSTANCE Instance, DWORD Reason, void* Reserved );

BOOL WINAPI _DllMainCRTStartup( HINSTANCE Instance, DWORD Reason, void* Reserved )
{
	BOOL Result;
	if( Reason == DLL_PROCESS_ATTACH )
	{
		OnExitBegin = (_PVFV*)malloc( 32 * sizeof(_PVFV) );
		if( !OnExitBegin )
			return FALSE;
		*OnExitBegin = NULL;
		OnExitEnd = OnExitBegin;
		_initterm( __xi_a, __xi_z );
		_initterm( __xc_a, __xc_z );
	}
	Result = DllMain( Instance, Reason, Reserved );
	if( Reason == DLL_PROCESS_DETACH && OnExitBegin )
	{
		while( --OnExitEnd >= OnExitBegin )
			if( *OnExitEnd )
				(**OnExitEnd)();
		free( OnExitBegin );
		OnExitBegin = NULL;
	}
	return Result;
}
