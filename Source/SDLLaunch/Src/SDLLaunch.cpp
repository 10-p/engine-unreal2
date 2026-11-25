/*=============================================================================
	SDLLaunch.cpp: the game on SDL2 (unreal2-bin): Launch.cpp's role where
	there is no Win32, the engine's startup and main loop over SDL2Drv,
	OpenGLDrv and ALAudio.

	For the retail Unreal II (U2_RETAIL) it does what the Windows launcher of
	the wine build does (Source/Launch/Src/LaunchRetail.cpp): -FLUSHLOG, the
	test run of UnLaunchTest.h with its seed before the first map, no Window.dll.
	On top, as engine-ut2004's SDLLaunch: the Windows devices the game's inis
	name are replaced by this build's (WinDrv -> SDL2Drv, D3DDrv -> OpenGLDrv;
	-NoReplaceViewport, -NoReplaceRenderDevice keep them), and
	-ini:<File>:[<Section>]:<Key>=<Value> sets an ini value for the run.

	The program is named after the game: unreal2-bin reads Unreal2.ini and
	writes Unreal2.log in its folder (System), as Unreal2.exe does
	(tools/test/scenario.py watches <stem>.log).
=============================================================================*/

#include <time.h>	// before the engine headers: UnFile.h's clock(Timer) macro
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <locale.h>
#if U2_RETAIL && defined(__i386__) && !defined(__SSE2_MATH__)
#include <fpu_control.h>
#endif

#include "Engine.h"
#include "UnRender.h"
#include "UnNet.h"
#include "UnLaunchTest.h"

/*-----------------------------------------------------------------------------
	Global variables.
-----------------------------------------------------------------------------*/

extern "C" {TCHAR GPackage[64]=TEXT("SDLLaunch");}

// Memory allocator: the C heap, which static initialisers already use before appInit.
#include "FMallocAnsi.h"
FMallocAnsi Malloc;

// Log file. With -FLUSHLOG every line reaches the file at once, so a crash leaves the whole log behind and a test
// script sees each line when it is logged (LaunchRetail.cpp's).
#include "FOutputDeviceFile.h"
static UBOOL GFlushLog = 0;
class FOutputDeviceFileFlushed : public FOutputDeviceFile
{
public:
	void Serialize( const TCHAR* Data, enum EName Event )
	{
		FOutputDeviceFile::Serialize( Data, Event );
		if( GFlushLog && LogAr )
			LogAr->Flush();
	}
};
FOutputDeviceFileFlushed Log;

// Error handler.
#include "FOutputDeviceAnsiError.h"
FOutputDeviceAnsiError Error;

// Feedback.
#include "FFeedbackContextAnsi.h"
FFeedbackContextAnsi Warn;

// File manager.
#include "FFileManagerLinux.h"
FFileManagerLinux FileManager;

// Config.
#include "FConfigCacheIni.h"

static FLaunchTestRun GTestRun;

/*-----------------------------------------------------------------------------
	The command line's ini values and the device replacement.
-----------------------------------------------------------------------------*/

//
// Every -ini:<File>:[<Section>]:<Key>=<Value> of the command line (engine-ut2004's appApplyIniOverrides, here so
// that Core keeps the stock exports): <File> is a file name or the config cache's generic System or User. Applied
// right after appInit, before any class reads its configuration.
//
static void ApplyIniOverrides()
{
	guard(ApplyIniOverrides);
	const TCHAR* Stream = appCmdLine();
	TCHAR Token[1024];
	while( ParseToken( Stream, Token, ARRAY_COUNT(Token), 0 ) )
	{
		if( appStrnicmp( Token, TEXT("-ini:"), 5 )!=0 )
			continue;
		TCHAR* File = Token + 5;
		TCHAR* Open = appStrstr( File, TEXT(":[") );
		if( !Open )
			continue;
		TCHAR* Section = Open + 2;
		TCHAR* Close = appStrstr( Section, TEXT("]:") );
		if( !Close )
			continue;
		TCHAR* Key = Close + 2;
		TCHAR* Eq = appStrstr( Key, TEXT("=") );
		if( !Eq || Eq==Key )
			continue;
		TCHAR* Value = Eq + 1;
		*Open = 0; *Close = 0; *Eq = 0;
		if( !*File || !*Section )
			continue;
		GConfig->SetString( Section, Key, Value, File );
		debugf( NAME_Init, TEXT("Ini override: [%s] %s=%s (%s)"), Section, Key, Value, File );
	}
	unguard;
}

