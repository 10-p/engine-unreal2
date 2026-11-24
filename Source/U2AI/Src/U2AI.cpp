/*=============================================================================
	U2AI.cpp: the retail Unreal II's AI script package, rewritten from the
	stock U2AI.dll (see U2AI.h).

	The package's script (U2AI.u, ScriptControllerBase and its children) runs
	the AI scripts of the levels: text files of commands (Scripts\<map>\*.u2s).
	The native part is small: it loads such a file, splits it into commands and
	resolves the labels the commands jump to. Every function here follows the
	stock DLL's function of the same name; the helpers are its unnamed ones.
=============================================================================*/

#include "U2AI.h"

/*-----------------------------------------------------------------------------
	Package.
-----------------------------------------------------------------------------*/

IMPLEMENT_PACKAGE_EX(U2AI)
{
}

IMPLEMENT_CLASS(UScriptControllerInterf);
IMPLEMENT_CLASS(UScriptControllerBase);

// The prefix of the loader's warnings.
#define U2S_WARNING TEXT("        U2SWARNING>")

/*-----------------------------------------------------------------------------
	Text helpers.
-----------------------------------------------------------------------------*/

static inline UBOOL U2AIIsSpace( TCHAR C )
{
	return (C>=9 && C<=13) || C==' ';
}
static inline UBOOL U2AIIsNameChar( TCHAR C )
{
	return (C>='a' && C<='z') || (C>='A' && C<='Z') || (C>='0' && C<='9') || C=='_';
}

// The next command of a script text: up to the end of the line or to a '|' outside quotes, without what follows
// "//". Returns where the following one starts, or NULL when the text has ended and nothing was read.
static const TCHAR* U2AIGetCommand( const TCHAR* Src, TCHAR* Dest, INT MaxLen )
{
	UBOOL bComment=0, bAny=0, bQuote=0;
	*Dest = 0;
	while( *Src )
	{
		TCHAR C = *Src;
		if( C=='\n' )
		{
			Src++;
			break;
		}
		if( C=='\r' || --MaxLen<1 )
			break;
		if( !bQuote )
		{
			if( C=='/' && Src[1]=='/' )
				bComment = 1;
			if( C=='|' )
				break;
		}
		if( C=='"' )
			bQuote = !bQuote;
		bAny = 1;
		if( !bComment )
			*Dest++ = C;
		Src++;
	}
	while( *Src=='\n' || *Src=='\r' || *Src=='|' )
		Src++;
	*Dest = 0;
	if( !bAny && !*Src )
		return NULL;
	return Src;
}

// Copies Src to Dest and cuts it after the name it starts with (letters, digits, underscores). Returns the name's
// length, or 0 when there is none or, with bWhole, when something follows it.
static INT U2AIGetName( TCHAR* Dest, const TCHAR* Src, UBOOL bWhole )
{
	appStrcpy( Dest, Src );
	INT Len = 0;
	while( U2AIIsNameChar(Dest[Len]) )
		Len++;
	if( Len>0 && (!bWhole || !Dest[Len]) )
	{
		Dest[Len] = 0;
		return Len;
	}
	return 0;
}

// Where the text after a keyword starts: the keyword at the start of Str, or with bAnywhere the first one further
// on that stands between spaces. NULL when there is none.
static const TCHAR* U2AIAfterKeyword( const TCHAR* Str, const TCHAR* Keyword, UBOOL bAnywhere )
{
	INT Len = appStrlen( Keyword );
	if( *Str && appStrncmp(Str,Keyword,Len)==0 && U2AIIsSpace(Str[Len]) )
	{
		const TCHAR* After = Str + Len;
		while( U2AIIsSpace(*After) )
			After++;
		return After;
	}
	if( bAnywhere && *Str )
	{
		const TCHAR* Found = appStrstr( Str+1, Keyword );
		if( Found && U2AIIsSpace(Found[Len]) && U2AIIsSpace(Found[-1]) )
		{
			const TCHAR* After = Found + Len;
			while( U2AIIsSpace(*After) )
				After++;
			return After;
		}
	}
	return NULL;
}

