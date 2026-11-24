/* ExeCrtWinMain.c: the entry point of a windowed program of the Visual C++ ABI build (see ExeCrt.c). */

#include <windows.h>
#include <stdlib.h>

void VcStartup( int AppType, int* Argc, char*** Argv, char*** Env );	// ExeCrt.c
int WINAPI WinMain( HINSTANCE Instance, HINSTANCE Previous, char* CmdLine, int Show );

// A windowed program: WinMain gets the command line after the program's name.
void __cdecl WinMainCRTStartup( void )
{
	int Argc; char** Argv; char** Env;
	STARTUPINFOA Info;
	char* Cmd = GetCommandLineA();
	VcStartup( 2, &Argc, &Argv, &Env );
	if( *Cmd == '"' )
	{
		for( Cmd++; *Cmd && *Cmd != '"'; Cmd++ );
		if( *Cmd )
			Cmd++;
	}
	else
		while( *Cmd && *Cmd != ' ' && *Cmd != '\t' )
			Cmd++;
	while( *Cmd == ' ' || *Cmd == '\t' )
		Cmd++;
	Info.dwFlags = 0;
	GetStartupInfoA( &Info );
	exit( WinMain( GetModuleHandleA( NULL ), NULL, Cmd, (Info.dwFlags & STARTF_USESHOWWINDOW) ? Info.wShowWindow : SW_SHOWDEFAULT ) );
}
