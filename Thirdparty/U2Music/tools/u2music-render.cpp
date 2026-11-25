/*
	u2music-render: plays routines of a DirectMusic container's script with U2Music and writes the mix and the
	event timeline.
	Copyright (c) 2026 The Unreal II port contributors. MIT license (LICENSE).

	u2music-render <container.con> <routine>[@<seconds>]... [--seconds N] [--out file.wav] [--events file.txt]
	               [--script Name] [--latency seconds] [--seed N] [--var Name]... [--rate Hz]

	Routines without a time are called at 0. The timeline's lines are "<seconds> <ticks> <kind> <text>", seconds
	after the first call and performance ticks since then, the format of the DirectMusic reference program
	(tools/dmref), so the two compare line by line.
*/

#include "u2music/u2music.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace u2music;

static void PutLe( FILE* F, uint32_t V, int Bytes ) { for( int i=0; i<Bytes; i++ ) fputc( (V >> (8*i)) & 255, F ); }

int main( int argc, char** argv )
{
	const char* Container = 0;
	const char* ScriptName = 0;
	const char* OutPath = 0;
	const char* EventsPath = 0;
	double Seconds = 60.0, Latency = 0.0;
	int Rate = 44100;
	uint32_t Seed = 0;
	bool bSeed = false;
	const char* Calls[64]; double CallAt[64]; int NumCalls = 0;
	const char* Vars[16]; int NumVars = 0;
	for( int i=1; i<argc; i++ )
	{
		if( !strcmp( argv[i], "--seconds" ) && i+1<argc ) Seconds = atof( argv[++i] );
		else if( !strcmp( argv[i], "--out" ) && i+1<argc ) OutPath = argv[++i];
		else if( !strcmp( argv[i], "--events" ) && i+1<argc ) EventsPath = argv[++i];
		else if( !strcmp( argv[i], "--script" ) && i+1<argc ) ScriptName = argv[++i];
		else if( !strcmp( argv[i], "--latency" ) && i+1<argc ) Latency = atof( argv[++i] );
		else if( !strcmp( argv[i], "--seed" ) && i+1<argc ) { Seed = (uint32_t)strtoul( argv[++i], 0, 0 ); bSeed = true; }
		else if( !strcmp( argv[i], "--rate" ) && i+1<argc ) Rate = atoi( argv[++i] );
		else if( !strcmp( argv[i], "--var" ) && i+1<argc && NumVars<16 ) Vars[NumVars++] = argv[++i];
		else if( argv[i][0]=='-' && argv[i][1]=='-' ) { fprintf( stderr, "u2music-render: unknown option %s\n", argv[i] ); return 2; }
		else if( !Container ) Container = argv[i];
		else if( NumCalls<64 )
		{
			char* Copy = strdup( argv[i] );
			char* At = strchr( Copy, '@' );
			CallAt[NumCalls] = 0.0;
			if( At ) { *At = 0; CallAt[NumCalls] = atof( At+1 ); }
			Calls[NumCalls++] = Copy;
		}
	}
	if( !Container || !NumCalls )
	{
		fprintf( stderr, "usage: u2music-render <container.con> <routine>[@<seconds>]... [--seconds N] [--out file.wav]\n"
			"       [--events file.txt] [--script Name] [--latency seconds] [--seed N] [--var Name]... [--rate Hz]\n" );
		return 2;
	}
	for( int i=1; i<NumCalls; i++ )
		for( int j=i; j>0 && CallAt[j-1]>CallAt[j]; j-- )
		{
			double t = CallAt[j]; CallAt[j] = CallAt[j-1]; CallAt[j-1] = t;
			const char* c = Calls[j]; Calls[j] = Calls[j-1]; Calls[j-1] = c;
		}

	FILE* In = fopen( Container, "rb" );
	if( !In ) { fprintf( stderr, "u2music-render: cannot open %s\n", Container ); return 1; }
	fseek( In, 0, SEEK_END );
	long Size = ftell( In );
	fseek( In, 0, SEEK_SET );
	void* Data = malloc( Size );
	if( fread( Data, 1, Size, In )!=(size_t)Size ) { fprintf( stderr, "u2music-render: cannot read %s\n", Container ); return 1; }
	fclose( In );

	FPlayer Player( Rate );
	if( bSeed ) Player.SetSeed( Seed );
	Player.SetQueueLatency( (int)(Latency * Rate + 0.5) );
	if( !Player.Load( Data, Size, ScriptName ) )
	{
		fprintf( stderr, "u2music-render: %s: %s\n", Container, Player.Error() );
		return 1;
	}
	free( Data );
	if( Player.Warning()[0] )
		fprintf( stderr, "u2music-render: warning: %s\n", Player.Warning() );

	FILE* Wav = 0;
	if( OutPath )
	{
		Wav = fopen( OutPath, "wb" );
		if( !Wav ) { fprintf( stderr, "u2music-render: cannot write %s\n", OutPath ); return 1; }
		fwrite( "RIFF\0\0\0\0WAVEfmt ", 1, 16, Wav );
		PutLe( Wav, 16, 4 ); PutLe( Wav, 1, 2 ); PutLe( Wav, 2, 2 ); PutLe( Wav, Rate, 4 ); PutLe( Wav, Rate*4, 4 );
		PutLe( Wav, 4, 2 ); PutLe( Wav, 16, 2 );
		fwrite( "data\0\0\0\0", 1, 8, Wav );
	}
	FILE* Ev = EventsPath ? fopen( EventsPath, "w" ) : 0;
	if( EventsPath && !Ev ) { fprintf( stderr, "u2music-render: cannot write %s\n", EventsPath ); return 1; }
	for( int r=0; Ev && r<Player.NumRoutines(); r++ )
		fprintf( Ev, "%10.4f %8ld %-12s %s\n", 0.0, 0L, "routine", Player.RoutineName( r ) );

	uint64_t FirstCall = (uint64_t)(CallAt[0] * Rate + 0.5);
	uint64_t EndFrame = FirstCall + (uint64_t)(Seconds * Rate + 0.5);
	double MusicZero = 0.0;
	bool bZero = false;
	int16_t Buffer[2048*2];
	int Next = 0, Errors = 0;
	int32_t Last[16]; bool bHave[16]; memset( bHave, 0, sizeof(bHave) );
	uint64_t DataBytes = 0;
	while( Player.Position() < EndFrame )
	{
		while( Next<NumCalls && Player.Position() >= (uint64_t)(CallAt[Next] * Rate + 0.5) )
		{
			if( !Player.CallRoutine( Calls[Next] ) )
			{
				fprintf( stderr, "u2music-render: %s\n", Player.Error() );
				Errors++;
			}
			Next++;
		}
		uint64_t Until = EndFrame;
		if( Next<NumCalls && (uint64_t)(CallAt[Next] * Rate + 0.5) < Until ) Until = (uint64_t)(CallAt[Next] * Rate + 0.5);
		int Frames = (int)(Until - Player.Position() < 2048 ? Until - Player.Position() : 2048);
		if( Frames<=0 ) Frames = 1;
		Player.Render16( Buffer, Frames );
		if( Wav ) { fwrite( Buffer, 4, Frames, Wav ); DataBytes += Frames*4; }
		FEvent E;
		while( Player.PopEvent( Player.Position(), E ) )
		{
			if( E.Kind==EV_Error ) { fprintf( stderr, "u2music-render: %s\n", E.Text ); Errors++; }
			if( !Ev ) continue;
			if( !bZero && E.Kind==EV_Call ) { MusicZero = E.MusicTime; bZero = true; }
			double S = ((double)E.Frame - (double)FirstCall) / Rate;
			fprintf( Ev, "%10.4f %8ld %-12s %s\n", S, (long)(E.MusicTime - MusicZero + (E.MusicTime>=MusicZero ? 0.5 : -0.5)), EventKindName( E.Kind ), E.Text );
		}
		for( int v=0; Ev && v<NumVars; v++ )
		{
			int32_t Value;
			if( Player.GetVariable( Vars[v], &Value ) && (!bHave[v] || Value!=Last[v]) )
			{
				fprintf( Ev, "%10.4f %8s %-12s %s=%d\n", ((double)Player.Position() - (double)FirstCall) / Rate, "-", "var", Vars[v], (int)Value );
				Last[v] = Value; bHave[v] = true;
			}
		}
	}
	if( Wav )
	{
		fseek( Wav, 4, SEEK_SET ); PutLe( Wav, (uint32_t)(36 + DataBytes), 4 );
		fseek( Wav, 40, SEEK_SET ); PutLe( Wav, (uint32_t)DataBytes, 4 );
		fclose( Wav );
	}
	if( Ev ) fclose( Ev );
	return Errors ? 3 : 0;
}
