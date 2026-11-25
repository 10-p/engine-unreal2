/*
	dmref: the DirectMusic reference for U2Music's player.

	Loads a DirectMusic container (.con) with IDirectMusicLoader8, gets one script of it, runs a timed sequence of
	its routines through IDirectMusicScript::CallRoutine on a performance (initialised as the stock Unreal II
	Engine.dll does: InitAudio, DMUS_APATH_DYNAMIC_STEREO, 128 pchannels) and logs, with times, what DirectMusic
	does: segment start/end/loop/abort notifications, lyric and script-lyric messages, wave messages. The log has
	the format of u2music-render's event timeline, so the two compare line by line.

	Usage: dmref <container.con> <Script> [--seconds N] [--out log.txt] [--volume hundredths-of-dB]
	              [--capture file.wav] [--var name]... routine[@seconds]...
	Times in the log are seconds of the performance's reference clock after the first routine call (the "zero").
	Waves are logged when DirectMusic makes their messages (ahead of time, before any invalidation); lyrics when
	they are due (a tool that takes them at their time, as the stock engine's does). --capture writes what the
	DirectSound sends to the sound device (Microsoft's dsound.dll mixes in software and plays through winmm's
	waveOutWrite, whose import in dsound.dll is redirected here: the blocks are copied to the file and then
	silenced, so nothing is heard). Changes of the master volume and of the audio path buffer's volume are logged.

	Windows program, built with clang as Visual C++ against wine's headers (build.sh); no C runtime startup: it
	has its own entry point and uses msvcrt's stdio only.
*/

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <initguid.h>		// (from here on DEFINE_GUID defines: the DirectMusic GUIDs live in this program)
#include <dmusicc.h>
#include <dmusici.h>
#include <dmerror.h>
#include <dsound.h>
#include <mmsystem.h>
#include <stdio.h>
#include <string.h>
#include <shellapi.h>

extern "C" int _fltused = 0;

