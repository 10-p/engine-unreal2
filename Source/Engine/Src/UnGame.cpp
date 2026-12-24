/*=============================================================================
	UnGame.cpp: Unreal game engine.
	Copyright 1997-1999 Epic Games, Inc. All Rights Reserved.

	Revision history:
		* Created by Tim Sweeney
=============================================================================*/

#include "EnginePrivate.h"
#include "UnNet.h"
#include "UnLinker.h"
#include "FTimerManager.h"
#include "UnUIScale.h"

#include "SafeBuild.h"	// IP_Checking support. (requires wsock32.lib)

/*-----------------------------------------------------------------------------
	Object class implementation.
-----------------------------------------------------------------------------*/

IMPLEMENT_CLASS(UGameEngine);

/*-----------------------------------------------------------------------------
	cleanup!!
-----------------------------------------------------------------------------*/

//
// Draws a frame while something that takes long happens, with the view dimmed. (Stock 0x1038d3c0.)
//
void UGameEngine::PaintProgress()
{
	guard(PaintProgress);

	UViewport* Viewport=Client->Viewports(0);

	FVector SavedFlashFog   = Viewport->Actor->FlashFog;
	Viewport->Actor->FlashFog = FVector(0.f,0.1f,0.25f);
	FVector SavedFlashScale = Viewport->Actor->FlashScale;
	Viewport->Actor->FlashScale = FVector(0.2f,0.2f,0.2f);

	Draw( Viewport, 1, NULL, NULL );
	if( FramePresentPending )
	{
		Viewport->Present();
		FramePresentPending = 0;
	}

	Viewport->Actor->FlashFog   = SavedFlashFog;
	Viewport->Actor->FlashScale = SavedFlashScale;

	unguard;
}

// While a level loads, the loading bar's frames are this far apart at least: each present can wait for the display's
// next refresh, and a level has thousands of actors.
static const DOUBLE LoadingBarFrameSeconds = 1.0 / 30.0;
static DOUBLE LoadingBarFrameEnd = 0.0;

// One more of the level's actors is loaded: the console's share of them.
static void MoveLoadingBar( UConsole* Console, INT& LoadedCount, INT TotalCount )
{
	LoadedCount++;
	Console->LevelLoadingPct = TotalCount>0 ? Clamp( (FLOAT)LoadedCount / (FLOAT)TotalCount, 0.f, 1.f ) : 0.f;
}

//
// Draws the console alone, with the share of the level's actors that are loaded: the loading bar. Called for every
// actor a level loads (retail only; stock 0x1038d1d0); an actor within LoadingBarFrameSeconds of the last frame
// moves the bar without one.
//
void UGameEngine::UpdateProgress()
{
	guard(UGameEngine::UpdateProgress);

	if( Client && Client->Viewports.Num()>0 )
	{
		UViewport* Viewport = Client->Viewports(0);

		// Between levels the viewport has no player: the loading controller stands in.
		if( !Viewport->Actor )
		{
			Viewport->Actor = LevelLoadingController;
			LevelLoadingController->Player = Viewport;
		}

		if( GIsLoadingLevel && appSeconds() - LoadingBarFrameEnd < LoadingBarFrameSeconds )
		{
			if( Viewport->Console )
				MoveLoadingBar( Viewport->Console, LevelLoadingActorCount, LevelLoadingTotalActorCount );
			return;
		}

		if( FramePresentPending )
		{
			Viewport->Present();
			FramePresentPending = 0;
		}

		if( Viewport->Lock(NULL,NULL) )
		{
			FSimpleSceneNode SceneNode(Viewport);

			Viewport->RI->Clear(0,FColor(0,0,0),1,1.0f,1,~DEPTH_COMPLEXITY_MASK(Viewport));
			Viewport->Precaching = 0;
			Viewport->RI->PushState();

			if( Viewport->Console )
			{
				MoveLoadingBar( Viewport->Console, LevelLoadingActorCount, LevelLoadingTotalActorCount );
				Viewport->Console->PreRender( &SceneNode );
				Viewport->Console->PostRender( &SceneNode );
			}

			Viewport->RI->PopState();
			Viewport->Unlock();
			FramePresentPending = 1;
		}

		if( FramePresentPending )
		{
			Viewport->Present();
			FramePresentPending = 0;
		}
		LoadingBarFrameEnd = appSeconds();
	}

	unguard;
}

INT UGameEngine::ChallengeResponse( INT Challenge )
{
	guard(UGameEngine::ChallengeResponse);
	return (Challenge*237) ^ (0x93fe92Ce) ^ (Challenge>>16) ^ (Challenge<<16);
	unguard;
}

void UGameEngine::UpdateConnectingMessage()
{
	guard(UGameEngine::UpdateConnectingMessage);
	if( GPendingLevel && Client && Client->Viewports.Num() )
	{
		if( Client->Viewports(0)->Actor->ProgressTimeOut<Client->Viewports(0)->Actor->Level->TimeSeconds )
		{
			TCHAR Msg1[256], Msg2[256];
			if( GPendingLevel->DemoRecDriver )
			{
				appSprintf( Msg1, TEXT("") );
				appSprintf( Msg2, *GPendingLevel->URL.Map );
			}
			else
			{
				appSprintf( Msg1, LocalizeProgress(TEXT("ConnectingText"),TEXT("Engine")) );
				appSprintf( Msg2, LocalizeProgress(TEXT("ConnectingURL"),TEXT("Engine")), *GPendingLevel->URL.Host, *GPendingLevel->URL.Map );
			}
			SetProgress( Msg1, Msg2, 60.f );
		}
	}
	unguard;
}
void UGameEngine::BuildServerMasterMap( UNetDriver* NetDriver, ULevel* InLevel )
{
	guard(UGameEngine::BuildServerMasterMap);
	check(NetDriver);
	check(InLevel);
	BeginLoad();
	{
		// Init LinkerMap.
		check(InLevel->GetLinker());
		NetDriver->MasterMap->AddLinker( InLevel->GetLinker() );

		// Load server-required packages.
		for( INT i=0; i<ServerPackages.Num(); i++ )
		{
			debugf( TEXT("Server Package: %s"), *ServerPackages(i) );
			ULinkerLoad* Linker = GetPackageLinker( NULL, *ServerPackages(i), LOAD_NoFail, NULL, NULL );
			if( NetDriver->MasterMap->AddLinker( Linker )==INDEX_NONE )
				debugf( TEXT("   (server-side only)") );
		}

		// Add GameInfo's package to map.
		check(InLevel->GetLevelInfo());
		check(InLevel->GetLevelInfo()->Game);
		check(InLevel->GetLevelInfo()->Game->GetClass()->GetLinker());
		NetDriver->MasterMap->AddLinker( InLevel->GetLevelInfo()->Game->GetClass()->GetLinker() );

		// Precompute linker info.
		NetDriver->MasterMap->Compute();
	}
	EndLoad();
	unguard;
}

/*-----------------------------------------------------------------------------
	Game init and exit.
-----------------------------------------------------------------------------*/

//
// Construct the game engine.
//
UGameEngine::UGameEngine()
: LastURL(TEXT(""))
{}

#if IP_CHECKING

static UBOOL s_bAuthorized=false;
static INT ValidIP [][4] = {
#if LEGEND_BUILD
	{ 66,95,39,-1 },	/* Legend subnet mask */
#endif
#if INFOGRAMES_BUILD
	{ 10,121,3,-1 },	/* Infogrames subnet mask */
#endif
#if TIM_HESS
	{ 10,121,3,38 },	/* Tim Hess */
#endif
#if ARON_DRAYER
	{ 10,121,3,x },		/* Aron Drayer */
#endif
#if MATT_POWERS
	{ 10,121,3,20 },	/* Matt Powers */
#endif
#if EPIC_BUILD
	{ 65,168,118,-1 },	/* Epic subnet mask */
#endif
#if NVIDIA_BUILD		/* nVidia developers */
	{ 172,16,194,16 },
	{ 172,16,193,173 },
	{ 172,16,194,52 },
#endif
#if ATARI_QA			/* Atari QA subnet masks */
	{ 10,21,50,-1 },
	{ 10,71,55,-1 },
#endif
};

static UBOOL GetHostIP( in_addr& HostAddr )
{
	guard(GetHostIP);
	UBOOL bSuccess=0;
	WSAData wsaData;
	char HostName[256];
	hostent* HostEnt;
	if(WSAStartup(MAKEWORD(1,1),&wsaData) != SOCKET_ERROR)
	{
		if(gethostname(HostName,sizeof(HostName)) != SOCKET_ERROR)
		{
			HostEnt = gethostbyname(HostName); 
			if(HostEnt && HostEnt->h_addrtype == PF_INET)
			{
				HostAddr = *(in_addr*)(*HostEnt->h_addr_list);
				bSuccess=1;
			}
		}
	}
	WSACleanup();
	return bSuccess;
	unguard;
}
#define IP(sin_addr,n) sin_addr.S_un.S_un_b.s_b##n
static void ValidateIP()
{
//	guard(ValidateIP);

	// s_bAuthorized=true; return; // DO NOT CHECK IN UNLESS COMMENTED OUT!

	struct in_addr Addr;
	if( GetHostIP(Addr) ){
		for(INT i=0;i<ARRAY_COUNT(ValidIP);i++)
			if
			(	(ValidIP[i][0]==-1 || ValidIP[i][0]==IP(Addr,1))
			&&	(ValidIP[i][1]==-1 || ValidIP[i][1]==IP(Addr,2))
			&&	(ValidIP[i][2]==-1 || ValidIP[i][2]==IP(Addr,3))
			&&	(ValidIP[i][3]==-1 || ValidIP[i][3]==IP(Addr,4))
			)	{ s_bAuthorized=true; return; } //valid
	}
	appErrorf(TEXT("D3D Driver: Requires newer version of DirectX."));	// diversionary tactics.  :)
//	unguard;
}
#undef IP
#endif

//
// Initialize the game engine.
//
// (0x10640d90 of the stock DLL; UGameEngine::Init reads it from the ini file and nothing of the code read so far uses it.)
static FString GEngineHeader;

// The dynamic music (retail only; Src/Retail/UnMusicScript.cpp).
ENGINE_API void DMSendEvents( ULevel* Level );
ENGINE_API void DMShutdown();

#if U2_RETAIL
static void UfrontSyncSaveSlotNames();
#endif

