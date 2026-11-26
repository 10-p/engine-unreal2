/*=============================================================================
	SDLLaunchCommands.cpp: the launcher's console commands of the frontend's
	engines, the same names, output and guard in each: the position cheats
	WHEREAMI and TELEPORT, the frame rate in the log (FPSLOG) and the inis
	written out (FLUSHCONFIG). The web's ue_exec_command runs them before the
	engine's own commands.

	  WHEREAMI    the local player's pawn and view: "<x> <y> <z> <yaw> <pitch>"
	              (world units with one decimal, Unreal rotation units: yaw
	              0..65535, pitch -32768..32767), on the console, on the screen
	              (ClientMessage) and in the log as "Cheat: WHEREAMI ..."
	  TELEPORT <x> <y> <z> [<yaw> [<pitch>]]
	              puts the pawn there (WHEREAMI's output pasted back gives the
	              same place and view); without yaw and pitch the view is kept
	  FPSLOG [<seconds>]
	              logs the frame rate every <seconds> ("FPS: ..."; 0 stops it),
	              also set by [Engine.GameEngine] FpsLogSeconds
	  FLUSHCONFIG writes the inis the engine keeps to their files now (the web
	              page then keeps them: a tab is closed, never shut down)

	The cheats run for the local player of a standalone game or of a listen
	server, else they are refused ("Cheat: <COMMAND> refused: ..."); a test
	harness opens them with [Engine.GameEngine] AllowNetCheats=True.

	An FPS line: FPS: <secs> s <frames> frames <fps> fps; frame ms avg <a> min
	<b> max <c> p99 <d>; 1% low <e> fps; <W>x<H>. A frame is the wall time
	between two engine ticks of the launcher's loop.
=============================================================================*/

#include <time.h>	// before the engine headers: UnFile.h's clock(Timer) macro
#include "Engine.h"
#include "UnRender.h"
#include "SDLLaunchCommands.h"

/*-----------------------------------------------------------------------------
	WHEREAMI and TELEPORT.
-----------------------------------------------------------------------------*/

// The log line carries "Cheat: " itself (NAME_Log is never suppressed); the console gets the short form unless it
// is the log.
static void CheatLog( FOutputDevice& Ar, const TCHAR* Text )
{
	debugf( NAME_Log, TEXT("Cheat: %s"), Text );
	if( &Ar != GLog )
		Ar.Log( Text );
}

static APlayerController* FirstLocalPlayer( UEngine* Engine )
{
	if( Engine && Engine->Client && Engine->Client->Viewports.Num() )
		return Engine->Client->Viewports(0)->Actor;
	return NULL;
}

// Whether cheats may run now; logs the refusal, or the line of the command that runs.
static UBOOL CheatsAllowed( APlayerController* PC, const TCHAR* Command, const TCHAR* Args, FOutputDevice& Ar )
{
	INT NetMode = NM_Standalone;
	if( PC && PC->Level )
		NetMode = PC->Level->NetMode;
	UBOOL Allowed = PC && ( NetMode==NM_Standalone || NetMode==NM_ListenServer );
	UBOOL ByKey = 0;
	if( !Allowed )
	{
		GConfig->GetBool( TEXT("Engine.GameEngine"), TEXT("AllowNetCheats"), ByKey );
		Allowed = ByKey;
	}
	if( !Allowed )
	{
		CheatLog( Ar, *FString::Printf( TEXT("%s refused: cheats are only for a standalone game or the host of a listen server"), Command ) );
		return 0;
	}
	while( Args && *Args==' ' )
		Args++;
	debugf( NAME_Log, TEXT("Cheat: %s %s%s"), Command, Args ? Args : TEXT(""), ByKey ? TEXT(" (AllowNetCheats: a test setting)") : TEXT("") );
	return 1;
}

