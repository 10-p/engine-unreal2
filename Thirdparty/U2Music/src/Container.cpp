/*
	U2Music: the container, segment, script and wave parser.
	Copyright (c) 2026 The Unreal II port contributors. MIT license (LICENSE).

	File formats from DirectX 8's dmusicf.h (RIFF forms DMCN, DMSC, DMSG, DMTK, WAVE). Only what a script-driven
	wave soundtrack uses is read; anything else (styles, bands, DLS collections, sequence tracks, references to
	other files) fails the load with its name, so a container the player cannot play is never half played.
*/

#include "U2MusicPrivate.h"
#include <stdio.h>
#include <stdarg.h>
#include <math.h>

namespace u2music
{

int Format( char* Out, int Size, const char* Fmt, ... )
{
	va_list Args;
	va_start( Args, Fmt );
#if defined(_MSC_VER) || defined(_WIN32)
	int N = _vsnprintf( Out, Size, Fmt, Args );		// (msvcrt.dll of Windows XP has no vsnprintf)
#else
	int N = vsnprintf( Out, Size, Fmt, Args );
#endif
	va_end( Args );
	if( Size>0 )
		Out[Size-1] = 0;
	return N;
}

bool StrIEq( const char* A, const char* B )
{
	if( !A || !B )
		return false;
	for( ; *A && *B; A++, B++ )
	{
		int a = *A, b = *B;
		if( a>='A' && a<='Z' ) a += 32;
		if( b>='A' && b<='Z' ) b += 32;
		if( a!=b )
			return false;
	}
	return *A==*B;
}

void FLibrary::Free()
{
	for( int i=0; i<Segments.Num; i++ )
	{
		FSegment& S = Segments[i];
		S.Tempos.Free(); S.TimeSigs.Free(); S.Markers.Free(); S.ValidStarts.Free();
		S.WaveTracks.Free(); S.Lyrics.Free(); S.ScriptEvents.Free();
	}
	Segments.Free();
	Waves.Free();
	Scripts.Free();
	Arena.Free();
}

/*-----------------------------------------------------------------------------
	RIFF reading.
-----------------------------------------------------------------------------*/

#define FOURCC(a,b,c,d) ((uint32_t)(uint8_t)(a) | ((uint32_t)(uint8_t)(b)<<8) | ((uint32_t)(uint8_t)(c)<<16) | ((uint32_t)(uint8_t)(d)<<24))

static uint16_t Rd16( const uint8_t* P ) { return (uint16_t)(P[0] | (P[1]<<8)); }
static uint32_t Rd32( const uint8_t* P ) { return (uint32_t)P[0] | ((uint32_t)P[1]<<8) | ((uint32_t)P[2]<<16) | ((uint32_t)P[3]<<24); }
static int64_t Rd64( const uint8_t* P ) { return (int64_t)((uint64_t)Rd32(P) | ((uint64_t)Rd32(P+4)<<32)); }
static double RdDouble( const uint8_t* P ) { uint64_t U = (uint64_t)Rd64(P); double D; memcpy( &D, &U, 8 ); return D; }

struct FChunk
{
	uint32_t		Id;			// RIFF, LIST or a chunk id
	uint32_t		Type;		// the form or list type (RIFF, LIST), else 0
	const uint8_t*	Data;		// the body (after the type for RIFF/LIST)
	uint32_t		Size;
};

// Walks the chunks of a range.
struct FChunkIter
{
	const uint8_t*	P;
	const uint8_t*	End;
	bool			bBad;

