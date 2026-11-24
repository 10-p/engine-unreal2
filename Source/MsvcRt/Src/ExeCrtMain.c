/* ExeCrtMain.c: the entry point of a console program of the Visual C++ ABI build (see ExeCrt.c). */

#include <windows.h>
#include <stdlib.h>

void VcStartup( int AppType, int* Argc, char*** Argv, char*** Env );	// ExeCrt.c
int __cdecl main( int Argc, char** Argv, char** Env );

// A console program.
void __cdecl mainCRTStartup( void )
{
	int Argc; char** Argv; char** Env;
	VcStartup( 1, &Argc, &Argv, &Env );
	exit( main( Argc, Argv, Env ) );
}