static FString PlaceOf( APlayerController* PC, APawn* P )
{
	INT Yaw = PC->Rotation.Yaw & 65535;
	INT Pitch = PC->Rotation.Pitch & 65535;
	if( Pitch >= 32768 )
		Pitch -= 65536;
	return FString::Printf( TEXT("%.1f %.1f %.1f %i %i"), P->Location.X, P->Location.Y, P->Location.Z, Yaw, Pitch );
}

UBOOL LaunchCheatExec( UEngine* Engine, const TCHAR* Cmd, FOutputDevice& Ar )
{
	guard(LaunchCheatExec);
	const TCHAR* Str = Cmd;
	APlayerController* PC = FirstLocalPlayer( Engine );
	if( ParseCommand( &Str, TEXT("WHEREAMI") ) )
	{
		if( !PC || !PC->Pawn )
		{
			if( CheatsAllowed( PC, TEXT("WHEREAMI"), TEXT(""), Ar ) )
				CheatLog( Ar, TEXT("WHEREAMI failed: no local player with a pawn") );
			return 1;
		}
		FString Pos = PlaceOf( PC, PC->Pawn );
		if( !CheatsAllowed( PC, TEXT("WHEREAMI"), *Pos, Ar ) )
			return 1;
		if( &Ar != GLog )
			Ar.Log( *Pos );
		PC->eventClientMessage( Pos, NAME_None );
		return 1;
	}
	if( ParseCommand( &Str, TEXT("TELEPORT") ) )
	{
		// TELEPORT alone is the game's own command, if it has one.
		FString Tok[5];
		INT N = 0;
		const TCHAR* Args = Str;
		while( N<5 && ParseToken( Str, Tok[N], 0 ) )
			N++;
		if( N==0 )
			return 0;
		if( !CheatsAllowed( PC, TEXT("TELEPORT"), Args, Ar ) )
			return 1;
		if( N<3 )
		{
			CheatLog( Ar, TEXT("TELEPORT failed: usage TELEPORT <x> <y> <z> [<yaw> [<pitch>]]") );
			return 1;
		}
		if( !PC || !PC->Pawn || !PC->GetLevel() || PC->Level->NetMode==NM_Client )
		{
			CheatLog( Ar, TEXT("TELEPORT failed: no local pawn this process moves (a network client cannot)") );
			return 1;
		}
		FVector To( appAtof(*Tok[0]), appAtof(*Tok[1]), appAtof(*Tok[2]) );
		APawn* P = PC->Pawn;
		UBOOL Moved = PC->GetLevel()->FarMoveActor( P, To, 0, 0 );
		P->Velocity = FVector(0,0,0);
		P->Acceleration = FVector(0,0,0);
		if( N>=4 )
		{
			INT Yaw = appAtoi( *Tok[3] );
			INT Pitch = N>=5 ? appAtoi( *Tok[4] ) : 0;
			P->Rotation = FRotator( 0, Yaw, 0 );
			PC->Rotation = FRotator( Pitch, Yaw, 0 );
		}
		CheatLog( Ar, *FString::Printf( TEXT("TELEPORT %s: %s"), Moved ? TEXT("ok") : TEXT("failed (no room there)"), *PlaceOf( PC, P ) ) );
		return 1;
	}
	return 0;
	unguard;
}

/*-----------------------------------------------------------------------------
	FPSLOG.
-----------------------------------------------------------------------------*/

static FName FpsLogName()
{
	// RF_Native keeps a name made at run time out of the purge of unreferenced names.
	static FName Name;
	if( Name==NAME_None )
	{
		Name = FName( TEXT("FPS") );
		Name.SetFlags( RF_Native );
	}
	return Name;
}

static FLOAT			GFpsLogSeconds = -1.f;	// -1: the ini not read yet
static DOUBLE			GFpsLogStart   = 0.0;	// start of the interval (0: the next frame starts one)
static DOUBLE			GFpsLogLast    = 0.0;	// the previous tick
static TArray<FLOAT>	GFpsLogFrames;			// frame lengths of this interval, seconds

static QSORT_RETURN CDECL CompareFrameDesc( const void* A, const void* B )
{
	const FLOAT X = *(const FLOAT*)A, Y = *(const FLOAT*)B;
	return X > Y ? -1 : X < Y ? 1 : 0;
}