	FChunkIter( const uint8_t* InData, uint32_t InSize ) : P(InData), End(InData+InSize), bBad(false) {}
	bool Next( FChunk& C )
	{
		if( P + 8 > End )
			return false;
		C.Id = Rd32( P );
		uint32_t Size = Rd32( P+4 );
		const uint8_t* Body = P + 8;
		if( Size > (uint32_t)(End - Body) )
		{
			bBad = true;		// truncated: stop here
			return false;
		}
		P = Body + Size + (Size & 1);
		if( P > End ) P = End;
		if( (C.Id==FOURCC('R','I','F','F') || C.Id==FOURCC('L','I','S','T')) && Size>=4 )
		{
			C.Type = Rd32( Body );
			C.Data = Body + 4;
			C.Size = Size - 4;
		}
		else
		{
			C.Type = 0;
			C.Data = Body;
			C.Size = Size;
		}
		return true;
	}
};

static bool IsList( const FChunk& C, uint32_t Type ) { return C.Id==FOURCC('L','I','S','T') && C.Type==Type; }
static bool IsRiff( const FChunk& C, uint32_t Type ) { return C.Id==FOURCC('R','I','F','F') && C.Type==Type; }

static void FourccText( uint32_t F, char* Out )
{
	for( int i=0; i<4; i++ )
	{
		char c = (char)(F >> (8*i));
		Out[i] = (c>=32 && c<127) ? c : '?';
	}
	Out[4] = 0;
}

static void GuidText( const uint8_t* G, char* Out, int Size )
{
	Format( Out, Size, "%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x", Rd32(G), Rd16(G+4), Rd16(G+6),
		G[8], G[9], G[10], G[11], G[12], G[13], G[14], G[15] );
}

/*-----------------------------------------------------------------------------
	The parser.
-----------------------------------------------------------------------------*/

static const uint8_t* Guid( uint32_t a, uint16_t b, uint16_t c, uint8_t d0, uint8_t d1, uint8_t d2, uint8_t d3,
	uint8_t d4, uint8_t d5, uint8_t d6, uint8_t d7, uint8_t* Out )
{
	Out[0]=(uint8_t)a; Out[1]=(uint8_t)(a>>8); Out[2]=(uint8_t)(a>>16); Out[3]=(uint8_t)(a>>24);
	Out[4]=(uint8_t)b; Out[5]=(uint8_t)(b>>8); Out[6]=(uint8_t)c; Out[7]=(uint8_t)(c>>8);
	Out[8]=d0; Out[9]=d1; Out[10]=d2; Out[11]=d3; Out[12]=d4; Out[13]=d5; Out[14]=d6; Out[15]=d7;
	return Out;
}

struct FGuids
{
	uint8_t Script[16], Segment[16], Wave[16], Container[16];
	uint8_t TempoTrack[16], TimeSigTrack[16], WaveTrack[16], MarkerTrack[16], LyricsTrack[16], ScriptTrack[16];
	FGuids()
	{
		Guid( 0x810b5013,0xe88d,0x11d2,0x8b,0xc1,0x00,0x60,0x08,0x93,0xb1,0xb6, Script );
		Guid( 0xd2ac2882,0xb39b,0x11d1,0x87,0x04,0x00,0x60,0x08,0x93,0xb1,0xbd, Segment );
		Guid( 0x8a667154,0xf9cb,0x11d2,0xad,0x8a,0x00,0x60,0xb0,0x57,0x5a,0xbc, Wave );
		Guid( 0x9301e380,0x1f22,0x11d3,0x82,0x26,0xd2,0xfa,0x76,0x25,0x5d,0x47, Container );
		Guid( 0xd2ac2885,0xb39b,0x11d1,0x87,0x04,0x00,0x60,0x08,0x93,0xb1,0xbd, TempoTrack );
		Guid( 0xd2ac2888,0xb39b,0x11d1,0x87,0x04,0x00,0x60,0x08,0x93,0xb1,0xbd, TimeSigTrack );
		Guid( 0xeed36461,0x9ea5,0x11d3,0x9b,0xd1,0x00,0x80,0xc7,0x15,0x0a,0x74, WaveTrack );
		Guid( 0x55a8fd00,0x4288,0x11d3,0x9b,0xd1,0x8a,0x0d,0x61,0xc8,0x88,0x35, MarkerTrack );
		Guid( 0x995c1cf5,0x54ff,0x11d3,0x8b,0xda,0x00,0x60,0x08,0x93,0xb1,0xb6, LyricsTrack );
		Guid( 0x4108fa85,0x3586,0x11d3,0x8b,0xd7,0x00,0x60,0x08,0x93,0xb1,0xb6, ScriptTrack );
	}
};

struct FParser
{
	FLibrary&	Lib;
	char*		Error;
	int			ErrorSize;
	bool		bFailed;
	FGuids		G;

	FParser( FLibrary& InLib, char* InError, int InErrorSize ) : Lib(InLib), Error(InError), ErrorSize(InErrorSize), bFailed(false) {}

	bool Fail( const char* Fmt, const char* A="", const char* B="" )
	{
		if( !bFailed )
			Format( Error, ErrorSize, Fmt, A, B );
		bFailed = true;
		return false;
	}

	// A NUL-terminated UTF-16LE string of a chunk as UTF-8, in the arena.
	const char* WStr( const FChunk& C )
	{
		int Count = (int)(C.Size / 2);
		char* Out = (char*)Lib.Arena.Alloc( Count*3 + 1 );
		int n = 0;
		for( int i=0; i<Count; i++ )
		{
			uint32_t c = Rd16( C.Data + i*2 );
			if( c==0 )
				break;
			if( c>=0xd800 && c<0xdc00 && i+1<Count )
			{
				uint32_t d = Rd16( C.Data + (i+1)*2 );
				if( d>=0xdc00 && d<0xe000 ) { c = 0x10000 + ((c-0xd800)<<10) + (d-0xdc00); i++; }
			}
			if( c<0x80 ) Out[n++] = (char)c;
			else if( c<0x800 ) { Out[n++] = (char)(0xc0|(c>>6)); Out[n++] = (char)(0x80|(c&0x3f)); }
			else if( c<0x10000 ) { Out[n++] = (char)(0xe0|(c>>12)); Out[n++] = (char)(0x80|((c>>6)&0x3f)); Out[n++] = (char)(0x80|(c&0x3f)); }
			else { Out[n++] = (char)(0xf0|(c>>18)); Out[n++] = (char)(0x80|((c>>12)&0x3f)); Out[n++] = (char)(0x80|((c>>6)&0x3f)); Out[n++] = (char)(0x80|(c&0x3f)); }
		}
		Out[n] = 0;
		return Out;
	}
	// An 8-bit string (RIFF INFO).
	const char* AStr( const FChunk& C )
	{
		int Len = 0;
		while( Len<(int)C.Size && C.Data[Len] ) Len++;
		return Lib.Arena.Str( (const char*)C.Data, Len );
	}

