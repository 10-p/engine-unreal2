/*
	U2Music: the performance (segment scheduler) and the mixer.
	Copyright (c) 2026 The Unreal II port contributors. MIT license (LICENSE).

	Time is the output frame. A segment played as primary gets a segment state that starts at a frame resolved
	from the play flags, as DirectMusic's performance resolves it (measured against Microsoft's DirectMusic, see
	the porting record):
	  - no timing flag: the segment's own default resolution (DMUS_SEGF_DEFAULT), for Play and for Stop;
	  - AtMarker: the next play marker of the primary segment at or after "now" (the call's frame plus the queue
	    latency), searched through the segment's loop repetitions; with no marker left, the next measure;
	  - AtMeasure / AtBeat / AtGrid: the next boundary of the primary segment's time signature, counted from the
	    signature's time in the segment;
	  - AtFinish: the end of the primary segment; nothing playing: at once.
	A new primary segment ends the one playing at its start, and a segment's waves stop when it ends, NoCutOff
	(DMUS_SEGF_NOINVALIDATE) or not: in DirectMusic the flag keeps the old segment's queued messages, but the wave
	track stops its waves with its segment state (measured: Intro01's wave stops when IntroFadeout starts with
	PlayIntro+AtMeasure+NoCutOff).

	A wave plays at DirectMusic's default level: the pchannel's MIDI volume 100 of 127 through the DLS curve
	(40 log10(100/127) = -4.15 dB; measured -4.10 dB, the rest of the mix identical to -66 dB).

	A segment plays from its play start to its loop end, repeats the loop as often as its header says (or for
	ever), then plays on to its length. Its tracks give waves (wave track), lyrics (lyric track), routine calls
	(script track: a "queue" event fires the queue latency before its time) and the play markers and time
	signature the boundaries use; the tempo track gives the frames per tick.
*/

#include "U2MusicPrivate.h"
#include <math.h>

namespace u2music
{

static const uint64_t Never = ~(uint64_t)0;

// DirectMusic's level for a wave: its pchannel's default MIDI volume, 100 of 127, through the DLS curve
// 40 log10(v/127) (-4.15 dB).
static const double DefaultVolume = (100.0/127.0) * (100.0/127.0);

const char* EventKindName( EEventKind Kind )
{
	static const char* Names[EV_Count] = { "call", "segstart", "segend", "segloop", "segabort", "musicstarted",
		"musicstopped", "lyric", "scriptlyric", "wave", "error" };
	return Kind>=0 && Kind<EV_Count ? Names[Kind] : "?";
}

/*-----------------------------------------------------------------------------
	Per segment: its timeline (waves and lyrics in segment time).
-----------------------------------------------------------------------------*/

enum ETimeline { TL_Wave, TL_Lyric };

struct FTimelineEvent
{
	double	Time;			// segment ticks
	int		Kind;
	int		Track, Part, Item;	// TL_Wave; TL_Lyric: Item = the lyric
};

struct FSegInfo
{
	TPod<FTimelineEvent>	Events;		// sorted by time
	int						NumParts;	// all wave parts of all wave tracks
	bool					bLoopEvents;	// timeline events inside the loop
	bool					bLoopScript;	// script events inside the loop
};

/*-----------------------------------------------------------------------------
	Segment states and voices.
-----------------------------------------------------------------------------*/

struct FSegState
{
	int			Id;
	int			Seg;
	bool		bPrimary;
	uint64_t	Created;		// the frame of the call that made it
	uint64_t	Start;			// frame of the segment's play start
	double		Fpt;			// frames per tick
	uint64_t	End;			// natural end (Never: loops for ever)
	uint64_t	Stop;			// stopped or replaced at (Never: not)
	bool		bStarted, bDone;
	int64_t		Pass;			// cursor of the timeline events
	int			Index;
	int64_t		ScriptPass;		// cursor of the script events
	int			ScriptIndex;
	int64_t		LoopPass;		// the next pass whose start is a loop (a SegLoop event)
	uint32_t	Variation[16];	// chosen variation bit per wave part
};

struct FVoice
{
	int			Wave;
	int			StateId;
	uint64_t	Start;			// first output frame
	uint64_t	End;			// one past the last output frame
	double		Pos;			// position in the wave (frames) at Start
	double		Step;			// wave frames per output frame
	float		Gain;
	// Decoder: the decoded block in Block (MS ADPCM), BlockIndex = which block (-1 none).
	int			BlockIndex;
	int16_t*	Block;
};

struct FPass { double A, B; double Offset; bool bValid; bool bLoop; };

struct FImpl
{
	int					Rate;
	FLibrary			Lib;
	bool				bLibrary;
	FProgram*			Program;
	int					Script;
	FSegInfo*			Info;
	char				Error[256];
	char				Warning[256];
	FScriptHost			Host;

	uint64_t			Pos;
	int					QueueFrames;
	int					PrepareFrames;	// DirectMusic's prepare time: how early a script event marked "prepare" fires
	uint32_t			Seed;
	uint32_t			EventMask;
	TPod<FSegState>		States;
	int					NextId;
	TPod<FVoice>		Voices;
	TPod<FEvent>		Events;
	bool				bMusicPlaying;

	// Performance music time: an anchor and the frames per tick from it (the primary segment's tempo).
	uint64_t			MtFrame;
	double				MtAt;
	double				MtFpt;

	// Volumes: the master in hundredths of a dB (the engine's, DirectMusic's GUID_PerfMasterVolume), and the
	// script's (its SetMasterVolume, the audio path's volume) as a level L whose square is the gain, ramped
	// linearly from RampFrom at RampStart to ScriptLevel at RampEnd.
	int32_t				MasterVolume;
	double				ScriptLevel, RampFrom;
	uint64_t			RampStart, RampEnd;

