/*=============================================================================
	GlmPlatform.h: what Golem needs from the system it runs on, and how the
	compiler spells it. Included first by GlmLib.h.

	The stock DLL is Win32 code made by Visual C++ 7: MSVC's calling
	convention keywords, its C runtime's names (_stricmp, _finite, _findfirst)
	and a few Win32 calls (the clock, the workspace file read as an .ini, the
	process's modules, plug-in DLLs, message boxes). The Windows builds keep
	all of it as it is. Elsewhere (Linux, Android, the web: no _WIN32):

	- the calling convention keywords are empty (one convention for all);
	- _stricmp is strcasecmp;
	- each source declares, in place of its Win32 imports, file-local
	  functions of the same names that do the same with this layer (below),
	  so the code under them reads as the stock code does;
	- file names stay as Golem makes them (backslashes, the case the data
	  has) and are turned into this system's at the calls that reach the disk:
	  '/' for '\', and a part of the path that is not there as written is
	  looked for whatever its case (the game's data names files in any case).

	What is the stock binary layout itself (MSVC slot numbers, mangled names,
	x87 instructions as the stock code has them) is under U2_STOCK_ABI
	(Core's UnBuild.h; build.py --retail), not here.
=============================================================================*/

#ifndef _INC_GLMPLATFORM
#define _INC_GLMPLATFORM

#if !defined(_WIN32)

	// MSVC's calling conventions (x86 only): one convention for everything here.
	#define __cdecl
	#define __stdcall
	#define __thiscall
	#define __fastcall

	// The C runtime's names of Visual C++ that the code uses.
	#include <strings.h>
	#define _stricmp strcasecmp
	inline int _finite( double X ) { return __builtin_isfinite( X ); }

	#include <stdio.h>

	namespace GLM
	{

	// The monotonic clock in nanoseconds (QueryPerformanceCounter's stand-in; its frequency is 1e9).
	long long PLAT_ClockNanoseconds();

	// Name as this system finds it ('/' for '\', each missing part of the path looked for whatever its case), in
	// Result (Size bytes); Result. A name that is not there at all comes back with only its separators changed.
	char* PLAT_FileName( const char* Name, char* Result, unsigned long Size );
	FILE* PLAT_OpenFile( const char* Name, const char* Mode );
	int PLAT_ChangeFolder( const char* Path );
	char* PLAT_CurrentFolder( char* Buffer, unsigned long Size );		// with '\' as Golem's own names have them
	char* PLAT_FullPath( char* Buffer, const char* Name, unsigned long Size );	// the same

	// The files a pattern matches ("..\Meshes\*.gem"; "*.*" is every name, as Windows has it), sorted by name
	// whatever the case (as Windows' file system gives them). A handle, or -1 when nothing matches; Name gets each
	// name in turn (without its folder) and Folder whether it is a folder.
	long PLAT_FindFirst( const char* Pattern, char* Name, unsigned long NameSize, bool& Folder );
	bool PLAT_FindNext( long Handle, char* Name, unsigned long NameSize, bool& Folder );
	void PLAT_FindClose( long Handle );

	// A value of an .ini file as GetPrivateProfileStringA reads it: section and key whatever their case, spaces
	// around the value taken away, one pair of quotes around it too; Default when there is none. Its length.
	unsigned long PLAT_ReadIniString( const char* Section, const char* Key, const char* Default, char* Result, unsigned long Size, const char* File );

	} // namespace GLM

#endif

#endif
