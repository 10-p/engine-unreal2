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

	U2_PORTABLE_MUSIC (every native build; the stock-ABI build with
	build.py's $U2_PORTABLE_MUSIC=1): the same entry points on U2Music
	(Thirdparty/U2Music), the portable player of these containers, in place
	of DirectMusic. See the end of this file.
=============================================================================*/

// (Windows and DirectMusic first: Core gives HANDLE and HINSTANCE stand-ins when windows.h has not been read.)
#if U2_RETAIL && (!U2_PORTABLE_MUSIC || U2_STOCK_ABI)
#pragma pack(push,8)
#include <windows.h>
#if !U2_PORTABLE_MUSIC
#include <objbase.h>
#include <dmusicc.h>
#include <dmusici.h>
#else
#include <mmsystem.h>
#endif
#pragma pack(pop)
#endif

// (windows.h names DrawText DrawTextW, which would rename UCanvas::DrawText in this file.)
#undef DrawText
#include "EnginePrivate.h"

#if U2_RETAIL

ENGINE_API void DMShutdown();
ENGINE_API void DMSendEvents( ULevel* Level );
ENGINE_API void DMCallRoutine( AActor* Context, const TCHAR* Script, const TCHAR* Song );

#if !U2_PORTABLE_MUSIC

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

#else // U2_PORTABLE_MUSIC

/*-----------------------------------------------------------------------------
	The portable player: U2Music in place of DirectMusic.

	What the game sees is the stock behaviour above: one script at a time,
	"Container.Script" loaded from ..\Music\Container.con (DirectMusic shut
	down and started again for it); a call names a routine of it; the lyrics
	and script lyrics of the music (DMUS_PMSGT_LYRIC, DMUS_PMSGT_SCRIPTLYRIC)
	go to GameInfo.DispatchMusicEvent on the next frame, and only for a script
	whose name has "Intro" in it; the volume is ALAudio's MusicVolume as
	Blend(-1500,100,V) hundredths of a decibel, or MusicScriptEvent's own.

	The mix: natively the audio subsystem pulls it (UAudioSubsystem::
	SetMusicStream with an FAudioStreamSource, on the game thread, in its
	Update); in the stock-ABI build winmm's waveOut plays it, its buffers
	filled each frame from DMSendEvents (no thread: a long frame can leave a
	gap, which DirectMusic's own threads did not). Events are given to the
	game when the frames they belong to have been heard. With no output at
	all (no audio device, -nosound, a sink that stopped pulling) the player
	runs on the clock without mixing, so the events still come in time.
-----------------------------------------------------------------------------*/

#include "u2music/u2music.h"

#define MUSIC_RATE		44100
#define MUSIC_STALL		0.5		// seconds without a pull after which the clock drives the player

class FPortableMusic
#if !U2_STOCK_ABI
	: public FAudioStreamSource
#endif
{
public:
	u2music::FPlayer	Player;
	UBOOL				bLoaded;
	UBOOL				bEvents;		// the game is told of the lyrics (an intro's script)
	QWORD				Rendered;		// frames the sink took
	QWORD				Heard;			// of those, the frames played out
	DOUBLE				LastPull;		// appSeconds of the sink's last pull (negative: never)
	DOUBLE				LastClock;		// appSeconds of the last frame, for the clock
	UEngine*			Engine;			// the engine whose audio subsystem plays the stream
	UAudioSubsystem*	Audio;			// the audio subsystem given the stream (NULL: none)

	FPortableMusic()
	:	Player( MUSIC_RATE ), bLoaded( 0 ), bEvents( 0 ), Rendered( 0 ), Heard( 0 ), LastPull( -1.0 )
	,	LastClock( appSeconds() ), Engine( NULL ), Audio( NULL )
	{}
	virtual ~FPortableMusic() {}

	// FAudioStreamSource.
	INT StreamRate() { return MUSIC_RATE; }
	void StreamRender( SWORD* Out, INT Frames )
	{
		Player.Render16( (int16_t*)Out, Frames );
		Rendered += Frames;
		LastPull = appSeconds();
	}
	void StreamHeard( QWORD Frames ) { Heard = Frames; }

	// The frame up to which events are due: what the sink has played out, or the clock's.
	QWORD HeardPosition()
	{
		DOUBLE Now = appSeconds();
		DOUBLE Elapsed = Now - LastClock;
		LastClock = Now;
		if( LastPull>=0.0 && Now-LastPull < MUSIC_STALL )
		{
			QWORD Queued = Rendered > Heard ? Rendered - Heard : 0;
			QWORD Pos = Player.Position();
			return Pos > Queued ? Pos - Queued : 0;
		}
		INT Frames = (INT)(Clamp( Elapsed, 0.0, 1.0 ) * MUSIC_RATE);
		if( Frames>0 )
			Player.Advance( Frames );
		return Player.Position();
	}
};

static FPortableMusic* GMusic = NULL;

#if U2_STOCK_ABI
//
// winmm's waveOut, filled from the game thread (the stock-ABI build: the stock ALAudio.dll takes no stream).
//
#define WAVEOUT_BUFFERS	8
#define WAVEOUT_FRAMES	2048

struct FWaveOutSink
{
	HWAVEOUT	Device;
	WAVEHDR		Headers[WAVEOUT_BUFFERS];
	UBOOL		bQueued[WAVEOUT_BUFFERS];
	SWORD		Data[WAVEOUT_BUFFERS][WAVEOUT_FRAMES*2];

	UBOOL Open()
	{
		WAVEFORMATEX Format;
		appMemzero( &Format, sizeof(Format) );
		Format.wFormatTag = WAVE_FORMAT_PCM;
		Format.nChannels = 2;
		Format.nSamplesPerSec = MUSIC_RATE;
		Format.wBitsPerSample = 16;
		Format.nBlockAlign = 4;
		Format.nAvgBytesPerSec = MUSIC_RATE*4;
		if( waveOutOpen( &Device, WAVE_MAPPER, &Format, 0, 0, CALLBACK_NULL )!=MMSYSERR_NOERROR )
			return 0;
		for( INT i=0; i<WAVEOUT_BUFFERS; i++ )
		{
			appMemzero( &Headers[i], sizeof(WAVEHDR) );
			Headers[i].lpData = (LPSTR)Data[i];
			Headers[i].dwBufferLength = sizeof(Data[i]);
			waveOutPrepareHeader( Device, &Headers[i], sizeof(WAVEHDR) );
			bQueued[i] = 0;
		}
		return 1;
	}
	void Close()
	{
		waveOutReset( Device );
		for( INT i=0; i<WAVEOUT_BUFFERS; i++ )
			waveOutUnprepareHeader( Device, &Headers[i], sizeof(WAVEHDR) );
		waveOutClose( Device );
	}
	// Counts the buffers played out and queues new ones (in order: the device plays them so).
	void Pump( FPortableMusic* Music )
	{
		for( INT i=0; i<WAVEOUT_BUFFERS; i++ )
			if( bQueued[i] && (Headers[i].dwFlags & WHDR_DONE) )
			{
				Music->StreamHeard( Music->Heard + WAVEOUT_FRAMES );
				bQueued[i] = 0;
			}
		for( INT i=0; i<WAVEOUT_BUFFERS; i++ )
			if( !bQueued[i] )
			{
				Music->Player.Render16( (int16_t*)Data[i], WAVEOUT_FRAMES );
				Music->Rendered += WAVEOUT_FRAMES;
				Music->LastPull = appSeconds();
				Headers[i].dwFlags &= ~WHDR_DONE;
				if( waveOutWrite( Device, &Headers[i], sizeof(WAVEHDR) )==MMSYSERR_NOERROR )
					bQueued[i] = 1;
			}
	}
};
static FWaveOutSink* GMusicSink = NULL;
#endif

// The output, once a script is loaded: the stock-ABI build opens waveOut; natively the stream is given to the
// level's audio subsystem by MusicOutputUpdate (again after the subsystem was made anew).
static void MusicOutputStart()
{
#if U2_STOCK_ABI
	FWaveOutSink* Sink = new FWaveOutSink;
	if( Sink->Open() )
		GMusicSink = Sink;
	else
	{
		debugf( NAME_Warning, TEXT("U2Music: no waveOut device: the music runs without sound") );
		delete Sink;
	}
#endif
}

static void MusicOutputUpdate( ULevel* Level )
{
#if !U2_STOCK_ABI
	UEngine* Engine = Level ? Level->Engine : NULL;
	UAudioSubsystem* Audio = Engine ? Engine->Audio : NULL;
	if( Audio != GMusic->Audio )
	{
		if( Audio )
			Audio->SetMusicStream( GMusic );
		GMusic->Engine = Engine;
		GMusic->Audio = Audio;
	}
#endif
}

static void MusicOutputStop()
{
#if U2_STOCK_ABI
	if( GMusicSink )
	{
		GMusicSink->Close();
		delete GMusicSink;
		GMusicSink = NULL;
	}
#else
	// (Only if that subsystem is still the engine's: one made anew does not know the stream.)
	if( GMusic && GMusic->Audio && GMusic->Engine && GMusic->Engine->Audio==GMusic->Audio )
		GMusic->Audio->SetMusicStream( NULL );
#endif
}

//
// Load "Container.Script" in place of the script there is (GetMusicScript, stock 0x104812a0).
//
static void MusicLoad( const TCHAR* Name )
{
	guard(MusicLoad);
	DMShutdown();

	debugf( TEXT("Initializing DirectMusic (U2Music)...") );
	GMusic = new FPortableMusic;
	GMusic->bEvents = appStrstr( Name, TEXT("Intro") )!=NULL;

	debugf( TEXT("Loading DirectMusic Script: %s..."), Name );
	FString ContainerName(TEXT("")), ScriptName(TEXT(""));
	FString(Name).Split( TEXT("."), &ContainerName, &ScriptName, 0 );
	FString Path = FString(TEXT("..")) * TEXT("Music") * ContainerName + TEXT(".con");
	TArray<BYTE> Data;
	if( !appLoadFileToArray( Data, *Path ) )
	{
		debugf( NAME_Warning, TEXT("U2Music: cannot read %s"), *Path );
		return;
	}
	ANSICHAR Script[256];
	{
		const ANSICHAR* A = appToAnsi( *ScriptName );
		INT i = 0;
		for( ; A[i] && i<255; i++ ) Script[i] = A[i];
		Script[i] = 0;
	}
	if( !GMusic->Player.Load( Data.Num() ? &Data(0) : NULL, Data.Num(), Script ) )
	{
		debugf( NAME_Warning, TEXT("U2Music: %s: %s"), Name, appFromAnsi( GMusic->Player.Error() ) );
		return;
	}
	if( GMusic->Player.Warning()[0] )
		debugf( NAME_Warning, TEXT("U2Music: %s: %s"), Name, appFromAnsi( GMusic->Player.Warning() ) );
	GMusic->bLoaded = 1;

	// The volume, as the stock (GetMusicScript): nothing is silence, the rest 100 hundredths of a decibel over
	// full volume down to 15 decibels under it.
	FString VolumeText = GConfig->GetStr( TEXT("ALAudio.ALAudioSubsystem"), TEXT("MusicVolume"), NULL );
	FLOAT Volume = appAtof( *VolumeText );
	FLOAT MasterVolume;
	if( Volume < 0.f )
		MasterVolume = -10000.f;
	else
	{
		if( Volume >= 1.f )
			Volume = 1.f;
		MasterVolume = Volume==0.f ? -10000.f : appBlend( -1500.f, 100.f, Volume );
	}
	GMusic->Player.SetMasterVolume( (INT)MasterVolume );

	MusicOutputStart();
	unguard;
}

ENGINE_API void DMShutdown()
{
	guard(DMShutdown);
	if( GMusic )
	{
		debugf( TEXT("Shutting down DirectMusic (U2Music)...") );
		MusicOutputStop();
		delete GMusic;
		GMusic = NULL;
	}
	unguard;
}

ENGINE_API void DMSendEvents( ULevel* Level )
{
	guard(DMSendEvents);
	if( !GMusic || !GMusic->bLoaded )
		return;
#if U2_STOCK_ABI
	if( GMusicSink )
		GMusicSink->Pump( GMusic );
#else
	MusicOutputUpdate( Level );
#endif
	QWORD Heard = GMusic->HeardPosition();

	// The events first (the game's handlers may play other music, or shut it down). At most 16 a frame: the stock
	// tool keeps 16 messages between two frames and drops the others (FMusicEventTool::ProcessPMsg).
	TArray<FString> Events;
	u2music::FEvent Event;
	while( GMusic->Player.PopEvent( Heard, Event ) )
	{
		if( Event.Kind==u2music::EV_Error )
			debugf( NAME_Warning, TEXT("U2Music: %s"), appFromAnsi( Event.Text ) );
		else if( (Event.Kind==u2music::EV_Lyric || Event.Kind==u2music::EV_ScriptLyric) && GMusic->bEvents && Events.Num()<16 )
			new(Events)FString( appFromAnsi( Event.Text ) );
	}
	AGameInfo* Game = Level->GetLevelInfo()->Game;
	for( INT i=0; i<Events.Num() && Game; i++ )
		Game->eventDispatchMusicEvent( Events(i) );
	unguard;
}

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
		if( *Song )
			MusicLoad( Song );
		if( GMusic && GMusic->bLoaded && *Script )
		{
			ANSICHAR Routine[256];
			const ANSICHAR* A = appToAnsi( Script );
			INT i = 0;
			for( ; A[i] && i<255; i++ ) Routine[i] = A[i];
			Routine[i] = 0;
			if( !GMusic->Player.CallRoutine( Routine ) )
				debugf( NAME_Warning, TEXT("U2Music: %s"), appFromAnsi( GMusic->Player.Error() ) );
		}
	}
	unguard;
}

void AMusicScriptEvent::execSetMasterVolume( FFrame& Stack, RESULT_DECL )
{
	guard(AMusicScriptEvent::execSetMasterVolume);
	P_GET_INT(Volume);
	P_FINISH;

	if( GMusic )
		GMusic->Player.SetMasterVolume( Volume );

	unguardexec;
}

void AMusicScriptEvent::execGetMasterVolume( FFrame& Stack, RESULT_DECL )
{
	guard(AMusicScriptEvent::execGetMasterVolume);
	P_FINISH;

	*(INT*)Result = GMusic ? GMusic->Player.GetMasterVolume() : 0;

	unguardexec;
}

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

#endif // U2_PORTABLE_MUSIC

IMPLEMENT_CLASS(AMusicScriptEvent);

#endif

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