#if U2_RETAIL
//
// Whether an ini's device names a package only the Windows game has.
//
static UBOOL IsWindowsDevice( const TCHAR* Device, const TCHAR* Package )
{
	INT Len = appStrlen( Package );
	return appStrnicmp( Device, Package, Len )==0 && Device[Len]=='.';
}

//
// The retail inis name Windows devices ([Engine.Engine] ViewportManager=WinDrv.WindowsClient,
// RenderDevice=D3DDrv.D3DRenderDevice, ...): this build's take their place, and the client's settings of
// [WinDrv.WindowsClient] carry over to [SDL2Drv.SDL2Client] where that section does not set them.
// (ALAudio.ALAudioSubsystem is this build's too.)
//
static void ReplaceWindowsDevices()
{
	guard(ReplaceWindowsDevices);

	if( !ParseParam(appCmdLine(),TEXT("NoReplaceViewport")) )
	{
		FString Viewport = GConfig->GetStr( TEXT("Engine.Engine"), TEXT("ViewportManager"), TEXT("System") );
		if( IsWindowsDevice( *Viewport, TEXT("WinDrv") ) )
		{
			debugf( NAME_Init, TEXT("ViewportManager=%s is not in this build -> SDL2Drv.SDL2Client"), *Viewport );
			GConfig->SetString( TEXT("Engine.Engine"), TEXT("ViewportManager"), TEXT("SDL2Drv.SDL2Client"), TEXT("System") );

			TMultiMap<FString,FString>* WinSection = GConfig->GetSectionPrivate( TEXT("WinDrv.WindowsClient"), 0, 1, TEXT("System") );
			if( WinSection )
			{
				INT Copied = 0;
				for( TMultiMap<FString,FString>::TIterator It(*WinSection); It; ++It )
				{
					FString Existing;
					if( !GConfig->GetString( TEXT("SDL2Drv.SDL2Client"), *It.Key(), Existing, TEXT("System") ) )
					{
						GConfig->SetString( TEXT("SDL2Drv.SDL2Client"), *It.Key(), *It.Value(), TEXT("System") );
						Copied++;
					}
				}
				if( Copied )
					debugf( NAME_Init, TEXT("[WinDrv.WindowsClient] -> [SDL2Drv.SDL2Client]: %i settings"), Copied );
			}
		}
	}

	if( !ParseParam(appCmdLine(),TEXT("NoReplaceRenderDevice")) )
	{
		static const TCHAR* const Keys[] = { TEXT("RenderDevice"), TEXT("GameRenderDevice"), TEXT("WindowedRenderDevice") };
#if defined(__ANDROID__)
		// OpenGL ES through gl4es: the GL device's GLES binding, in place of Direct3D and of the desktop GL device.
		static const TCHAR* const NativeDevice = TEXT("GL4ESDrv.GL4ESRenderDevice");
#else
		static const TCHAR* const NativeDevice = TEXT("OpenGLDrv.OpenGLRenderDevice");
#endif
		for( INT i=0; i<ARRAY_COUNT(Keys); i++ )
		{
			FString Device = GConfig->GetStr( TEXT("Engine.Engine"), Keys[i], TEXT("System") );
			UBOOL Replace = IsWindowsDevice( *Device, TEXT("D3DDrv") );
#if defined(__ANDROID__)
			Replace = Replace || IsWindowsDevice( *Device, TEXT("OpenGLDrv") );
#endif
			if( Replace )
			{
				debugf( NAME_Init, TEXT("%s=%s is not in this build -> %s"), Keys[i], *Device, NativeDevice );
				GConfig->SetString( TEXT("Engine.Engine"), Keys[i], NativeDevice, TEXT("System") );
			}
		}
	}

	unguard;
}
#endif

/*-----------------------------------------------------------------------------
	Engine startup (UnEngineWin.h's InitEngine without its Win32 dialogs).
-----------------------------------------------------------------------------*/