/*-----------------------------------------------------------------------------
	UScriptControllerBase.
-----------------------------------------------------------------------------*/

void UScriptControllerBase::Constructed()
{
	guard(UScriptControllerBase::Constructed);
	Super::Constructed();
	InitExecution();
	unguard;
}

void UScriptControllerBase::Destroy()
{
	guard(UScriptControllerBase::Destroy);
	DeleteData();
	Super::Destroy();
	unguard;
}

// Frees the commands.
void UScriptControllerBase::DeleteData()
{
	guard(UScriptControllerBase::DeleteData);
	for( INT i=0; i<Commands.Num(); i++ )
		Commands(i).CommandString.Empty();
	Commands.Empty();
	unguard;
}

// The index in Labels of the label of this name, or INDEX_NONE. A label is a command ":Name"; Labels holds the
// indices of the label commands.
INT UScriptControllerBase::FindLabel( const TArray<INT>& Labels, const TCHAR* LabelName )
{
	for( INT i=0; i<Labels.Num(); i++ )
		if( appStricmp( *Commands(Labels(i)).CommandString + 1, LabelName )==0 )
			return i;
	return INDEX_NONE;
}

// Reads the label name at *Text, steps *Text over it and the spaces after it, and appends " #<index of the label's
// command>" to the command. Returns 0, with a warning, when the name is no label.
INT UScriptControllerBase::AppendLabelIndex( FStringNoInit& CommandString, TCHAR** Text, const TArray<INT>& Labels )
{
	guard(UScriptControllerBase::AppendLabelIndex);
	TCHAR LabelName[256];
	INT Len = U2AIGetName( LabelName, *Text, 0 );
	if( Len )
	{
		*Text += Len;
		while( U2AIIsSpace(**Text) )
			(*Text)++;
		INT Index = FindLabel( Labels, LabelName );
		if( Index!=INDEX_NONE )
		{
			CommandString += FString::Printf( TEXT(" #%d"), Labels(Index) );
			return 1;
		}
	}
	GLog->Logf( TEXT("%s destination label '%s' not found in \"%s\""), U2S_WARNING, LabelName, *CommandString );
	return 0;
	unguard;
}

void UScriptControllerBase::DumpCommands( const TCHAR* From )
{
	GLog->Logf( TEXT(" ") );
	GLog->Logf( TEXT("@@@ Dumping Commands in C++ -- BEGIN (From: %s, Num: %d)"), From, Commands.Num() );
	for( INT i=0; i<Commands.Num(); i++ )
		GLog->Logf( TEXT("@@@ %03d: %s (Index: %d, CommandTarget: 0x%08x)"), i, *Commands(i).CommandString, Commands(i).CommandIndex, (DWORD)(size_t)Commands(i).CommandTarget );
	GLog->Logf( TEXT("@@@ Dumping Commands in C++ -- END") );
	GLog->Logf( TEXT(" ") );
}

void UScriptControllerBase::DumpLabels( const TCHAR* From, const TArray<INT>& Labels )
{
	GLog->Logf( TEXT(" ") );
	GLog->Logf( TEXT("@@@ Dumping Labels in C++ -- BEGIN (From: %s, Num: %d)"), From, Labels.Num() );
	for( INT i=0; i<Labels.Num(); i++ )
		GLog->Logf( TEXT("@@@ %03d: %s %d"), i, *Commands(Labels(i)).CommandString, Labels(i) );
	GLog->Logf( TEXT("@@@ Dumping Labels in C++ -- END") );
	GLog->Logf( TEXT(" ") );
}

