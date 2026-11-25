/*=============================================================================
	GlmCore.cpp: Golem's library core (part 1 of the rewrite): the application
	object, the allocator, and the string helpers. Written from the stock
	GlmLib.dll; each function names the stock function it is (image base
	0x10000000).
=============================================================================*/

#include "GlmLib.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>

extern "C" __declspec(dllimport) void* __stdcall GetModuleHandleA( const char* Name );

namespace GLM
{

/*-----------------------------------------------------------------------------
	Variables.
-----------------------------------------------------------------------------*/

GLM_VAR( ILibApp*,			GApp,				0x10276260 )	// the application (LIB_SetApp)
GLM_VAR( ILibApp*,			GDefaultApp,		0x10276264 )	// the one made when nobody gives one
GLM_VAR( void*,				GLibraryHandle,		0x10276268 )
GLM_VAR( void*,				GApplicationHandle,	0x1027626c )
GLM_VAR( ILibProgressSpy*[16], GProgressSpies,	0x10276220 )
GLM_VAR( unsigned long,		GProgressPercent,	0x10276284 )
GLM_VAR( CDatString,		GProgressTitle,		0x10276288 )
GLM_VAR( CDatString,		GProgressText,		0x10276298 )
GLM_VAR( IMemAlloc*,		GAlloc,				0x102762a8 )	// the allocator (MEM_SetAlloc)
GLM_VAR( IMemAlloc*,		GDefaultAlloc,		0x102762ac )
GLM_VAR( char[5120],		GVaBuffer,			0x102763c8 )	// STR_Va's own buffer
GLM_VAR( char[4096],		GTrimBuffer,		0x102777c8 )	// STR_TrimWhitespace's result

/*-----------------------------------------------------------------------------
	The application.
-----------------------------------------------------------------------------*/

// The application object of a program that gives none (stock table 0x1021a4b0).
class CLibStdApp : public ILibApp
{
public:
	char* AppGetName( bool Long )			{ return (char*)(Long ? "Unknown Application" : "Unknown"); }	// 0x100013f0
	float AppGetVersion()					{ return 0.f; }			// 0x10001410
	void AppQuit()							{ exit( 1 ); }			// 0x10001420
	void AppError( char* Text )				{ exit( 1 ); }			// 0x10001430
	unsigned long AppArgc()					{ return 0; }			// 0x10001440
	char* AppArgv( unsigned long Index )	{ return 0; }			// 0x10001450
};

// (Stock 0x10001050.)
void* LIB_GetApplicationHandle()
{
	if( !GApplicationHandle() )
		GApplicationHandle() = GetModuleHandleA( 0 );
	return GApplicationHandle();
}
GLM_HOOK( 0x10001050, LIB_GetApplicationHandle )

// (Stock 0x10001070. Not hooked in the hybrid build: there "GlmLib.dll" is this DLL, and the stock code's
// resources are in the stock one.)
void* LIB_GetLibraryHandle()
{
	if( GLibraryHandle() )
		return GLibraryHandle();
	return GetModuleHandleA( "GlmLib.dll" );
}

// (Stock 0x100016e0.)
void LIB_SetApp( ILibApp* App )
{
	if( !App && !(App = GDefaultApp()) )
	{
		// (The stock allocates it with operator new; one is enough.)
		static CLibStdApp StdApp;
		App = GDefaultApp() = &StdApp;
	}
	GApp() = App;
}
GLM_HOOK( 0x100016e0, LIB_SetApp )

// (Stock 0x100017a0.)
static ILibApp* GetApp()
{
	if( !GApp() )
		LIB_SetApp( 0 );
	return GApp();
}

// (Stock 0x100017c0.)
char* LIB_GetAppName( bool Long )
{
	return GetApp()->AppGetName( Long );
}
GLM_HOOK( 0x100017c0, LIB_GetAppName )

// (Stock 0x10001800. The stock formats with STR_Va into STR_Va's own buffer.)
void LIB_Errorf( char* Fmt, ... )
{
	ILibApp* App = GetApp();
	char* Text = 0;
	if( Fmt )
	{
		va_list Args;
		va_start( Args, Fmt );
		vsprintf( GVaBuffer(), Fmt, Args );
		va_end( Args );
		Text = GVaBuffer();
	}
	App->AppError( Text );
}
GLM_HOOK( 0x10001800, LIB_Errorf )

// (Stock 0x10001830.)
unsigned long LIB_Argc()
{
	return GetApp()->AppArgc();
}
GLM_HOOK( 0x10001830, LIB_Argc )

// (Stock 0x10001840.)
char* LIB_Argv( unsigned long Index )
{
	return GetApp()->AppArgv( Index );
}
GLM_HOOK( 0x10001840, LIB_Argv )

//
// The index of the argument "-Name" or "/Name", 0 when there is none. The last Reserve arguments (and one
// more) are not looked at: an option that takes values needs them after it. (Stock 0x10001860.)
//
unsigned long LIB_ArgOption( const char* Name, unsigned long Reserve )
{
	if( !Name )
		return 0;
	for( unsigned long i=1; (int)i < (int)(LIB_Argc()-Reserve); i++ )
		if( (LIB_Argv(i)[0]=='-' || LIB_Argv(i)[0]=='/') && _stricmp( LIB_Argv(i)+1, Name )==0 )
			return i;
	return 0;
}
GLM_HOOK( 0x10001860, LIB_ArgOption )

// (Stock 0x100018e0.)
void LIB_SetProgress( unsigned long Percent, const char* Title, const char* Text )
{
	GProgressPercent() = Percent;
	if( Title )
		GProgressTitle() = Title;
	if( Text )
		GProgressText() = Text;
	for( int i=0; i<16; i++ )
		if( GProgressSpies()[i] )
			GProgressSpies()[i]->ProgressSet( Percent, Title, Text );
}
GLM_HOOK( 0x100018e0, LIB_SetProgress )

/*-----------------------------------------------------------------------------
	Memory.
-----------------------------------------------------------------------------*/

#if !GLM_HYBRID
// The allocator of a program that gives none: the C runtime's, counted (stock "CMemStdAlloc", table 0x1021a580).
// In the hybrid build the stock DLL's own is used (0x100024e0): memory it has handed out is freed through it.
class CMemStdAlloc : public IMemAlloc
{
public:
	unsigned long	mBytes, mCount;
	CMemStdAlloc() : mBytes( 0 ), mCount( 0 ) {}
	void* MemMalloc( unsigned long Size )						// 0x100022f0
	{
		void* Memory = malloc( Size );
		if( !Memory )
			LIB_Errorf( (char*)"CMemStdAlloc::MemMalloc: Out of memory" );
		mCount++;
		mBytes += _msize( Memory );
		return Memory;
	}
	void* MemRealloc( void* Memory, unsigned long Size )		// 0x10002340
	{
		mBytes -= _msize( Memory );
		Memory = realloc( Memory, Size );
		if( !Memory )
			LIB_Errorf( (char*)"CMemStdAlloc::MemRealloc: Out of memory" );
		mBytes += _msize( Memory );
		return Memory;
	}
	void MemFree( void* Memory )								// 0x100023a0
	{
		if( Memory )
		{
			mBytes -= _msize( Memory );
			mCount--;
			free( Memory );
		}
	}
	unsigned long MemSize( void* Memory )	{ return Memory ? _msize( Memory ) : 0; }	// 0x100023e0
	unsigned long MemGetBytes()				{ return mBytes; }							// 0x10002400
	unsigned long MemGetCount()				{ return mCount; }							// 0x10002410
	bool MemSetOption( unsigned long Option, unsigned long Value )	{ return false; }	// 0x10002420
	unsigned long MemGetOption( unsigned long Option )				{ return 0; }		// 0x10002430
};
#endif

// (Stock 0x100024e0.)
static IMemAlloc* GetStdAlloc()
{
#if GLM_HYBRID
	return ((IMemAlloc* (__cdecl*)())GlmStock( 0x100024e0 ))();
#else
	static CMemStdAlloc StdAlloc;
	return &StdAlloc;
#endif
}

// (Stock 0x10002780.)
void MEM_SetAlloc( IMemAlloc* Alloc )
{
	if( !Alloc && !(Alloc = GDefaultAlloc()) )
		Alloc = GDefaultAlloc() = GetStdAlloc();
	GAlloc() = Alloc;
}
GLM_HOOK( 0x10002780, MEM_SetAlloc )

// (Stock 0x100027b0.)
IMemAlloc* MEM_GetAlloc()
{
	if( !GAlloc() )
		MEM_SetAlloc( 0 );
	return GAlloc();
}
GLM_HOOK( 0x100027b0, MEM_GetAlloc )

/*-----------------------------------------------------------------------------
	Strings.
-----------------------------------------------------------------------------*/

//
// Formats what follows Fmt among the arguments of the function Fmt is the last named argument of (so Fmt is
// passed by its place on that function's stack) into Buffer, or into a buffer of its own. (Stock 0x10003e80.)
//
char* STR_Va( char*& Fmt, char* Buffer )
{
	if( !Fmt )
		return 0;
	if( !Buffer )
		Buffer = GVaBuffer();
	vsprintf( Buffer, Fmt, (va_list)(&Fmt + 1) );
	return Buffer;
}
GLM_HOOK( 0x10003e80, STR_Va )

//
// Text without the blanks, tabs and line ends around it, in a buffer of its own. (Stock 0x10003f00.)
//
char* STR_TrimWhitespace( const char* Text )
{
	if( !Text )
		return 0;
	while( *Text==' ' || *Text=='\t' || *Text=='\n' || *Text=='\r' )
		Text++;
	if( !*Text )
		return (char*)"";
	char* Buffer = GTrimBuffer();
	char* Dest = Buffer;
	do { *Dest++ = *Text; } while( *Text++ );
	char* End = Buffer;
	while( End[1] )
		End++;
	// (End is the last character. The first is kept whatever it is.)
	for( ; End!=Buffer; End-- )
		if( *End!=' ' && *End!='\t' && *End!='\n' && *End!='\r' )
			break;
	End[1] = 0;
	return Buffer;
}
GLM_HOOK( 0x10003f00, STR_TrimWhitespace )

//
// The hash of a name, whatever its case. (Stock 0x10004130.)
//
unsigned long STR_Hashi( const char* Text )
{
	if( !Text )
		return 0;
	unsigned long Hash = (unsigned long)strlen( Text ) ^ 0x55555555;
	for( ; *Text; Text++ )
	{
		unsigned long C = (unsigned long)toupper( *Text );
		unsigned long X = ((C ^ 0x65) + 5) ^ Hash ^ 0x11;
		unsigned long Shift = Hash & 0x1f;
		Hash = ((X << Shift) | (Shift ? X >> (32 - Shift) : 0)) + C;
	}
	return Hash;
}
GLM_HOOK( 0x10004130, STR_Hashi )

/*-----------------------------------------------------------------------------
	File names.
-----------------------------------------------------------------------------*/

GLM_VAR( char[264],	GFilePathBuffer,	0x10277bc8 )
GLM_VAR( char[264],	GFileRootBuffer,	0x10277cd0 )
GLM_VAR( char[264],	GFullPathBuffer,	0x1029a520 )
GLM_VAR( char[260],	GCurrentFolderBuffer, 0x1029a628 )

//
// The folder of a file name, with its last backslash when WithSlash; of "c:name", the drive's root
// ("c:\" or "c:\."); nothing when the name has no folder. In a buffer of its own. (Stock 0x10004250.)
//
char* STR_FilePath( const char* Name, bool WithSlash )
{
	char* Buffer = GFilePathBuffer();
	strcpy( Buffer, Name );
	char* At = strrchr( Buffer, '\\' );
	if( At )
	{
		if( WithSlash )
			At[1] = 0;
		else
			At[0] = 0;
		return Buffer;
	}
	At = strrchr( Buffer, ':' );
	if( !At )
	{
		Buffer[0] = 0;
		return Buffer;
	}
	At[1] = '\\';
	if( WithSlash )
		At[2] = 0;
	else
	{
		At[3] = 0;
		At[2] = '.';
	}
	return Buffer;
}
GLM_HOOK( 0x10004250, STR_FilePath )

//
// A file name without its folder, and with NoExt without its extension. In a buffer of its own.
// (Stock 0x100042e0.)
//
char* STR_FileRoot( const char* Name, bool NoExt )
{
	const char* At = strrchr( Name, '\\' );
	if( !At && !(At = strrchr( Name, ':' )) )
		At = Name - 1;
	char* Buffer = GFileRootBuffer();
	strcpy( Buffer, At+1 );
	if( NoExt )
	{
		char* Dot = strrchr( Buffer, '.' );
		if( Dot )
			*Dot = 0;
	}
	return Buffer;
}
GLM_HOOK( 0x100042e0, STR_FileRoot )

// What follows the last dot of a name (inside the name itself), or an empty text. (Stock 0x10004340.)
char* STR_FileExt( const char* Name )
{
	const char* Dot = strrchr( Name, '.' );
	return (char*)(Dot ? Dot+1 : "");
}
GLM_HOOK( 0x10004340, STR_FileExt )

/*-----------------------------------------------------------------------------
	Disk: the two that only ask the C runtime. (The file objects - DISK_OpenFileRead,
	DISK_CreateFileWrite, MEM_CreateMemoryFile - hold the stock C runtime's FILE and have to be written as
	whole classes, constructor and every function, before any of them is hooked.)
-----------------------------------------------------------------------------*/

extern "C" char* _fullpath( char* Buffer, const char* Path, unsigned int Size );
extern "C" char* _getcwd( char* Buffer, int Size );

GLM_API const char* DISK_GetFullPath( const char* Name );
GLM_API const char* DISK_GetCurrentFolder();

// (Stock 0x10072cf0.)
const char* DISK_GetFullPath( const char* Name )
{
	_fullpath( GFullPathBuffer(), Name, 0x104 );
	return GFullPathBuffer();
}
GLM_HOOK( 0x10072cf0, DISK_GetFullPath )

// (Stock 0x10072d10.)
const char* DISK_GetCurrentFolder()
{
	_getcwd( GCurrentFolderBuffer(), 0x104 );
	return GCurrentFolderBuffer();
}
GLM_HOOK( 0x10072d10, DISK_GetCurrentFolder )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