static UEngine* InitEngine()
{
	guard(InitEngine);
	DOUBLE LoadTime = appSeconds();

#if !U2_RETAIL	// (XMP's launcher; the retail Unreal2.exe has neither)
	// A console command from the command line, then exit.
	FString Command;
	if( Parse(appCmdLine(),TEXT("consolecommand="), Command) )
	{
		debugf(TEXT("Executing console command %s"),*Command);
		if( GExec )
			GExec->Exec( *Command, *GLog );
		return NULL;
	}

	// Create is-running semaphore file.
	FArchive* Ar = GFileManager->CreateFileWriter(TEXT("Running.ini"),0);
	if( Ar )
		delete Ar;
#endif

#if U2_RETAIL
	ReplaceWindowsDevices();
#endif

	// Update first-run.
	INT FirstRun=0;
	GConfig->GetInt( TEXT("FirstRun"), TEXT("FirstRun"), FirstRun );
	if( FirstRun<ENGINE_VERSION )
		FirstRun = ENGINE_VERSION;
	GConfig->SetInt( TEXT("FirstRun"), TEXT("FirstRun"), FirstRun );

	// Create the global engine object.
	UClass* EngineClass = UObject::StaticLoadClass( UGameEngine::StaticClass(), NULL, TEXT("ini:Engine.Engine.GameEngine"), NULL, LOAD_NoFail, NULL );
	UEngine* Engine = ConstructObject<UEngine>( EngineClass );
	Engine->Init();
	debugf( TEXT("Startup time: %f seconds"), appSeconds()-LoadTime );

	return Engine;
	unguard;
}

/*-----------------------------------------------------------------------------
	Main loop (UnEngineWin.h's CMainLoop without its message pump: SDL2Drv
	reads SDL's events in the viewport's input update).
-----------------------------------------------------------------------------*/

static void MainLoop( UEngine* Engine )
{
	guard(MainLoop);
	check(Engine);

	GIsRunning = 1;
	DOUBLE	OldTime			= appSeconds();
	DOUBLE	SecondStartTime	= OldTime;
	INT		TickCount		= 0;
#if !U2_RETAIL
	DWORD	LastFrameCycles	= appCycles();

	// Benchmarking: fixed ticks, as the Windows loop (it writes no result files here).
	if( GIsBenchmarking )
		appRandInit( 0 );
#else
	// The test run starts here, as in LaunchRetail.cpp: the engine's own startup seeds the random numbers again.
	GTestRun.Init();
#endif

	while( GIsRunning && !GIsRequestingExit )
	{
#if !U2_RETAIL
		// Clear stats (will also update old stats).
		GStats.Clear();
#endif

		// Update the world.
		guard(UpdateWorld);
		DOUBLE	NewTime		= appSeconds();
#if U2_RETAIL
		FLOAT	DeltaTime	= GTestRun.DeltaTime( NewTime - OldTime );
		GTestRun.PreTick( Engine );
#else
		FLOAT	DeltaTime	= GIsBenchmarking ? 1.f/30.f : GTestRun.DeltaTime( NewTime - OldTime );
#endif
		Engine->Tick( DeltaTime );
		GTestRun.Tick( Engine );
		TickCount++;
		OldTime = NewTime;
		if( OldTime > SecondStartTime + 1 )
		{
			Engine->CurrentTickRate = (FLOAT)TickCount / (OldTime - SecondStartTime);
#if U2_RETAIL
			// -LOGTICKRATE: the ticks per second of each second in the log (test runs on slow software GL).
			static UBOOL LogTickRate = ParseParam( appCmdLine(), TEXT("LOGTICKRATE") );
			static DOUBLE FirstSecond = OldTime;
			if( LogTickRate )
				debugf( TEXT("TickRate: %.1f at %.0f s"), Engine->CurrentTickRate, OldTime - FirstSecond );
#endif
			SecondStartTime = OldTime;
			TickCount = 0;
		}
		unguard;

		// Enforce optional maximum tick rate.
		guard(EnforceTickRate);
		if( !GIsBenchmarking && !GTestRun.Enabled )
		{
			FLOAT MaxTickRate = Engine->GetMaxTickRate();
			if( MaxTickRate>0.0 )
			{
				FLOAT Delta = (1.0/MaxTickRate) - (appSeconds()-OldTime);
				appSleep( Max(0.f,Delta) );
			}
		}
		unguard;

#if !U2_RETAIL	// (the retail engine's statistics are UEngine::Stats; the retail launcher sets none)
		GStats.DWORDStats( GEngineStats.STATS_Frame_TotalCycles ) = appCycles() - LastFrameCycles;
		GStats.DWORDStats( GEngineStats.STATS_Game_ScriptCycles ) = GScriptCycles;
		GScriptCycles = 0;
		LastFrameCycles = appCycles();
#endif
	}
	GIsRunning = 0;

	unguard;
}

/*-----------------------------------------------------------------------------
	Main.
-----------------------------------------------------------------------------*/

