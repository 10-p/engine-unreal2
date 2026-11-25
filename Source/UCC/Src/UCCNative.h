/*=============================================================================
	UCCNative.h: what the native ucc-bin (one static program, not Windows) adds to UCC.cpp: the retail game's
	"ucc verifyclasses", "ucc nativedump" by symbol names, and the Windows client of the game's inis replaced
	by SDL2Drv's for the commandlets. Included once by UCC.cpp, before its commandlets; in every other build
	(the wine build's UCC.exe above all) it is empty, and UCC.cpp kept its line numbers, which its verify()
	compiles in.
=============================================================================*/

#if __STATIC_LINK && !defined(_MSC_VER)

#include <dlfcn.h>
#include <cxxabi.h>
#include "U2AI.h"		// (verifyclasses: the classes of every package with generated headers)
#include "U2Dialog.h"

/*-----------------------------------------------------------------------------
	The client named by the inis.
-----------------------------------------------------------------------------*/

// The retail inis name the Windows client ([Engine.Engine] ViewportManager=WinDrv.WindowsClient), and
// commandlets that load content ask it for its settings (UClient::GetDefaultSettings: the particle systems read
// their detail settings from it while they load). As the native launcher does (SDLLaunch.cpp,
// ReplaceWindowsDevices): SDL2Drv.SDL2Client in its place, and the settings of [WinDrv.WindowsClient] that
// [SDL2Drv.SDL2Client] lacks copied there. -NoReplaceViewport keeps the ini's.
static void UCCReplaceWindowsViewport()
{
	if( ParseParam(appCmdLine(),TEXT("NoReplaceViewport")) )
		return;
	FString Viewport = GConfig->GetStr( TEXT("Engine.Engine"), TEXT("ViewportManager"), TEXT("System") );
	if( appStrnicmp( *Viewport, TEXT("WinDrv."), 7 )!=0 )
		return;
	debugf( NAME_Init, TEXT("ViewportManager=%s is not in this build -> SDL2Drv.SDL2Client"), *Viewport );
	GConfig->SetString( TEXT("Engine.Engine"), TEXT("ViewportManager"), TEXT("SDL2Drv.SDL2Client"), TEXT("System") );
	TMultiMap<FString,FString>* WinSection = GConfig->GetSectionPrivate( TEXT("WinDrv.WindowsClient"), 0, 1, TEXT("System") );
	if( WinSection )
	{
		for( TMultiMap<FString,FString>::TIterator It(*WinSection); It; ++It )
		{
			FString Existing;
			if( !GConfig->GetString( TEXT("SDL2Drv.SDL2Client"), *It.Key(), Existing, TEXT("System") ) )
				GConfig->SetString( TEXT("SDL2Drv.SDL2Client"), *It.Key(), *It.Value(), TEXT("System") );
		}
	}
}
#define UCC_NATIVE_STARTUP() UCCReplaceWindowsViewport()

/*-----------------------------------------------------------------------------
	ucc verifyclasses (the retail game).
-----------------------------------------------------------------------------*/

static void UCCNativeWriteLine( FArchive* Ar, const FString& Line )
{
	for( INT i=0; i<Line.Len(); i++ )
	{
		ANSICHAR Ch = (ANSICHAR)(*Line)[i];
		Ar->Serialize( &Ch, 1 );
	}
	ANSICHAR Nl = '\n';
	Ar->Serialize( &Nl, 1 );
}