void UGameEngine::Init()
{
	guard(UGameEngine::Init);

	// (The retail game's Init: stock 0x1038f460.)
	check(sizeof(*this)==GetClass()->GetPropertiesSize());

	// Core's table of native function pointers.
	InitGNativeUFunctionPtrs();

	// Call base.
	UEngine::Init();

	GEngineHeader = GConfig->GetStr( TEXT("Engine.Engine"), TEXT("Header") );

	// Init variables.
	GLevel = NULL;

	// Delete temporary files in cache.
	appCleanFileCache();

	// If not a dedicated server.
	if( GIsClient )
	{	
		// Init client.
		LoadClass<UClient>( NULL, TEXT("Engine.Client"), NULL, LOAD_NoFail, NULL );
		UClass* ClientClass = StaticLoadClass( UClient::StaticClass(), NULL, TEXT("ini:Engine.Engine.ViewportManager"), NULL, LOAD_NoFail, NULL );
		Client = ConstructObject<UClient>( ClientClass );
		Client->Init( this );

		// Init Render Device
		UClass* RenDevClass = StaticLoadClass( URenderDevice::StaticClass(), NULL, TEXT("ini:Engine.Engine.RenderDevice"), NULL, LOAD_NoFail, NULL );
		GRenDev = ConstructObject<URenderDevice>( RenDevClass );
		GRenDev->Init();
	}
    
#ifdef WITH_KARMA
    KInitGameKarma(); // Init Karma physics.
#endif

	// Load the entry level.
	FString Error;
	if( Client )
	{
		if( !LoadMap( FURL(TEXT("Entry")), NULL, NULL, Error ) )
			appErrorf( LocalizeError(TEXT("FailedBrowse"),TEXT("Engine")), TEXT("Entry"), *Error );
		Exchange( GLevel, GEntry );

		// The controller the loading screens are seen through: at the entry level's LevelLoadingView, if it has one.
		if( !LevelLoadingController )
		{
			TObjectIterator<ALevelLoadingView> It;
			if( It )
				LevelLoadingController = (APlayerController*)GEntry->SpawnActor( APlayerController::StaticClass(), NAME_None, It->Location, It->Rotation );
			else
				LevelLoadingController = (APlayerController*)GEntry->SpawnActor( APlayerController::StaticClass(), NAME_None, FVector(0,0,0), FRotator(0,0,0) );
		}
#if U2_RETAIL
		// The save slots' names for the launcher, in step with the files.
		UfrontSyncSaveSlotNames();
#endif
	}

	// Create default URL.
	FURL DefaultURL;
	DefaultURL.LoadURLConfig( TEXT("DefaultPlayer"), TEXT("User") );

	// Enter initial world.
	TCHAR Parm[4096]=TEXT("");
	const TCHAR* Tmp = appCmdLine();
	if
	(	!ParseToken( Tmp, Parm, ARRAY_COUNT(Parm), 0 )
	||	(appStricmp(Parm,TEXT("SERVER"))==0 && !ParseToken( Tmp, Parm, ARRAY_COUNT(Parm), 0 ))
	||	Parm[0]=='-' )
		appStrcpy( Parm, *FURL::DefaultLocalMap );
	FURL URL( &DefaultURL, Parm, TRAVEL_Partial );
	if( !URL.Valid )
		appErrorf( LocalizeError(TEXT("InvalidUrl"),TEXT("Engine")), Parm );
	UBOOL Success = Browse( URL, NULL, Error );

	// If waiting for a network connection, go into the starting level.
	if( !Success && Error==TEXT("") && appStricmp( Parm, *FURL::DefaultLocalMap )!=0 )
		Success = Browse( FURL(&DefaultURL,*FURL::DefaultLocalMap,TRAVEL_Partial), NULL, Error );

	// Handle failure.
	if( !Success )
		appErrorf( LocalizeError(TEXT("FailedBrowse"),TEXT("Engine")), Parm, *Error );

	// Open initial Viewport.
	if( Client )
	{
		// Init input.!!Temporary
		UInput::StaticInitInput();

		// Create viewport.
		UViewport* Viewport = Client->NewViewport( NAME_None );

		// Create console.
		UClass* ConsoleClass = StaticLoadClass( UConsole::StaticClass(), NULL, TEXT("ini:Engine.Engine.Console"), NULL, LOAD_NoFail, NULL );
		Viewport->Console = ConstructObject<UConsole>( ConsoleClass );

		// Spawn play actor.
		FString Error;
		if( !GLevel->SpawnPlayActor( Viewport, ROLE_SimulatedProxy, URL, Error ) )
			appErrorf( TEXT("%s"), *Error );

		Viewport->Console->_Init( Viewport );
		GLevel->GetLevelInfo()->Game->eventNotifyHack();

		Viewport->Input->Init( Viewport );
		Viewport->OpenWindow( 0, 0, (INT) INDEX_NONE, (INT) INDEX_NONE, (INT) INDEX_NONE, (INT) INDEX_NONE );
		GLevel->DetailChange( Viewport->RenDev->HighDetailActors );

		// Initialize Audio.
		InitAudio();
		if( Audio )
			Audio->SetViewport( Viewport );
	}
	debugf( NAME_Init, TEXT("Game engine initialized") );

	unguard;
}

#if U2_RETAIL
//
// The settings of the class that have no script declaration of their own kind: the lists of server actors and
// server packages, in the [Engine.GameEngine] section. (Stock 0x1038ccf0.)
//
void UGameEngine::StaticConstructor()
{
	guard(UGameEngine::StaticConstructor);

	UArrayProperty* A = new(GetClass(),TEXT("ServerActors"),RF_Public)UArrayProperty( CPP_PROPERTY(ServerActors), TEXT("Settings"), CPF_Config );
	A->Inner = new(A,TEXT("StrProperty0"),RF_Public)UStrProperty;

	UArrayProperty* B = new(GetClass(),TEXT("ServerPackages"),RF_Public)UArrayProperty( CPP_PROPERTY(ServerPackages), TEXT("Settings"), CPF_Config );
	B->Inner = new(B,TEXT("StrProperty0"),RF_Public)UStrProperty;

	unguard;
}

//
// Before the engine is destroyed: the audio subsystem (UEngine::Exit), the level's net driver and the
// render device are deleted here. (Stock 0x1038cec0.)
//
void UGameEngine::Exit()
{
	guard(UGameEngine::Exit);

	Super::Exit();

	if( GLevel->NetDriver )
	{
		delete GLevel->NetDriver;
		GLevel->NetDriver = NULL;
	}

	if( GRenDev )
	{
		delete GRenDev;
		GRenDev = NULL;
	}

	unguard;
}
#endif

//
// Game exit.
//
void UGameEngine::Destroy()
{
	guard(UGameEngine::Destroy);

	// Game exit.
	if( GPendingLevel )
		CancelPending();
	GLevel = NULL;
	debugf( NAME_Exit, TEXT("Game engine shut down") );

#if U2_RETAIL
	// (Stock 0x1038cf60: Golem, Karma and the dynamic music go down here.)
	ULegendMesh::StaticShutdown( 1 );
#endif

#ifdef WITH_KARMA
    KGData->bShutdownPending = 1;
    KTermGameKarma();
#endif

#if U2_RETAIL
	DMShutdown();
#endif

	Super::Destroy();
	unguard;
}

//
// Progress text.
//
void UGameEngine::SetProgress( const TCHAR* Str1, const TCHAR* Str2, FLOAT Seconds )
{
	guard(UGameEngine::SetProgress);
	if( Client && Client->Viewports.Num() )
	{
		APlayerController* Actor = Client->Viewports(0)->Actor;
#if U2_RETAIL //(stock 0x1038df50) !!MERGE
		if( Seconds==-1.f )
		{
			// Upgrade message.
			if ( Actor->myHUD )
				Actor->myHUD->eventShowUpgradeMenu();
		}
#endif
		Actor->eventSetProgressMessage(0, Str1, FColor(255,255,255));
		Actor->eventSetProgressMessage(1, Str2, FColor(255,255,255));
		Actor->eventSetProgressTime(Seconds);
	}
	unguard;
}

/*-----------------------------------------------------------------------------
	Command line executor.
-----------------------------------------------------------------------------*/

//
// This always going to be the last exec handler in the chain. It
// handles passing the command to all other global handlers.
//
UBOOL UGameEngine::Exec( const TCHAR* Cmd, FOutputDevice& Ar )
{
	guard(UGameEngine::Exec);
	const TCHAR* Str=Cmd;
#if U2_RETAIL	// (Stock 0x1038fbe0: OPENMAP is OPEN.)
	if( ParseCommand( &Str, TEXT("OPEN") ) || ParseCommand( &Str, TEXT("OPENMAP") ) )
#else
	if( ParseCommand( &Str, TEXT("OPEN") ) )
#endif
	{
		FString Error;
		if( Client && Client->Viewports.Num() )
			SetClientTravel( Client->Viewports(0), Str, 0, TRAVEL_Partial );
		else
		if( !Browse( FURL(&LastURL,Str,TRAVEL_Partial), NULL, Error ) && Error!=TEXT("") )
			Ar.Logf( TEXT("Open failed: %s"), *Error );
		return 1;
	}
#if U2_RETAIL
	else if( ParseCommand( &Str, TEXT("UISCALE") ) )
	{
		// The UI scale (UnUIScale.h): UISCALE <n> sets and saves it (0: by the viewport's height); either way the
		// setting is printed (the HUD options' UI Scale reads it).
		FString Value;
		if( ParseToken( Str, Value, 0 ) )
			ufrontSetUIScale( appAtof( *Value ) );
		Ar.Logf( TEXT("%g"), ufrontUIScaleSetting() );
		return 1;
	}
#endif
	else if( ParseCommand( &Str, TEXT("START") ) )
	{
		FString Error;
		if( Client && Client->Viewports.Num() )
			SetClientTravel( Client->Viewports(0), Str, 0, TRAVEL_Absolute );
		else
		if( !Browse( FURL(&LastURL,Str,TRAVEL_Absolute), NULL, Error ) && Error!=TEXT("") )
			Ar.Logf( TEXT("Start failed: %s"), *Error );
		return 1;
	}
	else if( ParseCommand( &Str, TEXT("SERVERTRAVEL") ) && (GIsServer && !GIsClient) )
	{
		GLevel->GetLevelInfo()->eventServerTravel(Str,0);
		return 1;
	}
	else if( (GIsServer && !GIsClient) && ParseCommand( &Str, TEXT("SAY") ) )
	{
		GLevel->GetLevelInfo()->Game->eventBroadcast(NULL, Str, NAME_None);
		return 1;
	}
	else if( ParseCommand(&Str, TEXT("DISCONNECT")) )
	{
		FString Error;
		if( Client && Client->Viewports.Num() )
		{
			if( GLevel && GLevel->NetDriver && GLevel->NetDriver->ServerConnection && GLevel->NetDriver->ServerConnection->Channels[0] )
			{
				GLevel->NetDriver->ServerConnection->Channels[0]->Close();
				GLevel->NetDriver->ServerConnection->FlushNet();
			}
			if( GPendingLevel && GPendingLevel->NetDriver && GPendingLevel->NetDriver->ServerConnection && GPendingLevel->NetDriver->ServerConnection->Channels[0] )
			{
				GPendingLevel->NetDriver->ServerConnection->Channels[0]->Close();
				GPendingLevel->NetDriver->ServerConnection->FlushNet();
			}
			SetClientTravel( Client->Viewports(0), TEXT("?failed"), 0, TRAVEL_Absolute );
		}
		else
		if( !Browse( FURL(&LastURL,TEXT("?failed"),TRAVEL_Absolute), NULL, Error ) && Error!=TEXT("") )
			Ar.Logf( TEXT("Disconnect failed: %s"), *Error );
		return 1;
	}
	else if( ParseCommand(&Str, TEXT("RECONNECT")) )
	{
		FString Error;
		if( Client && Client->Viewports.Num() )
			SetClientTravel( Client->Viewports(0), *LastURL.String(), 0, TRAVEL_Absolute );
		else
		if( !Browse( FURL(LastURL), NULL, Error ) && Error!=TEXT("") )
			Ar.Logf( TEXT("Reconnect failed: %s"), *Error );
		return 1;
	}
	else if( ParseCommand(&Cmd,TEXT("EXIT")) || ParseCommand(&Cmd,TEXT("QUIT")))
	{
		if( GLevel && GLevel->NetDriver && GLevel->NetDriver->ServerConnection && GLevel->NetDriver->ServerConnection->Channels[0] )
		{
			GLevel->NetDriver->ServerConnection->Channels[0]->Close();
			GLevel->NetDriver->ServerConnection->FlushNet();
		}
		if( GPendingLevel && GPendingLevel->NetDriver && GPendingLevel->NetDriver->ServerConnection && GPendingLevel->NetDriver->ServerConnection->Channels[0] )
		{
			GPendingLevel->NetDriver->ServerConnection->Channels[0]->Close();
			GPendingLevel->NetDriver->ServerConnection->FlushNet();
		}
		Ar.Log( TEXT("Closing by request") );
		appRequestExit( 0 );
		return 1;
	}
	else if( ParseCommand( &Str, TEXT("GETCURRENTTICKRATE") ) )
	{
		Ar.Logf( TEXT("%f"), CurrentTickRate );
		return 1;
	}
	else if( ParseCommand( &Str, TEXT("GETMAXTICKRATE") ) )
	{
		Ar.Logf( TEXT("%f"), GetMaxTickRate() );
		return 1;
	}
	else if( ParseCommand( &Str, TEXT("GSPYLITE") ) )
	{
		FString Error;
		appLaunchURL( TEXT("GSpyLite.exe"), TEXT(""), &Error );
		return 1;
	}
#if U2_RETAIL
	else if( ParseCommand( &Str, TEXT("OBJCLEAN") ) )
	{
		// (retail only) Take the destroyed actors out of the level's list now.
		if( GLevel )
			GLevel->CleanupDestroyed( 1 );
		return 1;
	}
#endif
	else if( ParseCommand(&Str,TEXT("SAVEGAME")) )
	{
		if( appIsDigit(Str[0]) )
			SaveGame( appAtoi(Str) );
		return 1;
	}
	else if( ParseCommand( &Cmd, TEXT("CANCEL") ) )
	{
		static UBOOL InCancel = 0;
		if( !InCancel )	
		{
			//!!Hack for broken Input subsystem.  JP.
			//!!Inside LoadMap(), ResetInput() is called,
			//!!which can retrigger an Exec call.
			InCancel = 1;
			if( GPendingLevel )
			{
				if( GPendingLevel->TrySkipFile() )
				{
					InCancel = 0;
					return 1;
				}
				SetProgress( LocalizeProgress(TEXT("CancelledConnect"),TEXT("Engine")), TEXT(""), 2.f );
			}
			else
				SetProgress( TEXT(""), TEXT(""), 0.f );
			CancelPending();
			InCancel = 0;
		}
		return 1;
	}
    else if( ParseCommand(&Cmd,TEXT("SOUND_REBOOT"))  )
    {
        if( Audio )
        {
            UViewport* Viewport = Audio->GetViewport();
            delete Audio;
            InitAudio();
            if( Audio )
                Audio->SetViewport( Viewport );
#if U2_RETAIL	// (the game is told: its sounds and music have to start again)
			GLevel->GetLevelInfo()->Game->eventNotifyAudioSystemReset();
#endif
        }
		return 1;
    }
	else if( GLevel && GLevel->Exec( Cmd, Ar ) )
	{
		return 1;
	}
	else if( GLevel && GLevel->GetLevelInfo()->Game && GLevel->GetLevelInfo()->Game->ScriptConsoleExec(Cmd,Ar,NULL) )
	{
		return 1;
	}
#if U2_RETAIL
	else
	{
		// disallow set of actor property if network game (stock: every actor class but the game infos)
		if ( GLevel && (GLevel->GetLevelInfo()->NetMode == NM_Client) )
		{
			const TCHAR *Str = Cmd;
			if ( ParseCommand(&Str,TEXT("SET")) )
			{
				TCHAR ClassName[256];
				UClass* Class;
				if
				(	ParseToken( Str, ClassName, ARRAY_COUNT(ClassName), 1 )
				&&	(Class=FindObject<UClass>( ANY_PACKAGE, ClassName))!=NULL
				&&	Class->IsChildOf(AActor::StaticClass())
				&&	!Class->IsChildOf(AGameInfo::StaticClass()) )
					return 0;
			}
		}
		if( UEngine::Exec( Cmd, Ar ) )
			return 1;
		else
			return 0;
	}
#else
	else
	{
		// disallow set of pawn property if network game
		INT AllowSet = 1;
		if ( GLevel && (GLevel->GetLevelInfo()->NetMode == NM_Client) )
		{
			const TCHAR *Str = Cmd;
			if ( ParseCommand(&Str,TEXT("SET")) )
			{
				TCHAR ClassName[256];
				UClass* Class;
				if
				(	ParseToken( Str, ClassName, ARRAY_COUNT(ClassName), 1 )
				&&	(Class=FindObject<UClass>( ANY_PACKAGE, ClassName))!=NULL )
				{
					TCHAR PropertyName[256];
					UProperty* Property;
					if
					(	ParseToken( Str, PropertyName, ARRAY_COUNT(PropertyName), 1 )
					&&	(Property=FindField<UProperty>( Class, PropertyName))!=NULL )
					{
					if ( Class->IsChildOf(AActor::StaticClass()) 
							&& !Class->IsChildOf(AGameInfo::StaticClass()) 
							&& !(Property->PropertyFlags & (CPF_Config|CPF_GlobalConfig)) )
						{
						AllowSet = 0;
							debugf(
								TEXT("Not allowing set command: %u %u %u"),
								Class->IsChildOf(AActor::StaticClass()),
								!Class->IsChildOf(AGameInfo::StaticClass()),
								!(Property->PropertyFlags & (CPF_Config|CPF_GlobalConfig))
								);
						}
					}
				}
			}
		}
		if( AllowSet && UEngine::Exec( Cmd, Ar ) )
			return 1;
		else
			return 0;
	}
#endif

	unguard;
}