	// UNFO list: the name.
	const char* UnfoName( const FChunk& L )
	{
		FChunkIter It( L.Data, L.Size );
		FChunk C;
		while( It.Next(C) )
			if( C.Id==FOURCC('U','N','A','M') )
				return WStr( C );
		return 0;
	}

	bool ParseRef( const FChunk& L, FRef& Ref )
	{
		FChunkIter It( L.Data, L.Size );
		FChunk C;
		while( It.Next(C) )
		{
			if( C.Id==FOURCC('g','u','i','d') && C.Size>=16 ) { memcpy( Ref.Guid, C.Data, 16 ); Ref.HasGuid = true; }
			else if( C.Id==FOURCC('n','a','m','e') ) Ref.Name = WStr( C );
			else if( C.Id==FOURCC('f','i','l','e') ) Ref.File = WStr( C );
		}
		return true;
	}

	/*--- Waves -------------------------------------------------------------*/

	bool ParseWave( const FChunk& Form, const char* Alias )
	{
		FWaveObj& W = Lib.Waves.Add();
		W.Alias = Alias;
		bool bFmt = false, bData = false;
		uint32_t FactFrames = 0;
		FChunkIter It( Form.Data, Form.Size );
		FChunk C;
		while( It.Next(C) )
		{
			if( C.Id==FOURCC('g','u','i','d') && C.Size>=16 ) { memcpy( W.Guid, C.Data, 16 ); W.HasGuid = true; }
			else if( C.Id==FOURCC('f','m','t',' ') && C.Size>=16 )
			{
				W.Format = Rd16( C.Data );
				W.Channels = Rd16( C.Data+2 );
				W.Rate = Rd32( C.Data+4 );
				W.BlockAlign = Rd16( C.Data+12 );
				W.Bits = Rd16( C.Data+14 );
				if( W.Format==2 )
				{
					if( C.Size<22 )
						return Fail( "wave %s: MS ADPCM format chunk too short", Alias?Alias:"?" );
					W.SamplesPerBlock = Rd16( C.Data+18 );
					W.NumCoefs = Rd16( C.Data+20 );
					if( W.NumCoefs<1 || W.NumCoefs>MaxCoefs || 22u + 4u*W.NumCoefs > C.Size )
						return Fail( "wave %s: bad MS ADPCM coefficient table", Alias?Alias:"?" );
					for( int i=0; i<W.NumCoefs; i++ )
					{
						W.Coefs[i][0] = (int16_t)Rd16( C.Data + 22 + 4*i );
						W.Coefs[i][1] = (int16_t)Rd16( C.Data + 24 + 4*i );
					}
				}
				bFmt = true;
			}
			else if( C.Id==FOURCC('f','a','c','t') && C.Size>=4 ) FactFrames = Rd32( C.Data );
			else if( C.Id==FOURCC('d','a','t','a') ) { W.Data = C.Data; W.DataSize = C.Size; bData = true; }
			else if( IsList(C,FOURCC('I','N','F','O')) )
			{
				FChunkIter It2( C.Data, C.Size );
				FChunk D;
				while( It2.Next(D) )
					if( D.Id==FOURCC('I','N','A','M') && !W.Name )
						W.Name = AStr( D );
			}
			else if( IsList(C,FOURCC('U','N','F','O')) )
			{
				const char* N = UnfoName( C );
				if( N ) W.Name = N;
			}
			// (wavh: streaming flags and read-ahead; smpl/wsmp: no loops in our waves; wavu: unknown, private.)
		}
		const char* Name = Alias ? Alias : (W.Name ? W.Name : "?");
		if( !bFmt || !bData )
			return Fail( "wave %s: no format or no data", Name );
		if( W.Channels<1 || W.Channels>2 )
			return Fail( "wave %s: %s channels (only mono and stereo are played)", Name, W.Channels ? "more than two" : "zero" );
		if( W.Rate<1000 || W.Rate>192000 )
			return Fail( "wave %s: unusable sample rate", Name );
		if( W.Format==1 )
		{
			if( W.Bits!=16 && W.Bits!=8 )
				return Fail( "wave %s: PCM with %s bits per sample (only 8 and 16 are played)", Name, "other" );
			W.Frames = W.DataSize / (W.Channels * (W.Bits/8));
		}
		else if( W.Format==2 )
		{
			if( !W.BlockAlign || W.BlockAlign < 7*W.Channels || W.Bits!=4 )
				return Fail( "wave %s: bad MS ADPCM block layout", Name );
			int PerBlock = (W.BlockAlign - 7*W.Channels) * 2 / W.Channels + 2;
			if( W.SamplesPerBlock!=PerBlock )
				return Fail( "wave %s: MS ADPCM samples per block do not match the block size", Name );
			uint32_t Blocks = W.DataSize / W.BlockAlign;
			uint32_t Frames = Blocks * PerBlock;
			uint32_t Rest = W.DataSize % W.BlockAlign;
			if( Rest >= 7u*W.Channels )
				Frames += (Rest - 7*W.Channels) * 2 / W.Channels + 2;
			W.Frames = FactFrames && FactFrames<Frames ? FactFrames : Frames;
		}
		else
		{
			char T[16]; Format( T, sizeof(T), "%d", W.Format );
			return Fail( "wave %s: format tag %s (only PCM and MS ADPCM are played)", Name, T );
		}
		return true;
	}

