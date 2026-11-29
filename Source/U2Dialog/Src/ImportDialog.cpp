/*=============================================================================
	ImportDialog.cpp: reading dialog files, from the stock U2Dialog.dll.

	A dialog file (<DialogPath>\<directory>\<name>.<DialogExt>, in the retail
	game ..\Dialog\<map>\*.dlg; in a language other than int the directory
	<language>\<directory> when it has any, as ..\Dialog\frt\<map>\*.dlg)
	is a text file of sections like an .ini file,
	read through the config cache. A section is one object: a dialog node, a
	controller, or the engine's own section "Root" that lists the file's
	controllers ("Controller=") and conversations ("Conversation=", the root
	nodes of the dialog trees). A file without a "Root" section is one tree:
	its first section is the root node. Nodes name each other ("NextNode=B",
	or "File.B" for a node of another file of the directory), and a node is
	imported when it is first named.

	The stock importer is the UI's (Source/UI/Inc/ImportUI.h) put to another
	use: the same macros read a section's lines, split them into tokens and
	convert them (the stock DLL even keeps the guard name "ImportUI::StrToEnum").
	Each class reads its own lines in its Import function; they are all here,
	as they were in the stock source (its assertions name ImportDialog.cpp).
=============================================================================*/

#include "U2Dialog.h"
#include "ImportUI.h"

/*-----------------------------------------------------------------------------
	Importer state.
-----------------------------------------------------------------------------*/
#if !U2_STOCK_ABI && __STATIC_LINK	// The file being imported: the dialog importer's own. (ImportUI.h declares the UI's,
#define GetGFilename GetGDialogFilename	// which UI.dll does not export; one static binary links both, so this one is renamed.)
#endif
FString& GetGFilename()
{
	static FString GFilename;
	return GFilename;
}

// The directory being imported, below the dialog path.
static FString& GetGDirectory()
{
	static FString GDirectory;
	return GDirectory;
}

// The objects imported so far, by "File.Section".
static TMap<FString,ADialog*> GImported;

// The nodes named by "AbortNode=" and "ResumeNode=" lines, by name: each becomes a tree of its own, for a
// special event (ADialogEngine::LoadDialogFiles).
static TMap<FString,ADialogNode*> GSpecialEventNodes;

/*-----------------------------------------------------------------------------
	Files.
-----------------------------------------------------------------------------*/

// The name of the first section of a file ("[Name]" on a line of its own), read from the file's text.
// Empty when there is none.
static FString GetFirstSection( FString Filename )
{
	guard(ImportDialog::GetFirstSection);
	FString SectionName;
	FString Text;
	if( appLoadFileToString( Text, *Filename ) )
	{
		// (The text is cut into lines in place.)
		TCHAR* Ptr = const_cast<TCHAR*>( *Text );
		UBOOL bDone = 0;
		while( !bDone )
		{
			while( *Ptr=='\r' || *Ptr=='\n' )
				Ptr++;
			TCHAR* Start = Ptr;
			while( *Ptr && *Ptr!='\r' && *Ptr!='\n' )
				Ptr++;
			if( !*Ptr )
				bDone = 1;
			*Ptr++ = 0;
			if( Start[0]=='/' && Start[1]=='/' )
			{
				// A comment. (The stock code then runs on to the next end of line: after "\r\n" that is
				// the "\n" right here, in a file with bare line feeds it is the end of the following line.)
				while( *Ptr && *Ptr!='\r' && *Ptr!='\n' )
					Ptr++;
			}
			else if( Start[0]=='[' && Start[appStrlen(Start)-1]==']' )
			{
				Start[appStrlen(Start+1)] = 0;
				SectionName = Start+1;
				bDone = 1;
			}
		}
	}
	else
		debugf( NAME_Warning, TEXT("ImportDialog::GetFirstSection: Unable to read the first section of (%s)"), *Filename );
	return SectionName;
	unguard;
}

