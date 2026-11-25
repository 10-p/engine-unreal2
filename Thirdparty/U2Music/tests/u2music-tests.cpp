/*
	U2Music checks.
	Copyright (c) 2026 The Unreal II port contributors. MIT license (LICENSE).

	u2music-tests                      the checks on the game's containers ($U2MUSIC_GAME_MUSIC = <game>/Music):
	                                   every routine of every script runs without a script error, and the play
	                                   boundaries come out where Microsoft's DirectMusic puts them (measured with
	                                   tools/dmref, see the porting record)
	u2music-tests decode <in.wav> <out.raw>
	                                   decodes a WAVE file (PCM or MS ADPCM) with U2Music's decoder to raw 16-bit
	                                   samples, for the comparison with a reference decoder (tests/adpcm-check.sh)
*/

#include "U2MusicPrivate.h"
#include <stdio.h>
#include <math.h>

using namespace u2music;

static int Failures = 0;
#define CHECK(c, ...) do { if( !(c) ) { Failures++; printf( "FAIL %s:%d: ", __FILE__, __LINE__ ); printf( __VA_ARGS__ ); printf( "\n" ); } } while(0)

static void* ReadFile( const char* Path, size_t& Size )
{
	FILE* F = fopen( Path, "rb" );
	if( !F ) return 0;
	fseek( F, 0, SEEK_END );
	Size = (size_t)ftell( F );
	fseek( F, 0, SEEK_SET );
	void* D = malloc( Size );
	if( fread( D, 1, Size, F )!=Size ) { free( D ); D = 0; }
	fclose( F );
	return D;
}

static int Decode( const char* InPath, const char* OutPath )
{
	size_t Size;
	uint8_t* Data = (uint8_t*)ReadFile( InPath, Size );
	if( !Data ) { fprintf( stderr, "cannot read %s\n", InPath ); return 1; }
	FLibrary Lib; Lib.Init();
	char Error[256];
	if( !LoadLibrary( Lib, Data, Size, Error, sizeof(Error) ) || Lib.Waves.Num!=1 ) { fprintf( stderr, "%s: %s\n", InPath, Error ); return 1; }
	const FWaveObj& W = Lib.Waves[0];
	FILE* Out = fopen( OutPath, "wb" );
	if( !Out ) return 1;
	int16_t* Block = (int16_t*)malloc( sizeof(int16_t) * (W.SamplesPerBlock ? W.SamplesPerBlock : 1) * W.Channels );
	uint32_t Done = 0;
	if( W.Format==2 )
	{
		for( uint32_t Off=0; Off<W.DataSize && Done<W.Frames; Off+=W.BlockAlign )
		{
			int Bytes = Off + W.BlockAlign <= W.DataSize ? W.BlockAlign : (int)(W.DataSize - Off);
			int Max = (int)(W.Frames - Done < W.SamplesPerBlock ? W.Frames - Done : W.SamplesPerBlock);
			int N = DecodeMsAdpcmBlock( W.Data + Off, Bytes, W.Channels, W.Coefs, W.NumCoefs, Block, Max );
			fwrite( Block, 2*W.Channels, N, Out );
			Done += N;
		}
	}
	else
		fwrite( W.Data, 1, W.Frames * W.Channels * (W.Bits/8), Out );
	fclose( Out );
	printf( "%s: %u frames, %d channels, format %d\n", InPath, (unsigned)W.Frames, W.Channels, W.Format );
	return 0;
}

/*-----------------------------------------------------------------------------
	The game's containers.
-----------------------------------------------------------------------------*/

struct FScenario
{
	const char*	Container;
	const char*	Script;
};

static const FScenario Containers[] =
{
	{ "Intro", "Script1" }, { "M01", "Script2" }, { "M08", "Script1" }, { "AcheronE3", "U2Test1" },
	{ "Angels", "Script1" }, { "Body", "U2Test1" }, { "DrakkBoss", "Script2" }, { "Sulferon", "Script3" },
};