// Splits a script's text into the Commands array (comments removed, tabs turned to spaces) and gives every
// command that names a label ("call", "gotolabel", "interrupt", and both labels of "resumepatrol") the index of
// the label's command. Returns 0 when something was wrong with the comments or labels.
INT UScriptControllerBase::ExtractCommandsAndPatchLabels( FString& Text )
{
	guard(UScriptControllerBase::ExtractCommandsAndPatchLabels);
	INT         bSuccess = 1;
	TArray<INT> Labels;
	INT         CommentDepth = 0;

	const TCHAR* Ptr = *Text;
	for( ; ; )
	{
		TCHAR Line[1024];
		Ptr = U2AIGetCommand( Ptr, Line, 1024 );
		if( !Ptr )
			break;

		// Take out /* */ comments, which may nest and span lines.
		TCHAR Stripped[1024];
		INT Count = 0;
		for( INT i=0; Line[i]; )
		{
			if( Line[i]=='/' && Line[i+1]=='*' )
			{
				CommentDepth++;
				i += 2;
			}
			else if( Line[i]=='*' && Line[i+1]=='/' )
			{
				CommentDepth--;
				if( CommentDepth<0 )
				{
					GLog->Logf( TEXT("%s mismatched comment in \"%s\""), U2S_WARNING, Line );
					bSuccess = 0;
				}
				i += 2;
			}
			else
			{
				if( CommentDepth==0 )
					Stripped[Count++] = Line[i];
				i++;
			}
		}
		Stripped[Count] = 0;
		if( CommentDepth>0 || !Stripped[0] )
			continue;
		AUtil::StripSpaces( Stripped, 1, 1 );
		if( !Stripped[0] )
			continue;

		TCHAR Command[1024];
		INT j;
		for( j=0; Stripped[j]; j++ )
			Command[j] = Stripped[j]=='\t' ? ' ' : Stripped[j];
		Command[j] = 0;

		// A label: remember which command it is.
		if( Command[0]==':' )
		{
			TCHAR LabelName[1024];
			if( !U2AIGetName( LabelName, Command+1, 1 ) )
			{
				GLog->Logf( TEXT("%s invalid label in \"%s\""), U2S_WARNING, Line );
				bSuccess = 0;
			}
			else if( FindLabel( Labels, LabelName )!=INDEX_NONE )
			{
				GLog->Logf( TEXT("%s reused label in \"%s\""), U2S_WARNING, Line );
				bSuccess = 0;
			}
			else
				Labels.AddItem( Commands.Num() );
		}

		INT Index = Commands.AddZeroed();
		Commands(Index).CommandString = Command;
		Commands(Index).CommandIndex  = -1;
		Commands(Index).CommandTarget = NULL;
	}

	if( CommentDepth>0 )
	{
		GLog->Logf( TEXT("%s unterminated comment found"), U2S_WARNING );
		return 0;
	}

	for( INT i=0; i<Commands.Num(); i++ )
	{
		FString Command = Commands(i).CommandString;

		// "resumepatrol A B" names two labels: read it as "resumepatrol gotolabel A gotolabel B".
		if( Command.InStr(TEXT("resumepatrol"))==0 )
		{
			FString New = TEXT("resumepatrol");
			New += TEXT(" ");
			New += TEXT("gotolabel");
			INT Start = appStrlen(TEXT("resumepatrol")) + 1;
			INT Len   = 0;
			while( U2AIIsNameChar( (*Command)[Start+Len] ) )
				Len++;
			New += TEXT(" ");
			New += Command.Mid(Start,Len) + TEXT(" ") + TEXT("gotolabel") + Command.Mid(Start+Len);
			Command = New;
		}

		const TCHAR* After = U2AIAfterKeyword( *Command, TEXT("call"), 1 );
		if( !After )
			After = U2AIAfterKeyword( *Command, TEXT("gotolabel"), 1 );
		const TCHAR* Rest = *Command;
		TCHAR Buffer[1024];
		for( ; ; )
		{
			if( !After )
			{
				After = U2AIAfterKeyword( Rest, TEXT("interrupt"), 1 );
				if( !After )
					break;
			}
			appStrcpy( Buffer, After );
			TCHAR* Cursor = Buffer;
			if( !AppendLabelIndex( Commands(i).CommandString, &Cursor, Labels ) )
				bSuccess = 0;
			Rest  = Cursor;
			After = U2AIAfterKeyword( Rest, TEXT("call"), 1 );
			if( !After )
				After = U2AIAfterKeyword( Rest, TEXT("gotolabel"), 1 );
		}
	}
	return bSuccess;
	unguard;
}

