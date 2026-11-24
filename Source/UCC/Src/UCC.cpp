/*=============================================================================
	UCC.cpp: Unreal command-line launcher.
	Copyright 1997-1999 Epic Games, Inc. All Rights Reserved.

Revision history:
	* Created by Tim Sweeney.
=============================================================================*/

#if _MSC_VER	// MinGW takes the portable path (FFileManagerUnix, argv)
	#include <windows.h>
#else
	#include <errno.h>
	#include <sys/stat.h>
#endif
#include <malloc.h>
#include <stdio.h>

// Core and Engine
#include "Engine.h"

#if __STATIC_LINK

// Extra stuff for static links for Engine.
//#include "UnCon.h"
#include "UnRender.h"
#include "UnNet.h"

// NullNetDriver static stuff
//#include "NullNetDriver.h"

#if !defined(_MSC_VER)
// The packages whose native class layouts `ucc verifyclasses` checks.
#include "UnIpDrv.h"
#include "Legend.h"
#include "ParticleSystems.h"
#include "UI.h"
#include "U2.h"
#endif

#endif

INT GFilesOpen, GFilesOpened;

/*-----------------------------------------------------------------------------
	Global variables.
-----------------------------------------------------------------------------*/

// General.
#if _MSC_VER
	extern "C" {HINSTANCE hInstance;}
#endif
extern "C" {TCHAR GPackage[64]=TEXT("UCC");}

// Log.
#include "FOutputDeviceFile.h"
FOutputDeviceFile Log;

// Error.
#include "FOutputDeviceAnsiError.h"
FOutputDeviceAnsiError Error;

// Feedback.
#include "FFeedbackContextAnsi.h"
FFeedbackContextAnsi Warn;

// File manager.
#if _MSC_VER
	#include "FFileManagerWindows.h"
	FFileManagerWindows FileManager;
	#include "FMallocAnsi.h"
	FMallocAnsi Malloc;
#elif __LINUX_X86__ || defined(__MINGW32__)
	#include "FFileManagerLinux.h"
	FFileManagerLinux FileManager;
	#include "FMallocAnsi.h"
	FMallocAnsi Malloc;
#else
	#include "FFileManagerAnsi.h"
	FFileManagerAnsi FileManager;
	#include "FMallocAnsi.h"
	FMallocAnsi Malloc;
#endif

// Config.
#include "FConfigCacheIni.h"

/*-----------------------------------------------------------------------------
	Main.
-----------------------------------------------------------------------------*/

// Unreal command-line applet executor.
FString RightPad( FString In, INT Count )
{
	while( In.Len()<Count )
		In += TEXT(" ");
	return In;
}
static INT Compare( FString& A, FString& B )
{
	return appStricmp( *A, *B );
}
void ShowBanner( FOutputDevice& Warn )
{
	Warn.Logf( TEXT("=======================================") );
	Warn.Logf( TEXT("ucc.exe: UnrealOS execution environment") );
	Warn.Logf( TEXT("Copyright 2001 Epic Games Inc") );
	Warn.Logf( TEXT("=======================================") );
	Warn.Logf( TEXT("") );
}

#if __DO_LINUX_MCHECKING__
extern "C"
{
    int mcheck(void *feh);
}
#endif

#if __STATIC_LINK && !defined(_MSC_VER)
// "ucc verifyclasses": compare the script layout of every native class with the C++ layout, using the lists the
// generated class headers carry for the check in UGameEngine::LoadMap. That check only runs once a map has
// loaded, which is too late to diagnose a layout problem that breaks loading itself. Returns the mismatch count
// as seen in the log ("VERIFY: ..." lines).
static UBOOL VerifyNativeClasses()
{
	static const TCHAR* Packages[] = { TEXT("Engine"), TEXT("IpDrv"), TEXT("Legend"), TEXT("ParticleSystems"), TEXT("UI"), TEXT("U2") };
	for( INT i=0; i<ARRAY_COUNT(Packages); i++ )
	{
		debugf( TEXT("VERIFY: loading package %s"), Packages[i] );
		UObject::LoadPackage( NULL, Packages[i], LOAD_NoFail );
	}
	UBOOL Mismatch = false;
	#define VERIFY_CLASS_SIZES
	#define NAMES_ONLY
	#define AUTOGENERATE_NAME(name)
	#define AUTOGENERATE_FUNCTION(cls,idx,name)
	#include "EngineClasses.h"
	#include "IpDrvClasses.h"
	#include "LegendClasses.h"
	#include "ParticleSystemsClasses.h"
	#include "UIClasses.h"
	#include "U2Classes.h"
	#undef AUTOGENERATE_FUNCTION
	#undef AUTOGENERATE_NAME
	#undef NAMES_ONLY
	#undef VERIFY_CLASS_SIZES
	debugf( TEXT("VERIFY: %s"), Mismatch ? TEXT("C++ / script class layout MISMATCH") : TEXT("all native class layouts match") );
	return !Mismatch;
}
#endif

