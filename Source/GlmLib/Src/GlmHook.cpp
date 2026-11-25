/*=============================================================================
	GlmHook.cpp: the hybrid GlmLib.dll's start-up (see GlmLib.h, GlmHook.h).
	Loads the stock DLL (GlmStock.dll) and writes, at the address of every
	stock function we have written, a jump to ours.
=============================================================================*/

#include "GlmLib.h"

#if GLM_HYBRID

extern "C"
{
	__declspec(dllimport) void* __stdcall GetModuleHandleA( const char* Name );
	__declspec(dllimport) void* __stdcall LoadLibraryA( const char* Name );
	__declspec(dllimport) int __stdcall VirtualProtect( void* Address, unsigned long Size, unsigned long NewProtect, unsigned long* OldProtect );
	__declspec(dllimport) int __stdcall FlushInstructionCache( void* Process, const void* Address, unsigned long Size );
	__declspec(dllimport) void* __stdcall GetCurrentProcess();
	__declspec(dllimport) unsigned long __stdcall GetEnvironmentVariableA( const char* Name, char* Buffer, unsigned long Size );
	__declspec(dllimport) void __stdcall OutputDebugStringA( const char* Text );
	__declspec(dllimport) void* __stdcall CreateFileA( const char* Name, unsigned long Access, unsigned long Share, void* Security, unsigned long Disposition, unsigned long Flags, void* Template );
	__declspec(dllimport) int __stdcall ReadFile( void* File, void* Buffer, unsigned long Size, unsigned long* Read, void* Overlapped );
	__declspec(dllimport) int __stdcall WriteFile( void* File, const void* Buffer, unsigned long Size, unsigned long* Written, void* Overlapped );
	__declspec(dllimport) int __stdcall CloseHandle( void* Handle );
	__declspec(dllimport) void* __stdcall AddVectoredExceptionHandler( unsigned long First, long (__stdcall* Handler)( void* ) );
	__declspec(dllimport) unsigned long __stdcall VirtualQuery( const void* Address, void* Info, unsigned long Size );
	__declspec(dllimport) unsigned long __stdcall GetModuleFileNameA( void* Module, char* Name, unsigned long Size );
}

