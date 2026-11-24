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

// The initializer tables: the linker sorts the .CRT$X?? sections by name, so the compiler's entries
// (.CRT$XIU, .CRT$XCU) land between these markers.
#pragma section(".CRT$XIA",read)
#pragma section(".CRT$XIZ",read)
#pragma section(".CRT$XCA",read)
#pragma section(".CRT$XCZ",read)
__declspec(allocate(".CRT$XIA")) _PVFV __xi_a[] = { 0 };
__declspec(allocate(".CRT$XIZ")) _PVFV __xi_z[] = { 0 };
__declspec(allocate(".CRT$XCA")) _PVFV __xc_a[] = { 0 };
__declspec(allocate(".CRT$XCZ")) _PVFV __xc_z[] = { 0 };

// The compiler refers to it from every object that uses floating point.
int _fltused = 0x9875;

// type_info's virtual function table, which every RTTI type descriptor starts with. msvcrt.dll exports it, but as
// data it can only be reached through an import pointer, and the compiler's descriptors refer to it directly.
// Nothing calls through a descriptor's table (typeid, dynamic_cast and catch compare the descriptors' names), so
// each DLL has a table of its own with no entries.
void* VcTypeInfoVftable[2] __asm__("??_7type_info@@6B@") = { 0, 0 };

// The standard streams of a statically linked C runtime, which one object of the drop's nvDXT library was built
// against (it prints to stderr before giving up on an allocation). There is no such runtime here: the streams
// are closed ones.
char VcStaticIob[3][32] __asm__("__iob");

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