// Where the dialog files are: "DialogPath" of [Core.System].
static FString& GetDialogPath()
{
	guard(ImportDialog::GetDialogPath);
	static FString DialogPath;
	if( DialogPath == TEXT("") )
	{
		if( !GConfig->GetString( TEXT("Core.System"), TEXT("DialogPath"), DialogPath ) )
		{
			DialogPath += TEXT("..");
			DialogPath += TEXT("\\");
			DialogPath += TEXT("Dialog");
			debugf( NAME_Log, TEXT("DialogPath not set -- using '%s'"), *DialogPath );
		}
	}
	return DialogPath;
	unguard;
}

// Their extension: "DialogExt" of [Core.System].
static FString& GetDialogExt()
{
	guard(ImportDialog::GetDialogExt);
	static FString DialogExt;
	if( DialogExt == TEXT("") )
	{
		if( !GConfig->GetString( TEXT("Core.System"), TEXT("DialogExt"), DialogExt ) )
		{
			DialogExt += TEXT("dlg");
			debugf( NAME_Log, TEXT("DialogExt not set -- using '%s'"), *DialogExt );
		}
	}
	return DialogExt;
	unguard;
}

// The dialog files of a folder below the dialog path, with their paths.
static void FindDialogFilesIn( const FString& Folder, TArray<FString>& Files )
{
	guard(ImportDialog::FindDialogFilesIn);
	FString Wildcard, Path;
	Path = GetDialogPath();
	Path += TEXT("\\");
	Path += Folder;
	Path += TEXT("\\");
	Wildcard = Path;
	Wildcard += TEXT("*.");
	Wildcard += GetDialogExt();
	Files = GFileManager->FindFiles( *Wildcard, 1, 0 );
	for( INT i=0; i<Files.Num(); i++ )
		Files(i).Insert( Path, 0 );
	unguard;
}

// The folder below the dialog path that a directory's files are read from: in a language other than int,
// <language>\<directory> when it holds dialog files, else the directory.
static FString GetDialogFolder( const FString& Directory )
{
	guard(ImportDialog::GetDialogFolder);
	if( appStricmp( UObject::GetLanguage(), TEXT("int") )!=0 )
	{
		FString Folder = FString::Printf( TEXT("%s\\%s"), UObject::GetLanguage(), *Directory );
		TArray<FString> Files;
		FindDialogFilesIn( Folder, Files );
		if( Files.Num() )
			return Folder;
	}
	return Directory;
	unguard;
}

/*-----------------------------------------------------------------------------
	Objects.
-----------------------------------------------------------------------------*/

static ADialog* ImportDialog( AActor* Allocator, UClass* Class, FString Name );

// Imports an object of another file.
static ADialog* LoadDialog( AActor* Allocator, UClass* Class, FString Filename, FString Name )
{
	guard(ImportDialog::LoadDialog);
	FString OldFilename = GetGFilename();
	GetGFilename() = Filename;
	ADialog* Dialog = ImportDialog( Allocator, Class, Name );
	GetGFilename() = OldFilename;
	return Dialog;
	unguard;
}

// The object a section describes: the one imported for it before, or a new actor of Class, spawned in the
// allocator's level, that reads the section. "File.Section" is a section of another file of the directory
// being imported, a plain name one of the file being imported. NULL when there is no such section.
static ADialog* ImportDialog( AActor* Allocator, UClass* Class, FString Name )
{
	guard(ImportDialog::ImportDialog);
	check(Allocator);
	check(Class);

	ADialog* Dialog;
	FString File, Section;
	if( Name.Split( TEXT("."), &File, &Section ) )
	{
		Dialog = GImported.FindRef( FString::Printf( TEXT("%s.%s"), *File, *Section ) );
		if( !Dialog )
		{
			FString Filename;
			Filename = GetDialogPath();
			Filename += TEXT("\\");
			Filename += GetGDirectory();
			Filename += TEXT("\\");
			Filename += File;
			Filename += TEXT(".");
			Filename += GetDialogExt();
			Dialog = LoadDialog( Allocator, Class, FString(*Filename), FString(*Section) );
			GImported.Set( *FString::Printf( TEXT("%s.%s"), *File, *Section ), Dialog );
		}
	}
	else
	{
		Dialog = GImported.FindRef( FString::Printf( TEXT("%s.%s"), *GetGFilename(), *Name ) );
		if( !Dialog )
		{
			SectionData SectionMap = GConfig->GetSectionPrivate( *Name, 0, 1, *GetGFilename() );
			if( SectionMap )
			{
				Dialog = CastChecked<ADialog>( Allocator->GetLevel()->SpawnActor( Class, NAME_None, FVector(0,0,0), FRotator(0,0,0) ) );
				GImported.Set( *FString::Printf( TEXT("%s.%s"), *GetGFilename(), *Name ), Dialog );
				Dialog->Import( SectionMap );
			}
			else
				debugf( NAME_DevSpam, TEXT("ImportDialog::ImportDialog: Couldn't find dialog node '%s' in file '%s'"), *Name, *GetGFilename() );
		}
	}
	return Dialog;
	unguard;
}