static char MusicDir[1024];

static bool LoadPlayer( FPlayer& P, const char* Container, const char* Script )
{
	char Path[1200];
	snprintf( Path, sizeof(Path), "%s/%s.con", MusicDir, Container );
	size_t Size;
	void* Data = ReadFile( Path, Size );
	if( !Data ) { CHECK( 0, "cannot read %s", Path ); return false; }
	bool bOk = P.Load( Data, Size, Script );
	free( Data );
	// (DirectMusic's queue latency in the reference runs was 0.33 to 0.46 s.)
	P.SetQueueLatency( (int)(0.35 * 44100) );
	CHECK( bOk, "%s: %s", Container, P.Error() );
	return bOk;
}

// Runs for Seconds (no output kept); returns the frame of the first event of Kind with Text after From.
struct FRun
{
	FPlayer&	P;
	int			Errors;
	FEvent		Log[4096];
	int			NumLog;
	FRun( FPlayer& InP ) : P(InP), Errors(0), NumLog(0) {}
	void Advance( double Seconds )
	{
		float Buf[4096*2];
		uint64_t End = P.Position() + (uint64_t)(Seconds * P.SampleRate());
		while( P.Position() < End )
		{
			int N = (int)(End - P.Position() < 4096 ? End - P.Position() : 4096);
			P.Render( Buf, N );
			FEvent E;
			while( P.PopEvent( P.Position(), E ) )
			{
				if( E.Kind==EV_Error ) { Errors++; printf( "  script error: %s\n", E.Text ); }
				if( NumLog < 4096 && E.Kind!=EV_Lyric ) Log[NumLog++] = E;
			}
		}
	}
	bool Call( const char* R ) { bool b = P.CallRoutine( R ); if( !b ) { Errors++; printf( "  call %s: %s\n", R, P.Error() ); } return b; }
	// The frame of the n-th (0-based) event of the kind and text.
	int64_t Find( EEventKind Kind, const char* Text, int n=0 )
	{
		for( int i=0; i<NumLog; i++ )
			if( Log[i].Kind==Kind && (!Text || StrIEq( Log[i].Text, Text )) && n-- == 0 )
				return (int64_t)Log[i].Frame;
		return -1;
	}
};

static double Ticks( double Bpm, double Frames ) { return Frames / (44100.0 * 60.0 / (Bpm * 768)); }

static void CheckAllRoutines()
{
	for( unsigned c=0; c<sizeof(Containers)/sizeof(Containers[0]); c++ )
	{
		FPlayer P;
		if( !LoadPlayer( P, Containers[c].Container, Containers[c].Script ) )
			continue;
		int N = P.NumRoutines();
		// Each routine on a fresh performance, then all in a row on one.
		for( int r=0; r<N; r++ )
		{
			FPlayer Q;
			LoadPlayer( Q, Containers[c].Container, Containers[c].Script );
			FRun Run( Q );
			Run.Call( P.RoutineName( r ) );
			Run.Advance( 90.0 );
			CHECK( Run.Errors==0, "%s: routine %s gave script errors", Containers[c].Container, P.RoutineName( r ) );
		}
		FRun All( P );
		for( int r=0; r<N; r++ ) { All.Call( P.RoutineName( r ) ); All.Advance( 3.0 ); }
		All.Advance( 60.0 );
		CHECK( All.Errors==0, "%s: the routines in a row gave script errors", Containers[c].Container );
		printf( "%-10s %2d routines run\n", Containers[c].Container, N );
	}
}

