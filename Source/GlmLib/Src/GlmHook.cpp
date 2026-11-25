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

static void InstallHooks()
{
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
	for( FGlmHook* Hook = GHooks; Hook; Hook = Hook->Next )
	{
		if( Hook->StockAddress<STOCK_IMAGE_BASE+0x1000 || Hook->StockAddress>=STOCK_CODE_END || !Hook->Ours || !Wanted(Hook->Name,Filter) )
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

extern "C" int __stdcall DllMain( void* Instance, unsigned long Reason, void* Reserved )
{
	return 1;
}

#endif

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
