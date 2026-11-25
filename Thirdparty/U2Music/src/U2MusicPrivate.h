/*
	U2Music: private declarations (the loaded model, small containers, the script).
	Copyright (c) 2026 The Unreal II port contributors. MIT license (LICENSE).
*/

#ifndef U2MUSIC_PRIVATE_H
#define U2MUSIC_PRIVATE_H

#include "u2music/u2music.h"
#include <stdlib.h>
#include <string.h>

namespace u2music
{

/*-----------------------------------------------------------------------------
	Small helpers: a growable array of plain structures (no constructors run:
	elements start zeroed), a bump allocator, formatted text.
-----------------------------------------------------------------------------*/

template<class T> struct TPod
{
	T*	Data;
	int	Num;
	int	Max;

	void Init() { Data = 0; Num = 0; Max = 0; }
	void Free() { free( Data ); Init(); }
	T& Add()
	{
		if( Num==Max )
		{
			int NewMax = Max ? Max*2 : 8;
			T* NewData = (T*)realloc( Data, sizeof(T)*NewMax );
			if( !NewData )
				abort();
			Data = NewData;
			Max = NewMax;
		}
		memset( &Data[Num], 0, sizeof(T) );
		return Data[Num++];
	}
	void Remove( int Index )
	{
		memmove( &Data[Index], &Data[Index+1], sizeof(T)*(Num-Index-1) );
		Num--;
	}
	T& operator[]( int i ) { return Data[i]; }
	const T& operator[]( int i ) const { return Data[i]; }
};

// Memory that lives as long as the loaded container: freed at once.
struct FArena
{
	struct FBlock { FBlock* Next; size_t Size, Used; };
	FBlock* Blocks;

	void Init() { Blocks = 0; }
	void Free()
	{
		while( Blocks )
		{
			FBlock* Next = Blocks->Next;
			free( Blocks );
			Blocks = Next;
		}
	}
	void* Alloc( size_t Size )
	{
		Size = (Size + 7) & ~(size_t)7;
		if( !Blocks || Blocks->Used + Size > Blocks->Size )
		{
			size_t BlockSize = Size > 60000 ? Size : 60000;
			FBlock* B = (FBlock*)malloc( sizeof(FBlock) + BlockSize );
			if( !B )
				abort();
			B->Next = Blocks; B->Size = BlockSize; B->Used = 0;
			Blocks = B;
		}
		void* P = (char*)(Blocks + 1) + Blocks->Used;
		Blocks->Used += Size;
		memset( P, 0, Size );
		return P;
	}
	template<class T> T* New( int Count ) { return (T*)Alloc( sizeof(T)*(Count>0?Count:1) ); }
	const char* Str( const char* S, int Len=-1 )
	{
		if( Len<0 ) Len = (int)strlen( S );
		char* P = (char*)Alloc( Len + 1 );
		memcpy( P, S, Len );
		P[Len] = 0;
		return P;
	}
};

int Format( char* Out, int Size, const char* Fmt, ... );
bool StrIEq( const char* A, const char* B );

/*-----------------------------------------------------------------------------
	The loaded container: everything is in the arena; arrays are pointer + count.
-----------------------------------------------------------------------------*/

enum { PPQ = 768 };					// music ticks per quarter note (DMUS_PPQ)
enum { MaxCoefs = 32 };

// DMUS_SEGF_* flags (dmusici.h).
enum
{
	SEGF_REFTIME			= 1<<6,
	SEGF_SECONDARY			= 1<<7,
	SEGF_QUEUE				= 1<<8,
	SEGF_CONTROL			= 1<<9,
	SEGF_AFTERPREPARETIME	= 1<<10,
	SEGF_GRID				= 1<<11,
	SEGF_BEAT				= 1<<12,
	SEGF_MEASURE			= 1<<13,
	SEGF_DEFAULT			= 1<<14,
	SEGF_NOINVALIDATE		= 1<<15,
	SEGF_ALIGN				= 1<<16,
	SEGF_VALID_START_BEAT	= 1<<17,
	SEGF_VALID_START_GRID	= 1<<18,
	SEGF_VALID_START_TICK	= 1<<19,
	SEGF_AUTOTRANSITION		= 1<<20,
	SEGF_AFTERQUEUETIME		= 1<<21,
	SEGF_AFTERLATENCYTIME	= 1<<22,
	SEGF_SEGMENTEND			= 1<<23,
	SEGF_MARKER				= 1<<24,
	SEGF_TIMESIG_ALWAYS		= 1<<25,
	SEGF_USE_AUDIOPATH		= 1<<26,
	SEGF_VALID_START_MEASURE= 1<<27,
	SEGF_INVALIDATE_PRI		= 1<<28,
};

struct FRef					// a DMRF reference
{
	uint8_t		Guid[16];
	bool		HasGuid;
	const char*	Name;		// or NULL
	const char*	File;		// or NULL
};

struct FWaveObj
{
	const char*		Alias;			// the container's alias (coba), or NULL
	const char*		Name;			// INFO INAM / UNAM, or NULL
	uint8_t			Guid[16];
	bool			HasGuid;
	uint16_t		Format;			// 1 PCM, 2 MS ADPCM
	uint16_t		Channels;
	uint32_t		Rate;
	uint16_t		BlockAlign;
	uint16_t		Bits;
	uint16_t		SamplesPerBlock;
	int				NumCoefs;
	int16_t			Coefs[MaxCoefs][2];
	const uint8_t*	Data;
	uint32_t		DataSize;
	uint32_t		Frames;
};

struct FWaveItem
{
	int32_t		Volume, Pitch;
	uint32_t	Variations;
	int64_t		Time, StartOffset, Duration;	// music ticks, or 100 ns units in a clock-time track
	int32_t		LogicalTime;
	uint32_t	LoopStart, LoopEnd, Flags;
	FRef		Ref;
	bool		HasRef;
	int			Wave;							// index into the waves, or -1
};

struct FWavePart
{
	int32_t		Volume;
	uint32_t	Variations, PChannel, LockToPart, Flags, Index;
	FWaveItem*	Items;
	int			NumItems;
};

struct FWaveTrack
{
	int32_t		Volume;
	uint32_t	Flags;
	uint32_t	Config;			// DMUS_TRACKCONFIG_* (trkx)
	bool		ClockTime;		// DMUS_TRACKCONFIG_PLAY_CLOCKTIME: times and durations in 100 ns units
	FWavePart*	Parts;
	int			NumParts;
};

struct FLyric			{ int32_t Time, Logical; uint32_t TimingFlags; const char* Text; };
struct FScriptEvent		{ int32_t Time, Logical; uint32_t Flags; FRef Script; const char* Routine; };
struct FTempo			{ int32_t Time; double Bpm; };
struct FTimeSig			{ int32_t Time; uint8_t BeatsPerMeasure, Beat; uint16_t GridsPerBeat; };

struct FSegment
{
	const char*		Alias;
	const char*		Name;
	uint8_t			Guid[16];
	bool			HasGuid;
	uint32_t		Repeats;
	int32_t			Length, PlayStart, LoopStart, LoopEnd;
	uint32_t		Resolution;
	int64_t			RtLength;
	uint32_t		HeaderFlags;
	TPod<FTempo>		Tempos;
	TPod<FTimeSig>		TimeSigs;
	TPod<int32_t>		Markers;		// play markers, sorted, unique
	TPod<int32_t>		ValidStarts;
	TPod<FWaveTrack>	WaveTracks;
	TPod<FLyric>		Lyrics;			// sorted by time
	TPod<FScriptEvent>	ScriptEvents;	// sorted by time
	// Derived at load: the effective length and loop (ticks), the tempo.
	int32_t			EffLength, EffLoopStart, EffLoopEnd;
	uint32_t		EffRepeats;
	double			Bpm;
};

struct FScriptObj
{
	const char*		Alias;
	const char*		Name;
	uint8_t			Guid[16];
	bool			HasGuid;
	uint32_t		HeaderFlags;
	const char*		Language;
	const char*		Source;			// UTF-8
};

struct FLibrary
{
	FArena				Arena;
	TPod<FSegment>		Segments;
	TPod<FWaveObj>		Waves;
	TPod<FScriptObj>	Scripts;