// Where Microsoft's DirectMusic puts the segments (analysis/native-work/music/ref/*.dm.log). Each scenario calls
// its first routine, waits for the first segment to start, and makes the later calls at the reference's times
// after that start; the frames checked are counted from it.
struct FTimed
{
	FRun		R;
	int64_t		Zero;
	FTimed( FPlayer& P, const char* First, const char* FirstSeg ) : R(P), Zero(-1)
	{
		R.Call( First );
		R.Advance( 0.5 );
		Zero = R.Find( EV_SegStart, FirstSeg );
		CHECK( Zero>=0, "%s does not start", FirstSeg );
	}
	// Advances to Seconds after the first segment's start and calls the routine there.
	void CallAt( double Seconds, const char* Routine )
	{
		double Now = ((double)R.P.Position() - (double)Zero) / 44100.0;
		if( Seconds > Now ) R.Advance( Seconds - Now );
		R.Call( Routine );
	}
	void RunTo( double Seconds ) { double Now = ((double)R.P.Position() - (double)Zero) / 44100.0; if( Seconds > Now ) R.Advance( Seconds - Now ); }
	double At( EEventKind Kind, const char* Text, double Bpm, int n=0 ) { int64_t F = R.Find( Kind, Text, n ); return F<0 ? -1.0 : Ticks( Bpm, (double)(F - Zero) ); }
};

#define CHECK_TICKS(v, expect, what) CHECK( fabs( (v) - (expect) ) < 0.5, "%s at %.0f ticks (%.1f)", what, (double)(expect), (double)(v) )