/*-----------------------------------------------------------------------------
	ADialogEngine.
-----------------------------------------------------------------------------*/

// The dialog files of a directory, in the folder GetDialogFolder chooses, with their paths.
void ADialogEngine::FindDialogFiles( FString Directory, TArray<FString>& Files )
{
	guard(ImportDialog::FindDialogFiles);
	FindDialogFilesIn( GetDialogFolder( Directory ), Files );
	unguard;
}

// The engine's section ("Root") of a dialog file: the file's controllers and conversations.
void ADialogEngine::Import( SectionData Section )
{
	guard(ADialogEngine::Import);

	// The player's controller is the one called PLAYER.
	PARSE_LIST_BEGIN(Controller)
		DECLARE_NEXT_TOKEN(Name)
		ADialogController* DC;
		if( appStricmp( *Name, TEXT("PLAYER") )==0 )
			DC = Cast<ADialogControllerPlayer>( ImportDialog( this, ADialogControllerPlayer::StaticClass(), Name ) );
		else
			DC = Cast<ADialogControllerDefault>( ImportDialog( this, ADialogControllerDefault::StaticClass(), Name ) );
		if( DC )
			DControllers.AddUniqueItem( DC );
	PARSE_LIST_END

	PARSE_LIST_BEGIN(Conversation)
		DECLARE_NEXT_TOKEN(Name)
		FString TreeName = GetUnScoped( Name );
		ADialogNode* RootNode = Cast<ADialogNode>( ImportDialog( this, ADialogNode::StaticClass(), Name ) );
		AddDialogTree( TreeName, RootNode, false );
	PARSE_LIST_END

	unguard;
}

// Reads the dialog files of a directory, or the one of them named by File (with or without the extension).
void ADialogEngine::LoadDialogFiles( FString Directory, FString File )
{
	guard(ADialogEngine::LoadDialogFiles);
	FString RootName;
	TArray<FString> Files;

	// (A node of another file, "File.Node", is read from the same folder.)
	FString OldDirectory = GetGDirectory();
	GetGDirectory() = GetDialogFolder( Directory );

	FindDialogFilesIn( GetGDirectory(), Files );

	if( File != TEXT("") )
	{
		const TCHAR* Ext = appStrrchr( *File, '.' );
		if( !Ext || appStricmp( Ext+1, *GetDialogExt() )!=0 )
		{
			File += TEXT(".");
			File += GetDialogExt();
		}
		UBOOL bFound = 0;
		for( INT i=0; i<Files.Num(); i++ )
		{
			const TCHAR* Name = appStrrchr( *Files(i), '\\' );
			if( Name )
				Name++;
			else
				Name = *Files(i);
			if( appStricmp( Name, *File )==0 )
			{
				FString Found = Files(i);
				Files.Empty();
				new(Files)FString( Found );
				bFound = 1;
				break;
			}
		}
		if( !bFound )
			Files.Empty();
	}

	for( INT i=0; i<Files.Num(); i++ )
	{
		RootName = TEXT("Root");
		SectionData Section = GConfig->GetSectionPrivate( *RootName, 0, 1, *Files(i) );
		if( Section )
		{
			// The engine's own section.
			FString OldFilename = GetGFilename();
			GetGFilename() = Files(i);
			Import( Section );
			GetGFilename() = OldFilename;
		}
		else
		{
			// A file that is one tree.
			RootName = GetFirstSection( Files(i) );
			ADialogNode* RootNode = Cast<ADialogNode>( LoadDialog( this, ADialogNode::StaticClass(), FString(*Files(i)), RootName ) );
			AddDialogTree( RootName, RootNode, false );
		}
	}

	GetGDirectory() = OldDirectory;

	// The abort and resume nodes the files named.
	for( TMap<FString,ADialogNode*>::TIterator It(GSpecialEventNodes); It; ++It )
	{
		debugf( TEXT("Adding imported tree: %s"), *It.Key() );
		AddDialogTree( It.Key(), It.Value(), true );
	}

	GImported.Empty();
	GSpecialEventNodes.Empty();
	unguard;
}

