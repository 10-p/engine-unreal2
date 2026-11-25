/*
	U2Music: a portable player for the DirectMusic containers of Unreal II.
	Copyright (c) 2026 The Unreal II port contributors. MIT license (LICENSE).

	Plays what DirectMusic's script-driven wave music needs, without Windows or COM: a container file (RIFF DMCN)
	with its script (DMSC, AudioVBScript source), segments (DMSG) with wave, tempo, time signature, marker, lyric
	and script tracks, and waves (MS ADPCM or PCM). Routines of the script are called by name, as
	IDirectMusicScript::CallRoutine does; segments start at the play boundaries DirectMusic defines; lyrics and
	segment notifications come out as events stamped with the output frame they belong to; the mix is pulled as
	interleaved stereo PCM.

	Plain C++ (no standard library, no exceptions, no threads): it builds in the stock-ABI Windows build (clang as
	Visual C++ against wine's C headers), natively, with Emscripten and with the Android NDK. A player is not
	thread-safe: one thread at a time (the caller locks if the audio pull runs on another thread).
*/

#ifndef U2MUSIC_H
#define U2MUSIC_H

#include <stddef.h>
#include <stdint.h>

namespace u2music
{

// What an event is.
enum EEventKind
{
	EV_Call,			// a routine was called (Text: its name; from the caller or a script track)
	EV_SegStart,		// a segment started (Text: its name)
	EV_SegEnd,			// a segment reached its end
	EV_SegLoop,			// a segment looped
	EV_SegAbort,		// a segment was stopped or replaced before its end (or before it started)
	EV_MusicStarted,	// the performance started playing (nothing played before)
	EV_MusicStopped,	// nothing plays any more
	EV_Lyric,			// a lyric of a lyric track (DMUS_PMSGT_LYRIC; Text: the lyric)
	EV_ScriptLyric,		// a script's Trace (DMUS_PMSGT_SCRIPTLYRIC; Text: the text)
	EV_Wave,			// a wave started (Text: wave name and details)
	EV_Error,			// a script error (Text: the message)
	EV_Count
};

const char* EventKindName( EEventKind Kind );

// One event. Frame is the output frame (0 = the first frame rendered) at which it happens; MusicTime is the
// performance's music time then (768 ticks per quarter note, as DirectMusic's).
struct FEvent
{
	EEventKind	Kind;
	uint64_t	Frame;
	double		MusicTime;
	char		Text[120];
};

// The decoder of Microsoft ADPCM (WAVE_FORMAT_ADPCM, format tag 2), exposed for tests.
// Decodes one block of BlockBytes bytes into at most MaxFrames frames of interleaved 16-bit samples; returns the
// frames decoded (the block's frame count, or fewer when the block is short). Coefs: NumCoefs pairs.
int DecodeMsAdpcmBlock( const uint8_t* Block, int BlockBytes, int Channels, const int16_t (*Coefs)[2], int NumCoefs,
	int16_t* Out, int MaxFrames );

class FPlayer
{
public:
	explicit FPlayer( int SampleRate=44100 );
	~FPlayer();

	// Loads a container file's bytes (copied) and the named script in it ("Script1"; NULL or "" = the first one).
	// Anything the player cannot play (a track kind, an object class, a script statement it does not know) fails
	// the load, with the reason in Error().
	bool Load( const void* Data, size_t Size, const char* ScriptName );
	bool IsLoaded() const;
	const char* Error() const;
	// What the load found odd but DirectMusic accepts too (a name the script uses that nothing defines: the code
	// that uses it fails when it runs). Empty: nothing.
	const char* Warning() const;

	// Calls a routine of the script now (at the current render position). False on a script error (Error()).
	bool CallRoutine( const char* Routine );

	// Stops everything at once.
	void Stop();

	// The performance's master volume in hundredths of a decibel (DirectMusic's GUID_PerfMasterVolume: 0 is unity,
	// -10000 silence, at most +2000).
	void SetMasterVolume( int32_t Volume );
	int32_t GetMasterVolume() const;

	// Mixes Frames frames of interleaved stereo at the sample rate and advances the performance by them.
	void Render( float* Out, int Frames );
	void Render16( int16_t* Out, int Frames );
	// Advances the performance by Frames without mixing (events and calls happen as in Render).
	void Advance( int Frames );
	uint64_t Position() const;
	int SampleRate() const;

	// The oldest event at or before frame UpTo, removed from the queue; false when there is none.
	bool PopEvent( uint64_t UpTo, FEvent& Out );
	// Which kinds are queued (bit 1<<kind; default: all). Events of other kinds are dropped.
	void SetEventMask( uint32_t Mask );

	// How far after the current position "now" is for a call: the earliest a segment can start, as DirectMusic's
	// queue time. Script-track events marked "queue" fire this much before their time. Default 0.
	void SetQueueLatency( int Frames );
	// The seed of the script's Rand and of wave variations.
	void SetSeed( uint32_t Seed );

	// The script's routines and variables (for tools and tests).
	int NumRoutines() const;
	const char* RoutineName( int Index ) const;
	bool GetVariable( const char* Name, int32_t* Value ) const;
	// The segment playing as primary at the current position (NULL: none).
	const char* PrimarySegment() const;

private:
	struct FImpl* Impl;
	FPlayer( const FPlayer& );
	FPlayer& operator=( const FPlayer& );
};

}

#endif