/*-----------------------------------------------------------------------------
	Serialization.
-----------------------------------------------------------------------------*/

//
// Serializer.
//
void UGameEngine::Serialize( FArchive& Ar )
{
	guard(UGameEngine::Serialize);
	Super::Serialize( Ar );

	Ar << GLevel << GEntry << GPendingLevel;

	unguardobj;
}

/*-----------------------------------------------------------------------------
	Game entering.
-----------------------------------------------------------------------------*/

//
// Cancel pending level.
//
void UGameEngine::CancelPending()
{
	guard(UGameEngine::CancelPending);
	if( GPendingLevel )
	{
		if( GPendingLevel->NetDriver && GPendingLevel->NetDriver->ServerConnection && GPendingLevel->NetDriver->ServerConnection->Channels[0] )
		{
			GPendingLevel->NetDriver->ServerConnection->Channels[0]->Close();
			GPendingLevel->NetDriver->ServerConnection->FlushNet();
		}
		delete GPendingLevel;
		GPendingLevel = NULL;
	}
	unguard;
}

//
// Match Viewports to actors.
//
static void MatchViewportsToActors( UClient* Client, ULevel* Level, const FURL& URL )
{
	guard(MatchViewportsToActors);

	for( INT i=0; i<Client->Viewports.Num(); i++ )
	{
		FString Error;
		UViewport* Viewport = Client->Viewports(i);
		debugf( NAME_Log, TEXT("Spawning new actor for Viewport %s"), Viewport->GetName() );
		if( !Level->SpawnPlayActor( Viewport, ROLE_SimulatedProxy, URL, Error ) )
			appErrorf( TEXT("%s"), *Error );
	}
	unguardf(( TEXT("(%s)"), *Level->URL.Map ));
}

//
UBOOL UGameEngine::Browse( FURL URL, const TMap<FString,FString>* TravelInfo, FString& Error )
{
	guard(UGameEngine::Browse);
	Error = TEXT("");
	const TCHAR* Option;

	// Convert .unreal link files.
	const TCHAR* LinkStr = TEXT(".unreal");//!!
	if( appStrstr(*URL.Map,LinkStr)-*URL.Map==appStrlen(*URL.Map)-appStrlen(LinkStr) )
	{
		debugf( TEXT("Link: %s"), *URL.Map );
		FString NewUrlString;
		if( GConfig->GetString( TEXT("Link")/*!!*/, TEXT("Server"), NewUrlString, *URL.Map ) )
		{
			// Go to link.
			URL = FURL( NULL, *NewUrlString, TRAVEL_Absolute );//!!
		}
		else
		{
			// Invalid link.
			guard(InvalidLink);
			Error = FString::Printf( LocalizeError(TEXT("InvalidLink"),TEXT("Engine")), *URL.Map );
			unguard;
			return 0;
		}
	}

	// Crack the URL.
	debugf( TEXT("Browse: %s"), *URL.String() );

	// Handle it.
	if( !URL.Valid )
	{
		// Unknown URL.
		guard(UnknownURL);
		Error = FString::Printf( LocalizeError(TEXT("InvalidUrl"),TEXT("Engine")), *URL.String() );
		unguard;
		return 0;
	}
	else if( URL.HasOption(TEXT("failed")) || URL.HasOption(TEXT("entry")) )
	{
		// Handle failure URL.
		guard(FailedURL);
		debugf( NAME_Log, LocalizeError(TEXT("AbortToEntry"),TEXT("Engine")) );
		if( GLevel && GLevel!=GEntry )
			ResetLoaders( GLevel->GetOuter(), 1, 0 );
		NotifyLevelChange();
		GLevel = GEntry;
		GLevel->GetLevelInfo()->LevelAction = LEVACT_None;
		check(Client && Client->Viewports.Num());
		MatchViewportsToActors( Client, GLevel, URL );
		if( Audio )
			Audio->SetViewport( Audio->GetViewport() );
		//CollectGarbage( RF_Native ); // Causes texture corruption unless you flush.
		if( URL.HasOption(TEXT("failed")) )
		{
			if( !GPendingLevel )
				SetProgress( LocalizeError(TEXT("ConnectionFailed"),TEXT("Engine")), TEXT(""), 6.f );
		}
		unguard;
		return 1;
	}
	else if( URL.HasOption(TEXT("pop")) )
	{
		// Pop the hub.
		guard(PopURL);
		if( GLevel && GLevel->GetLevelInfo()->HubStackLevel>0 )
		{
			TCHAR Filename[256], SavedPortal[256];
			appSprintf( Filename, TEXT("%s\\Game%i.usa"), *GSys->SavePath, GLevel->GetLevelInfo()->HubStackLevel-1 );	// (a URL: a '/' would start its portal)
			appStrcpy( SavedPortal, *URL.Portal );
			URL = FURL( &URL, Filename, TRAVEL_Partial );
			URL.Portal = SavedPortal;
		}
		else return 0;
		unguard;
	}
	else if( URL.HasOption(TEXT("restart")) )
	{
		// Handle restarting.
		guard(RestartURL);
		if( GLevel->GetLevelInfo()->Game )
			GLevel->GetLevelInfo()->Game->eventNotifyLevelRestart();
		URL = LastURL;
		unguard;
	}
	else if( (Option=URL.GetOption(TEXT("load="),NULL))!=NULL )
	{
		// Handle loadgame.
		guard(LoadURL);
		FString Error, Temp=FString::Printf( TEXT("%s\\Save%i.usa?load"), *GSys->SavePath, appAtoi(Option) );	// (a URL: a '/' would start its portal)
		if( LoadMap(FURL(&LastURL,*Temp,TRAVEL_Partial),NULL,NULL,Error) )
		{
			// Copy the hub stack.
			INT i;
			for( i=0; i<GLevel->GetLevelInfo()->HubStackLevel; i++ )
			{
				TCHAR Src[256], Dest[256];//!!
				appSprintf( Src, TEXT("%s") PATH_SEPARATOR TEXT("Save%i%i.usa"), *GSys->SavePath, appAtoi(Option), i );
				appSprintf( Dest, TEXT("%s") PATH_SEPARATOR TEXT("Game%i.usa"), *GSys->SavePath, i );
				GFileManager->Copy( Src, Dest );
			}
			while( 1 )
			{
				Temp = FString::Printf( TEXT("%s") PATH_SEPARATOR TEXT("Game%i.usa"), *GSys->SavePath, i++ );
				if( GFileManager->FileSize(*Temp)<=0 )
					break;
				GFileManager->Delete( *Temp );
			}
			LastURL = GLevel->URL;
			return 1;
		}
		else return 0;
		unguard;
	}

	// Handle normal URL's.
	if( URL.IsLocalInternal() )
	{
		// Local map file.
		guard(LocalMapURL);
		return LoadMap( URL, NULL, TravelInfo, Error )!=NULL;
		unguard;
	}
	else if( URL.IsInternal() && GIsClient )
	{
		// Network URL.
		guard(NetworkURL);
		if( GPendingLevel )
			CancelPending();
		GPendingLevel = new UNetPendingLevel( this, URL );
		if( !GPendingLevel->NetDriver )
		{
			SetProgress( TEXT("Networking Failed"), *GPendingLevel->Error, 6.f );
			delete GPendingLevel;
			GPendingLevel = NULL;
		}
		return 0;
		unguard;
	}
	else if( URL.IsInternal() )
	{
		// Invalid.
		guard(InvalidURL);
		Error = LocalizeError(TEXT("ServerOpen"),TEXT("Engine"));
		unguard;
		return 0;
	}
	else
	{
		// External URL.
		guard(ExternalURL);
		Client->Viewports(0)->Exec(TEXT("ENDFULLSCREEN"));
		appLaunchURL( *URL.String(), TEXT(""), &Error );
		unguard;
		return 0;
	}
	unguard;
}