static void CheckBoundaries()
{
	{
		// Intro: Intro01 loops at 24537; its script track (21504) plays Intro05 at the next marker: the marker at
		// 0 of the next repetition, the loop end. Then each segment's loop end, to Intro23_end, whose script
		// track (6144) calls dmAllStop (TrackIndex 8): it stops at once, at 6144.
		FPlayer P; LoadPlayer( P, "Intro", "Script1" );
		FTimed T( P, "a001_Start", "Intro01" );
		T.RunTo( 125.0 );
		double B = T.At( EV_SegStart, "Intro05", 96 ), C = T.At( EV_SegStart, "Intro07", 96 );
		CHECK_TICKS( B, 24537, "Intro05" );
		CHECK_TICKS( C - B, 12280, "Intro07 after Intro05" );
		double E = T.At( EV_SegStart, "Intro23_end", 96 ), S = T.At( EV_SegAbort, "Intro23_end", 96 );
		CHECK( E > 0, "the Intro reaches Intro23_end" );
		CHECK_TICKS( S - E, 6144, "Intro23_end stopped by dmAllStop" );
		CHECK( T.At( EV_MusicStopped, 0, 96 )==S, "the music stops with Intro23_end" );
		int32_t V = 0;
		CHECK( P.GetVariable( "TrackIndex", &V ) && V==8, "TrackIndex ends at 8 (%d)", (int)V );
		// (DirectMusic: Intro05 20.1566-0.1884 s, Intro07 +9.9935, Intro11 +19.9772, Intro15 +20.0366,
		// Intro19 +19.9634, Intro23_end +19.9561, stopped +5.0.)
		double Ref[] = { 0.0, 19.9682, 29.9617, 49.9389, 69.9755, 89.9389, 109.8950 };
		const char* Names[] = { "Intro01", "Intro05", "Intro07", "Intro11", "Intro15", "Intro19", "Intro23_end" };
		for( int i=0; i<7; i++ )
		{
			int64_t F = T.R.Find( EV_SegStart, Names[i] );
			double Sec = ((double)F - (double)T.Zero) / 44100.0;
			CHECK( fabs( Sec - Ref[i] ) < 0.002, "%s starts at %.4f s (DirectMusic %.4f)", Names[i], Sec, Ref[i] );
		}
	}
	{
		// Intro, dmFadeout 8.2352 s after Intro01's start: IntroFadeout at the next measure (16/16: 3072), 12288.
		FPlayer P; LoadPlayer( P, "Intro", "Script1" );
		FTimed T( P, "a001_Start", "Intro01" );
		T.CallAt( 8.2352, "dmFadeout" ); T.RunTo( 20.0 );
		CHECK_TICKS( T.At( EV_SegStart, "IntroFadeout", 96 ), 12288, "IntroFadeout" );
		CHECK( T.At( EV_SegEnd, "IntroFadeout", 96 ) > 0, "IntroFadeout ends" );
	}
	{
		// Intro looping: dmLoopOn, then dmPlayNext 5.948 s after the start replays Intro01 at marker 12288.
		FPlayer P; LoadPlayer( P, "Intro", "Script1" );
		FTimed T( P, "a001_Start", "Intro01" );
		T.CallAt( 1.9488, "dmLoopOn" ); T.CallAt( 5.948, "dmPlayNext" ); T.RunTo( 12.0 );
		CHECK_TICKS( T.At( EV_SegStart, "Intro01", 96, 1 ), 12288, "Intro01 again" );
		// Then dmLoopOff and dmPlayNext 25.7802 s after the start queue Intro05 at the second Intro01's loop end;
		// its script track calls dmPlayNext again before that: Intro07 replaces the pending Intro05, at the same
		// loop end (DirectMusic 29.9683 s).
		T.CallAt( 24.7781, "dmLoopOff" ); T.CallAt( 25.7802, "dmPlayNext" ); T.RunTo( 31.0 );
		double I7 = (double)(T.R.Find( EV_SegStart, "Intro07" ) - T.Zero) / 44100.0;
		CHECK( fabs( I7 - 29.9683 ) < 0.002, "Intro07 at the second Intro01's loop end (%.4f s)", I7 );
		CHECK( T.R.Find( EV_SegStart, "Intro05" ) < 0, "the pending Intro05 never starts" );
	}
	{
		// Angels has no markers: AtMarker falls back to the next measure (4/4: 3072). a05_Level3 4.8259 s
		// after a01_Intro's start: d01_Level3_trans at 12288 (9216 is closer than the queue latency).
		FPlayer P; LoadPlayer( P, "Angels", "Script1" );
		FTimed T( P, "a01_Start", "a01_Intro" );
		T.CallAt( 4.8259, "a05_Level3" ); T.RunTo( 10.0 );
		CHECK_TICKS( T.At( EV_SegStart, "d01_Level3_trans", 140 ), 12288, "d01_Level3_trans" );
		FPlayer Q; LoadPlayer( Q, "Angels", "Script1" );
		FTimed U( Q, "a01_Start", "a01_Intro" );
		U.RunTo( 14.0 );
		CHECK_TICKS( U.At( EV_SegStart, "a02_Tutorial", 140 ), 21504, "a02_Tutorial (a01_Intro's end)" );
		CHECK( U.At( EV_SegEnd, "a01_Intro", 140 )==U.At( EV_SegStart, "a02_Tutorial", 140 ), "a01_Intro ends there" );
	}
	{
		// M01: markers every 12288 (80 bpm), AtBeat for dmFadeout.
		FPlayer P; LoadPlayer( P, "M01", "Script2" );
		FTimed T( P, "dmVerySlow", "M1VerySlow1" );
		T.CallAt( 11.9315, "dmAction" ); T.CallAt( 33.2260, "dmLab" ); T.CallAt( 49.9299, "dmFadeout" ); T.RunTo( 64.0 );
		CHECK_TICKS( T.At( EV_SegStart, "M1HighAction1", 80 ), 24576, "M1HighAction1" );
		CHECK_TICKS( T.At( EV_SegStart, "M1MedLab", 80 ), 36864, "M1MedLab" );
		CHECK_TICKS( T.At( EV_SegStart, "M1Ending", 80 ), 52224, "M1Ending" );
		CHECK_TICKS( T.At( EV_SegEnd, "M1Ending", 80 ), 64512, "M1Ending's end" );
	}
	{
		// AcheronE3: a play without timing flags takes the segment's default resolution (LowIntensity2: marker
		// or measure): from LowIntensity1's script track at 11520 to the measure 12288.
		FPlayer P; LoadPlayer( P, "AcheronE3", "U2Test1" );
		FTimed T( P, "dmLoIntensity1", "LowIntensity1" );
		T.RunTo( 8.0 );
		CHECK_TICKS( T.At( EV_SegStart, "LowIntensity2", 140 ), 12288, "LowIntensity2" );
		// dmAllStop 1.3558 s after EtherialIntro's start stops it at its default boundary, the measure 6144.
		// (The call plus the queue latency is within a few ms of the measure 3072: DirectMusic's latency was over
		// 0.36 s there. Called 0.05 s later here, clear of the tie.)
		FPlayer Q; LoadPlayer( Q, "AcheronE3", "U2Test1" );
		FTimed U( Q, "dmEtherialIntro", "EtherialIntro" );
		U.CallAt( 1.4058, "dmAllStop" ); U.RunTo( 6.0 );
		CHECK_TICKS( U.At( EV_SegAbort, "EtherialIntro", 140 ), 6144, "EtherialIntro stopped" );
	}
	{
		// A play without timing flags takes the segment's default resolution: Intro of Body has none, so a second
		// dmIntro restarts it at once (the call plus the queue latency); LowIntensity1 of AcheronE3 has marker or
		// measure, so dmLoIntensity1 4.3038 s into IntroGroove starts it at the next measure, 9216.
		FPlayer P; LoadPlayer( P, "Body", "U2Test1" );
		FTimed T( P, "dmIntro", "Intro" );
		T.CallAt( 5.2583, "dmIntro" ); T.RunTo( 7.0 );
		int64_t Again = T.R.Find( EV_SegStart, "Intro", 1 );
		CHECK( fabs( ((double)(Again - T.Zero)) / 44100.0 - (5.2583 + 0.35) ) < 0.001, "Body's Intro restarts at once (%.4f s)", ((double)(Again - T.Zero)) / 44100.0 );
		FPlayer Q; LoadPlayer( Q, "AcheronE3", "U2Test1" );
		FTimed U( Q, "dmIntroGroove", "IntroGroove" );
		U.CallAt( 4.3038, "dmLoIntensity1" ); U.RunTo( 7.0 );
		CHECK_TICKS( U.At( EV_SegStart, "LowIntensity1", 140 ), 9216, "LowIntensity1 after IntroGroove" );
	}
	{
		// Body: Intro (repeats 1, loop 0..12288, length 15360) loops once; its script event at 12288 falls in
		// the last pass (elapsed 24576): Low1 starts there.
		FPlayer P; LoadPlayer( P, "Body", "U2Test1" );
		FTimed T( P, "dmIntro", "Intro" );
		T.RunTo( 17.0 );
		CHECK_TICKS( T.At( EV_SegLoop, "Intro", 120 ), 12288, "Intro's loop" );
		CHECK_TICKS( T.At( EV_SegStart, "Low1", 120 ), 24576, "Low1" );
	}
}

