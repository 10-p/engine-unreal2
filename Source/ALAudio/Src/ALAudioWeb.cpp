/*=============================================================================
	ALAudioWeb.cpp: the web's OpenAL entry points. The web links openal-soft
	into the program, so the subsystem binds its function pointers from the
	library's own lookup instead of a shared library's symbols. A file of its
	own: OpenAL's headers declare the names ALAudioRetail.cpp gives its
	pointers.
=============================================================================*/

#if defined(__EMSCRIPTEN__)
#include <AL/al.h>
#include <AL/alc.h>

void* ALAudioWebProcAddress( const char* Name )
{
	// alGetProcAddress answers for the alc* functions too in openal-soft; alcGetProcAddress is asked as well.
	void* Proc = alGetProcAddress( Name );
	if( !Proc )
		Proc = alcGetProcAddress( nullptr, Name );
	return Proc;
}
#endif

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