/*-----------------------------------------------------------------------------
	ADialogController.
-----------------------------------------------------------------------------*/

// A controller's section: "Speaker=" and the dialogs for the ends of conversations,
// "AbortNode=Node,OtherSpeaker,Ending" and "ResumeNode=" (Ending is an EDialogEnding without its prefix;
// all aborts when left out).
void ADialogController::Import( SectionData Section )
{
	guard(ADialogController::Import);

	BEGIN_PARSE
		PARSE(Speaker) DCSpeaker = NEXT_TOKEN;
	END_PARSE

	PARSE_LIST_BEGIN(AbortNode)
		DECLARE_NEXT_TOKEN(NodeName)
		DECLARE_NEXT_TOKEN_OPTX(OtherSpeaker,TEXT(""))
		DECLARE_NEXT_TOKEN_ENUM_EX_OPTX(EDialogEnding,U2Dialog,Ending,DIALOGENDING_AllAborts)
		FString UnScoped = GetUnScoped( NodeName );
		ADialogNode* Node = Cast<ADialogNode>( ImportDialog( this, ADialogNode::StaticClass(), NodeName ) );
		GSpecialEventNodes.Set( *UnScoped, Node );
		SetAbortNodeDefault( UnScoped, OtherSpeaker, Ending );
	PARSE_LIST_END

	PARSE_LIST_BEGIN(ResumeNode)
		DECLARE_NEXT_TOKEN(NodeName)
		DECLARE_NEXT_TOKEN_OPTX(OtherSpeaker,TEXT(""))
		DECLARE_NEXT_TOKEN_ENUM_EX_OPTX(EDialogEnding,U2Dialog,Ending,DIALOGENDING_AllAborts)
		FString UnScoped = GetUnScoped( NodeName );
		ADialogNode* Node = Cast<ADialogNode>( ImportDialog( this, ADialogNode::StaticClass(), NodeName ) );
		GSpecialEventNodes.Set( *UnScoped, Node );
		SetResumeNodeDefault( UnScoped, OtherSpeaker, Ending );
	PARSE_LIST_END

	unguard;
}

/*-----------------------------------------------------------------------------
	ADialogControllerDefault.
-----------------------------------------------------------------------------*/

// (The stock function's guard carries the base class's name.)
void ADialogControllerDefault::Import( SectionData Section )
{
	guard(ADialogController::Import);
	Super::Import( Section );

	BEGIN_PARSE
		PARSE(Mood)		Mood		= NEXT_TOKEN_FLOAT;
		PARSE(Attitude)	Attitude	= NEXT_TOKEN_ENUM_EX(EDialogAttitude,U2Dialog);
	END_PARSE

	unguard;
}

/*-----------------------------------------------------------------------------
	ADialogNode.
-----------------------------------------------------------------------------*/