	float*				Mix;
	int					MixFrames;
};

/*-----------------------------------------------------------------------------
	Helpers.
-----------------------------------------------------------------------------*/

static const FSegment& Seg( FImpl* P, int i ) { return P->Lib.Segments[i]; }

static const char* SegName( FImpl* P, int i )
{
	const FSegment& S = Seg( P, i );
	return S.Alias ? S.Alias : (S.Name ? S.Name : "?");
}

static double MusicTimeAt( FImpl* P, uint64_t Frame )
{
	return P->MtAt + ((double)Frame - (double)P->MtFrame) / P->MtFpt;
}

static double FramesPerTick( FImpl* P, double Bpm )
{
	return (double)P->Rate * 60.0 / (Bpm * PPQ);
}

static void AddEvent( FImpl* P, EEventKind Kind, uint64_t Frame, const char* Fmt, const char* A="", const char* B="" )
{
	if( !(P->EventMask & (1u<<Kind)) )
		return;
	// Kept in frame order (stable: a new event goes after those of the same frame).
	int At = P->Events.Num;
	while( At>0 && P->Events[At-1].Frame > Frame ) At--;
	P->Events.Add();
	memmove( &P->Events[At+1], &P->Events[At], sizeof(FEvent)*(P->Events.Num-1-At) );
	FEvent& E = P->Events[At];
	memset( &E, 0, sizeof(E) );
	E.Kind = Kind;
	E.Frame = Frame;
	E.MusicTime = MusicTimeAt( P, Frame );
	Format( E.Text, sizeof(E.Text), Fmt, A, B );
}

static uint32_t NextRandom( FImpl* P )
{
	// xorshift32
	uint32_t x = P->Seed ? P->Seed : 0x9e3779b9u;
	x ^= x << 13; x ^= x >> 17; x ^= x << 5;
	P->Seed = x;
	return x;
}

static FSegState* FindState( FImpl* P, int Id )
{
	for( int i=0; i<P->States.Num; i++ )
		if( P->States[i].Id==Id )
			return &P->States[i];
	return 0;
}

/*-----------------------------------------------------------------------------
	Segment timing: passes.
	Pass 0 plays [PlayStart, A) where A is the loop end when the segment loops,
	else its length; passes 1..Repeats play [LoopStart, LoopEnd); the last pass
	plays [LoopEnd, Length) (finite repeats only).
-----------------------------------------------------------------------------*/

static FPass GetPass( const FSegment& S, int64_t p )
{
	FPass R; R.bValid = false; R.bLoop = false; R.A = R.B = R.Offset = 0;
	if( p<0 )
		return R;
	if( !S.EffRepeats )
	{
		if( p==0 ) { R.A = S.PlayStart; R.B = S.EffLength; R.Offset = 0; R.bValid = true; }
		return R;
	}
	double First = (double)S.EffLoopEnd - S.PlayStart;
	double L = (double)S.EffLoopEnd - S.EffLoopStart;
	bool bInfinite = S.EffRepeats==0xffffffffu;
	if( p==0 ) { R.A = S.PlayStart; R.B = S.EffLoopEnd; R.Offset = 0; R.bValid = true; return R; }
	if( bInfinite || p<=(int64_t)S.EffRepeats )
	{
		R.A = S.EffLoopStart; R.B = S.EffLoopEnd; R.Offset = First + (double)(p-1)*L; R.bValid = true; R.bLoop = true;
		return R;
	}
	if( p==(int64_t)S.EffRepeats+1 && S.EffLength>S.EffLoopEnd )
	{
		R.A = S.EffLoopEnd; R.B = S.EffLength; R.Offset = First + (double)S.EffRepeats*L; R.bValid = true;
	}
	return R;
}

// Total ticks, or a negative number for ever.
static double TotalTicks( const FSegment& S )
{
	if( !S.EffRepeats ) return (double)S.EffLength - S.PlayStart;
	if( S.EffRepeats==0xffffffffu ) return -1.0;
	double L = (double)S.EffLoopEnd - S.EffLoopStart;
	return ((double)S.EffLoopEnd - S.PlayStart) + S.EffRepeats*L + ((double)S.EffLength - S.EffLoopEnd);
}

static uint64_t FrameOf( const FSegState& St, double ElapsedTicks )
{
	double F = (double)St.Start + ElapsedTicks * St.Fpt;
	return F<=0.0 ? 0 : (uint64_t)floor( F + 0.5 );
}

// Which pass a frame falls in, and the segment time there. False: before the start or after the end.
static bool SegTimeAt( FImpl* P, const FSegState& St, uint64_t Frame, int64_t& Pass, double& SegTime )
{
	if( Frame < St.Start )
		return false;
	const FSegment& S = Seg( P, St.Seg );
	double E = ((double)Frame - (double)St.Start) / St.Fpt;
	if( !S.EffRepeats ) { Pass = 0; SegTime = S.PlayStart + E; return SegTime <= S.EffLength; }
	double First = (double)S.EffLoopEnd - S.PlayStart;
	if( E < First ) { Pass = 0; SegTime = S.PlayStart + E; return true; }
	double L = (double)S.EffLoopEnd - S.EffLoopStart;
	int64_t k = (int64_t)floor( (E - First) / L );
	if( S.EffRepeats==0xffffffffu || k < (int64_t)S.EffRepeats )
	{
		Pass = k + 1;
		SegTime = S.EffLoopStart + (E - First - (double)k*L);
		return true;
	}
	Pass = (int64_t)S.EffRepeats + 1;
	SegTime = S.EffLoopEnd + (E - First - (double)S.EffRepeats*L);
	return SegTime <= S.EffLength;
}

static uint64_t StateEnd( const FSegState& St ) { return St.Stop < St.End ? St.Stop : St.End; }

/*-----------------------------------------------------------------------------
	Boundaries.
-----------------------------------------------------------------------------*/

// The primary state playing at Frame (the latest started at or before it, not ended).
static FSegState* PrimaryAt( FImpl* P, uint64_t Frame )
{
	FSegState* Best = 0;
	for( int i=0; i<P->States.Num; i++ )
	{
		FSegState& St = P->States[i];
		if( !St.bPrimary || St.Start > Frame || Frame >= StateEnd( St ) )
			continue;
		if( !Best || St.Start >= Best->Start )
			Best = &St;
	}
	return Best;
}

static bool NextMarker( FImpl* P, FSegState& St, uint64_t E, uint64_t& Out )
{
	const FSegment& S = Seg( P, St.Seg );
	if( !S.Markers.Num )
		return false;
	int64_t Pass; double T;
	if( !SegTimeAt( P, St, E, Pass, T ) )
		return false;
	// (Up to the segment's own end: a stop that another pending segment set does not hide the marker there, as
	// that pending segment is replaced by this play. Intro: dmPlayNext twice before Intro01's loop end.)
	uint64_t EndF = St.End;
	bool bLoopMarkers = false;
	for( int i=0; i<S.Markers.Num; i++ )
		if( S.Markers[i] >= S.EffLoopStart && S.Markers[i] < S.EffLoopEnd ) bLoopMarkers = true;
	for( int64_t p=Pass, Seen=0; Seen<4; p++, Seen++ )
	{
		FPass R = GetPass( S, p );
		if( !R.bValid )
			break;
		if( R.bLoop && !bLoopMarkers )
		{
			// (No marker in the loop: none in any repetition; on to the pass after them, if there is one.)
			if( S.EffRepeats==0xffffffffu )
				break;
			p = (int64_t)S.EffRepeats;
			continue;
		}
		for( int i=0; i<S.Markers.Num; i++ )
		{
			double m = S.Markers[i];
			if( m < R.A || m >= R.B )
				continue;
			uint64_t F = FrameOf( St, R.Offset + m - R.A );
			if( F >= EndF )
				return false;
			if( F >= E )
			{
				Out = F;
				return true;
			}
		}
	}
	return false;
}

static void TimeSigOf( const FSegment& S, double& Measure, double& Beat, double& Grid )
{
	int Bpm = 4, BeatNote = 4, Grids = 4;		// (no time signature track: 4/4, four grids a beat)
	if( S.TimeSigs.Num )
	{
		Bpm = S.TimeSigs[0].BeatsPerMeasure ? S.TimeSigs[0].BeatsPerMeasure : 4;
		BeatNote = S.TimeSigs[0].Beat ? S.TimeSigs[0].Beat : 256;
		Grids = S.TimeSigs[0].GridsPerBeat ? S.TimeSigs[0].GridsPerBeat : 1;
	}
	Beat = (double)PPQ * 4.0 / BeatNote;
	Measure = Beat * Bpm;
	Grid = Beat / Grids;
}

static uint64_t NextBoundary( FImpl* P, FSegState& St, uint64_t E, double Unit )
{
	int64_t Pass; double T;
	if( !SegTimeAt( P, St, E, Pass, T ) )
		return E;
	const FSegment& S = Seg( P, St.Seg );
	double Origin = S.TimeSigs.Num ? S.TimeSigs[0].Time : 0.0;
	double Rel = T - Origin;
	double Next = ceil( Rel / Unit - 1e-9 ) * Unit;
	double Delta = Next - Rel;
	if( Delta < 0 ) Delta = 0;
	double F = (double)E + Delta * St.Fpt;
	return (uint64_t)floor( F + 0.5 );
}

// The frame a segment played or stopped with these flags starts or stops at, for a call at E.
static uint64_t Resolve( FImpl* P, int SegIndex, uint32_t Flags, uint64_t E )
{
	const uint32_t Timing = SEGF_GRID | SEGF_BEAT | SEGF_MEASURE | SEGF_MARKER | SEGF_SEGMENTEND | SEGF_QUEUE | SEGF_DEFAULT;
	if( !(Flags & Timing) || (Flags & SEGF_DEFAULT) )
		Flags |= Seg( P, SegIndex ).Resolution & (Timing & ~SEGF_DEFAULT);
	FSegState* Pri = PrimaryAt( P, E );
	if( Flags & SEGF_QUEUE )
	{
		// After the last primary segment (one that loops for ever is never followed).
		uint64_t Last = E;
		for( int i=0; i<P->States.Num; i++ )
		{
			const FSegState& St = P->States[i];
			if( !St.bPrimary || St.bDone )
				continue;
			if( StateEnd( St )==Never )
				return Never;
			if( StateEnd( St ) > Last )
				Last = StateEnd( St );
		}
		return Last;
	}
	if( !Pri )
		return E;
	if( Flags & SEGF_MARKER )
	{
		uint64_t F;
		if( NextMarker( P, *Pri, E, F ) )
			return F;
		Flags |= SEGF_MEASURE;		// (DirectMusic: no marker left, the next measure)
	}
	const FSegment& S = Seg( P, Pri->Seg );
	double Measure, Beat, Grid;
	TimeSigOf( S, Measure, Beat, Grid );
	if( Flags & SEGF_SEGMENTEND )
	{
		int64_t Pass; double T;
		if( SegTimeAt( P, *Pri, E, Pass, T ) )
		{
			FPass R = GetPass( S, Pass );
			if( R.bValid )
				return FrameOf( *Pri, R.Offset + R.B - R.A );
		}
		return E;
	}
	if( Flags & SEGF_MEASURE ) return NextBoundary( P, *Pri, E, Measure );
	if( Flags & SEGF_BEAT ) return NextBoundary( P, *Pri, E, Beat );
	if( Flags & SEGF_GRID ) return NextBoundary( P, *Pri, E, Grid );
	return E;
}

/*-----------------------------------------------------------------------------
	Playing and stopping.
-----------------------------------------------------------------------------*/

static void CutVoices( FImpl* P, int StateId, uint64_t At )
{
	for( int v=0; v<P->Voices.Num; v++ )
		if( P->Voices[v].StateId==StateId && P->Voices[v].End > At )
			P->Voices[v].End = At > P->Voices[v].Start ? At : P->Voices[v].Start;
}

// Ends a state at Frame (it was playing or will be by then): its waves stop there. Notifications come when the
// frame is reached.
static void EndState( FImpl* P, FSegState& St, uint64_t At )
{
	if( At < St.Stop )
		St.Stop = At;
	CutVoices( P, St.Id, At );
}

static bool PlaySegment( FImpl* P, int SegIndex, uint32_t Flags, char* Error, int ErrorSize )
{
	if( Flags & (SEGF_CONTROL | SEGF_ALIGN | SEGF_REFTIME) )
	{
		Format( Error, ErrorSize, "%s.Play: control segments, aligned starts and reference-time starts are not played", SegName( P, SegIndex ) );
		return false;
	}
	uint64_t E = P->Pos + P->QueueFrames;
	uint64_t T = Resolve( P, SegIndex, Flags, E );
	if( T==Never )
		return true;		// (queued after a segment that never ends: DirectMusic never plays it either)
	const FSegment& S = Seg( P, SegIndex );
	bool bPrimary = !(Flags & SEGF_SECONDARY);
	double Bpm = S.Bpm;
	if( bPrimary )
	{
		for( int i=0; i<P->States.Num; )
		{
			FSegState& Old = P->States[i];
			if( !Old.bPrimary || Old.bDone ) { i++; continue; }
			if( Old.Start >= T )
			{
				// Replaced before it started.
				AddEvent( P, EV_SegAbort, E, "%s", SegName( P, Old.Seg ) );
				CutVoices( P, Old.Id, Old.Start );
				P->States.Remove( i );
				continue;
			}
			if( StateEnd( Old ) > T )
				EndState( P, Old, T );
			i++;
		}
	}
	else if( Bpm<=0.0 )
	{
		FSegState* Pri = PrimaryAt( P, T );
		Bpm = Pri ? Seg( P, Pri->Seg ).Bpm : 0.0;
	}
	if( Bpm<=0.0 )
		Bpm = 120.0;

	FSegState& St = P->States.Add();
	St.Id = ++P->NextId;
	St.Seg = SegIndex;
	St.bPrimary = bPrimary;
	St.Created = P->Pos;
	St.Start = T;
	St.Fpt = FramesPerTick( P, Bpm );
	double Total = TotalTicks( S );
	St.End = Total < 0 ? Never : FrameOf( St, Total );
	St.Stop = Never;
	St.LoopPass = 1;
	// Variations: one per wave part, chosen among those the part enables.
	int Part = 0;
	for( int t=0; t<S.WaveTracks.Num; t++ )
		for( int p=0; p<S.WaveTracks[t].NumParts && Part<16; p++, Part++ )
		{
			uint32_t Mask = S.WaveTracks[t].Parts[p].Variations;
			int Count = 0;
			for( int b=0; b<32; b++ ) if( Mask & (1u<<b) ) Count++;
			uint32_t Bit = 1;
			if( Count )
			{
				int Pick = Count>1 ? (int)(NextRandom( P ) % (uint32_t)Count) : 0;
				for( int b=0; b<32; b++ ) if( Mask & (1u<<b) ) { if( !Pick-- ) { Bit = 1u<<b; break; } }
			}
			St.Variation[Part] = Bit;
		}
	return true;
}

static bool StopSegment( FImpl* P, int SegIndex, uint32_t Flags, char* Error, int ErrorSize )
{
	(void)Error; (void)ErrorSize;
	uint64_t E = P->Pos + P->QueueFrames;
	uint64_t T = Resolve( P, SegIndex, Flags & ~SEGF_QUEUE, E );
	for( int i=0; i<P->States.Num; )
	{
		FSegState& St = P->States[i];
		if( St.Seg!=SegIndex || St.bDone ) { i++; continue; }
		if( St.Start >= T )
		{
			AddEvent( P, EV_SegAbort, E, "%s", SegName( P, St.Seg ) );
			CutVoices( P, St.Id, St.Start );
			P->States.Remove( i );
			continue;
		}
		if( StateEnd( St ) > T )
			EndState( P, St, T );
		i++;
	}
	return true;
}

/*-----------------------------------------------------------------------------
	The script host.
-----------------------------------------------------------------------------*/

static int HostFindObject( void* User, const char* Name )
{
	FImpl* P = (FImpl*)User;
	for( int i=0; i<P->Lib.Segments.Num; i++ )
		if( StrIEq( P->Lib.Segments[i].Alias, Name ) )
			return i;
	for( int i=0; i<P->Lib.Segments.Num; i++ )
		if( !P->Lib.Segments[i].Alias && StrIEq( P->Lib.Segments[i].Name, Name ) )
			return i;
	return -1;
}
static bool HostPlay( void* User, int Obj, int32_t Flags, char* Error, int ErrorSize ) { return PlaySegment( (FImpl*)User, Obj, (uint32_t)Flags, Error, ErrorSize ); }
static bool HostStop( void* User, int Obj, int32_t Flags, char* Error, int ErrorSize ) { return StopSegment( (FImpl*)User, Obj, (uint32_t)Flags, Error, ErrorSize ); }
static bool HostIsPlaying( void* User, int Obj )
{
	FImpl* P = (FImpl*)User;
	for( int i=0; i<P->States.Num; i++ )
		if( P->States[i].Seg==Obj && !P->States[i].bDone && P->Pos < StateEnd( P->States[i] ) )
			return true;
	return false;
}
// The script's volume (SetMasterVolume in a script): DirectMusic sets the default audio path's volume, at most
// 0 dB, and fades it as a MIDI volume curve: the level ramps linearly and the gain is its square, the DLS curve
// 40 log10(level). Measured (Body's dmFadeout, SetMasterVolume -10000, 3000): the gain follows (1-t/3s)^2, -7 dB
// after a second, -19 after two; SetMasterVolume 100 changes nothing.
static double ScriptLevelAt( FImpl* P, uint64_t Frame )
{
	if( Frame >= P->RampEnd || P->RampEnd<=P->RampStart ) return P->ScriptLevel;
	if( Frame <= P->RampStart ) return P->RampFrom;
	double t = (double)(Frame - P->RampStart) / (double)(P->RampEnd - P->RampStart);
	return P->RampFrom + (P->ScriptLevel - P->RampFrom) * t;
}
static void HostSetVolume( void* User, int32_t Volume, int32_t DurationMs )
{
	FImpl* P = (FImpl*)User;
	uint64_t At = P->Pos + P->QueueFrames;
	if( Volume > 0 ) Volume = 0;
	P->RampFrom = ScriptLevelAt( P, At );
	P->ScriptLevel = Volume <= -9600 ? 0.0 : pow( 10.0, Volume / 4000.0 );
	P->RampStart = At;
	P->RampEnd = At + (DurationMs>0 ? (uint64_t)DurationMs * P->Rate / 1000 : 0);
}
static int32_t HostGetVolume( void* User )
{
	double L = ScriptLevelAt( (FImpl*)User, ((FImpl*)User)->Pos );
	return L <= 0.0 ? -9600 : (int32_t)floor( 4000.0 * log10( L ) + 0.5 );
}
static int32_t HostRand( void* User, int32_t Max ) { return 1 + (int32_t)(NextRandom( (FImpl*)User ) % (uint32_t)Max); }
static void HostTrace( void* User, const char* Text )
{
	FImpl* P = (FImpl*)User;
	AddEvent( P, EV_ScriptLyric, P->Pos + P->QueueFrames, "%s", Text );
}

static bool Call( FImpl* P, const char* Routine, uint64_t Frame )
{
	AddEvent( P, EV_Call, Frame, "%s", Routine );
	char Msg[256];
	if( !RunRoutine( P->Program, &P->Host, Routine, Msg, sizeof(Msg) ) )
	{
		Format( P->Error, sizeof(P->Error), "%s: %s", Routine, Msg );
		AddEvent( P, EV_Error, Frame, "%s", P->Error );
		return false;
	}
	return true;
}

/*-----------------------------------------------------------------------------
	Running the states: what happens next and when.
-----------------------------------------------------------------------------*/

// The frame of the state's next timeline event (Never: none), with the cursor moved to it.
static uint64_t NextTimelineFrame( FImpl* P, FSegState& St )
{
	const FSegment& S = Seg( P, St.Seg );
	const FSegInfo& I = P->Info[St.Seg];
	if( !I.Events.Num )
		return Never;
	for( ;; )
	{
		FPass R = GetPass( S, St.Pass );
		if( !R.bValid )
			return Never;
		if( R.bLoop && !I.bLoopEvents )
		{
			// (A loop with nothing in it: straight to the pass after the repeats.)
			if( S.EffRepeats==0xffffffffu )
				return Never;
			St.Pass = (int64_t)S.EffRepeats + 1;
			St.Index = 0;
			continue;
		}
		while( St.Index < I.Events.Num && I.Events[St.Index].Time < R.A ) St.Index++;
		if( St.Index < I.Events.Num && I.Events[St.Index].Time < R.B )
			return FrameOf( St, R.Offset + I.Events[St.Index].Time - R.A );
		St.Pass++;
		St.Index = 0;
	}
}

static int64_t ScriptLead( FImpl* P, uint32_t Flags )
{
	if( Flags & 4 ) return 0;					// DMUS_IO_SCRIPTTRACKF_ATTIME
	if( Flags & 2 ) return P->QueueFrames;		// DMUS_IO_SCRIPTTRACKF_QUEUE
	return P->QueueFrames > P->PrepareFrames ? P->QueueFrames : P->PrepareFrames;	// PREPARE (the default)
}

static uint64_t NextScriptFrame( FImpl* P, FSegState& St )
{
	const FSegment& S = Seg( P, St.Seg );
	if( !S.ScriptEvents.Num )
		return Never;
	for( ;; )
	{
		FPass R = GetPass( S, St.ScriptPass );
		if( !R.bValid )
			return Never;
		if( R.bLoop && !P->Info[St.Seg].bLoopScript )
		{
			if( S.EffRepeats==0xffffffffu )
				return Never;
			St.ScriptPass = (int64_t)S.EffRepeats + 1;
			St.ScriptIndex = 0;
			continue;
		}
		while( St.ScriptIndex < S.ScriptEvents.Num && S.ScriptEvents[St.ScriptIndex].Time < R.A ) St.ScriptIndex++;
		if( St.ScriptIndex < S.ScriptEvents.Num && S.ScriptEvents[St.ScriptIndex].Time < R.B )
		{
			const FScriptEvent& Ev = S.ScriptEvents[St.ScriptIndex];
			uint64_t F = FrameOf( St, R.Offset + Ev.Time - R.A );
			int64_t Lead = ScriptLead( P, Ev.Flags );
			uint64_t Fire = F > (uint64_t)Lead ? F - Lead : 0;
			return Fire < St.Created ? St.Created : Fire;
		}
		St.ScriptPass++;
		St.ScriptIndex = 0;
	}
}

static uint64_t NextLoopFrame( FImpl* P, FSegState& St )
{
	FPass R = GetPass( Seg( P, St.Seg ), St.LoopPass );
	if( !R.bValid || !R.bLoop )
		return Never;
	return FrameOf( St, R.Offset );
}

// The last frame events of the state happen before.
static uint64_t EventLimit( const FSegState& St )
{
	return StateEnd( St );
}

static void StartVoice( FImpl* P, FSegState& St, const FTimelineEvent& Ev, uint64_t Frame )
{
	const FSegment& S = Seg( P, St.Seg );
	const FWaveTrack& Track = S.WaveTracks[Ev.Track];
	const FWavePart& Part = Track.Parts[Ev.Part];
	const FWaveItem& Item = Part.Items[Ev.Item];
	if( Item.Wave<0 )
		return;
	// The variation: the item plays when the part's chosen variation is one of its.
	int Flat = 0;
	for( int t=0; t<Ev.Track; t++ ) Flat += S.WaveTracks[t].NumParts;
	Flat += Ev.Part;
	uint32_t Var = Flat<16 ? St.Variation[Flat] : 1;
	if( !(Item.Variations & Var) )
		return;
	const FWaveObj& W = P->Lib.Waves[Item.Wave];
	double Step = (double)W.Rate / P->Rate;
	if( Item.Pitch ) Step *= pow( 2.0, Item.Pitch / 1200.0 );
	double Offset = Item.StartOffset>0 ? (double)Item.StartOffset * W.Rate / 10000000.0 : 0.0;
	double Remaining = (double)W.Frames - Offset;
	if( Remaining <= 0 )
		return;
	double OutFrames = Remaining / Step;
	if( Item.Duration>0 )
	{
		double DurFrames = Track.ClockTime ? (double)Item.Duration * P->Rate / 10000000.0 : (double)Item.Duration * St.Fpt;
		if( DurFrames < OutFrames ) OutFrames = DurFrames;
	}
	FVoice& V = P->Voices.Add();
	V.Wave = Item.Wave;
	V.StateId = St.Id;
	V.Start = Frame;
	V.End = Frame + (uint64_t)floor( OutFrames + 0.5 );
	uint64_t Limit = StateEnd( St );
	if( V.End > Limit )
		V.End = Limit > Frame ? Limit : Frame;
	V.Pos = Offset;
	V.Step = Step;
	V.Gain = (float)(DefaultVolume * pow( 10.0, (double)(Track.Volume + Part.Volume + Item.Volume) / 2000.0 ));
	V.BlockIndex = -1;
	V.Block = 0;
	char Info[100];
	Format( Info, sizeof(Info), "%s frames=%u", W.Alias ? W.Alias : (W.Name ? W.Name : "?"), (unsigned)(V.End - V.Start) );
	AddEvent( P, EV_Wave, Frame, "%s", Info );
}

// Everything due at the current frame. Order: script calls, ends and stops, starts, loops, timeline events.
static void ProcessDue( FImpl* P )
{
	uint64_t Now = P->Pos;

	// Script calls (they may play and stop segments: the states array changes under them).
	for( bool bAgain=true; bAgain; )
	{
		bAgain = false;
		for( int i=0; i<P->States.Num; i++ )
		{
			FSegState& St = P->States[i];
			if( St.bDone )
				continue;
			uint64_t F = NextScriptFrame( P, St );
			if( F==Never || F > Now )
				continue;
			const FSegment& S = Seg( P, St.Seg );
			const FScriptEvent& Ev = S.ScriptEvents[St.ScriptIndex];
			FPass R = GetPass( S, St.ScriptPass );
			uint64_t EvFrame = FrameOf( St, R.Offset + Ev.Time - R.A );
			St.ScriptIndex++;
			if( EvFrame >= EventLimit( St ) )
				continue;
			const FScriptObj& Sc = P->Lib.Scripts[P->Script];
			bool bOurs = (Ev.Script.HasGuid && Sc.HasGuid && !memcmp( Ev.Script.Guid, Sc.Guid, 16 ))
				|| (Ev.Script.Name && (StrIEq( Ev.Script.Name, Sc.Name ) || StrIEq( Ev.Script.Name, Sc.Alias )));
			if( !bOurs )
			{
				char Msg[200];
				Format( Msg, sizeof(Msg), "segment %s calls %s of another script (%s), which is not loaded", SegName( P, St.Seg ), Ev.Routine );
				AddEvent( P, EV_Error, Now, "%s", Msg );
				continue;
			}
			Call( P, Ev.Routine, Now );
			bAgain = true;
			break;
		}
	}

	// Ends and stops.
	for( int i=0; i<P->States.Num; )
	{
		FSegState& St = P->States[i];
		uint64_t EndF = StateEnd( St );
		if( !St.bDone && EndF <= Now && St.bStarted )
		{
			bool bNatural = St.Stop==Never || St.End <= St.Stop;
			St.bDone = true;
			AddEvent( P, bNatural ? EV_SegEnd : EV_SegAbort, EndF, "%s", SegName( P, St.Seg ) );
			if( St.bPrimary )
			{
				// Music stops unless another primary state plays on (one that started before this frame; one
				// starting at this very frame after a natural end counts as a new start, as DirectMusic tells it).
				bool bOther = false;
				for( int k=0; k<P->States.Num; k++ )
				{
					FSegState& O = P->States[k];
					if( &O==&St || !O.bPrimary || O.bDone ) continue;
					if( O.Start < Now || (!bNatural && O.Start==Now) ) bOther = true;
				}
				if( !bOther && P->bMusicPlaying )
				{
					AddEvent( P, EV_MusicStopped, EndF, "" );
					P->bMusicPlaying = false;
				}
			}
		}
		// A finished state goes once it has no prepared events or sounding voices left.
		if( St.bDone && EventLimit( St ) <= Now )
		{
			bool bVoices = false;
			for( int v=0; v<P->Voices.Num; v++ ) if( P->Voices[v].StateId==St.Id ) bVoices = true;
			if( !bVoices ) { P->States.Remove( i ); continue; }
		}
		i++;
	}

	// Starts.
	for( int i=0; i<P->States.Num; i++ )
	{
		FSegState& St = P->States[i];
		if( St.bStarted || St.Start > Now )
			continue;
		St.bStarted = true;
		if( St.bPrimary )
		{
			// The performance's music time follows the primary segment's tempo from here.
			P->MtAt = MusicTimeAt( P, St.Start );
			P->MtFrame = St.Start;
			P->MtFpt = St.Fpt;
			if( !P->bMusicPlaying )
			{
				AddEvent( P, EV_MusicStarted, St.Start, "" );
				P->bMusicPlaying = true;
			}
		}
		AddEvent( P, EV_SegStart, St.Start, "%s", SegName( P, St.Seg ) );
	}

	// Loops and timeline events.
	for( int i=0; i<P->States.Num; i++ )
	{
		FSegState& St = P->States[i];
		if( !St.bStarted )
			continue;
		for( ;; )
		{
			uint64_t F = NextLoopFrame( P, St );
			if( F==Never || F > Now ) break;
			if( F < StateEnd( St ) )
				AddEvent( P, EV_SegLoop, F, "%s", SegName( P, St.Seg ) );
			St.LoopPass++;
		}
		for( ;; )
		{
			uint64_t F = NextTimelineFrame( P, St );
			if( F==Never || F > Now ) break;
			const FTimelineEvent& Ev = P->Info[St.Seg].Events[St.Index];
			St.Index++;
			if( F >= EventLimit( St ) )
				continue;
			if( Ev.Kind==TL_Wave )
				StartVoice( P, St, Ev, F );
			else
				AddEvent( P, EV_Lyric, F, "%s", Seg( P, St.Seg ).Lyrics[Ev.Item].Text );
		}
	}
}

// The next frame after the current one at which something is due.
static uint64_t NextDue( FImpl* P )
{
	uint64_t Next = Never, Now = P->Pos;
	#define CONSIDER(F) { uint64_t F_ = (F); if( F_ > Now && F_ < Next ) Next = F_; }
	for( int i=0; i<P->States.Num; i++ )
	{
		FSegState& St = P->States[i];
		if( !St.bDone )
		{
			CONSIDER( NextScriptFrame( P, St ) );
			CONSIDER( StateEnd( St ) );
		}
		if( !St.bStarted ) { CONSIDER( St.Start ); continue; }
		uint64_t L = NextLoopFrame( P, St );
		if( L < StateEnd( St ) ) CONSIDER( L );
		uint64_t T = NextTimelineFrame( P, St );
		if( T < EventLimit( St ) ) CONSIDER( T );
	}
	#undef CONSIDER
	return Next;
}

/*-----------------------------------------------------------------------------
	The mixer.
-----------------------------------------------------------------------------*/

// The wave's frame Index (both channels; a mono wave gives the same twice).
static inline void WaveFrame( FImpl* P, FVoice& V, int64_t Index, float& L, float& R )
{
	const FWaveObj& W = P->Lib.Waves[V.Wave];
	if( Index < 0 || Index >= (int64_t)W.Frames ) { L = R = 0.f; return; }
	if( W.Format==2 )
	{
		int Block = (int)(Index / W.SamplesPerBlock);
		if( Block != V.BlockIndex )
		{
			if( !V.Block )
				V.Block = (int16_t*)malloc( sizeof(int16_t) * W.SamplesPerBlock * W.Channels );
			uint32_t Off = (uint32_t)Block * W.BlockAlign;
			int Bytes = Off + W.BlockAlign <= W.DataSize ? W.BlockAlign : (int)(W.DataSize - Off);
			int Got = DecodeMsAdpcmBlock( W.Data + Off, Bytes, W.Channels, W.Coefs, W.NumCoefs, V.Block, W.SamplesPerBlock );
			for( int k=Got*W.Channels; k<W.SamplesPerBlock*W.Channels; k++ ) V.Block[k] = 0;
			V.BlockIndex = Block;
		}
		int In = (int)(Index - (int64_t)Block * W.SamplesPerBlock);
		const int16_t* S = V.Block + In*W.Channels;
		L = S[0] * (1.f/32768.f);
		R = W.Channels==2 ? S[1] * (1.f/32768.f) : L;
		return;
	}
	if( W.Bits==16 )
	{
		const uint8_t* S = W.Data + (size_t)Index * 2 * W.Channels;
		L = (int16_t)(S[0] | (S[1]<<8)) * (1.f/32768.f);
		R = W.Channels==2 ? (int16_t)(S[2] | (S[3]<<8)) * (1.f/32768.f) : L;
	}
	else
	{
		const uint8_t* S = W.Data + (size_t)Index * W.Channels;
		L = ((int)S[0] - 128) * (1.f/128.f);
		R = W.Channels==2 ? ((int)S[1] - 128) * (1.f/128.f) : L;
	}
}

// Mixes the voices into Out (frames From..To, Out is at From; NULL: time passes, nothing is mixed).
static void MixVoices( FImpl* P, float* Out, uint64_t From, uint64_t To )
{
	const int Fade = P->Rate / 500;		// 2 ms out at a cut, against clicks
	for( int v=0; v<P->Voices.Num && Out; v++ )
	{
		FVoice& V = P->Voices[v];
		uint64_t A = V.Start > From ? V.Start : From;
		uint64_t B = V.End < To ? V.End : To;
		if( A >= B )
			continue;
		const FWaveObj& W = P->Lib.Waves[V.Wave];
		bool bCutEnd = V.End < V.Start + (uint64_t)((W.Frames - V.Pos) / V.Step) - 1;
		for( uint64_t f=A; f<B; f++ )
		{
			double WavePos = V.Pos + (double)(f - V.Start) * V.Step;
			float L, R;
			if( V.Step==1.0 && WavePos==floor( WavePos ) )
				WaveFrame( P, V, (int64_t)WavePos, L, R );
			else
			{
				int64_t I = (int64_t)floor( WavePos );
				float Fr = (float)(WavePos - I), L1, R1;
				WaveFrame( P, V, I, L, R );
				WaveFrame( P, V, I+1, L1, R1 );
				L += (L1-L)*Fr; R += (R1-R)*Fr;
			}
			float G = V.Gain;
			if( bCutEnd && V.End - f <= (uint64_t)Fade )
				G *= (float)(V.End - f) / Fade;
			float* O = Out + (f - From)*2;
			O[0] += L*G;
			O[1] += R*G;
		}
	}
	// Finished voices go.
	for( int v=0; v<P->Voices.Num; )
	{
		if( P->Voices[v].End <= To ) { free( P->Voices[v].Block ); P->Voices.Remove( v ); }
		else v++;
	}
}

static void ApplyVolume( FImpl* P, float* Out, uint64_t From, int Frames )
{
	double Master = P->MasterVolume <= -10000 ? 0.0 : pow( 10.0, P->MasterVolume / 2000.0 );
	for( int f=0; f<Frames; f+=32 )
	{
		int N = Frames - f < 32 ? Frames - f : 32;
		double L0 = ScriptLevelAt( P, From + f ), L1 = ScriptLevelAt( P, From + f + N );
		float G0 = (float)(Master * L0 * L0);
		float G1 = (float)(Master * L1 * L1);
		for( int k=0; k<N; k++ )
		{
			float G = G0 + (G1-G0) * k / N;
			Out[(f+k)*2] *= G;
			Out[(f+k)*2+1] *= G;
		}
	}
}

/*-----------------------------------------------------------------------------
	FPlayer.
-----------------------------------------------------------------------------*/

static void Unload( FImpl* P )
{
	for( int v=0; v<P->Voices.Num; v++ ) free( P->Voices[v].Block );
	P->Voices.Free();
	P->States.Free();
	P->Events.Free();
	if( P->Info )
	{
		for( int i=0; i<P->Lib.Segments.Num; i++ ) P->Info[i].Events.Free();
		free( P->Info );
		P->Info = 0;
	}
	ProgramFree( P->Program );
	P->Program = 0;
	if( P->bLibrary )
	{
		P->Lib.Free();
		P->bLibrary = false;
	}
}

FPlayer::FPlayer( int SampleRate )
{
	Impl = (FImpl*)calloc( 1, sizeof(FImpl) );
	Impl->Rate = SampleRate>0 ? SampleRate : 44100;
	Impl->Lib.Init();
	Impl->States.Init(); Impl->Voices.Init(); Impl->Events.Init();
	Impl->EventMask = ~0u;
	Impl->Seed = 0x12345678u;
	Impl->PrepareFrames = Impl->Rate;		// DirectMusic's default prepare time: 1000 ms
	Impl->MtFpt = FramesPerTick( Impl, 120.0 );
	Impl->ScriptLevel = Impl->RampFrom = 1.0;
	Impl->Script = -1;
	Impl->Host.User = Impl;
	Impl->Host.FindObject = HostFindObject;
	Impl->Host.PlaySegment = HostPlay;
	Impl->Host.StopSegment = HostStop;
	Impl->Host.IsPlaying = HostIsPlaying;
	Impl->Host.SetVolume = HostSetVolume;
	Impl->Host.GetVolume = HostGetVolume;
	Impl->Host.Rand = HostRand;
	Impl->Host.Trace = HostTrace;
}

FPlayer::~FPlayer()
{
	Unload( Impl );
	free( Impl->Mix );
	free( Impl );
}

bool FPlayer::Load( const void* Data, size_t Size, const char* ScriptName )
{
	FImpl* P = Impl;
	Unload( P );
	P->Error[0] = 0;
	P->ScriptLevel = P->RampFrom = 1.0;		// (a new audio path: the script's volume back at 0 dB)
	P->RampStart = P->RampEnd = 0;
	P->Lib.Init();
	P->bLibrary = true;
	// The bytes live in the arena: waves are decoded from them while they play.
	uint8_t* Copy = (uint8_t*)P->Lib.Arena.Alloc( Size );
	memcpy( Copy, Data, Size );
	if( !LoadLibrary( P->Lib, Copy, Size, P->Error, sizeof(P->Error) ) )
	{
		Unload( P );
		return false;
	}
	P->Script = -1;
	for( int i=0; i<P->Lib.Scripts.Num && P->Script<0; i++ )
	{
		const FScriptObj& S = P->Lib.Scripts[i];
		if( !ScriptName || !*ScriptName || StrIEq( S.Name, ScriptName ) || StrIEq( S.Alias, ScriptName ) )
			P->Script = i;
	}
	if( P->Script<0 )
	{
		Format( P->Error, sizeof(P->Error), "no script %s in the container", ScriptName ? ScriptName : "" );
		Unload( P );
		return false;
	}
	P->Program = CompileScript( P->Lib.Scripts[P->Script].Source, P->Lib.Arena, P->Error, sizeof(P->Error) );
	P->Warning[0] = 0;
	if( !P->Program || !ProgramBindObjects( P->Program, &P->Host, P->Warning, sizeof(P->Warning) ) )
	{
		Unload( P );
		return false;
	}

	// Each segment's timeline: waves and lyrics in segment ticks (clock-time waves at the segment's tempo).
	P->Info = (FSegInfo*)calloc( P->Lib.Segments.Num ? P->Lib.Segments.Num : 1, sizeof(FSegInfo) );
	for( int s=0; s<P->Lib.Segments.Num; s++ )
	{
		const FSegment& S = P->Lib.Segments[s];
		FSegInfo& I = P->Info[s];
		I.Events.Init();
		double Bpm = S.Bpm>0.0 ? S.Bpm : 120.0;
		for( int t=0; t<S.WaveTracks.Num; t++ )
		{
			const FWaveTrack& T = S.WaveTracks[t];
			I.NumParts += T.NumParts;
			for( int p=0; p<T.NumParts; p++ )
				for( int k=0; k<T.Parts[p].NumItems; k++ )
				{
					const FWaveItem& Item = T.Parts[p].Items[k];
					if( Item.Wave<0 )
						continue;
					FTimelineEvent& E = I.Events.Add();
					E.Time = T.ClockTime ? (double)Item.Time * Bpm * PPQ / 600000000.0 : (double)Item.Time;
					E.Kind = TL_Wave; E.Track = t; E.Part = p; E.Item = k;
				}
		}
		if( I.NumParts > 16 )
		{
			Format( P->Error, sizeof(P->Error), "segment %s: more than 16 wave parts", SegName( P, s ) );
			Unload( P );
			return false;
		}
		for( int l=0; l<S.Lyrics.Num; l++ )
		{
			FTimelineEvent& E = I.Events.Add();
			E.Time = S.Lyrics[l].Time; E.Kind = TL_Lyric; E.Item = l;
		}
		if( S.EffRepeats )
		{
			for( int e=0; e<I.Events.Num; e++ )
				if( I.Events[e].Time >= S.EffLoopStart && I.Events[e].Time < S.EffLoopEnd ) I.bLoopEvents = true;
			for( int e=0; e<S.ScriptEvents.Num; e++ )
				if( S.ScriptEvents[e].Time >= S.EffLoopStart && S.ScriptEvents[e].Time < S.EffLoopEnd ) I.bLoopScript = true;
		}
		// Stable sort by time (waves before lyrics at the same time, each in file order).
		for( int a=1; a<I.Events.Num; a++ )
			for( int b=a; b>0 && I.Events[b-1].Time > I.Events[b].Time; b-- )
			{
				FTimelineEvent t = I.Events[b]; I.Events[b] = I.Events[b-1]; I.Events[b-1] = t;
			}
	}
	return true;
}

bool FPlayer::IsLoaded() const { return Impl->Program!=0; }
const char* FPlayer::Error() const { return Impl->Error; }
const char* FPlayer::Warning() const { return Impl->Warning; }

bool FPlayer::CallRoutine( const char* Routine )
{
	if( !Impl->Program )
	{
		Format( Impl->Error, sizeof(Impl->Error), "no script loaded" );
		return false;
	}
	bool bOk = Call( Impl, Routine, Impl->Pos );
	ProcessDue( Impl );		// (what the call made due at once)
	return bOk;
}

void FPlayer::Stop()
{
	FImpl* P = Impl;
	for( int i=0; i<P->States.Num; i++ )
	{
		FSegState& St = P->States[i];
		if( !St.bDone && St.bStarted )
			AddEvent( P, EV_SegAbort, P->Pos, "%s", SegName( P, St.Seg ) );
	}
	if( P->bMusicPlaying )
		AddEvent( P, EV_MusicStopped, P->Pos, "" );
	P->bMusicPlaying = false;
	for( int v=0; v<P->Voices.Num; v++ ) free( P->Voices[v].Block );
	P->Voices.Num = 0;
	P->States.Num = 0;
}

void FPlayer::SetMasterVolume( int32_t Volume )
{
	if( Volume < -10000 ) Volume = -10000;
	if( Volume > 2000 ) Volume = 2000;
	Impl->MasterVolume = Volume;
}
int32_t FPlayer::GetMasterVolume() const { return Impl->MasterVolume; }

void FPlayer::Render( float* Out, int Frames )
{
	FImpl* P = Impl;
	if( Out )
		memset( Out, 0, sizeof(float)*2*(Frames>0?Frames:0) );
	uint64_t End = P->Pos + (Frames>0 ? Frames : 0);
	uint64_t Start = P->Pos;
	ProcessDue( P );
	while( P->Pos < End )
	{
		uint64_t Next = NextDue( P );
		if( Next <= P->Pos ) Next = P->Pos + 1;		// (never stall)
		if( Next > End ) Next = End;
		MixVoices( P, Out ? Out + (P->Pos - Start)*2 : 0, P->Pos, Next );
		P->Pos = Next;
		ProcessDue( P );
	}
	if( Out )
		ApplyVolume( P, Out, Start, Frames );
}

void FPlayer::Advance( int Frames )
{
	Render( 0, Frames );
}

void FPlayer::Render16( int16_t* Out, int Frames )
{
	FImpl* P = Impl;
	if( P->MixFrames < 1024 )
	{
		P->Mix = (float*)realloc( P->Mix, sizeof(float)*2*1024 );
		P->MixFrames = 1024;
	}
	while( Frames>0 )
	{
		int N = Frames < 1024 ? Frames : 1024;
		Render( P->Mix, N );
		for( int i=0; i<N*2; i++ )
		{
			float S = P->Mix[i] * 32768.f;
			Out[i] = (int16_t)(S >= 32767.f ? 32767 : S <= -32768.f ? -32768 : (int)floorf( S + 0.5f ));
		}
		Out += N*2;
		Frames -= N;
	}
}

uint64_t FPlayer::Position() const { return Impl->Pos; }
int FPlayer::SampleRate() const { return Impl->Rate; }

bool FPlayer::PopEvent( uint64_t UpTo, FEvent& Out )
{
	FImpl* P = Impl;
	if( !P->Events.Num || P->Events[0].Frame > UpTo )
		return false;
	Out = P->Events[0];
	P->Events.Remove( 0 );
	return true;
}

void FPlayer::SetEventMask( uint32_t Mask ) { Impl->EventMask = Mask; }
void FPlayer::SetQueueLatency( int Frames ) { Impl->QueueFrames = Frames>0 ? Frames : 0; }
void FPlayer::SetSeed( uint32_t Seed ) { Impl->Seed = Seed; }
int FPlayer::NumRoutines() const { return ProgramNumRoutines( Impl->Program ); }
const char* FPlayer::RoutineName( int Index ) const { return ProgramRoutineName( Impl->Program, Index ); }
bool FPlayer::GetVariable( const char* Name, int32_t* Value ) const { return ProgramGetVariable( Impl->Program, Name, Value ); }

const char* FPlayer::PrimarySegment() const
{
	FSegState* St = PrimaryAt( Impl, Impl->Pos );
	return St && St->bStarted ? SegName( Impl, St->Seg ) : 0;
}

}