static const GUID DM_IID_IUnknown = {0x00000000,0x0000,0x0000,{0xc0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};

// (No C++ runtime: new and delete from the process heap.)
void* operator new( size_t Size ) { return HeapAlloc( GetProcessHeap(), 0, Size ); }
void operator delete( void* P ) { HeapFree( GetProcessHeap(), 0, P ); }
void operator delete( void* P, size_t ) { HeapFree( GetProcessHeap(), 0, P ); }

static FILE* Log = NULL;
static REFERENCE_TIME Zero = 0;		// the reference time of the first call
static MUSIC_TIME MusicZero = 0;
static bool bZero = false;
static IDirectMusicPerformance8* Perf = NULL;
static IDirectMusicLoader8* Loader = NULL;
static CRITICAL_SECTION LogLock;

// Names of the objects the container holds, by object pointer (segments, waves).
struct FNamed { IUnknown* Object; WCHAR Name[64]; };
static FNamed Named[512];
static int NumNamed = 0;

static const WCHAR* NameOf( IUnknown* Object )
{
	for( int i=0; i<NumNamed; i++ )
		if( Named[i].Object==Object )
			return Named[i].Name;
	// Not a script variable (a wave): the object's own name.
	IDirectMusicObject* Obj = NULL;
	if( Object && NumNamed<512 && SUCCEEDED(Object->QueryInterface( IID_IDirectMusicObject, (void**)&Obj )) && Obj )
	{
		DMUS_OBJECTDESC Desc;
		memset( &Desc, 0, sizeof(Desc) ); Desc.dwSize = sizeof(Desc);
		if( SUCCEEDED(Obj->GetDescriptor( &Desc )) && (Desc.dwValidData & DMUS_OBJ_NAME) )
		{
			Named[NumNamed].Object = Object;
			lstrcpynW( Named[NumNamed].Name, Desc.wszName, 64 );
			Obj->Release();
			return Named[NumNamed++].Name;
		}
		Obj->Release();
	}
	return L"?";
}

static double Seconds( REFERENCE_TIME Rt )
{
	return bZero ? (double)(Rt - Zero) / 10000000.0 : 0.0;
}

static void Logf( REFERENCE_TIME Rt, MUSIC_TIME Mt, const char* Kind, const WCHAR* Text )
{
	EnterCriticalSection( &LogLock );
	char Narrow[512];
	WideCharToMultiByte( CP_UTF8, 0, Text, -1, Narrow, sizeof(Narrow), NULL, NULL );
	fprintf( Log, "%10.4f %8ld %-12s %s\n", Seconds(Rt), (long)(bZero ? Mt - MusicZero : Mt), Kind, Narrow );
	fflush( Log );
	LeaveCriticalSection( &LogLock );
}

/*-----------------------------------------------------------------------------
	The capture: dsound.dll's waveOutOpen and waveOutWrite.
-----------------------------------------------------------------------------*/

static FILE* Cap = NULL;
static DWORD CapBytes = 0;
static WAVEFORMATEX CapFormat;
static CRITICAL_SECTION CapLock;
typedef MMRESULT (WINAPI *TWaveOutOpen)( LPHWAVEOUT, UINT, LPCWAVEFORMATEX, DWORD_PTR, DWORD_PTR, DWORD );
typedef MMRESULT (WINAPI *TWaveOutWrite)( HWAVEOUT, LPWAVEHDR, UINT );
static TWaveOutOpen RealWaveOutOpen;
static TWaveOutWrite RealWaveOutWrite;

static MMRESULT WINAPI HookWaveOutOpen( LPHWAVEOUT Out, UINT Device, LPCWAVEFORMATEX Format, DWORD_PTR Callback, DWORD_PTR Instance, DWORD Flags )
{
	if( Format && !(Flags & WAVE_FORMAT_QUERY) )
	{
		EnterCriticalSection( &CapLock );
		CapFormat = *Format;
		LeaveCriticalSection( &CapLock );
	}
	return RealWaveOutOpen( Out, Device, Format, Callback, Instance, Flags );
}

static MMRESULT WINAPI HookWaveOutWrite( HWAVEOUT Out, LPWAVEHDR Header, UINT Size )
{
	EnterCriticalSection( &CapLock );
	if( Cap && Header && Header->lpData )
	{
		fwrite( Header->lpData, 1, Header->dwBufferLength, Cap );
		CapBytes += Header->dwBufferLength;
		memset( Header->lpData, CapFormat.wBitsPerSample==8 ? 0x80 : 0, Header->dwBufferLength );
	}
	LeaveCriticalSection( &CapLock );
	return RealWaveOutWrite( Out, Header, Size );
}

// Points Module's import of Dll!Function at Hook; the old address in Real.
static bool HookImport( HMODULE Module, const char* Dll, const char* Function, void* Hook, void** Real )
{
	BYTE* Base = (BYTE*)Module;
	IMAGE_DOS_HEADER* Dos = (IMAGE_DOS_HEADER*)Base;
	IMAGE_NT_HEADERS* Nt = (IMAGE_NT_HEADERS*)(Base + Dos->e_lfanew);
	DWORD Rva = Nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
	if( !Rva )
		return false;
	for( IMAGE_IMPORT_DESCRIPTOR* Imp=(IMAGE_IMPORT_DESCRIPTOR*)(Base + Rva); Imp->Name; Imp++ )
	{
		if( lstrcmpiA( (const char*)(Base + Imp->Name), Dll ) )
			continue;
		IMAGE_THUNK_DATA* Names = (IMAGE_THUNK_DATA*)(Base + (Imp->OriginalFirstThunk ? Imp->OriginalFirstThunk : Imp->FirstThunk));
		IMAGE_THUNK_DATA* Addrs = (IMAGE_THUNK_DATA*)(Base + Imp->FirstThunk);
		for( ; Names->u1.AddressOfData; Names++, Addrs++ )
		{
			if( Names->u1.Ordinal & IMAGE_ORDINAL_FLAG )
				continue;
			IMAGE_IMPORT_BY_NAME* N = (IMAGE_IMPORT_BY_NAME*)(Base + Names->u1.AddressOfData);
			if( lstrcmpA( (const char*)N->Name, Function ) )
				continue;
			DWORD Old;
			VirtualProtect( &Addrs->u1.Function, sizeof(Addrs->u1.Function), PAGE_READWRITE, &Old );
			*Real = (void*)Addrs->u1.Function;
			Addrs->u1.Function = (DWORD_PTR)Hook;
			VirtualProtect( &Addrs->u1.Function, sizeof(Addrs->u1.Function), Old, &Old );
			return true;
		}
	}
	return false;
}

/*-----------------------------------------------------------------------------
	A tool in the performance graph that logs lyric and wave messages.
-----------------------------------------------------------------------------*/

class FLogTool : public IDirectMusicTool
{
public:
	LONG RefCount;
	DWORD Delivery;
	DWORD Types[3];
	DWORD NumTypes;
	FLogTool( DWORD InDelivery, DWORD A, DWORD B, DWORD C, DWORD N ) : RefCount(1), Delivery(InDelivery), NumTypes(N)
	{
		Types[0] = A; Types[1] = B; Types[2] = C;
	}
	STDMETHOD(QueryInterface)( REFIID riid, void** ppv )
	{
		if( IsEqualGUID(riid,DM_IID_IUnknown) || IsEqualGUID(riid,IID_IDirectMusicTool) )
		{
			*ppv = this;
			AddRef();
			return S_OK;
		}
		*ppv = NULL;
		return E_NOINTERFACE;
	}
	STDMETHOD_(ULONG,AddRef)() { return InterlockedIncrement( &RefCount ); }
	STDMETHOD_(ULONG,Release)() { return InterlockedDecrement( &RefCount ); }
	STDMETHOD(Init)( IDirectMusicGraph* ) { return E_NOTIMPL; }
	STDMETHOD(GetMsgDeliveryType)( DWORD* Type ) { *Type = Delivery; return S_OK; }
	STDMETHOD(GetMediaTypeArraySize)( DWORD* Num ) { *Num = NumTypes; return S_OK; }
	STDMETHOD(GetMediaTypes)( DWORD** Out, DWORD Num )
	{
		if( Num!=NumTypes )
			return E_FAIL;
		for( DWORD i=0; i<Num; i++ )
			(*Out)[i] = Types[i];
		return S_OK;
	}
	STDMETHOD(ProcessPMsg)( IDirectMusicPerformance* P, DMUS_PMSG* Msg )
	{
		if( Msg->dwType==DMUS_PMSGT_LYRIC || Msg->dwType==DMUS_PMSGT_SCRIPTLYRIC )
		{
			Logf( Msg->rtTime, Msg->mtTime, Msg->dwType==DMUS_PMSGT_LYRIC ? "lyric" : "scriptlyric", ((DMUS_LYRIC_PMSG*)Msg)->wszString );
			return DMUS_S_FREE;
		}
		if( Msg->dwType==DMUS_PMSGT_WAVE )
		{
			DMUS_WAVE_PMSG* W = (DMUS_WAVE_PMSG*)Msg;
			WCHAR Text[256];
			wsprintfW( Text, L"%s offset=%ld duration=%ld volume=%ld pitch=%ld flags=0x%x pmsgflags=0x%lx", NameOf(Msg->punkUser),
				(long)W->rtStartOffset, (long)W->rtDuration, W->lVolume, W->lPitch, W->bFlags, Msg->dwFlags );
			Logf( Msg->rtTime, Msg->mtTime, "wave", Text );
		}
		if( Msg->pGraph && SUCCEEDED(Msg->pGraph->StampPMsg(Msg)) )
			return DMUS_S_REQUEUE;
		return DMUS_S_FREE;
	}
	STDMETHOD(Flush)( IDirectMusicPerformance*, DMUS_PMSG* Msg, REFERENCE_TIME Rt )
	{
		WCHAR Text[64];
		wsprintfW( Text, L"type=%lu", Msg->dwType );
		Logf( Rt, Msg->mtTime, "flush", Text );
		return DMUS_S_FREE;
	}
};

/*-----------------------------------------------------------------------------
	Main.
-----------------------------------------------------------------------------*/

static void Drain()
{
	DMUS_NOTIFICATION_PMSG* N;
	while( Perf->GetNotificationPMsg( &N )==S_OK )
	{
		const char* Kind = "notify";
		if( IsEqualGUID(N->guidNotificationType,GUID_NOTIFICATION_SEGMENT) )
		{
			static const char* Kinds[] = { "segstart", "segend", "segalmostend", "segloop", "segabort" };
			Kind = N->dwNotificationOption < 5 ? Kinds[N->dwNotificationOption] : "segment?";
		}
		else if( IsEqualGUID(N->guidNotificationType,GUID_NOTIFICATION_PERFORMANCE) )
		{
			static const char* Kinds[] = { "musicstarted", "musicstopped", "musicalmostend" };
			Kind = N->dwNotificationOption < 3 ? Kinds[N->dwNotificationOption] : "performance?";
		}
		const WCHAR* Name = L"";
		IDirectMusicSegmentState* State = NULL;
		if( N->punkUser && SUCCEEDED(N->punkUser->QueryInterface(IID_IDirectMusicSegmentState,(void**)&State)) )
		{
			IDirectMusicSegment* Seg = NULL;
			if( SUCCEEDED(State->GetSegment(&Seg)) && Seg )
			{
				IUnknown* Unk = NULL;
				Seg->QueryInterface( DM_IID_IUnknown, (void**)&Unk );
				Name = NameOf( Unk );
				if( Unk ) Unk->Release();
				Seg->Release();
			}
			State->Release();
		}
		Logf( N->rtTime, N->mtTime, Kind, Name );
		Perf->FreePMsg( (DMUS_PMSG*)N );
	}
}

static int Main( int argc, WCHAR** argv )
{
	const WCHAR* ContainerPath = NULL;
	const WCHAR* ScriptName = NULL;
	const WCHAR* OutPath = L"dmref.log";
	const WCHAR* CapturePath = NULL;
	double TotalSeconds = 60.0;
	long Volume = 0;
	WCHAR* Calls[64]; double CallAt[64]; int NumCalls = 0;
	WCHAR* Vars[16]; int NumVars = 0;
	for( int i=1; i<argc; i++ )
	{
		if( !lstrcmpW(argv[i],L"--seconds") && i+1<argc ) TotalSeconds = _wtof( argv[++i] );
		else if( !lstrcmpW(argv[i],L"--out") && i+1<argc ) OutPath = argv[++i];
		else if( !lstrcmpW(argv[i],L"--volume") && i+1<argc ) Volume = _wtol( argv[++i] );
		else if( !lstrcmpW(argv[i],L"--var") && i+1<argc && NumVars<16 ) Vars[NumVars++] = argv[++i];
		else if( !lstrcmpW(argv[i],L"--capture") && i+1<argc ) CapturePath = argv[++i];
		else if( !ContainerPath ) ContainerPath = argv[i];
		else if( !ScriptName ) ScriptName = argv[i];
		else if( NumCalls<64 )
		{
			WCHAR* At = wcschr( argv[i], L'@' );
			CallAt[NumCalls] = 0.0;
			if( At ) { *At = 0; CallAt[NumCalls] = _wtof( At+1 ); }
			Calls[NumCalls++] = argv[i];
		}
	}
	if( !ContainerPath || !ScriptName )
	{
		fprintf( stderr, "usage: dmref <container.con> <Script> [--seconds N] [--out log] [--volume cB] [--var name]... routine[@s]...\n" );
		return 2;
	}
	Log = _wfopen( OutPath, L"w" );
	if( !Log ) { fprintf( stderr, "dmref: cannot write the log\n" ); return 1; }
	InitializeCriticalSection( &LogLock );

	InitializeCriticalSection( &CapLock );
	if( CapturePath )
	{
		HMODULE DSound = LoadLibraryW( L"dsound.dll" );
		if( !DSound || !HookImport( DSound, "WINMM.dll", "waveOutOpen", (void*)HookWaveOutOpen, (void**)&RealWaveOutOpen )
			|| !HookImport( DSound, "WINMM.dll", "waveOutWrite", (void*)HookWaveOutWrite, (void**)&RealWaveOutWrite ) )
		{
			fprintf( stderr, "dmref: cannot capture (dsound.dll's waveOut imports not found: is it Microsoft's?)\n" );
			return 1;
		}
		Cap = _wfopen( CapturePath, L"wb" );
		if( !Cap ) { fprintf( stderr, "dmref: cannot write the capture\n" ); return 1; }
		fwrite( "RIFF\0\0\0\0WAVEfmt \x10\0\0\0", 1, 20, Cap );
		fwrite( &CapFormat, 1, 16, Cap );		// (rewritten at the end with the format dsound opened)
		fwrite( "data\0\0\0\0", 1, 8, Cap );
	}
	HRESULT hr = CoInitialize( NULL );
	hr = CoCreateInstance( CLSID_DirectMusicLoader, NULL, CLSCTX_INPROC, IID_IDirectMusicLoader8, (void**)&Loader );
	if( FAILED(hr) ) { fprintf( stderr, "dmref: no loader (0x%lx)\n", hr ); return 1; }
	hr = CoCreateInstance( CLSID_DirectMusicPerformance, NULL, CLSCTX_INPROC, IID_IDirectMusicPerformance8, (void**)&Perf );
	if( FAILED(hr) ) { fprintf( stderr, "dmref: no performance (0x%lx)\n", hr ); return 1; }
	hr = Perf->InitAudio( NULL, NULL, NULL, DMUS_APATH_DYNAMIC_STEREO, 128, DMUS_AUDIOF_ALL, NULL );
	if( FAILED(hr) ) { fprintf( stderr, "dmref: InitAudio failed (0x%lx)\n", hr ); return 1; }
	Perf->SetGlobalParam( GUID_PerfMasterVolume, &Volume, sizeof(Volume) );
	Perf->AddNotificationType( GUID_NOTIFICATION_SEGMENT );
	Perf->AddNotificationType( GUID_NOTIFICATION_PERFORMANCE );

	// The tool, in the graph of the default audio path (as the stock engine puts its lyric tool).
	IDirectMusicAudioPath* Path = NULL;
	IDirectMusicGraph* Graph = NULL;
	Perf->GetDefaultAudioPath( &Path );
	if( Path && SUCCEEDED(Path->GetObjectInPath(0,DMUS_PATH_PERFORMANCE_GRAPH,0,GUID_All_Objects,0,IID_IDirectMusicGraph,(void**)&Graph)) )
	{
		Graph->InsertTool( new FLogTool( DMUS_PMSGF_TOOL_IMMEDIATE, DMUS_PMSGT_WAVE, 0, 0, 1 ), NULL, 0, 0 );
		Graph->InsertTool( new FLogTool( DMUS_PMSGF_TOOL_ATTIME, DMUS_PMSGT_LYRIC, DMUS_PMSGT_SCRIPTLYRIC, 0, 2 ), NULL, 0, 0 );
	}
	else
		fprintf( stderr, "dmref: no performance graph: lyrics and waves are not logged\n" );

	// The audio path's buffer, to watch its volume.
	IDirectSoundBuffer8* Buf = NULL;
	if( Path )
		Path->GetObjectInPath( DMUS_PCHANNEL_ALL, DMUS_PATH_BUFFER, 0, GUID_All_Objects, 0, IID_IDirectSoundBuffer8, (void**)&Buf );
	LONG LastBufVolume = 0x7fffffff;

	// The container: its folder is the search directory.
	WCHAR Dir[MAX_PATH], File[MAX_PATH];
	lstrcpynW( Dir, ContainerPath, MAX_PATH );
	WCHAR* Slash = wcsrchr( Dir, L'\\' ); if( !Slash ) Slash = wcsrchr( Dir, L'/' );
	if( Slash ) { lstrcpynW( File, Slash+1, MAX_PATH ); Slash[1] = 0; } else { lstrcpynW( File, Dir, MAX_PATH ); lstrcpyW( Dir, L".\\" ); }
	Loader->SetSearchDirectory( GUID_DirectMusicAllTypes, Dir, FALSE );
	IDirectMusicContainer* Container = NULL;
	hr = Loader->LoadObjectFromFile( CLSID_DirectMusicContainer, IID_IDirectMusicContainer, File, (void**)&Container );
	if( FAILED(hr) ) { fprintf( stderr, "dmref: container not loaded (0x%lx)\n", hr ); return 1; }

	DMUS_OBJECTDESC Desc;
	memset( &Desc, 0, sizeof(Desc) );
	Desc.dwSize = sizeof(Desc);
	Desc.dwValidData = DMUS_OBJ_CLASS | DMUS_OBJ_NAME;
	Desc.guidClass = CLSID_DirectMusicScript;
	lstrcpynW( Desc.wszName, ScriptName, DMUS_MAX_NAME );
	IDirectMusicScript8* Script = NULL;
	hr = Loader->GetObject( &Desc, IID_IDirectMusicScript8, (void**)&Script );
	if( FAILED(hr) ) { fprintf( stderr, "dmref: script not found (0x%lx)\n", hr ); return 1; }
	DMUS_SCRIPT_ERRORINFO Err;
	memset( &Err, 0, sizeof(Err) ); Err.dwSize = sizeof(Err);
	hr = Script->Init( Perf, &Err );
	if( FAILED(hr) ) { fprintf( stderr, "dmref: script Init failed (0x%lx) line %lu\n", hr, Err.ulLineNumber ); return 1; }

	// Name the script's own objects too (segments it plays are its variables).
	for( DWORD i=0; NumNamed<512; i++ )
	{
		WCHAR Var[DMUS_MAX_NAME];
		if( Script->EnumVariable( i, Var )!=S_OK )
			break;
		IUnknown* Unk = NULL;
		if( SUCCEEDED(Script->GetVariableObject( Var, DM_IID_IUnknown, (void**)&Unk, NULL )) && Unk )
		{
			bool bKnown = false;
			for( int k=0; k<NumNamed; k++ )
				if( Named[k].Object==Unk ) { bKnown = true; lstrcpynW( Named[k].Name, Var, 64 ); }
			if( !bKnown ) { Named[NumNamed].Object = Unk; lstrcpynW( Named[NumNamed].Name, Var, 64 ); NumNamed++; }
		}
	}
	for( DWORD i=0; ; i++ )
	{
		WCHAR R[DMUS_MAX_NAME];
		if( Script->EnumRoutine( i, R )!=S_OK )
			break;
		Logf( 0, 0, "routine", R );
	}

	REFERENCE_TIME Rt; MUSIC_TIME Mt;
	Perf->GetTime( &Rt, &Mt );
	REFERENCE_TIME Start = Rt;
	int Next = 0;
	for( ;; )
	{
		Perf->GetTime( &Rt, &Mt );
		double Now = (double)(Rt - Start) / 10000000.0;
		if( Buf )
		{
			LONG V = 0;
			if( SUCCEEDED(Buf->GetVolume( &V )) && V!=LastBufVolume )
			{
				WCHAR Text[64];
				wsprintfW( Text, L"%ld", V );
				Logf( Rt, Mt, "bufvolume", Text );
				LastBufVolume = V;
			}
		}
		{
			static LONG LastMaster = 0x7fffffff;
			LONG Master = 0;
			if( SUCCEEDED(Perf->GetGlobalParam( GUID_PerfMasterVolume, &Master, sizeof(Master) )) && Master!=LastMaster )
			{
				WCHAR Text[64];
				wsprintfW( Text, L"%ld", Master );
				Logf( Rt, Mt, "mastervolume", Text );
				LastMaster = Master;
			}
		}
		while( Next<NumCalls && Now>=CallAt[Next] )
		{
			if( !bZero )
			{
				Zero = Rt; MusicZero = Mt; bZero = true;
				if( Cap )
				{
					// Where the call is in the capture: the bytes written so far (they are ahead of what is heard by
					// dsound's latency).
					EnterCriticalSection( &CapLock );
					WCHAR Text[160];
					wsprintfW( Text, L"zero at byte %lu rate=%lu channels=%u bits=%u", CapBytes, CapFormat.nSamplesPerSec, CapFormat.nChannels, CapFormat.wBitsPerSample );
					LeaveCriticalSection( &CapLock );
					Logf( Rt, Mt, "capture", Text );
				}
			}
			Logf( Rt, Mt, "call", Calls[Next] );
			memset( &Err, 0, sizeof(Err) ); Err.dwSize = sizeof(Err);
			hr = Script->CallRoutine( Calls[Next], &Err );
			if( FAILED(hr) )
			{
				WCHAR Text[512];
				wsprintfW( Text, L"%s failed 0x%lx line %lu: %s", Calls[Next], hr, Err.ulLineNumber, Err.wszDescription );
				Logf( Rt, Mt, "error", Text );
			}
			Next++;
		}
		Drain();
		for( int v=0; v<NumVars; v++ )
		{
			static LONG Last[16]; static bool bHave[16];
			LONG Value = 0;
			if( SUCCEEDED(Script->GetVariableNumber( Vars[v], &Value, NULL )) && (!bHave[v] || Value!=Last[v]) )
			{
				WCHAR Text[128];
				wsprintfW( Text, L"%s=%ld", Vars[v], Value );
				Logf( Rt, Mt, "var", Text );
				Last[v] = Value; bHave[v] = true;
			}
		}
		if( Next>=NumCalls && bZero && Seconds(Rt) >= TotalSeconds )
			break;
		Sleep( 5 );
	}
	Perf->Stop( NULL, NULL, 0, 0 );
	Drain();
	if( Cap )
	{
		EnterCriticalSection( &CapLock );
		DWORD Riff = 36 + CapBytes;
		fseek( Cap, 4, SEEK_SET ); fwrite( &Riff, 4, 1, Cap );
		fseek( Cap, 20, SEEK_SET ); fwrite( &CapFormat, 1, 16, Cap );
		fseek( Cap, 40, SEEK_SET ); fwrite( &CapBytes, 4, 1, Cap );
		fclose( Cap );
		Cap = NULL;
		LeaveCriticalSection( &CapLock );
	}
	Perf->CloseDown();
	fclose( Log );
	return 0;
}

extern "C" void mainCRTStartup()
{
	int argc = 0;
	WCHAR** argv = CommandLineToArgvW( GetCommandLineW(), &argc );
	ExitProcess( Main( argc, argv ) );
}
