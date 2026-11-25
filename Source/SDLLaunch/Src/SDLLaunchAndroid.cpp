/*=============================================================================
	SDLLaunchAndroid.cpp: the Android entry point of libUnreal2.so.

	SDLActivity loads libUnreal2.so and calls its SDL_main on SDL's thread; it runs the launcher's main
	(SDLLaunch.cpp) with the process's stdout and stderr going to logcat (tag Unreal2-stdio). The engine's
	own log goes to logcat by itself (FOutputDeviceFile.h, tag Unreal2).
=============================================================================*/

#if defined(__ANDROID__)

#include <android/log.h>
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

// Android has no log.redirect-stdio for an app: a pipe and a reader thread make each line a logcat entry.
static int GAndroidStdioPipe[2] = { -1, -1 };

static void* AndroidStdioLogThread( void* )
{
	char Buffer[1024];
	ssize_t Count;
	while( (Count = read( GAndroidStdioPipe[0], Buffer, sizeof(Buffer) - 1 )) > 0 )
	{
		while( Count > 0 && (Buffer[Count-1] == '\n' || Buffer[Count-1] == '\r') )
			Count--;
		Buffer[Count] = 0;
		if( Count > 0 )
			__android_log_write( ANDROID_LOG_INFO, "Unreal2-stdio", Buffer );
	}
	return NULL;
}

static void AndroidRedirectStdioToLogcat()
{
	setvbuf( stdout, NULL, _IOLBF, 0 );
	setvbuf( stderr, NULL, _IONBF, 0 );
	if( pipe( GAndroidStdioPipe ) != 0 )
		return;
	dup2( GAndroidStdioPipe[1], STDOUT_FILENO );
	dup2( GAndroidStdioPipe[1], STDERR_FILENO );
	pthread_t Thread;
	if( pthread_create( &Thread, NULL, AndroidStdioLogThread, NULL ) == 0 )
		pthread_detach( Thread );
}

// The launcher (SDLLaunch.cpp).
int main( int argc, char* argv[] );

// SDLActivity looks SDL_main up by name in the last library of GameActivity.getLibraries().
extern "C" __attribute__((visibility("default"))) int SDL_main( int argc, char* argv[] )
{
	AndroidRedirectStdioToLogcat();
	return main( argc, argv );
}

#endif

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