/*-----------------------------------------------------------------------------
	A container made here: boundary arithmetic without the game's files.
-----------------------------------------------------------------------------*/

struct FBuf
{
	uint8_t	Data[65536];
	int		Num;
	FBuf() : Num(0) {}
	void Bytes( const void* P, int N ) { memcpy( Data+Num, P, N ); Num += N; }
	void U32( uint32_t V ) { Bytes( &V, 4 ); }
	void Fcc( const char* F ) { Bytes( F, 4 ); }
	int Open( const char* Id, const char* Type ) { Fcc( Id ); int At = Num; U32( 0 ); if( Type ) Fcc( Type ); return At; }
	void Close( int At ) { uint32_t Size = Num - At - 4; memcpy( Data+At, &Size, 4 ); if( Num & 1 ) Data[Num++] = 0; }
	void Chunk( const char* Id, const void* P, int N ) { int At = Open( Id, 0 ); Bytes( P, N ); Close( At ); }
	void WStr( const char* Id, const char* S ) { int At = Open( Id, 0 ); for( ; *S; S++ ) { uint16_t c = (uint8_t)*S; Bytes( &c, 2 ); } uint16_t z = 0; Bytes( &z, 2 ); Close( At ); }
};

static const uint8_t GuidSegment[16] = { 0x82,0x28,0xac,0xd2, 0x9b,0xb3, 0xd1,0x11, 0x87,0x04,0x00,0x60,0x08,0x93,0xb1,0xbd };
static const uint8_t GuidScript[16] = { 0x13,0x50,0x0b,0x81, 0x8d,0xe8, 0xd2,0x11, 0x8b,0xc1,0x00,0x60,0x08,0x93,0xb1,0xb6 };
static const uint8_t GuidTempoTrack[16] = { 0x85,0x28,0xac,0xd2, 0x9b,0xb3, 0xd1,0x11, 0x87,0x04,0x00,0x60,0x08,0x93,0xb1,0xbd };
static const uint8_t GuidTimeSigTrack[16] = { 0x88,0x28,0xac,0xd2, 0x9b,0xb3, 0xd1,0x11, 0x87,0x04,0x00,0x60,0x08,0x93,0xb1,0xbd };
static const uint8_t GuidMarkerTrack[16] = { 0x00,0xfd,0xa8,0x55, 0x88,0x42, 0xd3,0x11, 0x9b,0xd1,0x8a,0x0d,0x61,0xc8,0x88,0x35 };