	void Init() { Arena.Init(); Segments.Init(); Waves.Init(); Scripts.Init(); }
	void Free();
};

// Parses a container (or a bare segment/script/wave file) into Lib. False with Error filled when the data has
// something the player cannot play.
bool LoadLibrary( FLibrary& Lib, const uint8_t* Data, size_t Size, char* Error, int ErrorSize );

/*-----------------------------------------------------------------------------
	The script (AudioVBScript, the subset the game's scripts use).
-----------------------------------------------------------------------------*/

struct FScriptHost;		// what a script calls: segments, volume, rand, trace (Player.cpp)
struct FProgram;

FProgram* CompileScript( const char* Source, FArena& Arena, char* Error, int ErrorSize );
void ProgramFree( FProgram* Program );
// Runs a routine; false with Error filled on a run-time error or an unknown routine.
bool RunRoutine( FProgram* Program, FScriptHost* Host, const char* Routine, char* Error, int ErrorSize );
int ProgramNumRoutines( const FProgram* Program );
const char* ProgramRoutineName( const FProgram* Program, int Index );
bool ProgramGetVariable( const FProgram* Program, const char* Name, int32_t* Value );
// Script variables that name objects: checked at compile time against the host (unknown names fail).
bool ProgramBindObjects( FProgram* Program, FScriptHost* Host, char* Error, int ErrorSize );

// The host interface the interpreter calls (function pointers: no virtual tables, so the player needs no C++
// runtime support for its allocation).
struct FScriptHost
{
	void*	User;
	int		(*FindObject)( void* User, const char* Name );		// a segment, or -1
	bool	(*PlaySegment)( void* User, int Object, int32_t Flags, char* Error, int ErrorSize );
	bool	(*StopSegment)( void* User, int Object, int32_t Flags, char* Error, int ErrorSize );
	bool	(*IsPlaying)( void* User, int Object );
	void	(*SetVolume)( void* User, int32_t Volume, int32_t DurationMs );
	int32_t	(*GetVolume)( void* User );
	int32_t	(*Rand)( void* User, int32_t Max );
	void	(*Trace)( void* User, const char* Text );
};

}

#endif