//
// Notify that level is changing. (Stock 0x1038e0b0.)
//
void UGameEngine::NotifyLevelChange()
{
	guard(UGameEngine::NotifyLevelChange);

	if( Client && Client->Viewports.Num() && Client->Viewports(0)->Console )
	{
		Client->Viewports(0)->Console->eventNotifyLevelChange();
		GLevel->GetLevelInfo()->Game->eventNotifyLevelChange();

		// Make sure cinematic view is turned off when the level changes
		Client->Viewports(0)->bRenderCinematics = 0;
	}

	unguard;	
}

//
// Checks the level's navigation points: their size, and that they are static and cannot be deleted. (Stock
// 0x1038e190.)
//
void UGameEngine::FixUpLevel( )
{
	guard(UGameEngine::FixUpLevel);

	debugf(TEXT("Level is %s"), GLevel->GetFullName());
#if U2_RETAIL
	// The stock logs the path sizes here (ULevel's slot 0xb0) and leaves the actor list as loaded: the empty
	// slots after the level info stay, so no dynamic actor ends up among the first two, which are never ticked.
	GLevel->CheckPathSizes();
#else
	GLevel->CompactActors();
#endif

	INT NumErrors = 0;
	for( ANavigationPoint* Nav=GLevel->GetLevelInfo()->NavigationPointList; Nav; Nav=Nav->nextNavigationPoint )
	{
		ANavigationPoint* Default = (ANavigationPoint*)ANavigationPoint::StaticClass()->GetDefaultObject();
		if( Nav->IsA(ATeleporter::StaticClass()) )
		{
			if( Nav->CollisionRadius < Default->CollisionRadius || Nav->CollisionHeight < Default->CollisionHeight )
			{
				debugf( TEXT("Size for %s is %0.3f x %0.3f instead of at least %0.3f x %0.3f"), Nav->GetName(), Nav->CollisionRadius, Nav->CollisionHeight, Default->CollisionRadius, Default->CollisionHeight );
				NumErrors++;
			}
		}
		else if( Nav->CollisionRadius != Default->CollisionRadius || Nav->CollisionHeight != Default->CollisionHeight )
		{
			debugf( TEXT("Size for %s is %0.3f x %0.3f instead of %0.3f x %0.3f"), Nav->GetName(), Nav->CollisionRadius, Nav->CollisionHeight, Default->CollisionRadius, Default->CollisionHeight );
			NumErrors++;
		}
		if( Nav->GetClass()->GetDefaultActor()->bStatic != Nav->bStatic )
		{
			debugf( TEXT("bStatic was changed for %s"), Nav->GetName() );
			NumErrors++;
		}
		if( !Nav->bNoDelete )
		{
			debugf( TEXT("bNoDelete is false for %s"), Nav->GetName() );
			NumErrors++;
		}
	}
	if( NumErrors )
		appErrorf( TEXT("Level contains %d navigation points with errors. See log file for details."), NumErrors );

	unguard;
}
//
// Load a map.
//
ULevel* UGameEngine::LoadMap( const FURL& URL, UPendingLevel* Pending, const TMap<FString,FString>* TravelInfo, FString& Error )
{
	guard(UGameEngine::LoadMap);

	// (The retail game's LoadMap: stock 0x10390f00.)

	// The loading bar: how many actors the level had when it was loaded last (UpdateProgress counts them again).
	FString LevelName = URL.Map.InStr(TEXT("."))>=0 ? URL.Map.Left(URL.Map.InStr(TEXT("."))) : URL.Map;
	if( LevelName==TEXT("") )
		LevelName = TEXT("Default");
	if( !GConfig->GetInt( TEXT("LevelLoadingData"), *LevelName, LevelLoadingTotalActorCount ) )
	{
		LevelLoadingTotalActorCount = -1;
		debugf( NAME_Init, TEXT("Warning: [%s] Level-loading information not found, progress bar will not function properly"), *LevelName );
	}
	LevelLoadingActorCount = 0;

	Error = TEXT("");
	debugf( NAME_Log, TEXT("LoadMap: %s"), *URL.String() );
	GInitRunaway();

	// Notify of the level change, before we dissociate Viewport actors
	guard(NotifyLevelChange);
	if( GLevel )
		NotifyLevelChange();
	unguard;

	if( Audio )
		Audio->Exec( TEXT("MP3 STOP") );

	// Remember current level's stack level.
	INT SavedHubStackLevel = GLevel ? GLevel->GetLevelInfo()->HubStackLevel : 0;

	// Display loading screen.
	guard(LoadingScreen);
	if( Client && Client->Viewports.Num() && GLevel )
	{
		GLevel->GetLevelInfo()->LevelAction = LEVACT_Loading;
		GLevel->GetLevelInfo()->Pauser = NULL;
		PaintProgress();
		if( Audio )
			Audio->SetViewport( Audio->GetViewport() );
		GLevel->GetLevelInfo()->LevelAction = LEVACT_None;
	}
	unguard;

	// Get network package map.
	UPackageMap* PackageMap = NULL;
	if( Pending )
		PackageMap = Pending->GetDriver()->ServerConnection->PackageMap;

	// Verify that we can load all packages we need.
	UObject* MapParent = NULL;
	guard(VerifyPackages);
	try
	{ APP_THROWF_CATCHER
		BeginLoad();
		if( Pending )
		{
			// Verify that we can load everything needed for client in this network level.
			for( INT i=0; i<PackageMap->List.Num(); i++ )
				PackageMap->List(i).Linker = GetPackageLinker
				(
					PackageMap->List(i).Parent,
					NULL,
					LOAD_Verify | LOAD_Throw | LOAD_NoWarn | LOAD_NoVerify,
					NULL,
					&PackageMap->List(i).Guid
				);
			for( INT i=0; i<PackageMap->List.Num(); i++ )
				VerifyLinker( PackageMap->List(i).Linker );
			if( PackageMap->List.Num() )
				MapParent = PackageMap->List(0).Parent;
		}
		LoadObject<ULevel>( MapParent, TEXT("MyLevel"), *URL.Map, LOAD_Verify | LOAD_Throw | LOAD_NoWarn, NULL );
		EndLoad();
	}
	#if UNICODE
	catch( TCHAR* CatchError )
	#else
	catch( char* CatchError )
	#endif
	{
		// Safely failed loading.
		EndLoad();
		Error = CatchError;
        #if UNICODE
        TCHAR *e = CatchError;
        #else
        TCHAR *e = ANSI_TO_TCHAR(CatchError);
        #endif
		SetProgress( LocalizeError(TEXT("UrlFailed"),TEXT("Core")), e, 6.f );
		return NULL;
	}
	unguard;

	// Dissociate Viewport actors.
	guard(DissociateViewports);
	if( Client )
	{
		for( INT i=0; i<Client->Viewports.Num(); i++ )
		{
			APlayerController* Actor    = Client->Viewports(i)->Actor;
			ULevel*      Level          = Actor->GetLevel();
			Actor->Player               = NULL;
			Client->Viewports(i)->Actor = NULL;
			if ( Actor->Pawn )
				Level->DestroyActor(Actor->Pawn);
			Level->DestroyActor( Actor );
		}
	}
	unguard;

	UObject::CleanupDeleted();

	// Clean up game state.
	guard(ExitLevel);
	if( GLevel )
	{
		// Shut down.
		ResetLoaders( GLevel->GetOuter(), 1, 0 );
		if( GLevel->NetDriver )
		{
			delete GLevel->NetDriver;
			GLevel->NetDriver = NULL;
		}
		if( GLevel->DemoRecDriver )
		{
			delete GLevel->DemoRecDriver;
			GLevel->DemoRecDriver = NULL;
		}
		if( URL.HasOption(TEXT("push")) )
		{
			// Save the current level minus players actors.
			GLevel->CleanupDestroyed( 1 );
			TCHAR Filename[256];
			appSprintf( Filename, TEXT("%s") PATH_SEPARATOR TEXT("Game%i.usa"), *GSys->SavePath, SavedHubStackLevel );
			SavePackage( GLevel->GetOuter(), GLevel, 0, Filename, GLog );
		}
		GLevel = NULL;
	}
	unguard;

	// The old level's timers go with it.
	FTimerManager::FreeInstance();

	// Load the level and all objects under it, using the proper Guid. The entry level shows the loading message
	// meanwhile, and every actor that is loaded moves the loading bar (GIsLoadingLevel).
	guard(LoadLevel);
	GIsLoadingLevel = 1;
	if( GEntry )
		GEntry->GetLevelInfo()->LevelAction = LEVACT_Loading;
	GLevel = LoadObject<ULevel>( MapParent, TEXT("MyLevel"), *URL.Map, LOAD_NoFail, NULL );
	if( GEntry )
		GEntry->GetLevelInfo()->LevelAction = LEVACT_None;
	GIsLoadingLevel = 0;
	unguard;

	// Remember the count of actors for the next time's loading bar.
	if( LevelLoadingActorCount )
		GConfig->SetInt( TEXT("LevelLoadingData"), *LevelName, LevelLoadingActorCount );

	if( GEntry )
		GEntry->GetLevelInfo()->LevelAction = LEVACT_Initializing;
	UpdateProgress();

	// If pending network level.
	if( Pending )
	{
		// If playing this network level alone, ditch the pending level.
		if( Pending && Pending->LonePlayer )
			Pending = NULL;

		// Setup network package info.
		PackageMap->Compute();
		for( INT i=0; i<PackageMap->List.Num(); i++ )
			if( PackageMap->List(i).LocalGeneration!=PackageMap->List(i).RemoteGeneration )
				Pending->GetDriver()->ServerConnection->Logf( TEXT("HAVE GUID=%s GEN=%i"), PackageMap->List(i).Guid.String(), PackageMap->List(i).LocalGeneration );
	}

	// Verify classes.
	guard(VerifyClasses);
	UBOOL Mismatch = false;
	#define VERIFY_CLASS_SIZES
	#define NAMES_ONLY
	#define AUTOGENERATE_NAME(name)
	#define AUTOGENERATE_FUNCTION(cls,idx,name)
#if U2_RETAIL
	#include "Retail/EngineClasses.h"
#else
	#include "EngineClasses.h"
#endif
	#undef AUTOGENERATE_FUNCTION
	#undef AUTOGENERATE_NAME
	#undef NAMES_ONLY
	#undef VERIFY_CLASS_SIZES
	if( Mismatch )
		appErrorf(TEXT("C++/ Script class size mismatch"));

	VERIFY_CLASS_OFFSET( A, Actor,       Owner         );
	VERIFY_CLASS_OFFSET( A, Actor,       TimerCounter  );
	VERIFY_CLASS_OFFSET( A, PlayerController,  Player  );
	VERIFY_CLASS_OFFSET( A, Pawn,  Health );
  
    VERIFY_CLASS_SIZE( UCanvas );
    VERIFY_CLASS_SIZE( UCubemap );
    VERIFY_CLASS_SIZE( UEngine );
    VERIFY_CLASS_SIZE( UGameEngine );
    VERIFY_CLASS_SIZE( UPalette );
    VERIFY_CLASS_SIZE( UPlayer );
    VERIFY_CLASS_SIZE( UTexture );
	unguard;

	// Get LevelInfo.
	check(GLevel);
	ALevelInfo* Info = GLevel->GetLevelInfo();
	Info->ComputerName = appComputerName();

	// Handle pushing.
	guard(ProcessHubStack);
	Info->HubStackLevel
	=	URL.HasOption(TEXT("load")) ? Info->HubStackLevel
	:	URL.HasOption(TEXT("push")) ? SavedHubStackLevel+1
	:	URL.HasOption(TEXT("pop" )) ? Max(SavedHubStackLevel-1,0)
	:	URL.HasOption(TEXT("peer")) ? SavedHubStackLevel
	:	                              0;
	unguard;

	// Handle pending level.
	guard(ActivatePending);
	if( Pending )
	{
		check(Pending==GPendingLevel);

		// Hook network driver up to level.
		GLevel->NetDriver = Pending->NetDriver;
		if( GLevel->NetDriver )
			GLevel->NetDriver->Notify = GLevel;

		// Hook demo playback driver to level
		GLevel->DemoRecDriver = Pending->DemoRecDriver;
		if( GLevel->DemoRecDriver )
			GLevel->DemoRecDriver->Notify = GLevel;

		// Setup level.
		GLevel->GetLevelInfo()->NetMode = NM_Client;
	}
	else check(!GLevel->NetDriver);
	unguard;

	// Set level info.
	guard(InitLevel);
	if( !URL.GetOption(TEXT("load"),NULL) )
		GLevel->URL = URL;
	Info->EngineVersion = FString::Printf( TEXT("%i"), ENGINE_VERSION );
	Info->MinNetVersion = FString::Printf( TEXT("%i"), ENGINE_MIN_NET_VERSION );
	GLevel->Engine = this;
	if( TravelInfo )
		GLevel->TravelInfo = *TravelInfo;
	unguard;

	// Purge unused objects and flush caches.
	guard(Cleanup);
	if( appStricmp(GLevel->GetOuter()->GetName(),TEXT("Entry"))!=0 )
	{
		Flush(0);
		{for( TObjectIterator<AActor> It; It; ++It )
			if( It->IsIn(GLevel->GetOuter()) )
				It->SetFlags( RF_EliminateObject );}
		{for( INT i=0; i<GLevel->Actors.Num(); i++ )
			if( GLevel->Actors(i) )
				GLevel->Actors(i)->ClearFlags( RF_EliminateObject );}
		CollectGarbage( RF_Native );
	}
	unguard;

	// Tell the audio driver to clean up.
	if( Audio )
		Audio->CleanUp();

	// An actor that is in the list twice would be ticked and destroyed twice.
	INT NumDuplicates = 0;
	for( INT i=0; i<GLevel->Actors.Num(); i++ )
		if( GLevel->Actors(i) )
			for( INT j=i+1; j<GLevel->Actors.Num(); j++ )
				if( GLevel->Actors(i)==GLevel->Actors(j) )
				{
					NumDuplicates++;
					GWarn->Logf( TEXT("%s is in Actor list more than once!"), GLevel->Actors(i)->GetFullName(), GLevel->GetOuter()->GetName() );
				}
	if( NumDuplicates )
		appErrorf( TEXT("Actor list contains multiple entries (%d). See log file for details. Use clean command to fix."), NumDuplicates, GLevel->GetOuter()->GetName() );

	// Init collision.
	GLevel->SetActorCollision( 1 );

	// Setup zone distance table for sound damping. Fast enough: Approx 3 msec.
	guard(SetupZoneTable);
	QWORD OldConvConn[64];
	QWORD ConvConn[64];
	for( INT i=0; i<64; i++ )
	{
		for( INT j=0; j<64; j++ )
		{
			OldConvConn[i] = GLevel->Model->Zones[i].Connectivity;
			if( i == j )
				GLevel->ZoneDist[i][j] = 0;
			else
				GLevel->ZoneDist[i][j] = 255;
		}
	}
	for( INT i=1; i<64; i++ )
	{
		for( INT j=0; j<64; j++ )
			for( INT k=0; k<64; k++ )
				if( (GLevel->ZoneDist[j][k] > i) && ((OldConvConn[j] & ((QWORD)1 << k)) != 0) )
					GLevel->ZoneDist[j][k] = i;
		for( INT j=0; j<64; j++ )
			ConvConn[j] = 0;
		for( INT j=0; j<64; j++ )
			for( INT k=0; k<64; k++ )
				if( (OldConvConn[j] & ((QWORD)1 << k)) != 0 )
					ConvConn[j] = ConvConn[j] | OldConvConn[k];
		for( INT j=0; j<64; j++ )
			OldConvConn[j] = ConvConn[j];
	}
	unguard;

	// Update the LevelInfo's time.
	GLevel->UpdateTime(Info);

	// Init the game info.
	TCHAR Options[1024]=TEXT("");
	TCHAR GameClassName[256]=TEXT("");
	FString Error=TEXT("");
	guard(InitGameInfo);
	for( INT i=0; i<URL.Op.Num(); i++ )
	{
		appStrcat( Options, TEXT("?") );
		appStrcat( Options, *URL.Op(i) );
		Parse( *URL.Op(i), TEXT("GAME="), GameClassName, ARRAY_COUNT(GameClassName) );
	}
	if( GLevel->IsServer() && !Info->Game )
	{
		// Get the GameInfo class.
		UClass* GameClass=NULL;
		if ( GameClassName[0] )
			GameClass = StaticLoadClass( AGameInfo::StaticClass(), NULL, GameClassName, NULL, LOAD_NoFail, PackageMap );
		if( !GameClass && Info->DefaultGameType.Len() > 0 )
			GameClass = StaticLoadClass( AGameInfo::StaticClass(), NULL, *(Info->DefaultGameType), NULL, LOAD_NoFail, PackageMap );
		if( !GameClass && appStricmp(GLevel->GetOuter()->GetName(),TEXT("Entry"))==0 )
			GameClass = AGameInfo::StaticClass();
		if( !GameClass ) 
			GameClass = StaticLoadClass( AGameInfo::StaticClass(), NULL, Client ? TEXT("ini:Engine.Engine.DefaultGame") : TEXT("ini:Engine.Engine.DefaultServerGame"), NULL, LOAD_NoFail, PackageMap );
        if ( !GameClass ) 
			GameClass = AGameInfo::StaticClass();

		// Spawn the GameInfo.
		debugf( NAME_Log, TEXT("Game class is '%s'"), GameClass->GetName() );
		Info->Game = (AGameInfo*)GLevel->SpawnActor( GameClass );
		check(Info->Game!=NULL);
	}
	unguard;

	// Listen for clients.
	guard(Listen);
	if( !Client || URL.HasOption(TEXT("Listen")) )
	{
		if( GPendingLevel )
		{
			guard(CancelPendingForListen);
			check(!Pending);
			delete GPendingLevel;
			GPendingLevel = NULL;
			unguard;
		}
		FString Error;
		if( !GLevel->Listen( Error ) )
			appErrorf( LocalizeError(TEXT("ServerListen"),TEXT("Engine")), *Error );
	}
	unguard;

	// Init detail.
	Info->bHighDetailMode = 1;
	if(Client && Client->Viewports.Num() && Client->Viewports(0)->RenDev && !Client->Viewports(0)->RenDev->HighDetailActors)
		Info->bHighDetailMode = 0;

	// Init level gameplay info.
	guard(BeginPlay);
	GLevel->iFirstDynamicActor = 0;
	if( !Info->bBegunPlay )
	{

		// fix up level problems
		FixUpLevel();

		// Check that paths are valid: the level's stamp against the one this build asks for.
		if( Info->NavigationPointList && Info->PathsRebuiltStamp < Info->RequiredPathsRebuiltStamp )
		{
			FString MapName = URL.String().Mid( 0, URL.String().InStr(TEXT("?")) );
			if( MapName.Caps().Mid(0,4)!=TEXT("AUTO") || Info->PathsRebuiltStamp!=0 )
			{
				if( Info->NavigationPointList )
				{
					TCHAR Message[256]=TEXT("");
					if( Info->PathsRebuiltStamp==0 )
						appSprintf( Message, TEXT("Warning: Paths in '%s' should be rebuilt (level changed)!"), *MapName );
					else
						appSprintf( Message, TEXT("Error: Paths in '%s' must be rebuilt (build changed)!"), *MapName );
					debugf( TEXT("%s"), Message );

					// (The stock code makes the config property here, each time.)
					new(GetClass(),TEXT("IgnorePaths"),RF_Public)UIntProperty(CPP_PROPERTY(IgnorePaths),TEXT("Settings"),CPF_Config);
					if( IgnorePaths==0 )
					{
						appMsgf( 3, TEXT("%s Press OK to exit."), Message );
						exit(1);
					}
					else if( IgnorePaths==1 )
						appMsgf( 3, TEXT("%s Press OK to continue."), Message );
				}
			}
		}

		// Lock the level.
#if U2_RETAIL
		// The stock separator: event NAME_None, a line feed on each side (stock 0x103927c5).
		GLog->Logf( NAME_None, TEXT("\n-------------------------------------------------------------------------------\n") );
#else
		debugf( NAME_Log, TEXT("|-------------------------------------------------------------------------------") );
#endif
		debugf( NAME_Log, TEXT("Bringing %s up for play (%i)..."), GLevel->GetFullName(), appRound(GetMaxTickRate()) );
		GLevel->TimeSeconds = 0;
		GLevel->GetLevelInfo()->TimeSeconds = 0;
		GLevel->GetLevelInfo()->GetDefaultPhysicsVolume()->bNoDelete = true;

		// The level's settings of sound range and clipping planes.
		GAudioMaxRadiusMultiplier	= GLevel->GetLevelInfo()->AudioMaxRadiusMultiplier;
		NEAR_CLIPPING_PLANE			= GLevel->GetLevelInfo()->NearClippingPlane;
		FAR_CLIPPING_PLANE			= GLevel->GetLevelInfo()->FarClippingPlane;

		// Kill off actors that aren't interesting to the client.
		if( !GLevel->IsServer() )
		{
			for( INT i=0; i<GLevel->Actors.Num(); i++ )
			{
				AActor* Actor = GLevel->Actors(i);
				if( Actor )
				{
					if( Actor->bStatic || Actor->bNoDelete )
						Exchange( Actor->Role, Actor->RemoteRole );
					else
						GLevel->DestroyActor( Actor );
				}
			}
		}

		// Init touching actors & clear LastRenderTime
		for( INT i=0; i<GLevel->Actors.Num(); i++ )
			if( GLevel->Actors(i) )
			{
				GLevel->Actors(i)->LastRenderTime = 0.f;
				GLevel->Actors(i)->Touching.Empty();
				GLevel->Actors(i)->PhysicsVolume = GLevel->GetLevelInfo()->GetDefaultPhysicsVolume();
			}


		// Init scripting.
		for( INT i=0; i<GLevel->Actors.Num(); i++ )
			if( GLevel->Actors(i) )
				GLevel->Actors(i)->InitExecution();

		// Enable actor script calls.
		Info->bBegunPlay = 1;
		Info->bStartup = 1;

		// Init the game.
		if( Info->Game )
			Info->Game->eventInitGame( Options, Error );

		// Send PreBeginPlay.
		for( INT i=0; i<GLevel->Actors.Num(); i++ )
			if( GLevel->Actors(i) && !GLevel->Actors(i)->bScriptInitialized )
				GLevel->Actors(i)->eventPreBeginPlay();

		// Set BeginPlay.
		for( INT i=0; i<GLevel->Actors.Num(); i++ )
			if( GLevel->Actors(i) && !GLevel->Actors(i)->bScriptInitialized )
				GLevel->Actors(i)->eventBeginPlay();

		// Set zones.
		for( INT i=0; i<GLevel->Actors.Num(); i++ )
			if( GLevel->Actors(i) && !GLevel->Actors(i)->bScriptInitialized )
				GLevel->Actors(i)->SetZone( 1, 1 );

		// set appropriate volumes for each actor
		for( INT i=0; i<GLevel->Actors.Num(); i++ )
			if( GLevel->Actors(i) && !GLevel->Actors(i)->bScriptInitialized )
				GLevel->Actors(i)->SetVolumes();

		// Post begin play.
		for( INT i=0; i<GLevel->Actors.Num(); i++ )
			if( GLevel->Actors(i) && !GLevel->Actors(i)->bScriptInitialized )
			{
				GLevel->Actors(i)->eventPostBeginPlay();

				if(GLevel->Actors(i))
					GLevel->Actors(i)->PostBeginPlay();
			}

		// Begin scripting.
		for( INT i=0; i<GLevel->Actors.Num(); i++ )
			if( GLevel->Actors(i) && !GLevel->Actors(i)->bScriptInitialized )
				GLevel->Actors(i)->eventSetInitialState();

		// Find bases
		for( INT i=0; i<GLevel->Actors.Num(); i++ )
		{
			if( GLevel->Actors(i) ) 
			{
				if ( GLevel->Actors(i)->AttachTag != NAME_None )
				{
					//find actor to attach self onto: by tag, then by name
					for( INT j=0; j<GLevel->Actors.Num(); j++ )
					{
						if( GLevel->Actors(j) && GLevel->Actors(j)->Tag == GLevel->Actors(i)->AttachTag )
						{
							GLevel->Actors(i)->SetBase(GLevel->Actors(j), FVector(0,0,1), 0);
							break;
						}
					}
					if( !GLevel->Actors(i)->Base )
					{
						for( INT j=0; j<GLevel->Actors.Num(); j++ )
						{
							if( GLevel->Actors(j) && GLevel->Actors(j)->GetName() == *GLevel->Actors(i)->AttachTag )
							{
								GLevel->Actors(i)->SetBase(GLevel->Actors(j), FVector(0,0,1), 0);
								break;
							}
						}
					}
				}
				else if( !GLevel->Actors(i)->Base && GLevel->Actors(i)->bCollideWorld
				 &&	(GLevel->Actors(i)->IsA(ADecoration::StaticClass()) || GLevel->Actors(i)->IsA(APickup::StaticClass()) || GLevel->Actors(i)->IsA(APawn::StaticClass()))
				 &&	((GLevel->Actors(i)->Physics == PHYS_None) || (GLevel->Actors(i)->Physics == PHYS_Rotating)) )
				{
					 GLevel->Actors(i)->FindBase();
				}
			}
		}

		// The master map of what the server replicates.
		if( !Client || URL.HasOption(TEXT("Listen")) )
			BuildServerMasterMap( GLevel->NetDriver, GLevel );

		Info->bStartup = 0;
	}
	else GLevel->TimeSeconds = GLevel->GetLevelInfo()->TimeSeconds;
	unguard;

	// Rearrange actors: static first, then others.
	guard(Rearrange);
	TArray<AActor*> Actors;
	Actors.AddItem(GLevel->Actors(0));
	Actors.AddItem(GLevel->Actors(1));
	for( INT i=2; i<GLevel->Actors.Num(); i++ )
		if( GLevel->Actors(i) && GLevel->Actors(i)->bStatic && !GLevel->Actors(i)->bAlwaysRelevant )
			Actors.AddItem( GLevel->Actors(i) );
	GLevel->iFirstNetRelevantActor=Actors.Num();
	for( INT i=2; i<GLevel->Actors.Num(); i++ )
		if( GLevel->Actors(i) && GLevel->Actors(i)->bStatic && GLevel->Actors(i)->bAlwaysRelevant )
			Actors.AddItem( GLevel->Actors(i) );
	GLevel->iFirstDynamicActor=Actors.Num();
	for( INT i=2; i<GLevel->Actors.Num(); i++ )
		if( GLevel->Actors(i) && !GLevel->Actors(i)->bStatic )
			Actors.AddItem( GLevel->Actors(i) );
	GLevel->Actors.Empty();
	GLevel->Actors.Add( Actors.Num() );
	for( INT i=0; i<Actors.Num(); i++ )
		GLevel->Actors(i) = Actors(i);
	unguard;

	// Cleanup profiling.
	guard(CleanupProfiling);
	for( TObjectIterator<UFunction> It; It; ++It )
		It->Calls = It->Cycles=0;
	GTicks=1;
	unguard;

	// Client init.
	guard(ClientInit);
	if( Client )
	{
		// Match Viewports to actors.
		MatchViewportsToActors( Client, GLevel->IsServer() ? GLevel : GEntry, URL );

		// Set up audio.
		if( Audio )
			Audio->SetViewport( Audio->GetViewport() );

		// Reset viewports.
		for( INT i=0; i<Client->Viewports.Num(); i++ )
		{
			UViewport* Viewport = Client->Viewports(i);
			Viewport->Input->ResetInput();
			if( Viewport->RenDev )
				Viewport->RenDev->Flush(Viewport);
		}
	}
	unguard;

	// Reset console.
	if( Client && Client->Viewports.Num() && Client->Viewports(0)->Console )
	{
		Client->Viewports(0)->Console->LevelBegin();
		GLevel->GetLevelInfo()->Game->eventNotifyHack();
	}

	// Init detail.
	GLevel->DetailChange( Info->bHighDetailMode );

	// Remember the URL.
	guard(RememberURL);
	if( !URL.GetOption(TEXT("load"),NULL) )
		LastURL = GLevel->URL;
	else
		LastURL = URL;
	unguard;

	// Remember DefaultPlayer options.
	if( GIsClient )
	{
		URL.SaveURLConfig( TEXT("DefaultPlayer"), TEXT("Name" ), TEXT("User") );
		URL.SaveURLConfig( TEXT("DefaultPlayer"), TEXT("Team" ), TEXT("User") );
		URL.SaveURLConfig( TEXT("DefaultPlayer"), TEXT("Class"), TEXT("User") );
		URL.SaveURLConfig( TEXT("DefaultPlayer"), TEXT("Skin" ), TEXT("User") );
		URL.SaveURLConfig( TEXT("DefaultPlayer"), TEXT("Face" ), TEXT("User") );
		URL.SaveURLConfig( TEXT("DefaultPlayer"), TEXT("Voice" ), TEXT("User") );
		URL.SaveURLConfig( TEXT("DefaultPlayer"), TEXT("OverrideClass" ), TEXT("User") );
	}

#if U2_RETAIL
	// Stock 0x103935f1 (the end of LoadMap, 0x10390f00): the game is told the level change is over (U2's game
	// infos start the level's DirectMusic script there).
	GLevel->GetLevelInfo()->Game->eventNotifyLevelChangeEnd();
#endif

	// Successfully started local level.
	return GLevel;
	unguard;
}