static void Track( FBuf& B, const uint8_t* Class, const char* CkId, const char* Type )
{
	uint8_t H[32]; memset( H, 0, 32 ); memcpy( H, Class, 16 );
	if( CkId ) memcpy( H+24, CkId, 4 );
	if( Type ) memcpy( H+28, Type, 4 );
	B.Chunk( "trkh", H, 32 );
}

// A segment: Bpm, 4/4, Length ticks, loop LoopStart..LoopEnd Repeats times, play markers.
static void Segment( FBuf& B, const char* Name, double Bpm, int32_t Length, int32_t LoopStart, int32_t LoopEnd, uint32_t Repeats,
	const int32_t* Markers, int NumMarkers, uint32_t Resolution )
{
	int L = B.Open( "LIST", "cobl" );
	B.WStr( "coba", Name );
	uint8_t H[28]; memset( H, 0, 28 ); memcpy( H, GuidSegment, 16 ); memcpy( H+20, "RIFF", 4 ); memcpy( H+24, "DMSG", 4 );
	B.Chunk( "cobh", H, 28 );
	int R = B.Open( "RIFF", "DMSG" );
	int32_t Seg[14]; memset( Seg, 0, sizeof(Seg) );
	Seg[0] = (int32_t)Repeats; Seg[1] = Length; Seg[3] = LoopStart; Seg[4] = LoopEnd; Seg[5] = (int32_t)Resolution;
	B.Chunk( "segh", Seg, 56 );
	int Tl = B.Open( "LIST", "trkl" );
	int T = B.Open( "RIFF", "DMTK" );
	Track( B, GuidTempoTrack, "tetr", 0 );
	uint8_t Tempo[20]; memset( Tempo, 0, 20 ); uint32_t Sz = 16; memcpy( Tempo, &Sz, 4 ); memcpy( Tempo+12, &Bpm, 8 );
	B.Chunk( "tetr", Tempo, 20 );
	B.Close( T );
	T = B.Open( "RIFF", "DMTK" );
	Track( B, GuidTimeSigTrack, 0, "TIMS" );
	int Ts = B.Open( "LIST", "TIMS" );
	uint8_t Sig[12] = { 8,0,0,0, 0,0,0,0, 4, 4, 4, 0 };
	B.Chunk( "tims", Sig, 12 );
	B.Close( Ts );
	B.Close( T );
	if( NumMarkers )
	{
		T = B.Open( "RIFF", "DMTK" );
		Track( B, GuidMarkerTrack, 0, "MARK" );
		int M = B.Open( "LIST", "MARK" );
		uint32_t Play[17]; Play[0] = 4;
		for( int i=0; i<NumMarkers; i++ ) Play[1+i] = (uint32_t)Markers[i];
		B.Chunk( "play", Play, 4 + 4*NumMarkers );
		B.Close( M );
		B.Close( T );
	}
	B.Close( Tl );
	B.Close( R );
	B.Close( L );
}

