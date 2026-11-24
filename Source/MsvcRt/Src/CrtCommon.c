/*=============================================================================
	CrtCommon.c: what every module of the Visual C++ ABI build (DLL or
	program) has from Visual C++'s static runtime library: the tables of the
	static initializers and the data the compiler or the drop's libraries
	refer to by name.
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