	/*--- Tracks ------------------------------------------------------------*/

	// The track's data chunk: the first chunk after trkh/trkx (others of the same id follow in some files: the
	// marker tracks of Unreal II carry 18 identical MARK lists, read as one).
	bool ParseTrack( const FChunk& Form, FSegment& Seg )
	{
		const char* SegName = Seg.Alias ? Seg.Alias : (Seg.Name ? Seg.Name : "?");
		uint8_t Class[16];
		bool bHeader = false;
		uint32_t Config = 0x10;		// (no trkx: DMUS_TRACKCONFIG_DEFAULT includes play enabled)
		uint32_t CkId = 0, FccType = 0;
		FChunkIter It( Form.Data, Form.Size );
		FChunk C;
		while( It.Next(C) )
		{
			if( C.Id==FOURCC('t','r','k','h') && C.Size>=32 )
			{
				memcpy( Class, C.Data, 16 );
				CkId = Rd32( C.Data+24 );
				FccType = Rd32( C.Data+28 );
				bHeader = true;
			}
			else if( C.Id==FOURCC('t','r','k','x') && C.Size>=8 )
				Config = Rd32( C.Data );
		}
		if( !bHeader )
			return Fail( "segment %s: a track without a header", SegName );

		FChunkIter It2( Form.Data, Form.Size );
		while( It2.Next(C) )
		{
			if( C.Id==FOURCC('t','r','k','h') || C.Id==FOURCC('t','r','k','x') )
				continue;
			bool bMatch = CkId ? (C.Id==CkId && (!FccType || C.Type==FccType)) : (C.Type==FccType);
			if( !bMatch )
				continue;
			if( !memcmp( Class, G.TempoTrack, 16 ) )
			{
				if( C.Id!=FOURCC('t','e','t','r') || C.Size<4 )
					return Fail( "segment %s: bad tempo track", SegName );
				uint32_t ItemSize = Rd32( C.Data );
				if( ItemSize<16 )
					return Fail( "segment %s: bad tempo item size", SegName );
				for( uint32_t o=4; o+ItemSize<=C.Size; o+=ItemSize )
				{
					FTempo& T = Seg.Tempos.Add();
					T.Time = (int32_t)Rd32( C.Data+o );
					T.Bpm = RdDouble( C.Data+o+8 );		// (MUSIC_TIME, then the double at offset 8)
				}
			}
			else if( !memcmp( Class, G.TimeSigTrack, 16 ) )
			{
				FChunk Sig = C;
				if( IsList(C,FOURCC('T','I','M','S')) )
				{
					FChunkIter It3( C.Data, C.Size );
					bool bFound = false;
					while( It3.Next(Sig) )
						if( Sig.Id==FOURCC('t','i','m','s') ) { bFound = true; break; }
					if( !bFound )
						return true;		// (an empty list: Intro23_end has one; no time signature)
				}
				if( Sig.Id!=FOURCC('t','i','m','s') || Sig.Size<4 )
					return Fail( "segment %s: bad time signature track", SegName );
				uint32_t ItemSize = Rd32( Sig.Data );
				if( ItemSize<8 )
					return Fail( "segment %s: bad time signature item size", SegName );
				for( uint32_t o=4; o+ItemSize<=Sig.Size; o+=ItemSize )
				{
					FTimeSig& T = Seg.TimeSigs.Add();
					T.Time = (int32_t)Rd32( Sig.Data+o );
					T.BeatsPerMeasure = Sig.Data[o+4];
					T.Beat = Sig.Data[o+5];
					T.GridsPerBeat = Rd16( Sig.Data+o+6 );
				}
			}
			else if( !memcmp( Class, G.MarkerTrack, 16 ) )
			{
				if( !IsList(C,FOURCC('M','A','R','K')) )
					return Fail( "segment %s: bad marker track", SegName );
				FChunkIter It3( C.Data, C.Size );
				FChunk M;
				while( It3.Next(M) )
				{
					bool bPlay = M.Id==FOURCC('p','l','a','y');
					if( (!bPlay && M.Id!=FOURCC('v','a','l','s')) || M.Size<4 )
						continue;
					uint32_t ItemSize = Rd32( M.Data );
					if( ItemSize<4 )
						return Fail( "segment %s: bad marker item size", SegName );
					for( uint32_t o=4; o+ItemSize<=M.Size; o+=ItemSize )
					{
						int32_t T = (int32_t)Rd32( M.Data+o );
						TPod<int32_t>& List = bPlay ? Seg.Markers : Seg.ValidStarts;
						bool bHave = false;
						for( int k=0; k<List.Num; k++ ) if( List[k]==T ) bHave = true;
						if( !bHave ) List.Add() = T;
					}
				}
			}
			else if( !memcmp( Class, G.LyricsTrack, 16 ) )
			{
				if( !IsList(C,FOURCC('l','y','r','t')) )
					return Fail( "segment %s: bad lyrics track", SegName );
				FChunkIter It3( C.Data, C.Size );
				FChunk L;
				while( It3.Next(L) )
				{
					if( !IsList(L,FOURCC('l','y','r','l')) )
						continue;
					FChunkIter It4( L.Data, L.Size );
					FChunk E;
					while( It4.Next(E) )
					{
						if( !IsList(E,FOURCC('l','y','r','e')) )
							continue;
						FLyric Ly; memset( &Ly, 0, sizeof(Ly) );
						bool bHead = false;
						FChunkIter It5( E.Data, E.Size );
						FChunk D;
						while( It5.Next(D) )
						{
							if( D.Id==FOURCC('l','y','r','h') && D.Size>=16 )
							{
								Ly.TimingFlags = Rd32( D.Data+4 );
								Ly.Logical = (int32_t)Rd32( D.Data+8 );
								Ly.Time = (int32_t)Rd32( D.Data+12 );
								bHead = true;
							}
							else if( D.Id==FOURCC('l','y','r','n') )
								Ly.Text = WStr( D );
						}
						if( !bHead || !Ly.Text )
							return Fail( "segment %s: a lyric without header or text", SegName );
						Seg.Lyrics.Add() = Ly;
					}
				}
			}
			else if( !memcmp( Class, G.ScriptTrack, 16 ) )
			{
				if( !IsList(C,FOURCC('s','c','r','t')) )
					return Fail( "segment %s: bad script track", SegName );
				FChunkIter It3( C.Data, C.Size );
				FChunk L;
				while( It3.Next(L) )
				{
					if( !IsList(L,FOURCC('s','c','r','l')) )
						continue;
					FChunkIter It4( L.Data, L.Size );
					FChunk E;
					while( It4.Next(E) )
					{
						if( !IsList(E,FOURCC('s','c','r','e')) )
							continue;
						FScriptEvent Ev; memset( &Ev, 0, sizeof(Ev) );
						bool bHead = false, bRef = false;
						FChunkIter It5( E.Data, E.Size );
						FChunk D;
						while( It5.Next(D) )
						{
							if( D.Id==FOURCC('s','c','r','h') && D.Size>=12 )
							{
								Ev.Flags = Rd32( D.Data );
								Ev.Logical = (int32_t)Rd32( D.Data+4 );
								Ev.Time = (int32_t)Rd32( D.Data+8 );
								bHead = true;
							}
							else if( IsList(D,FOURCC('D','M','R','F')) )
								bRef = ParseRef( D, Ev.Script );
							else if( D.Id==FOURCC('s','c','r','n') )
								Ev.Routine = WStr( D );
						}
						if( !bHead || !bRef || !Ev.Routine )
							return Fail( "segment %s: a script event without header, script or routine", SegName );
						Seg.ScriptEvents.Add() = Ev;
					}
				}
			}
			else if( !memcmp( Class, G.WaveTrack, 16 ) )
			{
				if( !IsList(C,FOURCC('w','a','v','t')) )
					return Fail( "segment %s: bad wave track", SegName );
				FWaveTrack& T = Seg.WaveTracks.Add();
				T.Config = Config;
				T.ClockTime = (Config & 0x40)!=0;		// DMUS_TRACKCONFIG_PLAY_CLOCKTIME
				TPod<FWavePart> Parts; Parts.Init();
				FChunkIter It3( C.Data, C.Size );
				FChunk P;
				while( It3.Next(P) )
				{
					if( P.Id==FOURCC('w','a','t','h') && P.Size>=8 )
					{
						T.Volume = (int32_t)Rd32( P.Data );
						T.Flags = Rd32( P.Data+4 );
						if( T.Flags & 1 )
						{
							Parts.Free();
							return Fail( "segment %s: a wave track that takes its variations from a pattern track (not played)", SegName );
						}
					}
					else if( IsList(P,FOURCC('w','a','v','p')) )
					{
						FWavePart& Part = Parts.Add();
						TPod<FWaveItem> Items; Items.Init();
						FChunkIter It4( P.Data, P.Size );
						FChunk H;
						while( It4.Next(H) )
						{
							if( H.Id==FOURCC('w','a','p','h') && H.Size>=24 )
							{
								Part.Volume = (int32_t)Rd32( H.Data );
								Part.Variations = Rd32( H.Data+4 );
								Part.PChannel = Rd32( H.Data+8 );
								Part.LockToPart = Rd32( H.Data+12 );
								Part.Flags = Rd32( H.Data+16 );
								Part.Index = Rd32( H.Data+20 );
							}
							else if( IsList(H,FOURCC('w','a','v','i')) )
							{
								FChunkIter It5( H.Data, H.Size );
								FChunk WL;
								while( It5.Next(WL) )
								{
									if( !IsList(WL,FOURCC('w','a','v','e')) )
										continue;
									FWaveItem& Item = Items.Add();
									Item.Wave = -1;
									FChunkIter It6( WL.Data, WL.Size );
									FChunk D;
									bool bHead = false;
									while( It6.Next(D) )
									{
										if( D.Id==FOURCC('w','a','i','h') && D.Size>=64 )
										{
											// (MSVC layout: the REFERENCE_TIMEs are 8-aligned, after 4 bytes of padding.)
											Item.Volume = (int32_t)Rd32( D.Data );
											Item.Pitch = (int32_t)Rd32( D.Data+4 );
											Item.Variations = Rd32( D.Data+8 );
											Item.Time = Rd64( D.Data+16 );
											Item.StartOffset = Rd64( D.Data+24 );
											Item.Duration = Rd64( D.Data+40 );
											Item.LogicalTime = (int32_t)Rd32( D.Data+48 );
											Item.LoopStart = Rd32( D.Data+52 );
											Item.LoopEnd = Rd32( D.Data+56 );
											Item.Flags = Rd32( D.Data+60 );
											bHead = true;
										}
										else if( IsList(D,FOURCC('D','M','R','F')) )
											Item.HasRef = ParseRef( D, Item.Ref );
									}
									if( !bHead )
									{
										Items.Free(); Parts.Free();
										return Fail( "segment %s: a wave item without header", SegName );
									}
								}
							}
						}
						Part.NumItems = Items.Num;
						Part.Items = Lib.Arena.New<FWaveItem>( Items.Num );
						if( Items.Num ) memcpy( Part.Items, Items.Data, sizeof(FWaveItem)*Items.Num );
						Items.Free();
					}
				}
				T.NumParts = Parts.Num;
				T.Parts = Lib.Arena.New<FWavePart>( Parts.Num );
				if( Parts.Num ) memcpy( T.Parts, Parts.Data, sizeof(FWavePart)*Parts.Num );
				Parts.Free();
			}
			else
			{
				char Text[64], Fcc[8];
				GuidText( Class, Text, sizeof(Text) );
				FourccText( CkId ? CkId : FccType, Fcc );
				char Both[96]; Format( Both, sizeof(Both), "%s, data '%s'", Text, Fcc );
				return Fail( "segment %s: a track of class %s, which the player does not play", SegName, Both );
			}
			return true;	// (the first matching chunk only, merged MARK lists aside)
		}
		char Fcc[8]; FourccText( CkId ? CkId : FccType, Fcc );
		return Fail( "segment %s: a track without its data chunk '%s'", SegName, Fcc );
	}