static void FpsLogReport( UEngine* Engine, DOUBLE Seconds )
{
	const INT N = GFpsLogFrames.Num();
	if( N <= 0 || Seconds <= 0.0 )
		return;
	TArray<FLOAT> Sorted;
	Sorted.Add( N );
	DOUBLE Sum = 0.0;
	for( INT i=0; i<N; i++ )
	{
		Sorted(i) = GFpsLogFrames(i);
		Sum += GFpsLogFrames(i);
	}
	appQsort( &Sorted(0), N, sizeof(FLOAT), CompareFrameDesc );
	const INT Slow = Max( 1, N / 100 );
	DOUBLE SlowSum = 0.0;
	for( INT i=0; i<Slow; i++ )
		SlowSum += Sorted(i);
	const INT P99 = Min( N-1, (INT)(N * 0.01f) );
	INT SizeX = 0, SizeY = 0;
	if( Engine->Client && Engine->Client->Viewports.Num() && Engine->Client->Viewports(0) )
	{
		SizeX = Engine->Client->Viewports(0)->SizeX;
		SizeY = Engine->Client->Viewports(0)->SizeY;
	}
	debugf( (EName)FpsLogName().GetIndex(),
		TEXT("%.2f s %i frames %.1f fps; frame ms avg %.2f min %.2f max %.2f p99 %.2f; 1%% low %.1f fps; %ix%i"),
		Seconds, N, N / Seconds,
		1000.0 * Sum / N, 1000.f * Sorted(N-1), 1000.f * Sorted(0), 1000.f * Sorted(P99),
		SlowSum > 0.0 ? Slow / SlowSum : 0.0,
		SizeX, SizeY );
}

void LaunchFpsLogTick( UEngine* Engine )
{
	if( GFpsLogSeconds < 0.f )
	{
		GFpsLogSeconds = 0.f;
		GConfig->GetFloat( TEXT("Engine.GameEngine"), TEXT("FpsLogSeconds"), GFpsLogSeconds );
		GFpsLogSeconds = Max( 0.f, GFpsLogSeconds );
		if( GFpsLogSeconds > 0.f )
			debugf( NAME_Log, TEXT("FpsLogSeconds=%g: the frame rate is logged every %g s"), GFpsLogSeconds, GFpsLogSeconds );
	}
	if( GFpsLogSeconds <= 0.f )
		return;
	const DOUBLE Now = appSeconds();
	if( GFpsLogStart == 0.0 )
	{
		GFpsLogStart = GFpsLogLast = Now;
		return;
	}
	GFpsLogFrames.AddItem( (FLOAT)(Now - GFpsLogLast) );
	GFpsLogLast = Now;
	if( Now - GFpsLogStart >= GFpsLogSeconds )
	{
		FpsLogReport( Engine, Now - GFpsLogStart );
		GFpsLogStart = Now;
		GFpsLogFrames.Empty();
	}
}

UBOOL LaunchFpsLogExec( const TCHAR* Cmd, FOutputDevice& Ar )
{
	if( !ParseCommand( &Cmd, TEXT("FPSLOG") ) )
		return 0;
	if( *Cmd )
	{
		GFpsLogSeconds = Max( 0.f, appAtof( Cmd ) );
		GFpsLogStart = GFpsLogLast = 0.0;
		GFpsLogFrames.Empty();
	}
	Ar.Logf( TEXT("FPSLOG: %g s (0 = off)"), Max( 0.f, GFpsLogSeconds ) );
	return 1;
}

UBOOL LaunchConfigExec( const TCHAR* Cmd, FOutputDevice& Ar )
{
	if( !ParseCommand( &Cmd, TEXT("FLUSHCONFIG") ) )
		return 0;
	GConfig->Flush( 0 );
	Ar.Log( TEXT("FLUSHCONFIG: flushed config to disk (ok)") );
	return 1;
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