/*-----------------------------------------------------------------------------
	Layout dump.
-----------------------------------------------------------------------------*/

// "ucc layoutdump <out file> <package> [<package>...]": loads the packages and writes where the running DLLs keep
// the data of every class and struct, as the script system knows it: one "C" line per class and one "S" line per
// struct (name, parent, size), each followed by a "P" line per variable of its own (name, kind, offset, element
// size, array size, bit of a bool, what it refers to). Run inside the retail game this is the retail layout, the
// truth our headers have to match; tools/msvcabi/layout.py compares two dumps.
static void LayoutDumpLine( FArchive* Ar, const FString& Line )
{
	for( INT i=0; i<Line.Len(); i++ )
	{
		ANSICHAR Ch = (ANSICHAR)(*Line)[i];
		Ar->Serialize( &Ch, 1 );
	}
	ANSICHAR Nl = '\n';
	Ar->Serialize( &Nl, 1 );
}
static INT LayoutDump( const TCHAR* Parms, FFeedbackContext& Warn )
{
	FString OutName, Package;
	if( !ParseToken(Parms,OutName,0) )
	{
		Warn.Logf( TEXT("Usage: ucc layoutdump <out file> <package> [<package>...]") );
		return 1;
	}
	while( ParseToken(Parms,Package,0) )
		UObject::LoadPackage( NULL, *Package, LOAD_NoWarn );
	FArchive* Ar = GFileManager->CreateFileWriter( *OutName );
	if( !Ar )
	{
		Warn.Logf( TEXT("Cannot write %s"), *OutName );
		return 1;
	}
	INT Count = 0;
	for( TObjectIterator<UStruct> It; It; ++It )
	{
		UStruct* Struct = *It;
		UBOOL IsClass = Struct->GetClass()==UClass::StaticClass();
		if( !IsClass && Struct->GetClass()!=UStruct::StaticClass() )
			continue;
		UStruct* Super = Struct->GetSuperStruct();
		FString StructName = Struct->GetPathName();		// (GetPathName answers in one shared buffer.)
		FString SuperName  = Super ? Super->GetPathName() : TEXT("None");
		LayoutDumpLine( Ar, FString::Printf( TEXT("%s %s %s %d %s"), IsClass ? TEXT("C") : TEXT("S"), *StructName,
			*SuperName, Struct->GetPropertiesSize(), (Struct->GetFlags() & RF_Native) ? TEXT("native") : TEXT("script") ) );
		Count++;
		for( UField* Field=Struct->Children; Field; Field=Field->Next )
		{
			UProperty* Prop = Cast<UProperty>( Field );
			if( !Prop )
				continue;
			DWORD   Bit = 0;
			FString Ref = TEXT("-");
			if( Cast<UBoolProperty>(Prop) )
				Bit = ((UBoolProperty*)Prop)->BitMask;
			else if( Cast<UStructProperty>(Prop) && ((UStructProperty*)Prop)->Struct )
				Ref = ((UStructProperty*)Prop)->Struct->GetPathName();
			else if( Cast<UObjectProperty>(Prop) && ((UObjectProperty*)Prop)->PropertyClass )
				Ref = ((UObjectProperty*)Prop)->PropertyClass->GetPathName();
			else if( Cast<UByteProperty>(Prop) && ((UByteProperty*)Prop)->Enum )
				Ref = ((UByteProperty*)Prop)->Enum->GetPathName();
			else if( Cast<UArrayProperty>(Prop) && ((UArrayProperty*)Prop)->Inner )
				Ref = ((UArrayProperty*)Prop)->Inner->GetClass()->GetName();
			LayoutDumpLine( Ar, FString::Printf( TEXT("P %s %s %d %d %d %08X %s"), Prop->GetName(), Prop->GetClass()->GetName(),
				Prop->Offset, Prop->ElementSize, Prop->ArrayDim, Bit, *Ref ) );
		}
	}
	delete Ar;
	Warn.Logf( TEXT("Layout of %d classes and structs written to %s"), Count, *OutName );
	return 0;
}