	/*--- Segments ----------------------------------------------------------*/

	bool ParseSegment( const FChunk& Form, const char* Alias )
	{
		int Index = Lib.Segments.Num;
		{
			FSegment& S = Lib.Segments.Add();
			S.Alias = Alias;
			S.Tempos.Init(); S.TimeSigs.Init(); S.Markers.Init(); S.ValidStarts.Init();
			S.WaveTracks.Init(); S.Lyrics.Init(); S.ScriptEvents.Init();
		}
		bool bHeader = false;
		FChunkIter It( Form.Data, Form.Size );
		FChunk C;
		while( It.Next(C) )
		{
			FSegment& S = Lib.Segments[Index];
			if( C.Id==FOURCC('s','e','g','h') && C.Size>=24 )
			{
				S.Repeats = Rd32( C.Data );
				S.Length = (int32_t)Rd32( C.Data+4 );
				S.PlayStart = (int32_t)Rd32( C.Data+8 );
				S.LoopStart = (int32_t)Rd32( C.Data+12 );
				S.LoopEnd = (int32_t)Rd32( C.Data+16 );
				S.Resolution = Rd32( C.Data+20 );
				if( C.Size>=40 )
				{
					S.RtLength = Rd64( C.Data+24 );
					S.HeaderFlags = Rd32( C.Data+32 );
				}
				bHeader = true;
			}
			else if( C.Id==FOURCC('g','u','i','d') && C.Size>=16 ) { memcpy( S.Guid, C.Data, 16 ); S.HasGuid = true; }
			else if( IsList(C,FOURCC('U','N','F','O')) ) S.Name = UnfoName( C );
			else if( IsRiff(C,FOURCC('D','M','C','N')) )
			{
				if( !ParseContainer( C ) )
					return false;
			}
			else if( IsList(C,FOURCC('t','r','k','l')) )
			{
				FChunkIter It2( C.Data, C.Size );
				FChunk T;
				while( It2.Next(T) )
				{
					if( !IsRiff(T,FOURCC('D','M','T','K')) )
						continue;
					if( !ParseTrack( T, Lib.Segments[Index] ) )
						return false;
				}
			}
		}
		FSegment& S = Lib.Segments[Index];
		const char* Name = S.Alias ? S.Alias : (S.Name ? S.Name : "?");
		if( !bHeader )
			return Fail( "segment %s: no header", Name );
		return FinishSegment( S, Name );
	}