/*-----------------------------------------------------------------------------
	Game Viewport functions.
-----------------------------------------------------------------------------*/

//
// Draw a global view.
//
void UGameEngine::Draw( UViewport* Viewport, UBOOL Blit, BYTE* HitData, INT* HitSize )
{
	guard(UGameEngine::Draw);

	// (The retail game's Draw: stock 0x1038ed60.)

	// If not up and running yet, don't draw.
	if(!GIsRunning)
		return;

	// Determine the camera actor, location and rotation.
	AActor*		CameraActor		= Viewport->Actor;
	FVector		CameraLocation	= CameraActor->Location;
	FRotator	CameraRotation	= CameraActor->Rotation;

	Viewport->Actor->eventPlayerCalcView(CameraActor,CameraLocation,CameraRotation);

	// Render the level.
	UpdateConnectingMessage();

	BYTE SavedAction = Viewport->Actor->Level->LevelAction;

	if( Viewport->RenDev->PrecacheOnFlip && !Viewport->bSuspendPrecaching )
	{
		// Show the precaching message while it happens, without the sounds of the level before.
		if( Audio )
			Audio->Exec( TEXT("STOPSOUNDS") );
		Viewport->Actor->Level->LevelAction = LEVACT_Precaching;
		UpdateProgress();
	}

	// Present the last frame.
	if( FramePresentPending )
	{
		clock(Stats->Render_PresentCycles);
		Viewport->Present();
		unclock(Stats->Render_PresentCycles);
		FramePresentPending = 0;
	}

	if( Viewport->RenDev->PrecacheOnFlip && !Viewport->bSuspendPrecaching )
	{
		// Precache now.
		Viewport->RenDev->PrecacheOnFlip = 0;
		if( !Viewport->Actor->Level->bNeverPrecache )
		{
			Viewport->Precaching = 1;

			// The level's geometry, as seen from the player.
			if(Viewport->Lock(HitData,HitSize))
			{
#if U2_RETAIL
				FPlayerSceneNode	SceneNode(Viewport,CameraActor,CameraLocation,CameraRotation,ufrontEffectiveFov(Viewport->Actor->FovAngle,Viewport->SizeX,Viewport->SizeY));
#else
				FPlayerSceneNode	SceneNode(Viewport,CameraActor,CameraLocation,CameraRotation,Viewport->Actor->FovAngle);
#endif
				Viewport->RI->SetPrecacheMode( PRECACHE_VertexBuffers );
				SceneNode.Render(Viewport->RI);
				Viewport->Unlock();
			}

			// Every material that is loaded, drawn once.
			Viewport->RI->SetPrecacheMode( PRECACHE_All );
			if(Viewport->Lock(HitData,HitSize))
			{
				for( TObjectIterator<UShadowBitmapMaterial> It; It; ++It )
					FCanvasUtil(Viewport,Viewport->RI).DrawTile(0,0,1,1,0,0,1,1,1,*It,FColor(255,255,255,255));

				for( TObjectIterator<UMaterial> It; It; ++It )
					if( !It->IsIn(UObject::GetTransientPackage()) )
						FCanvasUtil(Viewport,Viewport->RI).DrawTile(0,0,1,1,0,0,1,1,1,*It,FColor(255,255,255,255));

				// The first pass leaves the level drawn with the default material in the back buffer, and a frame
				// clears only depth before it draws: cleared here, a part of the next frames that is not drawn over,
				// or a loading bar presented on what is there, shows black instead of that (a web page's back buffer
				// keeps its pixels from frame to frame). UT2004's last pass draws the scene in its own materials.
				Viewport->RI->Clear( 1, FColor(0,0,0), 1, 1.0f, 1, ~DEPTH_COMPLEXITY_MASK(Viewport) );

				Viewport->Unlock();
			}

			Viewport->Precaching = 0;
			FramePresentPending = 0;
		}
	}
	else if(Viewport->Lock(HitData,HitSize))
	{
#if U2_RETAIL
		// AutoFOV: the view is drawn with the FOV widened for the viewport's aspect; the player's FovAngle stays.
		FPlayerSceneNode	SceneNode(Viewport,CameraActor,CameraLocation,CameraRotation,ufrontEffectiveFov(Viewport->Actor->FovAngle,Viewport->SizeX,Viewport->SizeY,1));
#else
		FPlayerSceneNode	SceneNode(Viewport,CameraActor,CameraLocation,CameraRotation,Viewport->Actor->FovAngle);
#endif

		Viewport->RI->Clear(0,FColor(0,0,0),1,1.0f,1,~DEPTH_COMPLEXITY_MASK(Viewport));

		// Update level audio.
		if(Audio)
		{
			clock(GLevel->AudioTickCycles);
			Audio->Update(&SceneNode);
			unclock(GLevel->AudioTickCycles);
		}

		Viewport->Precaching = 0;
		SceneNode.Render(Viewport->RI);

		check(Viewport->Actor==NULL || Viewport->Actor->Pawn==NULL || Viewport->Actor->Pawn->Region.Zone->ZoneBrightness == 255);

		Viewport->Unlock();
		FramePresentPending = Blit ? 1 : 0;
	}

	Viewport->Actor->Level->LevelAction = SavedAction;

	unguard;
}

