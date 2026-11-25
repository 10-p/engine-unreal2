/*=============================================================================
	GlmTool.cpp: the entry points into Golem's tool side (its editor's windows
	and message boxes, source control) that the runtime's code calls
	(<work folder>/analysis/glmlib/work/cuts.txt), with the answer a game
	gets. Part 1 of the rewrite has the ones in its address ranges.

	The stock functions open Windows message boxes. These are for the final
	build, which has no window system of Golem's: in the hybrid build the
	stock DLL's own functions stay in place (nothing here is hooked, and
	nothing here is compiled), so the game behaves as it does today.
=============================================================================*/

#include "GlmLib.h"
#include <stdio.h>
#include <stdarg.h>

#if !GLM_HYBRID

namespace GLM
{

class WWindow;
class RVssDatabase;

GLM_API GlmUnsignedLong WIN_AppAddDialog( void* Dialog );
GLM_API bool WIN_AppRemoveDialog( GlmUnsignedLong Number );
GLM_API WWindow* WIN_GetMainWindow();
GLM_API void WIN_OkBox( const char* Title, char* Fmt, ... );
GLM_API bool WIN_YesNoBox( const char* Title, char* Fmt, ... );
GLM_API RVssDatabase* VSS_CreateDatabase( const char*, const char*, const char* );

GLM_VAR( void*[64],	GAppDialogs,	0x1029ace8 )
GLM_VAR( WWindow*,	GMainWindow,	0x1029adec )

// The first free place of 64 for a dialog; its number from 1, or 0. (Stock 0x1007f510, as it is.)
GlmUnsignedLong WIN_AppAddDialog( void* Dialog )
{
	if( Dialog )
		for( GlmUnsignedLong i=0; i<64; i++ )
			if( !GAppDialogs()[i] )
			{
				GAppDialogs()[i] = Dialog;
				return i+1;
			}
	return 0;
}

// (Stock 0x1007f540, as it is.)
bool WIN_AppRemoveDialog( GlmUnsignedLong Number )
{
	if( Number-1 < 64 && GAppDialogs()[Number-1] )
	{
		GAppDialogs()[Number-1] = 0;
		return true;
	}
	return false;
}

// (Stock 0x1007f580, as it is: a game has none.)
WWindow* WIN_GetMainWindow()
{
	return GMainWindow();
}

// The stock function (0x1007fda0) shows a message box with an OK button. A game logs the text.
void WIN_OkBox( const char* Title, char* Fmt, ... )
{
	static char Text[5120];
	Text[0] = 0;
	if( Fmt )
	{
		va_list Args;
		va_start( Args, Fmt );
		vsprintf( Text, Fmt, Args );
		va_end( Args );
	}
	LOG_Warnf( (char*)"%s: %s", Title ? Title : "", Text );
}

// The stock function (0x1007fdf0) asks with a Yes/No message box. A game logs the question and answers no.
bool WIN_YesNoBox( const char* Title, char* Fmt, ... )
{
	static char Text[5120];
	Text[0] = 0;
	if( Fmt )
	{
		va_list Args;
		va_start( Args, Fmt );
		vsprintf( Text, Fmt, Args );
		va_end( Args );
	}
	LOG_Warnf( (char*)"%s: %s (answered: no)", Title ? Title : "", Text );
	return false;
}

// The stock function (0x1008f440) connects to a SourceSafe database. A game has none.
RVssDatabase* VSS_CreateDatabase( const char*, const char*, const char* )
{
	return 0;
}

// The class of source-control files: none in a game (stock 0x1008ac70 registers it). GlmCast<RVssFile> (part 2's
// GemFileCreateVssFile) then finds no file, as it never has one.
RClass* RVssFile::StaticGetClass()
{
	return 0;
}

// The stock function (0x1006f480) asks for a file to open with the common dialog box; only the agent editor's
// "Import GAL File" command calls it. A game gets no file.
GLM_API char* DISK_OpenBox( const char* Filter, const char* Title, const char* DefaultExt );
char* DISK_OpenBox( const char* Filter, const char* Title, const char* DefaultExt )
{
	LOG_Warnf( (char*)"%s: no file dialog in a game", Title ? Title : "DISK_OpenBox" );
	return 0;
}

} // namespace GLM

#endif

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