static void MakeContainer( FBuf& B, const char* Source )
{
	int C = B.Open( "RIFF", "DMCN" );
	uint32_t Zero = 0;
	B.Chunk( "conh", &Zero, 4 );
	int Cosl = B.Open( "LIST", "cosl" );
	int L = B.Open( "LIST", "cobl" );
	uint8_t H[28]; memset( H, 0, 28 ); memcpy( H, GuidScript, 16 ); memcpy( H+20, "RIFF", 4 ); memcpy( H+24, "DMSC", 4 );
	B.Chunk( "cobh", H, 28 );
	int Sc = B.Open( "RIFF", "DMSC" );
	B.Chunk( "schd", &Zero, 4 );
	int U = B.Open( "LIST", "UNFO" ); B.WStr( "UNAM", "Test" ); B.Close( U );
	B.WStr( "scla", "AudioVBScript" );
	B.WStr( "scsr", Source );
	int Cn = B.Open( "RIFF", "DMCN" );
	B.Chunk( "conh", &Zero, 4 );
	int Cosl2 = B.Open( "LIST", "cosl" );
	// A: 120 bpm (a tick is 44100*60/(120*768) frames), 8 measures, measures 3 to 6 (6144..18432) looped twice
	// more (passes: 0..18432, then 6144..18432 twice from 18432 and 30720, then 18432..24576 from 43008: 49152 in
	// all), markers at 7680 (in the loop) and 21504 (after it). B: 4 measures, no markers, default resolution
	// measure.
	int32_t MarkA[] = { 7680, 21504 };
	Segment( B, "A", 120.0, 24576, 6144, 18432, 2, MarkA, 2, 0 );
	Segment( B, "B", 120.0, 12288, 0, 0, 0, 0, 0, SEGF_MEASURE );
	B.Close( Cosl2 );
	B.Close( Cn );
	B.Close( Sc );
	B.Close( L );
	B.Close( Cosl );
	B.Close( C );
}

