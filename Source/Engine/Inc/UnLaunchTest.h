/*=============================================================================
	UnLaunchTest.h: the launchers' test run (Launch.cpp, SDLLaunch.cpp).

	-TESTRUN makes a run repeatable: every tick is 1/30 s whatever the machine's
	speed, the random number generator starts from a fixed seed and the inis are
	not written back. On top of it:

		-TESTSHOTS=<frame>[,<frame>...]	"shot" at those ticks (..\ScreenShots)
		-TESTEXEC=<frame>:<command>		one console command at that tick
		-TESTEXIT=<frame>				leave the game at that tick
		-TESTRANDTRACE=<file>			(Linux) every random number's callers, one line each

	The log gets one "TestRun:" line per event and, at the exit, the next value
	of the random number generator: two runs that simulated the same thing print
	the same value. tools/test/ runs the builds this way and compares them.
=============================================================================*/

#ifndef _INC_UNLAUNCHTEST
#define _INC_UNLAUNCHTEST

// The random number generator's state (the MSVC build has the C runtime's, which cannot be read).
#if _MSC_VER
#define LAUNCHTEST_RANDSTATE 0
#else
#define LAUNCHTEST_RANDSTATE appRandPeek()
#endif

struct FLaunchTestRun
{
	UBOOL			Enabled;
	INT				Frame;
	INT				ExitFrame;
	TArray<INT>		ShotFrames;
	INT				ExecFrame;
	FString			ExecCommand;

	FLaunchTestRun()
	:	Enabled(0), Frame(0), ExitFrame(0), ExecFrame(-1)
	{}

	// After appInit.
	void Init()
	{
		Enabled = ParseParam( appCmdLine(), TEXT("TESTRUN") );
		if( !Enabled )
			return;
		Parse( appCmdLine(), TEXT("TESTEXIT="), ExitFrame );
		// (Parse stops at a comma.)
		const TCHAR* S = appStrfind( appCmdLine(), TEXT("TESTSHOTS=") );
		if( S )
		{
			S += 10;
			while( appIsDigit(*S) )
			{
				ShotFrames.AddItem( appAtoi(S) );
				while( appIsDigit(*S) )
					S++;
				if( *S==',' )
					S++;
			}
		}
		// The command runs to the end of the command line: it is the last switch.
		const TCHAR* Exec = appStrfind( appCmdLine(), TEXT("TESTEXEC=") );
		if( Exec )
		{
			Exec += 9;
			ExecFrame = appAtoi( Exec );
			while( *Exec && *Exec!=':' )
				Exec++;
			if( *Exec==':' )
				ExecCommand = Exec+1;
		}
#if !_MSC_VER
		FString RandTrace;
		if( Parse( appCmdLine(), TEXT("TESTRANDTRACE="), RandTrace ) )
		{
			extern CORE_API void appRandTrace( const ANSICHAR* Filename );
			appRandTrace( TCHAR_TO_ANSI(*RandTrace) );
		}
#endif
#if U2_RETAIL
		// (The retail game's Core has no GIni and GUserIni: the files are the program's name and User.)
		GConfig->Detach( *(FString(appPackage())+TEXT(".ini")) );
		GConfig->Detach( TEXT("User.ini") );
#else
		GConfig->Detach( GIni );
		GConfig->Detach( GUserIni );
#endif
		appRandInit( 0 );
		debugf( TEXT("TestRun: fixed 1/30 s ticks, exit at tick %i, %i shots"), ExitFrame, ShotFrames.Num() );
	}

	// The tick's length: the fixed step of a test run, else the measured one.
	FLOAT DeltaTime( FLOAT Measured )
	{
		return Enabled ? 1.f/30.f : Measured;
	}

	// After the engine's tick.
	void Tick( UEngine* Engine )
	{
		if( !Enabled )
			return;
		Frame++;
		if( Frame<=ExitFrame && (Frame%10)==0 )
			debugf( TEXT("TestRun: tick %i rand state %i"), Frame, LAUNCHTEST_RANDSTATE );
		UViewport* Viewport = (Engine->Client && Engine->Client->Viewports.Num()) ? Engine->Client->Viewports(0) : NULL;
		if( Frame==ExecFrame && Viewport )
		{
			debugf( TEXT("TestRun: tick %i exec '%s'"), Frame, *ExecCommand );
			Viewport->Exec( *ExecCommand, *GLog );
		}
		if( ShotFrames.FindItemIndex(Frame)!=INDEX_NONE && Viewport )
		{
			debugf( TEXT("TestRun: tick %i shot"), Frame );
			Viewport->Exec( TEXT("shot"), *GLog );
		}
		if( ExitFrame && Frame>=ExitFrame && !GIsRequestingExit )
		{
			debugf( TEXT("TestRun: tick %i exit rand[%i]"), Frame, appRand() );
			appRequestExit( 0 );
		}
	}
};

#endif
