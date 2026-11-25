/*=============================================================================
	UnMusicScript.cpp: the retail Unreal II's dynamic music (retail only).

	The retail game plays its interactive music with DirectMusic scripts: a
	MusicScriptEvent names a routine of a script, and the script lives in a
	container file of the Music folder ("Container.Script" is the script
	"Script" of ..\Music\Container.con). One script is loaded at a time; a
	script can send text events back to the game, which GameInfo's
	DispatchMusicEvent receives, when the script is an intro.

	The stock Engine.dll exports DMCallRoutine, DMSendEvents and DMShutdown
	and the three natives of MusicScriptEvent; the classes behind them have
	no names in it (they are the DirectX 8 SDK's CMusicManager and
	CMusicScript, cut down, and a DirectMusic tool), so the names here are
	ours. Written from the stock DLL, function by function; each one has its
	stock address.
=============================================================================*/

// (Windows and DirectMusic first: Core gives HANDLE and HINSTANCE stand-ins when windows.h has not been read.)
#if U2_RETAIL
#pragma pack(push,8)
#include <windows.h>
#include <objbase.h>
#include <dmusicc.h>
#include <dmusici.h>
#pragma pack(pop)
#endif

// (windows.h names DrawText DrawTextW, which would rename UCanvas::DrawText in this file.)
#undef DrawText
#include "EnginePrivate.h"

#if U2_RETAIL

ENGINE_API void DMShutdown();
ENGINE_API void DMSendEvents( ULevel* Level );
ENGINE_API void DMCallRoutine( AActor* Context, const TCHAR* Script, const TCHAR* Song );

/*-----------------------------------------------------------------------------
	GUIDs (the stock DLL has its own copies, at 0x1053ff80 to 0x10540050).
-----------------------------------------------------------------------------*/

