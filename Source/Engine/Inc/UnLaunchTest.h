/*=============================================================================
	UnLaunchTest.h: the launchers' test run (Launch.cpp, SDLLaunch.cpp).

	-TESTRUN makes a run repeatable: every tick is 1/30 s whatever the machine's
	speed, the random number generator starts from a fixed seed and the inis are
	not written back. On top of it:

		-TESTSHOTS=<frame>[,<frame>...]	"shot" at those ticks (..\ScreenShots)
		-TESTEXEC=<frame>:<command>[|<frame>:<command>...]
										console commands at those ticks; "KEY <n>" presses
										input key n (EInputKey) at the tick and lets it go
										at the next (the last switch: it runs to the end of
										the command line)
		-TESTEXIT=<frame>				leave the game at that tick
		-TESTRANDTRACE=<file>			(Linux) every random number's callers, one line each
		-TESTRANDCHECK					every 10 ticks one random number is logged and the
										generator seeded again with the tick, so two runs'
										logs show in which 10 ticks their draws first differ
										(for the C runtime's generator, which cannot be read)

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
	TArray<INT>		ExecFrames;
	TArray<FString>	ExecCommands;
	TArray<INT>		ReleaseKeys;
	UBOOL			RandCheck;

	FLaunchTestRun()
	:	Enabled(0), Frame(0), ExitFrame(0), RandCheck(0)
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
		// The commands run to the end of the command line: it is the last switch. (Quotes the shell put
		// around it are skipped.)
		const TCHAR* Exec = appStrfind( appCmdLine(), TEXT("TESTEXEC=") );
		if( Exec )
		{
			Exec += 9;
			while( *Exec )
			{
				while( *Exec=='"' || *Exec=='|' )
					Exec++;
				if( !appIsDigit(*Exec) )
					break;
				INT ExecFrame = appAtoi( Exec );
				while( *Exec && *Exec!=':' )
					Exec++;
				if( *Exec!=':' )
					break;
				Exec++;
				FString Command;
				while( *Exec && *Exec!='|' && *Exec!='"' )
				{
					TCHAR C[2] = { *Exec++, 0 };
					Command += C;
				}
				ExecFrames.AddItem( ExecFrame );
				new(ExecCommands) FString( Command );
			}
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
		RandCheck = ParseParam( appCmdLine(), TEXT("TESTRANDCHECK") );
		if( RandCheck )
			debugf( TEXT("TestRun: before tick 0 rand %i"), appRand() );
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
		{
			if( RandCheck )
			{
				debugf( TEXT("TestRun: tick %i rand %i"), Frame, appRand() );
				appRandInit( Frame );
			}
			else
				debugf( TEXT("TestRun: tick %i rand state %i"), Frame, LAUNCHTEST_RANDSTATE );
		}
		UViewport* Viewport = (Engine->Client && Engine->Client->Viewports.Num()) ? Engine->Client->Viewports(0) : NULL;
		for( INT i=0; i<ReleaseKeys.Num() && Viewport; i++ )
			Engine->InputEvent( Viewport, (EInputKey)ReleaseKeys(i), IST_Release );
		ReleaseKeys.Empty();
		for( INT i=0; i<ExecFrames.Num(); i++ )
		{
			if( ExecFrames(i)!=Frame || !Viewport )
				continue;
			debugf( TEXT("TestRun: tick %i exec '%s'"), Frame, *ExecCommands(i) );
			const TCHAR* Cmd = *ExecCommands(i);
			if( ParseCommand( &Cmd, TEXT("KEY") ) )
			{
				INT Key = appAtoi( Cmd );
				Engine->InputEvent( Viewport, (EInputKey)Key, IST_Press );
				ReleaseKeys.AddItem( Key );
			}
			else
				Viewport->Exec( Cmd, *GLog );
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