	static void SortInts( TPod<int32_t>& A )
	{
		for( int i=1; i<A.Num; i++ )
			for( int j=i; j>0 && A[j-1]>A[j]; j-- ) { int32_t t=A[j]; A[j]=A[j-1]; A[j-1]=t; }
	}

	bool FinishSegment( FSegment& S, const char* Name )
	{
		// Events in time order (a stable insertion sort: the files are almost sorted already).
		for( int i=1; i<S.Lyrics.Num; i++ )
			for( int j=i; j>0 && S.Lyrics[j-1].Time>S.Lyrics[j].Time; j-- ) { FLyric t=S.Lyrics[j]; S.Lyrics[j]=S.Lyrics[j-1]; S.Lyrics[j-1]=t; }
		for( int i=1; i<S.ScriptEvents.Num; i++ )
			for( int j=i; j>0 && S.ScriptEvents[j-1].Time>S.ScriptEvents[j].Time; j-- ) { FScriptEvent t=S.ScriptEvents[j]; S.ScriptEvents[j]=S.ScriptEvents[j-1]; S.ScriptEvents[j-1]=t; }
		SortInts( S.Markers );
		SortInts( S.ValidStarts );
		if( S.Tempos.Num>1 || (S.Tempos.Num==1 && S.Tempos[0].Time!=0) )
			return Fail( "segment %s: tempo changes inside a segment are not played", Name );
		for( int i=0; i<S.TimeSigs.Num; i++ )
			if( S.TimeSigs[i].Time!=0 || S.TimeSigs.Num>1 )
				return Fail( "segment %s: time signature changes inside a segment are not played", Name );
		S.Bpm = S.Tempos.Num ? S.Tempos[0].Bpm : 0.0;
		if( S.Tempos.Num && !(S.Bpm>0.0 && S.Bpm<10000.0) )
			return Fail( "segment %s: a tempo out of range", Name );

		// The length: in reference time (100 ns units) when the header says so (DMUS_SEGIOF_REFLENGTH), as ticks
		// at the segment's tempo.
		S.EffLength = S.Length;
		if( (S.HeaderFlags & 1) && S.RtLength>0 && S.Bpm>0.0 )
			S.EffLength = (int32_t)floor( (double)S.RtLength * S.Bpm * PPQ / 600000000.0 + 0.5 );
		S.EffRepeats = S.Repeats;
		S.EffLoopStart = S.LoopStart;
		S.EffLoopEnd = S.LoopEnd ? S.LoopEnd : S.EffLength;
		if( S.EffLoopEnd > S.EffLength ) S.EffLoopEnd = S.EffLength;
		if( S.EffLoopEnd <= S.EffLoopStart )
			S.EffRepeats = 0;
		if( S.PlayStart<0 || S.PlayStart>S.EffLength || (S.EffRepeats && S.PlayStart>=S.EffLoopEnd) )
			return Fail( "segment %s: a play start outside the segment", Name );
		return true;
	}