static const GUID DM_CLSID_DirectMusicLoader		= {0xd2ac2892,0xb39b,0x11d1,{0x87,0x04,0x00,0x60,0x08,0x93,0xb1,0xbd}};
static const GUID DM_IID_IDirectMusicLoader8		= {0x19e7c08c,0x0a44,0x4e6a,{0xa1,0x16,0x59,0x5a,0x7c,0xd5,0xde,0x8c}};
static const GUID DM_CLSID_DirectMusicPerformance	= {0xd2ac2881,0xb39b,0x11d1,{0x87,0x04,0x00,0x60,0x08,0x93,0xb1,0xbd}};
static const GUID DM_IID_IDirectMusicPerformance8	= {0x679c4137,0xc62e,0x4147,{0xb2,0xb4,0x9d,0x56,0x9a,0xcb,0x25,0x4c}};
static const GUID DM_GUID_DirectMusicAllTypes		= {0xd2ac2893,0xb39b,0x11d1,{0x87,0x04,0x00,0x60,0x08,0x93,0xb1,0xbd}};
static const GUID DM_GUID_PerfMasterVolume			= {0xd2ac28b1,0xb39b,0x11d1,{0x87,0x04,0x00,0x60,0x08,0x93,0xb1,0xbd}};
static const GUID DM_CLSID_DirectMusicContainer		= {0x9301e380,0x1f22,0x11d3,{0x82,0x26,0xd2,0xfa,0x76,0x25,0x5d,0x47}};
static const GUID DM_IID_IDirectMusicContainer		= {0x9301e386,0x1f22,0x11d3,{0x82,0x26,0xd2,0xfa,0x76,0x25,0x5d,0x47}};
static const GUID DM_CLSID_DirectMusicScript		= {0x810b5013,0xe88d,0x11d2,{0x8b,0xc1,0x00,0x60,0x08,0x93,0xb1,0xb6}};
static const GUID DM_IID_IDirectMusicScript			= {0x2252373a,0x5814,0x489b,{0x82,0x09,0x31,0xfe,0xde,0xba,0xf1,0x37}};
static const GUID DM_IID_IDirectMusicGraph			= {0x2befc277,0x5497,0x11d2,{0xbc,0xcb,0x00,0xa0,0xc9,0x22,0xe6,0xeb}};
static const GUID DM_IID_IDirectMusicTool			= {0xd2ac28ba,0xb39b,0x11d1,{0x87,0x04,0x00,0x60,0x08,0x93,0xb1,0xbd}};
static const GUID DM_IID_IUnknown					= {0x00000000,0x0000,0x0000,{0xc0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
static const GUID DM_GUID_All_Objects				= {0x00000000,0x0000,0x0000,{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}};

// A string for DirectMusic: all of it (Count -1) or Count characters of it. (Stock 0x10481e80.)
static void DMCopyString( WCHAR* Dest, const WCHAR* Src, INT Count )
{
	if( Dest && Src && Count!=0 )
	{
		if( Count==-1 )
		{
			wcscpy( Dest, Src );
			return;
		}
		wcsncpy( Dest, Src, Count );
		Dest[Count-1] = 0;
	}
}

/*-----------------------------------------------------------------------------
	FMusicScript: one loaded script (16 bytes in the stock DLL).
-----------------------------------------------------------------------------*/

class FMusicScript
{
public:
	IDirectMusicScript*			Script;			// 4
	IDirectMusicLoader8*		Loader;			// 8
	IDirectMusicPerformance8*	Performance;	// 12

	FMusicScript( IDirectMusicPerformance8* InPerformance, IDirectMusicLoader8* InLoader, IDirectMusicScript* InScript )
	:	Script		( InScript )
	,	Loader		( InLoader )
	,	Performance	( InPerformance )
	{}

	// (Stock 0x10481da0.)
	virtual ~FMusicScript()
	{
		if( Loader )
		{
			Loader->ReleaseObjectByUnknown( Script );
			Loader = NULL;
		}
		if( Script )
		{
			Script->Release();
			Script = NULL;
		}
	}

	// (Stock 0x10481980.)
	void CallRoutine( const TCHAR* Routine )
	{
		WCHAR WideRoutine[MAX_PATH];
		DMCopyString( WideRoutine, (const WCHAR*)Routine, -1 );
		Script->CallRoutine( WideRoutine, NULL );
	}
};

/*-----------------------------------------------------------------------------
	FMusicManager: the loader and the performance (16 bytes in the stock DLL).
-----------------------------------------------------------------------------*/

class FMusicManager
{
public:
	UBOOL						bCleanupCOM;	// 0
	IDirectMusicLoader8*		Loader;			// 4
	IDirectMusicPerformance8*	Performance;	// 8
	IDirectSound*				DirectSound;	// 12

	// (Stock 0x10481770: the three pointers start NULL; Init sets them.)
	FMusicManager()
	:	Loader( NULL )
	,	Performance( NULL )
	,	DirectSound( NULL )
	{
		bCleanupCOM = SUCCEEDED( CoInitialize( NULL ) );
	}

	// (Stock 0x104817a0.)
	~FMusicManager()
	{
		if( Performance )
		{
			Performance->Stop( NULL, NULL, 0, 0 );
			Performance->CloseDown();
			if( Performance )
			{
				Performance->Release();
				Performance = NULL;
			}
		}
		if( DirectSound )
		{
			DirectSound->Release();
			DirectSound = NULL;
		}
		if( Loader )
		{
			Loader->Release();
			Loader = NULL;
		}
	}

	// (Stock 0x10481810.)
	HRESULT Init( HWND hWnd, DWORD PChannels, DWORD DefaultPathType )
	{
		HRESULT hr = CoCreateInstance( DM_CLSID_DirectMusicLoader, NULL, CLSCTX_INPROC, DM_IID_IDirectMusicLoader8, (void**)&Loader );
		if( SUCCEEDED(hr) )
		{
			hr = CoCreateInstance( DM_CLSID_DirectMusicPerformance, NULL, CLSCTX_INPROC, DM_IID_IDirectMusicPerformance8, (void**)&Performance );
			if( SUCCEEDED(hr) )
			{
				hr = Performance->InitAudio( NULL, &DirectSound, hWnd, DefaultPathType, PChannels, DMUS_AUDIOF_ALL, NULL );
				if( FAILED(hr) )
				{
					if( hr==DSERR_NODRIVER )
						return DSERR_NODRIVER;
				}
				else hr = S_OK;
			}
		}
		return hr;
	}

	// (Stock 0x10481890.)
	HRESULT SetSearchDirectory( const TCHAR* Path )
	{
		if( !Loader )
			return E_UNEXPECTED;
		WCHAR WidePath[MAX_PATH];
		DMCopyString( WidePath, (const WCHAR*)Path, -1 );
		return Loader->SetSearchDirectory( DM_GUID_DirectMusicAllTypes, WidePath, FALSE );
	}

	// (Stock 0x104818f0.) In hundredths of a decibel.
	HRESULT SetMasterVolume( long Volume )
	{
		if( !Performance )
			return E_UNEXPECTED;
		return Performance->SetGlobalParam( DM_GUID_PerfMasterVolume, &Volume, sizeof(long) );
	}

	// (Stock 0x10481920.)
	HRESULT GetMasterVolume( long* Volume )
	{
		if( !Performance )
			return E_UNEXPECTED;
		return Performance->GetGlobalParam( DM_GUID_PerfMasterVolume, Volume, sizeof(long) );
	}

	// (Stock 0x10481950.)
	IDirectMusicAudioPath* GetDefaultAudioPath()
	{
		if( !Performance )
			return NULL;
		IDirectMusicAudioPath* Path;
		Performance->GetDefaultAudioPath( &Path );
		return Path;
	}

	//
	// Load the script Name: "Container.Script" is the script Script of the container file Container.con.
	// (Stock 0x10481b00.)
	//
	HRESULT CreateScript( FMusicScript** OutScript, const TCHAR* Name )
	{
		FString ContainerName(TEXT("")), ScriptName(TEXT(""));
		FString(Name).Split( TEXT("."), &ContainerName, &ScriptName, 0 );
		ContainerName += TEXT(".con");

		WCHAR WideContainer[MAX_PATH];
		DMCopyString( WideContainer, (const WCHAR*)*ContainerName, -1 );

		IDirectMusicContainer* Container = NULL;
		HRESULT hr = Loader->LoadObjectFromFile( DM_CLSID_DirectMusicContainer, DM_IID_IDirectMusicContainer, WideContainer, (void**)&Container );
		if( SUCCEEDED(hr) )
		{
			DMUS_OBJECTDESC Desc;
			appMemzero( &Desc, sizeof(Desc) );
			Desc.dwSize			= sizeof(Desc);
			Desc.dwValidData	= DMUS_OBJ_CLASS | DMUS_OBJ_NAME | DMUS_OBJ_LOADED;
			Desc.guidClass		= DM_CLSID_DirectMusicScript;
			DMCopyString( Desc.wszName, (const WCHAR*)*ScriptName, -1 );

			IDirectMusicScript* Script = NULL;
			hr = Loader->GetObject( &Desc, DM_IID_IDirectMusicScript, (void**)&Script );
			if( SUCCEEDED(hr) )
			{
				hr = Script->Init( Performance, NULL );
				if( SUCCEEDED(hr) )
				{
					*OutScript = new FMusicScript( Performance, Loader, Script );
					if( !*OutScript )
						return E_OUTOFMEMORY;

					// The loader need not keep the container.
					Loader->ReleaseObjectByUnknown( Container );
					if( Container )
						Container->Release();
				}
			}
		}
		return hr;
	}
};

/*-----------------------------------------------------------------------------
	FMusicEventTool: a DirectMusic tool in the performance's graph that keeps
	the lyrics of the music (100 bytes in the stock DLL), which are the events
	the game is told of.
-----------------------------------------------------------------------------*/

class FMusicEventTool : public IDirectMusicTool
{
public:
	LONG				RefCount;			// 4
	CRITICAL_SECTION	Critical;			// 8
	DMUS_PMSG*			Messages[16];		// 0x20
	BYTE				NumMessages;		// 0x60

	// (Stock 0x10481e50, which leaves the reference count as the allocator gave it; here it starts at one, so
	// that the tool stays while the graph and GetMusicEventTool know it.)
	FMusicEventTool()
	{
		RefCount = 1;
		NumMessages = 0;
		InitializeCriticalSection( &Critical );
	}

	// IUnknown. (Stock 0x104819c0, 0x10481a20, 0x10481e00.)
	STDMETHOD(QueryInterface)( REFIID riid, void** ppv )
	{
		if( appMemcmp(&riid,&DM_IID_IUnknown,sizeof(GUID))==0 || appMemcmp(&riid,&DM_IID_IDirectMusicTool,sizeof(GUID))==0 )
		{
			*ppv = this;
			AddRef();
			return S_OK;
		}
		*ppv = NULL;
		return E_NOINTERFACE;
	}
	STDMETHOD_(ULONG,AddRef)()
	{
		return InterlockedIncrement( &RefCount );
	}
	STDMETHOD_(ULONG,Release)()
	{
		if( InterlockedDecrement( &RefCount )==0 )
		{
			DeleteCriticalSection( &Critical );
			appFree( this );
			return 0;
		}
		return RefCount;
	}

	// IDirectMusicTool. (Stock 0x10481a40 to 0x10481af0.)
	STDMETHOD(Init)( IDirectMusicGraph* Graph )
	{
		return E_NOTIMPL;
	}
	STDMETHOD(GetMsgDeliveryType)( DWORD* DeliveryType )
	{
		*DeliveryType = DMUS_PMSGF_TOOL_ATTIME;
		return S_OK;
	}
	STDMETHOD(GetMediaTypeArraySize)( DWORD* NumElements )
	{
		*NumElements = 2;
		return S_OK;
	}
	STDMETHOD(GetMediaTypes)( DWORD** Types, DWORD NumElements )
	{
		if( NumElements==2 )
		{
			(*Types)[0] = DMUS_PMSGT_LYRIC;
			(*Types)[1] = DMUS_PMSGT_SCRIPTLYRIC;
			return S_OK;
		}
		return E_FAIL;
	}
	STDMETHOD(ProcessPMsg)( IDirectMusicPerformance* Performance, DMUS_PMSG* Message )
	{
		// Keep the message: SendEvents frees it.
		if( Message->pGraph )
			Message->pGraph->StampPMsg( Message );
		EnterCriticalSection( &Critical );
		if( NumMessages < ARRAY_COUNT(Messages) )
			Messages[NumMessages++] = Message;
		LeaveCriticalSection( &Critical );
		return S_OK;
	}
	STDMETHOD(Flush)( IDirectMusicPerformance* Performance, DMUS_PMSG* Message, REFERENCE_TIME Time )
	{
		return E_NOTIMPL;
	}

	void SendEvents( ULevel* Level );
};

/*-----------------------------------------------------------------------------
	The manager, the event tool and the script there are.
-----------------------------------------------------------------------------*/

static FMusicEventTool*& GetMusicEventTool( UBOOL bCreate );

//
// The music manager; made when there is none and bCreate says so. (Stock 0x10480d20, "GetMusicManager".)
// bEvents: with the tool that sends the music's events to the game.
//
static FMusicManager*& GetMusicManager( UBOOL bEvents, UBOOL bCreate )
{
	guard(GetMusicManager);
	static FMusicManager* Manager = NULL;
	if( !Manager && bCreate )
	{
		debugf( TEXT("Initializing DirectMusic...") );
		Manager = new FMusicManager;
		Manager->Init( NULL, 128, DMUS_APATH_DYNAMIC_STEREO );
		Manager->SetSearchDirectory( TEXT("..\\music\\") );
		GetMusicEventTool( bEvents );
	}
	return Manager;
	unguard;
}

//
// The event tool; made, and put in the graph of the default audio path, when there is none and bCreate says
// so. (Stock 0x10480c10, "GetEventTool".)
//
static FMusicEventTool*& GetMusicEventTool( UBOOL bCreate )
{
	guard(GetEventTool);
	static FMusicEventTool* Tool = NULL;
	if( !Tool && bCreate )
	{
		IDirectMusicGraph* Graph = NULL;
		IDirectMusicAudioPath* Path = GetMusicManager(0,1)->GetDefaultAudioPath();
		Path->GetObjectInPath( 0, DMUS_PATH_PERFORMANCE_GRAPH, 0, DM_GUID_All_Objects, 0, DM_IID_IDirectMusicGraph, (void**)&Graph );
		Tool = new FMusicEventTool;
		Graph->InsertTool( Tool, NULL, 0, 0 );
		Tool->Release();
		Graph->Release();
	}
	return Tool;
	unguard;
}

//
// The script there is; a name loads that one in its place, with DirectMusic started again for it.
// (Stock 0x104812a0, "GetMusicScript".)
//
static FMusicScript*& GetMusicScript( const TCHAR* Name )
{
	guard(GetMusicScript);
	static FMusicScript* Script = NULL;
	if( *Name )
	{
		DMShutdown();

		// Only an intro's script sends events to the game.
		GetMusicManager( appStrstr(Name,TEXT("Intro"))!=NULL, 1 );

		debugf( TEXT("Loading DirectMusic Script: %s..."), Name );
		GetMusicManager(0,1)->CreateScript( &Script, Name );

		// The music's volume is the audio subsystem's setting: nothing is silence, the rest 100 hundredths of
		// a decibel over full volume down to 15 decibels under it.
		FString VolumeText = GConfig->GetStr( TEXT("ALAudio.ALAudioSubsystem"), TEXT("MusicVolume"), NULL );
		FLOAT Volume = appAtof( *VolumeText );
		FLOAT MasterVolume;
		if( Volume < 0.f )
			MasterVolume = -10000.f;
		else
		{
			if( Volume >= 1.f )
				Volume = 1.f;
			if( Volume==0.f )
				MasterVolume = -10000.f;
			else
				MasterVolume = appBlend( -1500.f, 100.f, Volume );
		}
		GetMusicManager(0,1)->SetMasterVolume( (INT)MasterVolume );
	}
	return Script;
	unguard;
}

//
// Tell the game of the events the music sent, and free them. (Stock 0x10480f50.)
//
void FMusicEventTool::SendEvents( ULevel* Level )
{
	DMUS_PMSG* Sent[ARRAY_COUNT(Messages)];
	BYTE NumSent = 0;

	EnterCriticalSection( &Critical );
	if( NumMessages )
	{
		NumSent = NumMessages;
		for( INT i=0; i<NumMessages; i++ )
			Sent[i] = Messages[i];
		NumMessages = 0;
	}
	LeaveCriticalSection( &Critical );

	if( NumSent )
	{
		IDirectMusicPerformance8* Performance = GetMusicManager(0,1)->Performance;
		for( INT i=0; i<NumSent; i++ )
		{
			DMUS_LYRIC_PMSG* Lyric = (DMUS_LYRIC_PMSG*)Sent[i];
			FString Event( (const TCHAR*)Lyric->wszString );
			Level->GetLevelInfo()->Game->eventDispatchMusicEvent( Event );
			Performance->FreePMsg( Sent[i] );
		}
	}
}

/*-----------------------------------------------------------------------------
	What the engine calls.
-----------------------------------------------------------------------------*/

//
// Stop the music: the script, the manager and the tool go. (Stock 0x10480e20.)
//
ENGINE_API void DMShutdown()
{
	guard(DMShutdown);
	if( GetMusicManager(0,0) )
	{
		debugf( TEXT("Shutting down DirectMusic...") );
		if( GetMusicScript(TEXT("")) )
		{
			delete GetMusicScript(TEXT(""));
			GetMusicScript(TEXT("")) = NULL;
		}
		if( GetMusicManager(0,0) )
			delete GetMusicManager(0,0);
		GetMusicManager(0,0) = NULL;
		GetMusicEventTool(0) = NULL;
	}
	unguard;
}

//
// Every frame (UGameEngine::Tick): the music's events go to the game. (Stock 0x10481540.)
//
ENGINE_API void DMSendEvents( ULevel* Level )
{
	guard(DMSendEvents);
	if( GetMusicEventTool(0) )
		GetMusicEventTool(0)->SendEvents( Level );
	unguard;
}

//
// Call the routine Script of the script Song; the level remembers both (LevelInfo.DMScript and DMSong), for a
// saved game. Neither stops the music. (Stock 0x10481440.)
//
ENGINE_API void DMCallRoutine( AActor* Context, const TCHAR* Script, const TCHAR* Song )
{
	guard(DMCallRoutine);
	if( !*Script && !*Song )
	{
		DMShutdown();
	}
	else
	{
		ALevelInfo* LevelInfo = Context->XLevel->GetLevelInfo();
		if( *Script )
			LevelInfo->DMScript = Script;
		if( *Song )
			LevelInfo->DMSong = Song;
		if( GetMusicScript(Song) )
			GetMusicScript(TEXT(""))->CallRoutine( Script );
	}
	unguard;
}

/*-----------------------------------------------------------------------------
	AMusicScriptEvent natives.
-----------------------------------------------------------------------------*/

// (Stock 0x104810a0.)
void AMusicScriptEvent::execSetMasterVolume( FFrame& Stack, RESULT_DECL )
{
	guard(AMusicScriptEvent::execSetMasterVolume);
	P_GET_INT(Volume);
	P_FINISH;

	if( GetMusicManager(0,0) )
		GetMusicManager(0,0)->SetMasterVolume( Volume );

	unguardexec;
}
// (Registered by the class header: AUTOGENERATE_FUNCTION in Retail/EngineClasses.h, expanded in UnEngine.cpp.)

// (Stock 0x104811b0.)
void AMusicScriptEvent::execGetMasterVolume( FFrame& Stack, RESULT_DECL )
{
	guard(AMusicScriptEvent::execGetMasterVolume);
	P_FINISH;

	long Volume = 0;
	if( GetMusicManager(0,0) )
		GetMusicManager(0,0)->GetMasterVolume( &Volume );
	*(INT*)Result = Volume;

	unguardexec;
}
// (Registered by the class header: AUTOGENERATE_FUNCTION in Retail/EngineClasses.h, expanded in UnEngine.cpp.)

// (Stock 0x104815d0.)
void AMusicScriptEvent::execCallRoutine( FFrame& Stack, RESULT_DECL )
{
	guard(AMusicScriptEvent::execCallRoutine);
	P_GET_OBJECT(AActor,Context);
	P_GET_STR(Script);
	P_GET_STR_OPTX(Song,TEXT(""));
	P_FINISH;

	DMCallRoutine( Context, *Script, *Song );

	unguardexec;
}
// (Registered by the class header: AUTOGENERATE_FUNCTION in Retail/EngineClasses.h, expanded in UnEngine.cpp.)

IMPLEMENT_CLASS(AMusicScriptEvent);

#endif

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
