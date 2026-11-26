/*=============================================================================
	LaunchRetail.cpp: the launcher of the retail Unreal II (Unreal2.exe), for
	the retail layout build (U2_RETAIL). Launch.cpp includes it in place of
	its own body.

	The retail game's DLLs are an older engine than the XMP source this tree
	comes from. Until Window.dll is built in the retail layout too, this
	launcher uses nothing of Window.dll's classes: no log window, no splash
	screen and no configuration wizard. It starts the engine and runs its
	loop, with the test run of UnLaunchTest.h.
=============================================================================*/

#pragma pack(push,8)
#include <windows.h>
#pragma pack(pop)
#include "Engine.h"
#include "UnRender.h"
#include "UnLaunchTest.h"
#include "KarmaTrace.h"

// Window.dll's start-up (its window classes and the globals WinDrv uses).
__declspec(dllimport) void InitWindowing();

/*-----------------------------------------------------------------------------
	Global variables.
-----------------------------------------------------------------------------*/

extern "C" {HINSTANCE hInstance;}
extern "C" {TCHAR GPackage[64]=TEXT("Launch");}

// Memory allocator.
#include "FMallocWindows.h"
FMallocWindows Malloc;

// Log file. With -FLUSHLOG every line reaches the file at once, so a crash leaves the whole log behind
// (the file is otherwise written in blocks).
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

// Error handler and feedback: the console ones, as UCC has (the Windows ones show Window.dll's dialogs).
#include "FOutputDeviceAnsiError.h"
FOutputDeviceAnsiError Error;
#include "FFeedbackContextAnsi.h"
FFeedbackContextAnsi Warn;

// File manager.
#include "FFileManagerWindows.h"
FFileManagerWindows FileManager;

// Config.
#include "FConfigCacheIni.h"

static FLaunchTestRun GLaunchTestRun;

/*-----------------------------------------------------------------------------
	Engine startup and main loop.
-----------------------------------------------------------------------------*/

static UEngine* InitEngine()
{
	guard(InitEngine);
	DOUBLE LoadTime = appSeconds();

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

static void MainLoop( UEngine* Engine )
{
	guard(MainLoop);
	check(Engine);

	GIsRunning = 1;
	DOUBLE	OldTime			= appSeconds();
	DOUBLE	SecondStartTime	= OldTime;
	INT		TickCount		= 0;
	GLaunchTestRun.Init();

	while( GIsRunning && !GIsRequestingExit )
	{
		// Update the world.
		guard(UpdateWorld);
		DOUBLE	NewTime		= appSeconds();
		FLOAT	DeltaTime	= GLaunchTestRun.DeltaTime( NewTime - OldTime );
		GLaunchTestRun.PreTick( Engine );
		Engine->Tick( DeltaTime );
		GLaunchTestRun.Tick( Engine );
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
		if( !GLaunchTestRun.Enabled )
		{
			FLOAT MaxTickRate = Engine->GetMaxTickRate();
			if( MaxTickRate>0.0 )
			{
				FLOAT Delta = (1.0/MaxTickRate) - (appSeconds()-OldTime);
				appSleep( Max(0.f,Delta) );
			}
		}
		unguard;

		// Handle all incoming messages.
		guard(MessagePump);
		MSG Msg;
		while( PeekMessageW(&Msg,NULL,0,0,PM_REMOVE) )
		{
			if( Msg.message == WM_QUIT )
				GIsRequestingExit = 1;
			TranslateMessage( &Msg );
			DispatchMessageW( &Msg );
		}
		unguard;
	}
	GIsRunning = 0;

	unguard;
}

/*-----------------------------------------------------------------------------
	WinMain.
-----------------------------------------------------------------------------*/

INT WINAPI WinMain( HINSTANCE hInInstance, HINSTANCE hPrevInstance, char*, INT nCmdShow )
{
	INT ErrorLevel = 0;
	GIsStarted     = 1;
	hInstance      = hInInstance;
	const TCHAR* CmdLine = GetCommandLineW();
	GFlushLog = appStrfind( CmdLine, TEXT("FLUSHLOG") ) != NULL;
	appStrcpy( GPackage, appPackage() );

	try
	{
		// Init core.
		GIsClient = GIsGuarded = 1;
		appInit( GPackage, CmdLine, &Malloc, &Log, &Error, &Warn, &FileManager, FConfigCacheIni::Factory, 1 );

		// A test run (UnLaunchTest.h) starts the random numbers from the fixed seed before the first map loads
		// as well (appInit seeds them from the clock), so the actors a map sets up at random are the same in
		// every run; the main loop seeds again at its first tick.
		if( ParseParam(appCmdLine(),TEXT("TESTRUN")) )
			appRandInit( 0 );

		// -KARMATRACE=<file>: every call the engine and Golem make into Karma, with the test run's tick (KarmaTrace.h);
		// Engine.dll and GlmLib.dll are loaded and Karma has not started yet.
		FString KarmaTrace;
		if( Parse( appCmdLine(), TEXT("KARMATRACE="), KarmaTrace ) )
			debugf( TEXT("KarmaTrace: %i sites traced into %s"), KarmaTraceInit( TCHAR_TO_ANSI(*KarmaTrace), &GLaunchTestRun.Frame ), *KarmaTrace );

		// Init mode.
		GIsServer     = 1;
		GIsClient     = !ParseParam(appCmdLine(),TEXT("SERVER"));
		GIsEditor     = 0;
		GIsScriptable = 1;
		GLazyLoad     = !GIsClient || ParseParam(appCmdLine(),TEXT("LAZY"));

		// Init windowing.
		InitWindowing();

		// Init engine.
		UEngine* Engine = InitEngine();
		if( Engine && !GIsRequestingExit )
			MainLoop( Engine );

		// Clean shutdown.
		appPreExit();
		GIsGuarded = 0;
	}
	catch( ... )
	{
		// Crashed.
		ErrorLevel = 1;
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