// native function bool LoadCommandsFromFile( string FileName, LevelInfo Level ): loads the script
// <ScriptPath>\<the level's MapName>\<FileName>.<ScriptExt>, or failing that <ScriptPath>\<FileName>.<ScriptExt>,
// or <ScriptPath>\Test\<FileName>.<ScriptExt>. A FileName with a folder in it is taken under ScriptPath as it is.
void UScriptControllerBase::execLoadCommandsFromFile( FFrame& Stack, RESULT_DECL )
{
	guard(UScriptControllerBase::execLoadCommandsFromFile);
	P_GET_STR(FileName);
	P_GET_OBJECT(ALevelInfo,Level);
	P_FINISH;

	DeleteData();

	FString ScriptPath, ScriptExt, MapName, Path;
	if( !GConfig->GetString( TEXT("Core.System"), TEXT("ScriptPath"), ScriptPath ) )
	{
		ScriptPath = TEXT("..\\Scripts");
		GLog->Logf( NAME_Warning, TEXT("ScriptPaths not set -- using '%s'"), *ScriptPath );
	}
	if( !GConfig->GetString( TEXT("Core.System"), TEXT("ScriptExt"), ScriptExt ) )
	{
		ScriptExt = TEXT("u2s");
		GLog->Logf( NAME_Warning, TEXT("ScriptExt not set -- using '%s'"), *ScriptExt );
	}
	if( appStrstr( *FileName, TEXT("\\") ) )
		Path = ScriptPath + TEXT("\\") + FileName + TEXT(".") + ScriptExt;
	else
	{
		if( Level->MapName.Len()==0 )
		{
			MapName = TEXT("Test");
			if( DebugMode & 2 )
				GLog->Logf( TEXT("MapName not set in LevelInfo -- using scripts from '%s' folder"), *MapName );
		}
		else
			MapName = Level->MapName;
		Path = ScriptPath + TEXT("\\") + MapName + TEXT("\\") + FileName + TEXT(".") + ScriptExt;
	}
	if( DebugMode & 2 )
		GLog->Logf( TEXT("Loading script #1 '%s'"), *Path );

	FString Text;
	if( !appLoadFileToString( Text, *Path, GFileManager ) )
	{
		Path = ScriptPath + TEXT("\\") + FileName + TEXT(".") + ScriptExt;
		if( DebugMode & 2 )
			GLog->Logf( TEXT("Loading script #2 '%s'"), *Path );
		if( !appLoadFileToString( Text, *Path, GFileManager ) )
		{
			Path = ScriptPath + TEXT("\\Test\\") + FileName + TEXT(".") + ScriptExt;
			if( DebugMode & 2 )
				GLog->Logf( TEXT("Loading script #3 '%s'"), *Path );
			if( !appLoadFileToString( Text, *Path, GFileManager ) )
			{
				*(UBOOL*)Result = 0;
				GLog->Logf( TEXT("%s couldn't load %s.%s (ScriptPath=%s, MapName=%s)"), U2S_WARNING, *FileName, *ScriptExt, *ScriptPath, *MapName );
				return;
			}
		}
	}
	*(UBOOL*)Result = ExtractCommandsAndPatchLabels( Text );
	unguard;
}
IMPLEMENT_FUNCTION( UScriptControllerBase, INDEX_NONE, execLoadCommandsFromFile );

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
