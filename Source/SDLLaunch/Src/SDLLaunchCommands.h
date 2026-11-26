/*=============================================================================
	SDLLaunchCommands.h: the launcher's console commands (SDLLaunchCommands.cpp).
=============================================================================*/

// WHEREAMI, TELEPORT <x> <y> <z> [<yaw> [<pitch>]]: 1 when the command was one of them.
UBOOL LaunchCheatExec( UEngine* Engine, const TCHAR* Cmd, FOutputDevice& Ar );

// FPSLOG [<seconds>]: 1 when the command was it.
UBOOL LaunchFpsLogExec( const TCHAR* Cmd, FOutputDevice& Ar );

// FLUSHCONFIG: 1 when the command was it.
UBOOL LaunchConfigExec( const TCHAR* Cmd, FOutputDevice& Ar );

// Once per engine tick of the launcher's loop: the frame rate in the log, when asked for.
void LaunchFpsLogTick( UEngine* Engine );