static void ExportTravel( FOutputDevice& Out, AActor* Actor )
{
	guard(ExportTravel);
#if U2_RETAIL	// (stock 0x1038e41e: logged as DevSpam, which the ini suppresses)
	debugf( NAME_DevSpam, TEXT("Exporting travelling actor of class %s"), Actor->GetClass()->GetPathName() );
#else
	debugf( TEXT("Exporting travelling actor of class %s"), Actor->GetClass()->GetPathName() );//!!xyzzy
#endif
	check(Actor);
	if( !Actor->bTravel )
		return;
	Out.Logf( TEXT("Class=%s Name=%s\r\n{\r\n"), Actor->GetClass()->GetPathName(), Actor->GetName() );
	for( TFieldIterator<UProperty,CLASS_IsAUProperty> It(Actor->GetClass()); It; ++It )
	{
		for( INT Index=0; Index<It->ArrayDim; Index++ )
		{
			TCHAR Value[1024];
			if
			(	(It->PropertyFlags & CPF_Travel)
			&&	It->ExportText( Index, Value, (BYTE*)Actor, &Actor->GetClass()->Defaults(0), 0 ) )
			{
				Out.Log( It->GetName() );
				if( It->ArrayDim!=1 )
					Out.Logf( TEXT("[%i]"), Index );
				Out.Log( TEXT("=") );
				UObjectProperty* Ref = Cast<UObjectProperty>( *It );
				if( Ref && Ref->PropertyClass->IsChildOf(AActor::StaticClass()) )
				{
					UObject* Obj = *(UObject**)( (BYTE*)Actor + It->Offset + Index*It->ElementSize );
					Out.Logf( TEXT("%s\r\n"), Obj ? Obj->GetName() : TEXT("None") );
				}
				Out.Logf( TEXT("%s\r\n"), Value );
			}
		}
	}
	Out.Logf( TEXT("}\r\n") );
	unguard;
}