static void CheckMadeContainer()
{
	static const char* Source =
		"' boundary checks\n"
		"dim n\n"
		"sub PlayA\n  A.Play\n  n = n + 1\nend sub\n"
		"sub MarkerB\n  B.Play AtMarker\nend sub\n"
		"sub MeasureB\n  B.Play(AtMeasure)\nend sub\n"
		"sub BeatB\n  B.Play(AtBeat)\nend sub\n"
		"sub DefaultB\n  B.Play\nend sub\n"
		"sub FinishB\n  B.Play(AtFinish)\nend sub\n"
		"sub StopA\n  A.Stop\nend sub\n";
	FBuf* B = new FBuf;
	MakeContainer( *B, Source );
	const double Fpt = 44100.0 * 60.0 / (120.0 * 768.0);
	struct { const char* Call; double At; double Expect; const char* What; } Cases[] =
	{
		{ "MarkerB",  1000, 7680,  "AtMarker: the marker ahead in the first pass" },
		{ "MarkerB",  8000, 19968, "AtMarker: the marker of the first repetition (18432 + 7680 - 6144)" },
		{ "MarkerB",  20000, 32256, "AtMarker: the marker of the second repetition (30720 + 1536)" },
		{ "MarkerB",  33000, 46080, "AtMarker: after the repetitions, the marker at 21504 (43008 + 3072)" },
		{ "MeasureB", 1000, 3072,  "AtMeasure" },
		{ "MeasureB", 3072, 3072,  "AtMeasure on a measure: at once" },
		{ "BeatB",    1000, 1536,  "AtBeat" },
		{ "DefaultB", 1000, 3072,  "no flag: B's default resolution (measure)" },
		{ "FinishB",  1000, 49152, "AtFinish: A's end" },
	};
	for( unsigned i=0; i<sizeof(Cases)/sizeof(Cases[0]); i++ )
	{
		FPlayer P;
		CHECK( P.Load( B->Data, B->Num, "Test" ), "made container: %s", P.Error() );
		FRun R( P );
		R.Call( "PlayA" );
		R.Advance( Cases[i].At * Fpt / 44100.0 );
		R.Call( Cases[i].Call );
		R.Advance( 34.0 );
		double Got = R.Find( EV_SegStart, "B" ) / Fpt;
		CHECK( fabs( Got - Cases[i].Expect ) < 0.5, "%s: %.1f, expected %.0f", Cases[i].What, Got, Cases[i].Expect );
	}
	{
		// The passes: loops at 18432 and 30720, the end at 49152.
		FPlayer P; P.Load( B->Data, B->Num, "Test" );
		FRun R( P ); R.Call( "PlayA" ); R.Advance( 34.0 );
		CHECK( fabs( R.Find( EV_SegLoop, "A" ) / Fpt - 18432 ) < 0.5 && fabs( R.Find( EV_SegLoop, "A", 1 ) / Fpt - 30720 ) < 0.5, "A loops at 18432 and 30720" );
		CHECK( R.Find( EV_SegLoop, "A", 2 ) < 0, "A loops twice only" );
		CHECK( fabs( R.Find( EV_SegEnd, "A" ) / Fpt - 49152 ) < 0.5, "A ends at 49152 (%.1f)", R.Find( EV_SegEnd, "A" ) / Fpt );
		int32_t V = 0;
		CHECK( P.GetVariable( "n", &V ) && V==1, "n = n + 1 from Empty gives 1 (%d)", (int)V );
		// Stop without flags: A's default resolution is none: at once, and the music stops.
		FPlayer Q; Q.Load( B->Data, B->Num, "Test" );
		FRun S( Q ); S.Call( "PlayA" ); S.Advance( 1.0 ); S.Call( "StopA" ); S.Advance( 1.0 );
		CHECK( S.Find( EV_SegAbort, "A" )==44100 && S.Find( EV_MusicStopped, 0 )==44100, "A.Stop stops at once" );
	}
	// Anything the interpreter does not know fails the load, with its line.
	{
		FBuf* C = new FBuf;
		MakeContainer( *C, "sub X\n  for i = 1 to 3\n  next\nend sub\n" );
		FPlayer P;
		CHECK( !P.Load( C->Data, C->Num, "Test" ) && strstr( P.Error(), "line 2" ), "a For loop fails the load: %s", P.Error() );
		delete C;
	}
	delete B;
	printf( "made container checked\n" );
}

int main( int argc, char** argv )
{
	if( argc==4 && !strcmp( argv[1], "decode" ) )
		return Decode( argv[2], argv[3] );
	CheckMadeContainer();
	const char* Dir = getenv( "U2MUSIC_GAME_MUSIC" );
	if( !Dir )
	{
		printf( "u2music-tests: the checks on the game's containers need U2MUSIC_GAME_MUSIC (the game's Music folder)\n" );
		printf( Failures ? "%d FAILED\n" : "all passed\n", Failures );
		return Failures ? 1 : 0;
	}
	snprintf( MusicDir, sizeof(MusicDir), "%s", Dir );
	CheckAllRoutines();
	CheckBoundaries();
	printf( Failures ? "%d FAILED\n" : "all passed\n", Failures );
	return Failures ? 1 : 0;
}