int main( int argc, char* argv[] )
{
    #if __LINUX__ || defined(__MINGW32__)
        setbuf(stdout, NULL);
        setbuf(stderr, NULL);
        #if __DO_LINUX_MCHECKING__
            mcheck(NULL);
        #endif
    #endif

	// (The static lookup tables are filled after appInit, with the class registrants; see below.)

	INT ErrorLevel = 0;
	GIsStarted     = 1;
#ifndef _DEBUG
	try
#endif
	{
		GIsGuarded = 1;

		#if !_MSC_VER
		// Set module name.
		strcpy( GModule, "ucc" );
		//!!vogel: pathname might be too long
		//appStrcpy( GModule, argv[0] );
		#endif
		
		// Parse command line.
		TCHAR CmdLine[1024], *CmdLinePtr=CmdLine;
		*CmdLinePtr = 0;
		#if _MSC_VER
			ANSICHAR* Ch = GetCommandLineA();
			while( *Ch && *Ch!=' ' )
				Ch++;
			while( *Ch==' ' )
				Ch++;
			while( *Ch )
				*CmdLinePtr++ = *Ch++;
			*CmdLinePtr++ = 0;
		#else
			for( INT i=2; i<argc; i++ )
			{
				if( i>2 )
					appStrcat( CmdLine, TEXT(" ") );
				appStrcat( CmdLine, ANSI_TO_TCHAR(argv[i]) );
			}
		#endif

		// Init engine core.
		// The game whose ini the commandlets read: Unreal2.ini for the retail game, U2XMP.ini for XMP.
#if U2_RETAIL
		appInit( TEXT("Unreal2"), CmdLine, &Malloc, &Log, &Error, &Warn, &FileManager, FConfigCacheIni::Factory, 1 );
#else
		appInit( TEXT("U2XMP"), CmdLine, &Malloc, &Log, &Error, &Warn, &FileManager, FConfigCacheIni::Factory, 1 ); //!!
#endif

		// Get the ucc stuff going.	
		UObject::SetLanguage(TEXT("int"));
		FString Token = argc>1 ? appFromAnsi(argv[1]) : TEXT("");
		TArray<FRegistryObjectInfo> List;
		UObject::GetRegistryObjects( List, UClass::StaticClass(), UCommandlet::StaticClass(), 0 );
		GIsClient = GIsServer = GIsEditor = GIsScriptable = GIsUCC = 1;
		GLazyLoad = 0;
		UBOOL Help = 0;
		DWORD LoadFlags = LOAD_NoWarn | LOAD_Quiet;
		if( Token==TEXT("") )
		{
			ShowBanner( Warn );
			Warn.Logf( TEXT("Use \"ucc help\" for help") );
		}
#if __STATIC_LINK && !defined(_MSC_VER)
		else if( Token==TEXT("VERIFYCLASSES") )
		{
			UBOOL Ok = VerifyNativeClasses();
			Warn.Logf( TEXT("%s (details: the VERIFY lines in the log)"), Ok ? TEXT("All native class layouts match") : TEXT("Class layout mismatches found") );
			ErrorLevel = Ok ? 0 : 1;
		}
#endif
		else if( Token==TEXT("LAYOUTDUMP") )
		{
			const TCHAR* Tmp = appCmdLine();
			FString Skip;
			ParseToken( Tmp, Skip, 0 );
			if( Skip!=TEXT("LAYOUTDUMP") )
				Tmp = appCmdLine();
			// (As the editor: a native class the DLLs do not have is then no error.)
			ErrorLevel = LayoutDump( Tmp, Warn );
		}
		else if( Token==TEXT("HELP") )
		{
			ShowBanner( Warn );
			verify(UObject::StaticLoadClass( UCommandlet::StaticClass(), NULL, TEXT("Core.Commandlet"), NULL, LOAD_NoFail, NULL )==UCommandlet::StaticClass());
			const TCHAR* Tmp = appCmdLine();
			GIsEditor = 0; // To enable loading localized text.
			if( !ParseToken( Tmp, Token, 0 ) )
			{
				INT i;
				Warn.Logf( TEXT("Usage:") );
				Warn.Logf( TEXT("   ucc <command> <parameters>") );
				Warn.Logf( TEXT("") );
				Warn.Logf( TEXT("Commands for \"ucc\":") );
				TArray<FString> Items;
				for( i=0; i<List.Num(); i++ )
				{
					UClass* Class = UObject::StaticLoadClass( UCommandlet::StaticClass(), NULL, *List(i).Object, NULL, LoadFlags, NULL );
					if( Class )
					{
						UCommandlet* Default = (UCommandlet*)Class->GetDefaultObject();
						new(Items)FString( FString(TEXT("   ucc ")) + RightPad(Default->HelpCmd,21) + TEXT(" ") + Default->HelpOneLiner );
					}
				}
				new(Items)FString( TEXT("   ucc help <command>        Get help on a command") );
				Sort( &Items(0), Items.Num() );
				for( i=0; i<Items.Num(); i++ )
					Warn.Log( Items(i) );
			}
			else
			{
				Help = 1;
				goto Process;
			}
		}
		else
		{
			// Look it up.
			if( Token==TEXT("Make") )
				LoadFlags |= LOAD_DisallowFiles;
		Process:
			UClass* Class = UObject::StaticLoadClass( UCommandlet::StaticClass(), NULL, *Token, NULL, LoadFlags, NULL );
			if( !Class )
				Class = UObject::StaticLoadClass( UCommandlet::StaticClass(), NULL, *(Token+TEXT("Commandlet")), NULL, LoadFlags, NULL );
			if( !Class )
			{
				INT i;
				for( i=0; i<List.Num(); i++ )
				{
					FString Str = List(i).Object;
					while( Str.InStr(TEXT("."))>=0 )
						Str = Str.Mid(Str.InStr(TEXT("."))+1);
					if( Token==Str || Token+TEXT("Commandlet")==Str )
						break;
				}
				if( i<List.Num() )
					Class = UObject::StaticLoadClass( UCommandlet::StaticClass(), NULL, *List(i).Object, NULL, LoadFlags, NULL );
			}
			if( Class )
			{
				UCommandlet* Default = (UCommandlet*)Class->GetDefaultObject();
				if( Help )
				{
					// Get help on it.
					if( Default->HelpUsage!=TEXT("") )
					{
						Warn.Logf( TEXT("Usage:") );
						Warn.Logf( TEXT("   ucc %s"), *Default->HelpUsage );
					}
					if( Default->HelpParm[0]!=TEXT("") )
					{
						Warn.Logf( TEXT("") );
						Warn.Logf( TEXT("Parameters:") );
						for( INT i=0; i<ARRAY_COUNT(Default->HelpParm) && Default->HelpParm[i]!=TEXT(""); i++ )
							Warn.Logf( TEXT("   %s %s"), *RightPad(Default->HelpParm[i],16), *Default->HelpDesc[i] );
					}
					if( Default->HelpWebLink!=TEXT("") )
					{
						Warn.Logf( TEXT("") );
						Warn.Logf( TEXT("For more info, see") );
						Warn.Logf( TEXT("   %s"), *Default->HelpWebLink );
					}
				}
				else
				{
					// Run it.
					if( Default->LogToStdout )
					{
						Warn.AuxOut = GLog;
						GLog        = &Warn;
					}
					if( Default->ShowBanner )
					{
						ShowBanner( Warn );
					}
					debugf( TEXT("Executing %s"), Class->GetFullName() );
					GIsClient = Default->IsClient;
					GIsServer = Default->IsServer;
					GIsEditor = Default->IsEditor;
					GLazyLoad = Default->LazyLoad;
					UCommandlet* Commandlet = ConstructObject<UCommandlet>( Class );
					Commandlet->InitExecution();
					Commandlet->ParseParms( appCmdLine() );
					Commandlet->Main( appCmdLine() );
					if( Commandlet->ShowErrorCount )
					{
                        if ( Warn.ErrorCount == 0 )
#if 1 //NEW (mdf) hack to show # changed header files when build ends					
						{
						    GWarn->Logf( TEXT("Success - %d error(s), %d warning(s), %d update(s)"), Warn.ErrorCount, Warn.WarningCount, GWarn->WarningCount );                        
						}
#else
						    GWarn->Logf( TEXT("Success - %d error(s), %d warning(s)"), Warn.ErrorCount, Warn.WarningCount );                        
#endif
					    else
                        {
#if 1 //NEW (mdf) hack to show # changed header files when build ends					
						    GWarn->Logf( TEXT("Failure - %d error(s), %d warning(s), %d update(s)"), Warn.ErrorCount, Warn.WarningCount, GWarn->WarningCount );
#else
						    GWarn->Logf( TEXT("Failure - %d error(s), %d warning(s)"), Warn.ErrorCount, Warn.WarningCount );
#endif
                            ErrorLevel = 1;
                        }
					}
					if( Default->LogToStdout )
					{
						Warn.AuxOut = NULL;
						GLog        = &Log;
					}
				}
			}
			else
			{
				ShowBanner( Warn );
				Warn.Logf( TEXT("Commandlet %s not found"), *Token );
			}
		}
		appPreExit();
		GIsGuarded = 0;
	}
#ifndef _DEBUG
	catch( ... )
	{
		// Crashed.
		ErrorLevel = 1;
		GIsGuarded = 0;
		Error.HandleError();
	}
#endif
	appExit();
	GIsStarted = 0;
	return ErrorLevel;
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