//
// Jumping viewport.
//
void UGameEngine::SetClientTravel( UPlayer* Player, const TCHAR* NextURL, UBOOL bItems, ETravelType TravelType )
{
	guard(UGameEngine::SetClientTravel);
	check(Player);

	UViewport* Viewport    = CastChecked<UViewport>( Player );
	Viewport->TravelURL    = NextURL;
	Viewport->TravelType   = TravelType;
	Viewport->bTravelItems = bItems;

	unguard;
}

/*-----------------------------------------------------------------------------
	Tick.
-----------------------------------------------------------------------------*/

//
// Get tick rate limitor.
//
FLOAT UGameEngine::GetMaxTickRate()
{
	guard(UGameEngine::GetMaxTickRate);
	// (Stock 0x1038d8a0.)
	static UBOOL LanPlay = ParseParam(appCmdLine(),TEXT("lanplay"));
	if( GLevel && GLevel->NetDriver && !GIsClient )
	{
		// We're a dedicated server, use the LAN or Net tick rate.
		return Clamp( LanPlay ? GLevel->NetDriver->LanServerMaxTickRate : GLevel->NetDriver->NetServerMaxTickRate, 10, 120 );
	}
	else if( GLevel && GLevel->NetDriver && GLevel->NetDriver->ServerConnection )
	{
		// We're a network client: the connection's rate, or the client's own cap when that is lower.
		FLOAT Rate = GLevel->NetDriver->ServerConnection->CurrentNetSpeed/64;
		if( Client->MaxClientTickRate>0 && Client->MaxClientTickRate<=Rate )
			return Client->MaxClientTickRate;
		return Rate;
	}
	else if( GLevel && GLevel->DemoRecDriver && !GLevel->DemoRecDriver->ServerConnection )
	{
		// Recording a demo. (The LAN rate is read from the net driver, as in the stock code.)
		return Clamp( LanPlay ? GLevel->NetDriver->LanServerMaxTickRate : GLevel->DemoRecDriver->NetServerMaxTickRate, 10, 120 );
	}
	else
		return 0;
	unguard;
}

//
// @@Cheat Protection - Check a given GUID/MD5 against the PackageValidation database and return if it's ok
//

// Exec variables of the tick (stock: "FastForward" at 0x10640358, "GolemFlushTimeSeconds" at 0x105c92bc).
EXECVAR( UBOOL, FastForward, 0 );
EXECVAR( FLOAT, GolemFlushTimeSeconds, 120.0f );

void UGameEngine::Tick( FLOAT DeltaSeconds )
{
	guard(UGameEngine::Tick);
	INT LocalTickCycles=0;
	clock(LocalTickCycles);

	// (The retail game's Tick: stock 0x103938f0.)

	// Golem lets go of what was not used for a while.
	if( ULegendMesh::StaticWorkspace )
	{
		ULegendMesh::StaticWorkspace->mTime += DeltaSeconds;
		ULegendMesh::StaticWorkspace->GemWorkspaceFlush( GolemFlushTimeSeconds );
	}

	// Fast forward: the game runs in steps of a tenth of a second at least, and nothing is drawn.
	if( FastForward && DeltaSeconds < 0.1f )
		DeltaSeconds = 0.1f;

	GRealDeltaTime = DeltaSeconds;
	GGameDeltaTime = GRealDeltaTime*GLevel->GetLevelInfo()->TimeDilation;

	// If all viewports closed, time to exit.
	if( Client && Client->Viewports.Num()==0 )
	{
		debugf( TEXT("All Windows Closed") );
		appRequestExit( 0 );
		return;
	}

	// If game is paused, release the cursor.
	static UBOOL WasPaused=1;
	if
	(	Client
	&&	Client->Viewports.Num()==1
	&&	GLevel
	&&	!Client->Viewports(0)->IsFullscreen() )
	{
		UBOOL IsPaused
		=	GLevel->IsPaused()
		||	Client->Viewports(0)->bShowWindowsMouse;
		if( IsPaused && !WasPaused )
			Client->Viewports(0)->SetMouseCapture( 0, 0, 0 );
		else if( WasPaused && !IsPaused && Client->CaptureMouse )
			Client->Viewports(0)->SetMouseCapture( 1, 1, 1 );
		WasPaused = IsPaused;
	}
	else WasPaused=0;

	// Update subsystems.
	UObject::StaticTick();				
	GCache.Tick();

	// Update the level.
	guard(TickLevel);
	GameCycles=0;
	clock(GameCycles);
	if( GLevel )
	{
		// Decide whether to drop high detail because of frame rate
		if ( Client )
		{
			GLevel->GetLevelInfo()->bDropDetail = (DeltaSeconds > 1.f/Clamp(Client->MinDesiredFrameRate,1.f,100.f));
			GLevel->GetLevelInfo()->bAggressiveLOD = (DeltaSeconds > 1.f/Clamp(Client->MinDesiredFrameRate - 5.f,1.f,100.f));
		}

		// The dynamic music's events of the frame.
		if( !GLevel->GetLevelInfo()->bPlayersOnly && !GLevel->IsPaused() )
			DMSendEvents( GLevel );

		// tick the level
		GLevel->Tick( LEVELTICK_All, DeltaSeconds );

		// tick timers using current slomo setting unless playersonly is in effect or paused
		if( !GLevel->GetLevelInfo()->bPlayersOnly && !GLevel->IsPaused() )
		{
			FTimerManager::GetInstance()->Tick( DeltaSeconds*GLevel->GetLevelInfo()->TimeDilation );
			GLevel->ShowControllers();
		}
	}
	if( GEntry && GEntry!=GLevel )
		GEntry->Tick( LEVELTICK_All, DeltaSeconds );
	if( Client && Client->Viewports.Num() && Client->Viewports(0)->Actor->GetLevel()!=GLevel )
		Client->Viewports(0)->Actor->GetLevel()->Tick( LEVELTICK_All, DeltaSeconds );
	unclock(GameCycles);
	unguard;

	// Handle server travelling.
	guard(ServerTravel);
	if( GLevel && GLevel->GetLevelInfo()->NextURL!=TEXT("") )
	{
		if( (GLevel->GetLevelInfo()->NextSwitchCountdown-=DeltaSeconds) <= 0.f )
		{
			// Travel to new level, and exit.
			TMap<FString,FString> TravelInfo;
			if( GLevel->GetLevelInfo()->NextURL==TEXT("?RESTART") )
			{
				TravelInfo = GLevel->TravelInfo;
			}
			else if( GLevel->GetLevelInfo()->bNextItems )
			{
				TravelInfo = GLevel->TravelInfo;
				for( INT i=0; i<GLevel->Actors.Num(); i++ )
				{
					APlayerController* P = Cast<APlayerController>( GLevel->Actors(i) );
					if( P && P->Player && P->Pawn )
					{
						// Export items and self.
						FStringOutputDevice PlayerTravelInfo;
						ExportTravel( PlayerTravelInfo, P->Pawn );
						for( AActor* Inv=P->Pawn->Inventory; Inv; Inv=Inv->Inventory )
							ExportTravel( PlayerTravelInfo, Inv );
						TravelInfo.Set( *P->PlayerReplicationInfo->PlayerName, *PlayerTravelInfo );

						// Prevent local ClientTravel from taking place, since it will happen automatically.
						if( Cast<UViewport>( P->Player ) )
							Cast<UViewport>( P->Player )->TravelURL = TEXT("");
					}
				}
			}
			debugf( TEXT("Server switch level: %s"), *GLevel->GetLevelInfo()->NextURL );
			FString Error;
			Browse( FURL(&LastURL,*GLevel->GetLevelInfo()->NextURL,TRAVEL_Relative), &TravelInfo, Error );
			GLevel->GetLevelInfo()->NextURL = TEXT("");
			return;
		}
	}
	unguard;

	// Handle client travelling.
	guard(ClientTravel);
	if( Client && Client->Viewports.Num() && Client->Viewports(0)->TravelURL!=TEXT("") )
	{
		// Travel to new level, and exit.
		UViewport* Viewport = Client->Viewports( 0 );
		TMap<FString,FString> TravelInfo;

		// Export items.
		if( appStricmp(*Viewport->TravelURL,TEXT("?RESTART"))==0 )
		{
			TravelInfo = GLevel->TravelInfo;
		}
		else if( Viewport->bTravelItems )
		{
			debugf( TEXT("Export travel for: %s"), *Viewport->Actor->PlayerReplicationInfo->PlayerName );
			FStringOutputDevice PlayerTravelInfo;
			ExportTravel( PlayerTravelInfo, Viewport->Actor->Pawn );
			for( AActor* Inv=Viewport->Actor->Pawn->Inventory; Inv; Inv=Inv->Inventory )
				ExportTravel( PlayerTravelInfo, Inv );
			TravelInfo.Set( *Viewport->Actor->PlayerReplicationInfo->PlayerName, *PlayerTravelInfo );
		}
		FString Error;
		Browse( FURL(&LastURL,*Viewport->TravelURL,Viewport->TravelType), &TravelInfo, Error );
		Viewport->TravelURL=TEXT("");

		return;
	}
	unguard;

	// Update the pending level.
	guard(TickPending);
	if( GPendingLevel )
	{
		GPendingLevel->Tick( DeltaSeconds );
		if( GPendingLevel->Error!=TEXT("") )
		{
			// Pending connect failed.
			guard(PendingFailed);
			SetProgress( LocalizeError(TEXT("ConnectionFailed"),TEXT("Engine")), *GPendingLevel->Error, 4.f );
			debugf( NAME_Log, LocalizeError(TEXT("Pending"),TEXT("Engine")), *GPendingLevel->URL.String(), *GPendingLevel->Error );
			delete GPendingLevel;
			GPendingLevel = NULL;
			unguard;
		}
		else if( GPendingLevel->Success && !GPendingLevel->FilesNeeded && !GPendingLevel->SentJoin )
		{
			// Attempt to load the map.
			FString Error;
			guard(AttemptLoadPending);
			LoadMap( GPendingLevel->URL, GPendingLevel, NULL, Error );
			if( Error!=TEXT("") )
			{
				SetProgress( LocalizeError(TEXT("ConnectionFailed"),TEXT("Engine")), *Error, 4.f );
			}
			else
			{
				// A map with bLonePlayer is joined like any other: it only asks for no coordination between players.
				// Show connecting message, cause precaching to occur.
				GLevel->GetLevelInfo()->LevelAction = LEVACT_Connecting;
				GEntry->GetLevelInfo()->LevelAction = LEVACT_Connecting;
				if( Client )
					Client->Tick();

				// Send join.
				GPendingLevel->SendJoin();
				GPendingLevel->NetDriver = NULL;
				GPendingLevel->DemoRecDriver = NULL;
			}
			unguard;

			// Kill the pending level.
			guard(KillPending);
			delete GPendingLevel;
			GPendingLevel = NULL;
			unguard;
		}
	}
	unguard;

	// Render everything.
	guard(ClientTick);
	// (Counted in the member itself: FStats::Render, called while the client draws, takes its own time out of it.)
	ClientCycles=0;
	if( Client && !FastForward )
	{
		clock(ClientCycles);
		Client->Tick();
		unclock(ClientCycles);
	}
	unguard;

	unclock(LocalTickCycles);
	TickCycles=LocalTickCycles;
	GTicks++;
	unguard;
}