int main( int argc, char* argv[] )
{
	INT ErrorLevel = 0;
	GIsStarted     = 1;

#if U2_RETAIL && defined(__i386__) && !defined(__SSE2_MATH__)
	// The x87 as Windows sets it for a process, and so as the stock game computes: 53-bit precision, round to
	// nearest, every exception masked (0x27f; its Direct3D device keeps it, D3DCREATE_FPU_PRESERVE). Linux starts
	// at 64 bits. Threads made later inherit it.
	{
		fpu_control_t Cw = 0x27f;
		_FPU_SETCW( Cw );
	}
#endif

	// The program's name without its extension or "-bin": the ini and log names (appPackage).
	{
		const char* Base = argv[0];
		for( const char* P=argv[0]; *P; P++ )
			if( *P=='/' || *P=='\\' )
				Base = P+1;
		strncpy( GModule, Base, sizeof(GModule)-1 );
		char* Dash = strrchr( GModule, '-' );	// unreal2-bin
		if( Dash && !strcmp( Dash, "-bin" ) )
			*Dash = 0;
		char* Dot = strrchr( GModule, '.' );
		if( Dot )
			*Dot = 0;
#if U2_RETAIL
		// The game's own spelling, as Unreal2.exe has it: Unreal2.ini, Unreal2.log, the files the game ships.
		if( !strcasecmp( GModule, "unreal2" ) )
			strcpy( GModule, "Unreal2" );
#endif
	}
	appStrcpy( GPackage, appPackage() );

	// The decimal point stays a point whatever the user's locale: the inis and the script text are parsed with it.
	setlocale( LC_ALL, "C" );

	try
	{
		GIsGuarded = 1;

		// The arguments as one command line.
		TCHAR CmdLine[4096] = TEXT("");
		for( INT i=1; i<argc; i++ )
		{
			if( i>1 )
				appStrcat( CmdLine, TEXT(" ") );
			if( appStrlen(CmdLine) + strlen(argv[i]) + 2 < ARRAY_COUNT(CmdLine) )
				appStrcat( CmdLine, ANSI_TO_TCHAR(argv[i]) );
		}
		GFlushLog = appStrfind( CmdLine, TEXT("FLUSHLOG") ) != NULL;

		// Init core.
		GIsClient = 1;
		appInit( GPackage, CmdLine, &Malloc, &Log, &Error, &Warn, &FileManager, FConfigCacheIni::Factory, 1 );
		ApplyIniOverrides();

#if U2_RETAIL
		// A test run (UnLaunchTest.h) starts the random numbers from the fixed seed before the first map loads
		// as well (appInit seeds them from the clock), so the actors a map sets up at random are the same in
		// every run; the main loop seeds again at its first tick. (LaunchRetail.cpp's.)
		if( ParseParam(appCmdLine(),TEXT("TESTRUN")) )
			appRandInit( 0 );
#endif

		// Init mode.
		GIsServer		= 1;
		GIsClient		= !ParseParam(appCmdLine(),TEXT("SERVER"));
		GIsEditor		= 0;
		GIsScriptable	= 1;
		GLazyLoad		= !GIsClient || ParseParam(appCmdLine(),TEXT("LAZY"));

#if !U2_RETAIL
		// Benchmarking.
		GIsBenchmarking	= ParseParam(appCmdLine(),TEXT("BENCHMARK"));
		if( GIsBenchmarking )
		{
			GConfig->Detach( GIni );
			GConfig->Detach( GUserIni );
		}
#endif

		// Init engine.
		UEngine* Engine = InitEngine();
		if( Engine )
		{
			// Optionally Exec an exec file.
			FString Temp;
			if( Parse(appCmdLine(), TEXT("EXEC="), Temp) )
			{
				Temp = FString(TEXT("exec ")) + Temp;
				if( Engine->Client && Engine->Client->Viewports.Num() && Engine->Client->Viewports(0) )
					Engine->Client->Viewports(0)->Exec( *Temp, *GLog );
			}

#if !U2_RETAIL
			// The test run starts here, as in the Windows loop: the engine's own startup seeds the random number
			// generator from the clock.
			GTestRun.Init();
#endif

			// Start main engine loop.
			if( !GIsRequestingExit )
				MainLoop( Engine );
		}

		// Clean shutdown.
#if !U2_RETAIL
		GFileManager->Delete(TEXT("Running.ini"),0,0);
#endif
		appPreExit();
		GIsGuarded = 0;
	}
	catch( ... )
	{
		// Crashed.
		ErrorLevel = 1;
		GIsGuarded = 0;
		Error.HandleError();
	}

	// Final shut down.
	appExit();
	GIsStarted = 0;
	return ErrorLevel;
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