// A node's section. The delays given with a line ("Animation=Wave,Aida,50") are per cent of the line's length.
void ADialogNode::Import( SectionData Section )
{
	guard(ADialogNode::Import);

	BEGIN_PARSE
		PARSE(ShortText)		ShortText		= *ParseText;
		PARSE(LongText)			LongText		= *ParseText;
		PARSE(Speaker)			Speaker			= NEXT_TOKEN;
		PARSE(PreDelay)			PreDelay		= NEXT_TOKEN_FLOAT;
		PARSE(Delay)			PostDelay		= NEXT_TOKEN_FLOAT;
		PARSE(PostDelay)		PostDelay		= NEXT_TOKEN_FLOAT;
		PARSE(Priority)			Priority		= NEXT_TOKEN_INT;
		PARSE(Mood)				Mood			= NEXT_TOKEN_FLOAT;
		PARSE(Tone)				Tone			= NEXT_TOKEN_ENUM_EX(EDialogTone,U2Dialog);
		PARSE(ChangeTone)		ToneChange		= NEXT_TOKEN_ENUM_EX(EDialogTone,U2Dialog);
		PARSE(AudioDuration)	AudioDuration	= NEXT_TOKEN_FLOAT;
		PARSE(SpokenMax)		SpokenMax		= NEXT_TOKEN_INT;
		PARSE(Enabled)			bEnabled		= NEXT_TOKEN_BOOL;
		PARSE(HideChoices)		bHideChoices	= NEXT_TOKEN_BOOL;
		PARSE(UseBookmark)		UseBookmark		= NEXT_TOKEN_ENUM_EX(EDialogBoolean,U2Dialog);
		PARSE(LipSync)			bDoLipSync		= NEXT_TOKEN_BOOL;
		PARSE(TalkRadius)		TalkRadius		= NEXT_TOKEN_FLOAT;
		PARSE(SoundRadius)		SoundRadius		= NEXT_TOKEN_FLOAT;
		PARSE(SubtitleRadius)	SubtitleRadius	= NEXT_TOKEN_FLOAT;
		PARSE(Volume)			Volume			= NEXT_TOKEN_FLOAT;
		PARSE(Attitude)			Attitude		= NEXT_TOKEN_ENUM_EX(EDialogAttitude,U2Dialog);
		PARSE(TurnToSpeaker)	TurnToSpeaker	= NEXT_TOKEN_ENUM_EX(EDialogBoolean,U2Dialog);
		PARSE(SoundFile)
		{
			// The voice file and, optionally, an actor the sound comes from.
			DECLARE_NEXT_TOKEN(SoundFile)
			DECLARE_NEXT_TOKEN_OPTX(SoundActor,TEXT(""))
			Filename = SoundFile;
			if( SoundActor != TEXT("") )
				new(SoundSourceActors)FString( SoundActor );
		}
		PARSE(EndingFocus)
		{
			DECLARE_NEXT_TOKEN_OPTX(Focus,TEXT("None"))
			EndingFocus = Focus;
		}
		PARSE(Condition)
		{
			DECLARE_NEXT_TOKEN(Expression)
			Condition = new DialogCondition( const_cast<char*>(appToAnsi(*Expression)), Expression.Len() );
		}
	END_PARSE

	PARSE_LIST_BEGIN(SoundActor)
		new(SoundSourceActors)FString( NEXT_TOKEN );
	PARSE_LIST_END

	PARSE_LIST_BEGIN(UseGestures)
		DECLARE_NEXT_TOKEN_BOOL(bUse)
		DECLARE_NEXT_TOKEN_OPTX(Target,TEXT(""))
		DECLARE_NEXT_TOKEN_INT_OPTX(Percent,0)
		AddGestures( bUse, Target, Percent * 0.01f );
	PARSE_LIST_END

	PARSE_LIST_BEGIN(Satellite)
		DECLARE_NEXT_TOKEN_OPTX(Target,TEXT(""))
		DECLARE_NEXT_TOKEN_OPTX(Tracker,TEXT(""))
		DECLARE_NEXT_TOKEN_INT_OPTX(Percent,0)
		AddSatellite( Target, Tracker, Percent * 0.01f );
	PARSE_LIST_END

	PARSE_LIST_BEGIN(ChangeMood)
		DECLARE_NEXT_TOKEN_FLOAT(Amount)
		DECLARE_NEXT_TOKEN_OPTX(Who,TEXT(""))
		AddMoodChange( Amount, Who );
	PARSE_LIST_END

	PARSE_LIST_BEGIN(Animation)
		DECLARE_NEXT_TOKEN(AnimName)
		DECLARE_NEXT_TOKEN_OPTX(Target,TEXT(""))
		DECLARE_NEXT_TOKEN_INT_OPTX(Percent,0)
		AddAnimation( AnimName, Target, Percent * 0.01f );
	PARSE_LIST_END

	PARSE_LIST_BEGIN(Event)
		DECLARE_NEXT_TOKEN(EventName)
		DECLARE_NEXT_TOKEN_OPTX(Target,TEXT(""))
		DECLARE_NEXT_TOKEN_INT_OPTX(Percent,0)
		AddNodeEvent( EventName, Target, Percent * 0.01f );
	PARSE_LIST_END

	PARSE_LIST_BEGIN(ExitEvent)
		DECLARE_NEXT_TOKEN(EventName)
		DECLARE_NEXT_TOKEN_OPTX(Target,TEXT(""))
		AddExitEvent( EventName, Target );
	PARSE_LIST_END

	PARSE_LIST_BEGIN(EnableNode)
		AddEnable( NEXT_TOKEN, 1, 0 );
	PARSE_LIST_END

	PARSE_LIST_BEGIN(DisableNode)
		AddEnable( NEXT_TOKEN, 0, 0 );
	PARSE_LIST_END

	PARSE_LIST_BEGIN(EnableNodeOnExit)
		AddEnable( NEXT_TOKEN, 1, 1 );
	PARSE_LIST_END

	PARSE_LIST_BEGIN(DisableNodeOnExit)
		AddEnable( NEXT_TOKEN, 0, 1 );
	PARSE_LIST_END

	PARSE_LIST_BEGIN(PauseNPC)
		DECLARE_NEXT_TOKEN(Target)
		DECLARE_NEXT_TOKEN_INT_OPTX(Percent,0)
		AddNPCControl( 1, Target, Percent * 0.01f );
	PARSE_LIST_END

	PARSE_LIST_BEGIN(UnPauseNPC)
		DECLARE_NEXT_TOKEN(Target)
		DECLARE_NEXT_TOKEN_INT_OPTX(Percent,0)
		AddNPCControl( 0, Target, Percent * 0.01f );
	PARSE_LIST_END

	PARSE_LIST_BEGIN(NextNode)
		DECLARE_NEXT_TOKEN(NodeName)
		FString UnScoped = GetUnScoped( NodeName );
		ADialogNode* Node = Cast<ADialogNode>( ImportDialog( this, ADialogNode::StaticClass(), NodeName ) );
		AddNextNode( UnScoped, Node );
	PARSE_LIST_END

	PARSE_LIST_BEGIN(AbortNode)
		DECLARE_NEXT_TOKEN_OPTX(NodeName,TEXT(""))
		DECLARE_NEXT_TOKEN_OPTX(OtherSpeaker,TEXT(""))
		DECLARE_NEXT_TOKEN_ENUM_EX_OPTX(EDialogEnding,U2Dialog,Ending,DIALOGENDING_AllAborts)
		FString UnScoped = GetUnScoped( NodeName );
		ADialogNode* Node = Cast<ADialogNode>( ImportDialog( this, ADialogNode::StaticClass(), NodeName ) );
		GSpecialEventNodes.Set( *UnScoped, Node );
		SetAbortNode( UnScoped, OtherSpeaker, Ending );
	PARSE_LIST_END

	PARSE_LIST_BEGIN(ResumeNode)
		DECLARE_NEXT_TOKEN_OPTX(NodeName,TEXT(""))
		DECLARE_NEXT_TOKEN_OPTX(OtherSpeaker,TEXT(""))
		DECLARE_NEXT_TOKEN_ENUM_EX_OPTX(EDialogEnding,U2Dialog,Ending,DIALOGENDING_AllAborts)
		FString UnScoped = GetUnScoped( NodeName );
		ADialogNode* Node = Cast<ADialogNode>( ImportDialog( this, ADialogNode::StaticClass(), NodeName ) );
		GSpecialEventNodes.Set( *UnScoped, Node );
		SetResumeNode( UnScoped, OtherSpeaker, Ending );
	PARSE_LIST_END

	unguard;
}
