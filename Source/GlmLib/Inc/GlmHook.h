/*=============================================================================
	GlmHook.h: putting our functions in place of the stock GlmLib.dll's, one
	by one (the hybrid build, see GlmLib.h).

	After the definition of a function that is written from the stock code,
	name the stock function it replaces by its address in the stock DLL (as
	the decompile dump and CLASSES.md give it, image base 0x10000000):

		void RGemModel::StaticClassInit() { ... }
		GLM_HOOK( 0x100cb9f0, RGemModel::StaticClassInit )

	GLM_HOOK takes a free function, a static member or a non-virtual member.
	The address of a virtual member cannot be taken in C++ (it gives a thunk
	that calls through the table), so a virtual member is named by the name
	the linker knows it by (for an exported function, the stock export name;
	otherwise what llvm-nm shows for our object file):

		GLM_HOOK_SYM( 0x100cbb30, "?GemObjInitAttributes@RGemModel@GLM@@UAEXXZ" )

	Stock code and data that have no exported name are reached by address:

		typedef int (__cdecl *FStockHash)( const char* );
		int Hash = ((FStockHash)GlmStock(0x10071d50))( Name );
		RClass*& sClass = GlmStockData<RClass*>( 0x102b6f78 );

	At run time the environment variable GLM_HOOKS chooses what is put in
	place, to find the function that breaks the game: not set, every hook;
	"0", none (the stock DLL alone); otherwise a comma-separated list of
	pieces of names, and only the hooks whose name contains one are used
	(a piece starting with "-" leaves those out instead).
=============================================================================*/

#ifndef _INC_GLMHOOK
#define _INC_GLMHOOK

namespace GLM
{

#if GLM_HYBRID

struct FGlmHook
{
	unsigned long	StockAddress;
	void*			Ours;
	const char*		Name;
	FGlmHook*		Next;
	FGlmHook( unsigned long InStockAddress, void* InOurs, const char* InName );
};

// The address of a function of any kind (member functions of classes with one base are one pointer).
template<class F> inline void* GlmFunctionAddress( F Function )
{
	union { F Function; void* Address; } U;
	U.Address = 0;
	U.Function = Function;
	return U.Address;
}

// Where something of the stock DLL is, given its address in the stock image (base 0x10000000).
void* GlmStock( unsigned long StockAddress );
template<class T> inline T& GlmStockData( unsigned long StockAddress )
{
	return *(T*)GlmStock( StockAddress );
}

#define GLM_HOOK(address,function) \
	static GLM::FGlmHook GlmHook_##address( address, GLM::GlmFunctionAddress(&function), #function );
#define GLM_HOOK_SYM(address,symbol) \
	extern "C" char GlmHookSym_##address __asm__(symbol); \
	static GLM::FGlmHook GlmHook_##address( address, &GlmHookSym_##address, symbol );

#else

#define GLM_HOOK(address,function)
#define GLM_HOOK_SYM(address,symbol)

#endif

} // namespace GLM

#endif