/*-----------------------------------------------------------------------------
	Saving the game.
-----------------------------------------------------------------------------*/

#if U2_RETAIL
//
// The save slots' names in the engine's ini: [ufront.SaveGames] SlotNames[0..9], one line a slot, blank for a slot with
// no save, which the launcher's save list reads before the engine starts (ufront target data `saveGames`). The game
// itself keeps a save's summary inside its file (the level's Description, a LevelDesc, which the Load page reads with
// DynamicLoadObject("Save<n>.Description")); this is a copy of the row that page shows: slots 0 and 1, the quick save
// and the one before it, read "QuickSave: <map>", the others "<map>", then the save's date.
//
#define UFRONT_SAVE_SLOTS 10
static FString UfrontSaveSlotKey( INT Slot )
{
	return FString::Printf( TEXT("SlotNames[%i]"), Slot );
}
static FString UfrontSaveSlotName( INT Slot )
{
	FString Name;
	GConfig->GetString( TEXT("ufront.SaveGames"), *UfrontSaveSlotKey(Slot), Name );
	return Name;
}
static void UfrontSetSaveSlotName( INT Slot, const TCHAR* Name )
{
	GConfig->SetString( TEXT("ufront.SaveGames"), *UfrontSaveSlotKey(Slot), Name );
}
static UBOOL UfrontSaveSlotExists( INT Slot )
{
	TCHAR Filename[256];
	appSprintf( Filename, TEXT("%s") PATH_SEPARATOR TEXT("Save%i.usa"), *GSys->SavePath, Slot );
	return GFileManager->FileSize( Filename ) > 0;
}
// A row as the Load page shows it: the quick saves' prefix, the map's name, the save's date.
static FString UfrontSaveSlotRow( INT Slot, const FString& MapName, const FString& SaveDate )
{
	FString Row = MapName.Len() ? MapName : FString(TEXT("Untitled"));
	if( SaveDate.Len() )
		Row = Row + TEXT(", ") + SaveDate;
	if( Slot <= 1 )
		Row = FString(Localize( TEXT("CodeMonkey"), TEXT("QuickSaveText"), TEXT("U2"), NULL, 1 )) + TEXT(" ") + Row;
	return Row;
}
// Now, in the game's date format (U2Menus.int [General] DateFormat), as CodeMonkey.ConstructDate writes a save's date.
static FString UfrontSaveDateNow()
{
	INT Year, Month, DayOfWeek, Day, Hour, Min, Sec, MSec;
	appSystemTime( Year, Month, DayOfWeek, Day, Hour, Min, Sec, MSec );
	FString Date = Localize( TEXT("General"), TEXT("DateFormat"), TEXT("U2Menus"), NULL, 1 );
	if( !Date.Len() )
		Date = TEXT("YEAR.MONTH.DAY - HOUR:MINUTE:SECOND");
	const TCHAR* Words[6]	= { TEXT("YEAR"), TEXT("MONTH"), TEXT("DAY"), TEXT("HOUR"), TEXT("MINUTE"), TEXT("SECOND") };
	INT Values[6]			= { Year, Month, Day, Hour, Min, Sec };
	for( INT i=0; i<6; i++ )
	{
		INT At = Date.InStr( Words[i] );
		if( At >= 0 )
			Date = Date.Left(At) + FString::Printf( TEXT("%02i"), Values[i] ) + Date.Mid( At + appStrlen(Words[i]) );
	}
	return Date;
}
// At start: a slot whose file is gone loses its row, and every slot has its line.
static void UfrontSyncSaveSlotNames()
{
	guard(UfrontSyncSaveSlotNames);
	for( INT Slot=0; Slot<UFRONT_SAVE_SLOTS; Slot++ )
	{
		FString Name;
		UBOOL Known = GConfig->GetString( TEXT("ufront.SaveGames"), *UfrontSaveSlotKey(Slot), Name );
		if( !Known )
			UfrontSetSaveSlotName( Slot, TEXT("") );
		else if( Name.Len() && !UfrontSaveSlotExists(Slot) )
		{
			UfrontSetSaveSlotName( Slot, TEXT("") );
			debugf( NAME_Log, TEXT("ufront: save slot %i has no file: its row is cleared"), Slot );
		}
	}
	GConfig->Flush( 0 );
	unguard;
}
// After a save: its slot's name (the quick save's previous one, now in slot 1, keeps its own).
static void UfrontNameSaveSlot( ULevel* Level, INT Slot )
{
	guard(UfrontNameSaveSlot);
	if( Slot < 0 || Slot >= UFRONT_SAVE_SLOTS )
		return;
	if( Slot == 0 )
	{
		FString Previous = UfrontSaveSlotName( 0 );
		UfrontSetSaveSlotName( 1, *Previous );
		if( Previous.Len() )
			debugf( NAME_Log, TEXT("ufront: save slot 1 is \"%s\" (the previous quick save)"), *Previous );
	}
	FString MapName;
	ULevelDesc* Desc = Level->GetLevelDesc();
	if( Desc && Desc->MapName.Len() )
		MapName = Desc->MapName;
	else if( Level->GetLevelInfo()->Title.Len() )
		MapName = Level->GetLevelInfo()->Title;
	else
		MapName = Level->GetOuter()->GetName();
	FString Row = UfrontSaveSlotRow( Slot, MapName, UfrontSaveDateNow() );
	UfrontSetSaveSlotName( Slot, *Row );
	GConfig->Flush( 0 );
	debugf( NAME_Log, TEXT("ufront: save slot %i is \"%s\""), Slot, *Row );
	unguard;
}
#endif

//
// Save the current game state to a file.
//
void UGameEngine::SaveGame( INT Position )
{
	guard(UGameEngine::SaveGame);

	TCHAR Filename[256];
	GFileManager->MakeDirectory( *GSys->SavePath, 0 );
	appSprintf( Filename, TEXT("%s") PATH_SEPARATOR TEXT("Save%i.usa"), *GSys->SavePath, Position );
	GLevel->GetLevelInfo()->LevelAction=LEVACT_Saving;
	PaintProgress();
	GWarn->BeginSlowTask( LocalizeProgress(TEXT("Saving"),TEXT("Engine")), 1);
	GLevel->CleanupDestroyed( 1 );
#if U2_RETAIL
	// (Stock 0x1038e6d0.) Position 0 is the quick save: the one before it is kept, as position 1, when the new
	// one is written; and a save that fails says so on the console.
	if( Position==0 )
	{
		TCHAR Backup[256];
		appSprintf( Backup, TEXT("%s") PATH_SEPARATOR TEXT("Backup.tmp"), *GSys->SavePath );
		GFileManager->Copy( Backup, Filename, 1, 0, 0, NULL );
	}
	if( !SavePackage( GLevel->GetOuter(), GLevel, 0, Filename, GLog ) )
	{
		if( Client && Client->Viewports.Num() && Client->Viewports(0) && Client->Viewports(0)->Console )
			Client->Viewports(0)->Console->Logf( LocalizeError("SaveWarning",TEXT("Core")), Filename );
	}
	else
	{
		if( Position==0 )
		{
			TCHAR Backup[256], Previous[256];
			appSprintf( Backup, TEXT("%s") PATH_SEPARATOR TEXT("Backup.tmp"), *GSys->SavePath );
			appSprintf( Previous, TEXT("%s") PATH_SEPARATOR TEXT("Save%i.usa"), *GSys->SavePath, 1 );
			GFileManager->Move( Previous, Backup, 1, 0, 0 );
		}
		UfrontNameSaveSlot( GLevel, Position );

		// Copy the hub stack.
		INT i;
#else
	if( SavePackage( GLevel->GetOuter(), GLevel, 0, Filename, GLog ) )
	{
		// Copy the hub stack.
		INT i;
#endif
		for( i=0; i<GLevel->GetLevelInfo()->HubStackLevel; i++ )
		{
			TCHAR Src[256], Dest[256];
			appSprintf( Src, TEXT("%s") PATH_SEPARATOR TEXT("Game%i.usa"), *GSys->SavePath, i );
			appSprintf( Dest, TEXT("%s") PATH_SEPARATOR TEXT("Save%i%i.usa"), *GSys->SavePath, Position, i );
			GFileManager->Copy( Src, Dest );
		}
		while( 1 )
		{
			appSprintf( Filename, TEXT("%s") PATH_SEPARATOR TEXT("Save%i%i.usa"), *GSys->SavePath, Position, i++ );
			if( GFileManager->FileSize(Filename)<=0 )
				break;
			GFileManager->Delete( Filename );
		}
	}
	for( INT i=0; i<GLevel->Actors.Num(); i++ )
		if( Cast<AMover>(GLevel->Actors(i)) )
			Cast<AMover>(GLevel->Actors(i))->SavedPos = FVector(-1,-1,-1);
	GWarn->EndSlowTask();
	GLevel->GetLevelInfo()->LevelAction=LEVACT_None;
	GCache.Flush();

	unguard;
}

/*-----------------------------------------------------------------------------
	Mouse feedback.
-----------------------------------------------------------------------------*/

void UGameEngine::MouseWheel( UViewport* Viewport, DWORD Buttons, INT Delta )
{
}

//
// Mouse delta while dragging.
//
void UGameEngine::MouseDelta( UViewport* Viewport, DWORD ClickFlags, FLOAT DX, FLOAT DY )
{
	guard(UGameEngine::MouseDelta);
	if
	(	(ClickFlags & MOUSE_FirstHit)
	&&	Client
	&&	Client->Viewports.Num()==1
	&&	GLevel
	&&	!Client->Viewports(0)->IsFullscreen()
	&&	!GLevel->IsPaused()
	&&  !Viewport->bShowWindowsMouse )
	{
		Viewport->SetMouseCapture( 1, 1, 1 );
	}
	else if( (ClickFlags & MOUSE_LastRelease) && !Client->CaptureMouse )
	{
		Viewport->SetMouseCapture( 0, 0, 0 );
	}
	unguard;
}

//
// Absolute mouse position.
//
void UGameEngine::MousePosition( UViewport* Viewport, DWORD ClickFlags, FLOAT X, FLOAT Y )
{
#if !U2_RETAIL	// (stock 0x1038d100 has no guard)
	guard(UGameEngine::MousePosition);
#endif

	if( Viewport )
	{
		Viewport->WindowsMouseX = X;
		Viewport->WindowsMouseY = Y;
	}

#if !U2_RETAIL
	unguard;
#endif
}

//
// Mouse clicking.
//
void UGameEngine::Click( UViewport* Viewport, DWORD ClickFlags, FLOAT X, FLOAT Y )
{
	guard(UGameEngine::Click);
	unguard;
}

void UGameEngine::UnClick( UViewport* Viewport, DWORD ClickFlags, INT MouseX, INT MouseY )
{
	guard(UGameEngine::UnClick);
	unguard;
}

//
// InitSpecial - Performs a full MD5 on a given filename
//


/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/