	/*--- Scripts -----------------------------------------------------------*/

	bool ParseScript( const FChunk& Form, const char* Alias )
	{
		FScriptObj Sc; memset( &Sc, 0, sizeof(Sc) );
		Sc.Alias = Alias;
		FChunkIter It( Form.Data, Form.Size );
		FChunk C;
		while( It.Next(C) )
		{
			if( C.Id==FOURCC('s','c','h','d') && C.Size>=4 ) Sc.HeaderFlags = Rd32( C.Data );
			else if( C.Id==FOURCC('g','u','i','d') && C.Size>=16 ) { memcpy( Sc.Guid, C.Data, 16 ); Sc.HasGuid = true; }
			else if( IsList(C,FOURCC('U','N','F','O')) ) Sc.Name = UnfoName( C );
			else if( C.Id==FOURCC('s','c','l','a') ) Sc.Language = WStr( C );
			else if( C.Id==FOURCC('s','c','s','r') ) Sc.Source = WStr( C );
			else if( IsRiff(C,FOURCC('D','M','C','N')) )
			{
				if( !ParseContainer( C ) )
					return false;
			}
			else if( IsList(C,FOURCC('D','M','R','F')) )
				return Fail( "script %s: its content is a reference to another file (only embedded content is played)", Alias?Alias:"?" );
		}
		const char* Name = Alias ? Alias : (Sc.Name ? Sc.Name : "?");
		if( !Sc.Source )
			return Fail( "script %s: no source", Name );
		// (Angels, Body and Sulferon name VBScript, the full Windows engine, but use the same subset.)
		if( Sc.Language && !StrIEq( Sc.Language, "AudioVBScript" ) && !StrIEq( Sc.Language, "VBScript" ) )
			return Fail( "script %s: language %s (only AudioVBScript and VBScript are run)", Name, Sc.Language );
		Lib.Scripts.Add() = Sc;
		return true;
	}

	/*--- Containers --------------------------------------------------------*/