namespace GLM
{

static FGlmHook*		GHooks = 0;
static unsigned char*	GStockBase = 0;
enum { STOCK_IMAGE_BASE = 0x10000000, STOCK_CODE_END = 0x1021a000 };

FGlmHook::FGlmHook( unsigned long InStockAddress, void* InOurs, const char* InName )
:	StockAddress( InStockAddress ), Ours( InOurs ), Name( InName ), Next( GHooks )
{
	GHooks = this;
}

void* GlmStock( unsigned long StockAddress )
{
	return GStockBase + (StockAddress - STOCK_IMAGE_BASE);
}

static bool Contains( const char* Text, const char* Piece, int PieceLen )
{
	for( ; *Text; Text++ )
	{
		int i = 0;
		while( i<PieceLen && Text[i] && Text[i]==Piece[i] )
			i++;
		if( i==PieceLen )
			return true;
	}
	return false;
}

// GLM_HOOKS: see GlmHook.h.
static bool Wanted( const char* Name, const char* Filter )
{
	if( !Filter[0] )
		return true;
	if( Filter[0]=='0' && !Filter[1] )
		return false;
	bool AnyPositive = false, Hit = false;
	for( const char* P = Filter; *P; )
	{
		const char* End = P;
		while( *End && *End!=',' )
			End++;
		bool Negative = *P=='-';
		const char* Piece = Negative ? P+1 : P;
		if( End>Piece )
		{
			bool Has = Contains( Name, Piece, (int)(End-Piece) );
			if( Negative )
			{
				if( Has )
					return false;
			}
			else
			{
				AnyPositive = true;
				Hit = Hit || Has;
			}
		}
		P = *End ? End+1 : End;
	}
	return !AnyPositive || Hit;
}

// GLM_CRASHLOG=<file>: on the first access violation, the faulting address, the registers and every dword on
// the stack that points into a loaded module's code are written to the file, as "module+offset", innermost
// first: a call chain to read with analysis/engine-work/game/addr.py and the modules' map files.
static char GCrashLog[512];
static void CrashWrite( void* File, const char* Text )
{
	unsigned long n = 0, Written = 0;
	while( Text[n] ) n++;
	WriteFile( File, Text, n, &Written, 0 );
}
static void CrashHex( char* Out, unsigned long Value )
{
	const char* Hex = "0123456789abcdef";
	for( int i=0; i<8; i++ )
		Out[i] = Hex[(Value>>(28-4*i))&15];
	Out[8] = 0;
}
static void CrashWhere( void* File, unsigned long Address )
{
	// The module the address is in: VirtualQuery's MEMORY_BASIC_INFORMATION.AllocationBase.
	struct { void* Base; void* AllocationBase; unsigned long Protect; unsigned long Size; unsigned long State, Prot, Type; } Info;
	char Name[260], Hex[9];
	Name[0] = 0;
	if( VirtualQuery( (void*)Address, &Info, sizeof(Info) ) && Info.AllocationBase )
		GetModuleFileNameA( Info.AllocationBase, Name, sizeof(Name) );
	const char* Short = Name;
	for( const char* c = Name; *c; c++ )
		if( *c=='\\' || *c=='/' ) Short = c+1;
	CrashHex( Hex, Address ); CrashWrite( File, Hex ); CrashWrite( File, " " );
	CrashWrite( File, Short[0] ? Short : "?" ); CrashWrite( File, "+" );
	CrashHex( Hex, Address - (unsigned long)Info.AllocationBase ); CrashWrite( File, Hex ); CrashWrite( File, "\n" );
}
static long __stdcall CrashHandler( void* Pointers )
{
	unsigned long* Record = *(unsigned long**)Pointers;					// EXCEPTION_RECORD
	unsigned char* Context = *((unsigned char**)Pointers + 1);			// CONTEXT (i386)
	static int Done = 0;
	if( Done || Record[0]!=0xC0000005 )
		return 0;
	Done = 1;
	void* File = CreateFileA( GCrashLog, 0x40000000, 0, 0, 2, 0x80, 0 );
	if( File==(void*)-1 )
		return 0;
	unsigned long Eip = *(unsigned long*)(Context+0xb8), Esp = *(unsigned long*)(Context+0xc4), Ebp = *(unsigned long*)(Context+0xb4);
	CrashWrite( File, "fault " ); CrashWhere( File, Eip );
	const char* Regs[] = { "edi","esi","ebx","edx","ecx","eax" };
	for( int r=0; r<6; r++ )
	{
		char Hex[9];
		CrashWrite( File, Regs[r] ); CrashWrite( File, "=" );
		CrashHex( Hex, *(unsigned long*)(Context+0x9c+4*r) ); CrashWrite( File, Hex ); CrashWrite( File, " " );
	}
	char Hex[9];
	CrashWrite( File, "ebp=" ); CrashHex( Hex, Ebp ); CrashWrite( File, Hex );
	CrashWrite( File, " esp=" ); CrashHex( Hex, Esp ); CrashWrite( File, Hex ); CrashWrite( File, "\nstack:\n" );
	for( int i=0; i<4096; i++ )
	{
		unsigned long Value;
		struct { void* Base; void* AllocationBase; unsigned long Protect; unsigned long Size; unsigned long State, Prot, Type; } Info;
		if( !VirtualQuery( (void*)(Esp+4*i), &Info, sizeof(Info) ) || Info.State!=0x1000 )
			break;
		Value = *(unsigned long*)(Esp+4*i);
		if( VirtualQuery( (void*)Value, &Info, sizeof(Info) ) && Info.State==0x1000 && (Info.Prot & 0xf0) )	// executable
			CrashWhere( File, Value );
	}
	CloseHandle( File );
	return 0;
}

static void InstallHooks()
{
	if( GetEnvironmentVariableA( "GLM_CRASHLOG", GCrashLog, sizeof(GCrashLog) ) && GCrashLog[0] )
		AddVectoredExceptionHandler( 1, CrashHandler );

	GStockBase = (unsigned char*)GetModuleHandleA( "GlmStock.dll" );
	if( !GStockBase )
		GStockBase = (unsigned char*)LoadLibraryA( "GlmStock.dll" );
	if( !GStockBase )
	{
		OutputDebugStringA( "GlmLib (hybrid): GlmStock.dll, the stock GlmLib.dll under that name, was not found\n" );
		return;
	}
	char Filter[1024];
	unsigned long Len = GetEnvironmentVariableA( "GLM_HOOKS", Filter, sizeof(Filter) );
	if( Len==0 || Len>=sizeof(Filter) )
		Filter[0] = 0;

	// GLM_HOOKS_LIST=<file>: every hook's stock address and name are written to the file (one per line).
	// GLM_HOOKS_FILE=<file>: only the hooks whose stock addresses the file lists (hex, one per line) are installed;
	// GLM_HOOKS is then not used. (For bisecting by address: analysis/glmlib/work/bisect.)
	char Path[512];
	Len = GetEnvironmentVariableA( "GLM_HOOKS_LIST", Path, sizeof(Path) );
	if( Len && Len<sizeof(Path) )
	{
		void* File = CreateFileA( Path, 0x40000000 /*GENERIC_WRITE*/, 0, 0, 2 /*CREATE_ALWAYS*/, 0x80, 0 );
		if( File!=(void*)-1 )
		{
			for( FGlmHook* Hook = GHooks; Hook; Hook = Hook->Next )
			{
				char Line[600];
				int n = 0;
				const char* Hex = "0123456789abcdef";
				Line[n++]='0'; Line[n++]='x';
				for( int b=28; b>=0; b-=4 )
					Line[n++] = Hex[(Hook->StockAddress>>b)&15];
				Line[n++] = ' ';
				for( const char* c = Hook->Name; *c && n<590; c++ )
					Line[n++] = *c;
				Line[n++] = '\n';
				unsigned long Written = 0;
				WriteFile( File, Line, n, &Written, 0 );
			}
			CloseHandle( File );
		}
	}
	static unsigned long Selected[8192];
	int NumSelected = -1;
	Len = GetEnvironmentVariableA( "GLM_HOOKS_FILE", Path, sizeof(Path) );
	if( Len && Len<sizeof(Path) )
	{
		void* File = CreateFileA( Path, 0x80000000 /*GENERIC_READ*/, 1, 0, 3 /*OPEN_EXISTING*/, 0x80, 0 );
		NumSelected = 0;
		if( File!=(void*)-1 )
		{
			static char Text[8192*12];
			unsigned long Read = 0;
			ReadFile( File, Text, sizeof(Text)-1, &Read, 0 );
			CloseHandle( File );
			Text[Read] = 0;
			unsigned long Value = 0;
			bool Any = false;
			for( char* c = Text; ; c++ )
			{
				int d = (*c>='0'&&*c<='9') ? *c-'0' : (*c>='a'&&*c<='f') ? *c-'a'+10 : (*c>='A'&&*c<='F') ? *c-'A'+10 : -1;
				if( *c=='x' && Value==0 )
					continue;
				if( d>=0 )
				{
					Value = Value*16 + d; Any = true;
				}
				else
				{
					if( Any && NumSelected<8192 )
						Selected[NumSelected++] = Value;
					Value = 0; Any = false;
					if( !*c )
						break;
					// (the rest of the line, a name, is skipped)
					while( *c && *c!='\n' )
						c++;
					if( !*c )
						break;
				}
			}
		}
	}
	for( FGlmHook* Hook = GHooks; Hook; Hook = Hook->Next )
	{
		if( Hook->StockAddress<STOCK_IMAGE_BASE+0x1000 || Hook->StockAddress>=STOCK_CODE_END || !Hook->Ours )
			continue;
		if( NumSelected>=0 )
		{
			bool Found = false;
			for( int i=0; i<NumSelected && !Found; i++ )
				Found = Selected[i]==Hook->StockAddress;
			if( !Found )
				continue;
		}
		else if( !Wanted(Hook->Name,Filter) )
			continue;
		// jmp rel32. (The stock functions start on 16-byte boundaries, so five bytes are theirs to overwrite.)
		unsigned char* At = (unsigned char*)GlmStock( Hook->StockAddress );
		unsigned long Old = 0;
		if( VirtualProtect( At, 5, 0x40 /*PAGE_EXECUTE_READWRITE*/, &Old ) )
		{
			At[0] = 0xE9;
			*(int*)(At+1) = (int)((unsigned char*)Hook->Ours - (At+5));
			VirtualProtect( At, 5, Old, &Old );
			FlushInstructionCache( GetCurrentProcess(), At, 5 );
		}
	}
}

} // namespace GLM

extern "C" int __stdcall DllMain( void* Instance, unsigned long Reason, void* Reserved )
{
	if( Reason==1 /*DLL_PROCESS_ATTACH*/ )
		GLM::InstallHooks();
	return 1;
}

#else

// (Stock 0x10001020, exported as _DllMain@12: the module is the library's, LIB_GetLibraryHandle. The variable is
// GlmCore.cpp's: the same GLM_VAR is the same inline function, so the same static.)
namespace GLM { GLM_VAR( void*, GLibraryHandle, 0x10276268 ) }
extern "C" int __stdcall DllMain( void* Instance, unsigned long Reason, void* Reserved )
{
	GLM::GLibraryHandle() = Instance;
	return 1;
}

#endif

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
