/*=============================================================================
	SDLLaunch.cpp: the game on SDL2. Launch.cpp's role where there is no Win32:
	the engine's startup and main loop over SDL2Drv, OpenGLDrv and ALAudio.
=============================================================================*/

#include <time.h>	// before the engine headers: UnFile.h's clock(Timer) macro
#include <stdio.h>
#include <string.h>
#include <locale.h>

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

// Log file.
#include "FOutputDeviceFile.h"
FOutputDeviceFile Log;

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
	Engine startup (UnEngineWin.h's InitEngine without its Win32 dialogs).
-----------------------------------------------------------------------------*/

static UEngine* InitEngine()
{
	guard(InitEngine);
	DOUBLE LoadTime = appSeconds();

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
	DWORD	LastFrameCycles	= appCycles();

	// Benchmarking: fixed ticks, as the Windows loop (it writes no result files here).
	if( GIsBenchmarking )
		appRandInit( 0 );

	while( GIsRunning && !GIsRequestingExit )
	{
		// Clear stats (will also update old stats).
		GStats.Clear();

		// Update the world.
		guard(UpdateWorld);
		DOUBLE	NewTime		= appSeconds();
		FLOAT	DeltaTime	= GIsBenchmarking ? 1.f/30.f : GTestRun.DeltaTime( NewTime - OldTime );
		Engine->Tick( DeltaTime );
		GTestRun.Tick( Engine );
		TickCount++;
		OldTime = NewTime;
		if( OldTime > SecondStartTime + 1 )
		{
			Engine->CurrentTickRate = (FLOAT)TickCount / (OldTime - SecondStartTime);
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

		GStats.DWORDStats( GEngineStats.STATS_Frame_TotalCycles ) = appCycles() - LastFrameCycles;
		GStats.DWORDStats( GEngineStats.STATS_Game_ScriptCycles ) = GScriptCycles;
		GScriptCycles = 0;
		LastFrameCycles = appCycles();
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

	// The program's name without its extension: the ini and log names (appPackage).
	{
		const char* Base = argv[0];
		for( const char* P=argv[0]; *P; P++ )
			if( *P=='/' || *P=='\\' )
				Base = P+1;
		strncpy( GModule, Base, sizeof(GModule)-1 );
		char* Dash = strrchr( GModule, '-' );	// u2xmp-bin
		if( Dash && !strcmp( Dash, "-bin" ) )
			*Dash = 0;
		char* Dot = strrchr( GModule, '.' );
		if( Dot )
			*Dot = 0;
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

		// Init core.
		GIsClient = 1;
		appInit( GPackage, CmdLine, &Malloc, &Log, &Error, &Warn, &FileManager, FConfigCacheIni::Factory, 1 );

		// Init mode.
		GIsServer		= 1;
		GIsClient		= !ParseParam(appCmdLine(),TEXT("SERVER"));
		GIsEditor		= 0;
		GIsScriptable	= 1;
		GLazyLoad		= !GIsClient || ParseParam(appCmdLine(),TEXT("LAZY"));

		// Benchmarking.
		GIsBenchmarking	= ParseParam(appCmdLine(),TEXT("BENCHMARK"));
		if( GIsBenchmarking )
		{
			GConfig->Detach( GIni );
			GConfig->Detach( GUserIni );
		}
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

			// The test run starts here, as in the Windows loop: the engine's own startup seeds the random number
			// generator from the clock.
			GTestRun.Init();

			// Start main engine loop.
			if( !GIsRequestingExit )
				MainLoop( Engine );
		}

		// Clean shutdown.
		GFileManager->Delete(TEXT("Running.ini"),0,0);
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