	bool ParseObject( const FChunk& Data, const uint8_t* Class, const char* Alias )
	{
		if( IsRiff(Data,FOURCC('D','M','S','C')) ) return ParseScript( Data, Alias );
		if( IsRiff(Data,FOURCC('D','M','S','G')) ) return ParseSegment( Data, Alias );
		if( IsRiff(Data,FOURCC('W','A','V','E')) ) return ParseWave( Data, Alias );
		if( IsRiff(Data,FOURCC('D','M','C','N')) ) return ParseContainer( Data );
		if( IsList(Data,FOURCC('D','M','R','F')) )
			return Fail( "object %s: a reference to another file (only embedded objects are played)", Alias?Alias:"?" );
		char Text[64], Fcc[8];
		GuidText( Class, Text, sizeof(Text) );
		FourccText( Data.Type ? Data.Type : Data.Id, Fcc );
		char Both[96]; Format( Both, sizeof(Both), "%s ('%s')", Text, Fcc );
		return Fail( "object %s: class %s, which the player does not play", Alias?Alias:"?", Both );
	}

	bool ParseContainer( const FChunk& Form )
	{
		FChunkIter It( Form.Data, Form.Size );
		FChunk C;
		while( It.Next(C) )
		{
			if( !IsList(C,FOURCC('c','o','s','l')) )
				continue;
			FChunkIter It2( C.Data, C.Size );
			FChunk L;
			while( It2.Next(L) )
			{
				if( !IsList(L,FOURCC('c','o','b','l')) )
					continue;
				const char* Alias = 0;
				uint8_t Class[16]; memset( Class, 0, 16 );
				uint32_t CkId = 0, FccType = 0;
				bool bHeader = false;
				FChunkIter It3( L.Data, L.Size );
				FChunk D;
				while( It3.Next(D) )
				{
					if( D.Id==FOURCC('c','o','b','a') ) Alias = WStr( D );
					else if( D.Id==FOURCC('c','o','b','h') && D.Size>=28 )
					{
						memcpy( Class, D.Data, 16 );
						CkId = Rd32( D.Data+20 );
						FccType = Rd32( D.Data+24 );
						bHeader = true;
					}
				}
				if( !bHeader )
					return Fail( "container: an object without a header%s%s", Alias?" ":"", Alias?Alias:"" );
				FChunkIter It4( L.Data, L.Size );
				bool bDone = false;
				while( It4.Next(D) )
				{
					if( D.Id==FOURCC('c','o','b','a') || D.Id==FOURCC('c','o','b','h') )
						continue;
					if( D.Id!=CkId && !(D.Id==FOURCC('L','I','S','T') && D.Type==FOURCC('D','M','R','F')) )
						continue;
					if( FccType && D.Type!=FccType && D.Type!=FOURCC('D','M','R','F') )
						continue;
					if( !ParseObject( D, Class, Alias ) )
						return false;
					bDone = true;
					break;
				}
				if( !bDone )
					return Fail( "container: object %s has no data", Alias?Alias:"?" );
			}
		}
		if( It.bBad )
			return Fail( "container: truncated" );
		return true;
	}

	bool ParseFile( const uint8_t* Data, size_t Size )
	{
		if( Size<12 || Size>0x7fffffff )
			return Fail( "not a RIFF file" );
		FChunkIter It( Data, (uint32_t)Size );
		FChunk C;
		if( !It.Next(C) || C.Id!=FOURCC('R','I','F','F') )
			return Fail( "not a RIFF file" );
		uint8_t None[16]; memset( None, 0, 16 );
		return ParseObject( C, None, 0 );
	}

	// Wave items name their wave by a reference: GUID first, then name or file name against aliases and names.
	bool ResolveWaves()
	{
		for( int s=0; s<Lib.Segments.Num; s++ )
		{
			FSegment& S = Lib.Segments[s];
			for( int t=0; t<S.WaveTracks.Num; t++ )
				for( int p=0; p<S.WaveTracks[t].NumParts; p++ )
				{
					FWavePart& Part = S.WaveTracks[t].Parts[p];
					for( int i=0; i<Part.NumItems; i++ )
					{
						FWaveItem& Item = Part.Items[i];
						if( !Item.HasRef )
							continue;		// (an empty variation)
						for( int w=0; w<Lib.Waves.Num && Item.Wave<0; w++ )
							if( Item.Ref.HasGuid && Lib.Waves[w].HasGuid && !memcmp( Item.Ref.Guid, Lib.Waves[w].Guid, 16 ) )
								Item.Wave = w;
						for( int w=0; w<Lib.Waves.Num && Item.Wave<0; w++ )
						{
							const FWaveObj& W = Lib.Waves[w];
							if( Item.Ref.Name && (StrIEq( Item.Ref.Name, W.Alias ) || StrIEq( Item.Ref.Name, W.Name )) )
								Item.Wave = w;
						}
						if( Item.Wave<0 )
						{
							const char* SegName = S.Alias ? S.Alias : (S.Name ? S.Name : "?");
							return Fail( "segment %s: wave %s is not in the container", SegName,
								Item.Ref.Name ? Item.Ref.Name : (Item.Ref.File ? Item.Ref.File : "?") );
						}
					}
				}
		}
		return true;
	}
};

bool LoadLibrary( FLibrary& Lib, const uint8_t* Data, size_t Size, char* Error, int ErrorSize )
{
	FParser P( Lib, Error, ErrorSize );
	if( !P.ParseFile( Data, Size ) )
		return false;
	return P.ResolveWaves();
}

}