// The checks of the lists tools/dev/verify-lists.py writes from the generated class headers (UCCVerifyRetail.h, in
// the build folder): a class's sizeof against its linked script size, a member's offset against its script
// variable's, a bitfield's word and bit against its bool variable's (found by setting it in a cleared buffer).
static INT GVerifyChecked, GVerifyBad;
static UProperty* VerifyFindProperty( UClass* Class, const TCHAR* Name )
{
	for( TFieldIterator<UProperty> It(Class); It; ++It )
		if( appStricmp( It->GetName(), Name )==0 )
			return *It;
	return NULL;
}
static void VerifyMismatch( const TCHAR* Class, const TCHAR* Member, INT Script, INT Cpp, const TCHAR* What )
{
	debugf( TEXT("VERIFY: Class %s Member %s problem (%s): Script=%i C++=%i"), Class, Member, What, Script, Cpp );
	GVerifyBad++;
}
#define VERIFY_RETAIL_SIZE(Cls) \
	{ GVerifyChecked++; if( (INT)sizeof(Cls)!=Cls::StaticClass()->GetPropertiesSize() ) \
		VerifyMismatch( TEXT(#Cls), TEXT("-"), Cls::StaticClass()->GetPropertiesSize(), (INT)sizeof(Cls), TEXT("size") ); }
#define VERIFY_RETAIL_OFFSET(Cls,Member) \
	{ GVerifyChecked++; UProperty* P = VerifyFindProperty( Cls::StaticClass(), TEXT(#Member) ); \
	  if( !P ) VerifyMismatch( TEXT(#Cls), TEXT(#Member), -1, (INT)STRUCT_OFFSET(Cls,Member), TEXT("no script variable") ); \
	  else if( P->Offset!=(INT)STRUCT_OFFSET(Cls,Member) ) VerifyMismatch( TEXT(#Cls), TEXT(#Member), P->Offset, (INT)STRUCT_OFFSET(Cls,Member), TEXT("offset") ); }
#define VERIFY_RETAIL_BOOL(Cls,Member) \
	{ GVerifyChecked++; UBoolProperty* P = Cast<UBoolProperty>( VerifyFindProperty( Cls::StaticClass(), TEXT(#Member) ) ); \
	  DWORD* Words = (DWORD*)appMalloc( sizeof(Cls), TEXT("VerifyBool") ); appMemzero( Words, sizeof(Cls) ); \
	  ((Cls*)Words)->Member = 1; INT Word = 0; \
	  while( Word<(INT)(sizeof(Cls)/4) && !Words[Word] ) Word++; \
	  if( !P ) VerifyMismatch( TEXT(#Cls), TEXT(#Member), -1, Word*4, TEXT("no script bool") ); \
	  else if( P->Offset!=Word*4 ) VerifyMismatch( TEXT(#Cls), TEXT(#Member), P->Offset, Word*4, TEXT("bool offset") ); \
	  else if( P->BitMask!=Words[Word] ) VerifyMismatch( TEXT(#Cls), TEXT(#Member), P->BitMask, Words[Word], TEXT("bool bit") ); \
	  appFree( Words ); }

// DUMP=<file>: the linked layout of every class, script struct and function (its parameters) in the format of
// engine-uc2's verifyclasses dump, which tools/dev/layout-check.py compares with the DWARF of this program:
// "S <class|struct|function> <path> <size> 0", then "P <name> <offset> <element size> <array size> <kind>
// <bool mask> <element size of a dynamic array's element> 0" per variable of its own.
static void UCCDumpScriptLayouts( const TCHAR* DumpFile )
{
	FArchive* Out = GFileManager->CreateFileWriter( DumpFile );
	if( !Out )
		return;
	for( TObjectIterator<UStruct> It; It; ++It )
	{
		const TCHAR* Kind = It->GetClass()==UClass::StaticClass() ? TEXT("class") : It->GetClass()==UStruct::StaticClass() ? TEXT("struct")
			: It->GetClass()==UFunction::StaticClass() ? TEXT("function") : NULL;
		if( !Kind )
			continue;
		FString Path = It->GetPathName();
		UCCNativeWriteLine( Out, FString::Printf( TEXT("S %s %s %i 0"), Kind, *Path, It->GetPropertiesSize() ) );
		for( TFieldIterator<UProperty> P(*It); P; ++P )
		{
			if( P.GetStruct()!=*It )
				continue;
			UArrayProperty* A = Cast<UArrayProperty>(*P);
			UBoolProperty*  B = Cast<UBoolProperty>(*P);
			UCCNativeWriteLine( Out, FString::Printf( TEXT("P %s %i %i %i %s %i %i 0"), P->GetName(), P->Offset, P->ElementSize, P->ArrayDim,
				P->GetClass()->GetName(), B ? (INT)B->BitMask : 0, A && A->Inner ? A->Inner->ElementSize : 0 ) );
		}
	}
	delete Out;
	debugf( TEXT("VERIFY: layout dump written to %s"), DumpFile );
}

// The retail class headers are written by the retail game's own exporter, which gives them no member lists for
// VERIFY_CLASS_SIZES. So: every package of the game is loaded (those tools/msvcabi/retail-dump.sh dumps the retail
// layout from, but the Editor's, whose C++ this program does not have); the lists of verify-lists.py are checked;
// every native class is listed that has no C++ class here (the game would stop on it, "Can't bind to native
// class"; ucc runs as the editor, which skips them); DUMP=<file> writes the layouts for tools/dev/layout-check.py,
// which compares them with the program's DWARF (script structs, event parameters, hand-written headers too).
// Returns success: no mismatch.
static UBOOL VerifyRetailClasses()
{
	static const TCHAR* Packages[] = { TEXT("Engine"), TEXT("Fire"), TEXT("IpDrv"), TEXT("UWeb"), TEXT("Legend"), TEXT("ParticleSystems"),
		TEXT("UI"), TEXT("U2"), TEXT("Golem"), TEXT("U2Dialog"), TEXT("U2AI"), TEXT("U2AIOld"), TEXT("U2Weapons"), TEXT("U2Pawns"),
		TEXT("U2Vehicles"), TEXT("U2Decorations"), TEXT("Environment") };
	for( INT i=0; i<ARRAY_COUNT(Packages); i++ )
	{
		debugf( TEXT("VERIFY: loading package %s"), Packages[i] );
		UObject::LoadPackage( NULL, Packages[i], LOAD_NoFail );
	}
	GVerifyChecked = GVerifyBad = 0;
	#include "UCCVerifyRetail.h"
	debugf( TEXT("VERIFY: %i class sizes, member offsets and bits checked, %i mismatches"), GVerifyChecked, GVerifyBad );
	INT Native = 0, WithoutCpp = 0;
	for( TObjectIterator<UClass> It; It; ++It )
	{
		if( !(It->GetFlags() & RF_Native) )
			continue;
		Native++;
		// A class with C++ has its static class pointer in the program (IMPLEMENT_CLASS, static link:
		// UClass* AActor::PrivateStaticClass, Itanium name _ZN6AActor18PrivateStaticClassE). Either prefix: Legend
		// named some Object classes' C++ with an A (AMeshEditProps).
		ANSICHAR Symbol[2][256];
		FString Name = It->GetName();
		snprintf( Symbol[0], sizeof(Symbol[0]), "_ZN%dA%s18PrivateStaticClassE", Name.Len()+1, appToAnsi(*Name) );
		snprintf( Symbol[1], sizeof(Symbol[1]), "_ZN%dU%s18PrivateStaticClassE", Name.Len()+1, appToAnsi(*Name) );
		if( !dlsym( RTLD_DEFAULT, Symbol[0] ) && !dlsym( RTLD_DEFAULT, Symbol[1] ) )
		{
			debugf( TEXT("VERIFY: native class %s has no C++ class in this program"), It->GetPathName() );
			WithoutCpp++;
		}
	}
	debugf( TEXT("VERIFY: %i native classes, %i without C++ here"), Native, WithoutCpp );
	FString DumpFile;
	if( Parse( appCmdLine(), TEXT("DUMP="), DumpFile ) )
		UCCDumpScriptLayouts( *DumpFile );
	debugf( TEXT("VERIFY: %s"), GVerifyBad ? TEXT("C++ / script class layout MISMATCH") : TEXT("all native class layouts match") );
	return GVerifyBad==0;
}
/*-----------------------------------------------------------------------------
	ucc nativedump, by name.
-----------------------------------------------------------------------------*/

// "ucc nativedump <out file> [<package>...]" natively: the function behind every number of the script machine as
// "<number> <program> <function>", named from the program's own dynamic symbols (it is linked -export-dynamic)
// and demangled without its parameters, as tools/re/natives.py names the Windows dump's offsets from the DLLs'
// exports ("UObject::execUndefined"); natives.py --compare reads either kind. "?+<offset>" where no symbol starts
// at the address.
#define U2_UCC_NATIVEDUMP 1
static INT NativeDump( const TCHAR* Parms, FFeedbackContext& Warn )
{
	FString OutName, Package;
	if( !ParseToken(Parms,OutName,0) )
	{
		Warn.Logf( TEXT("Usage: ucc nativedump <out file> [<package>...]") );
		return 1;
	}
	while( ParseToken(Parms,Package,0) )
		UObject::LoadPackage( NULL, *Package, LOAD_NoWarn );
	FArchive* Ar = GFileManager->CreateFileWriter( *OutName );
	if( !Ar )
		return 1;
	INT Count = 0;
	for( INT i=0; i<EX_Max; i++ )
	{
		void* Address = *(void**)&GNatives[i];	// (the Itanium member pointer's first word: the function)
		Dl_info Info;
		FString Name = FString::Printf( TEXT("?+%08X"), (DWORD)(PTRINT)Address );
		const ANSICHAR* Module = "?";
		if( dladdr( Address, &Info ) )
		{
			if( Info.dli_fname )
			{
				Module = Info.dli_fname;
				for( const ANSICHAR* C=Info.dli_fname; *C; C++ )
					if( *C=='/' )
						Module = C+1;
			}
			if( Info.dli_sname && Info.dli_saddr==Address )
			{
				int Status = 0;
				ANSICHAR* Demangled = abi::__cxa_demangle( Info.dli_sname, NULL, NULL, &Status );
				FString Full = appFromAnsi( Demangled && Status==0 ? Demangled : Info.dli_sname );
				free( Demangled );
				INT Paren = Full.InStr( TEXT("(") );
				Name = Paren>=0 ? Full.Left(Paren) : Full;
			}
		}
		UCCNativeWriteLine( Ar, FString::Printf( TEXT("%d %s %s"), i, appFromAnsi(Module), *Name ) );
		Count++;
	}
	delete Ar;
	Warn.Logf( TEXT("%d numbers written to %s"), Count, *OutName );
	return 0;
}

#else

#define UCC_NATIVE_STARTUP()

#endif

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
