/*
	U2Music: the Microsoft ADPCM decoder (WAVE_FORMAT_ADPCM, format tag 2).
	Copyright (c) 2026 The Unreal II port contributors. MIT license (LICENSE).

	A block starts with, per channel, a predictor index (byte), a delta (16 bits), the second sample and the
	first sample (16 bits each; the first sample is the older one and is output first). Then 4-bit codes follow,
	high nibble first, alternating channels in a stereo block. Each code predicts
	(s1*coef1 + s2*coef2) / 256 (integer division, rounding toward zero), adds the signed code times delta,
	clamps to 16 bits, and adapts delta by a table (at least 16). This is the decode of Microsoft's ACM codec,
	which ffmpeg's adpcm_ms matches bit for bit.
*/

#include "U2MusicPrivate.h"

namespace u2music
{

static const int AdaptationTable[16] = { 230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230 };

struct FMsAdpcmChannel
{
	int Coef1, Coef2, Delta, Sample1, Sample2;

	inline int Expand( int Nibble )
	{
		int Predict = (Sample1 * Coef1 + Sample2 * Coef2) / 256;
		int Signed = Nibble & 8 ? Nibble - 16 : Nibble;
		int Sample = Predict + Signed * Delta;
		if( Sample < -32768 ) Sample = -32768;
		else if( Sample > 32767 ) Sample = 32767;
		Sample2 = Sample1;
		Sample1 = Sample;
		Delta = (AdaptationTable[Nibble] * Delta) >> 8;
		if( Delta < 16 ) Delta = 16;
		return Sample;
	}
};

int DecodeMsAdpcmBlock( const uint8_t* Block, int BlockBytes, int Channels, const int16_t (*Coefs)[2], int NumCoefs,
	int16_t* Out, int MaxFrames )
{
	if( Channels<1 || Channels>2 || BlockBytes < 7*Channels || MaxFrames<=0 )
		return 0;
	FMsAdpcmChannel Ch[2];
	const uint8_t* P = Block;
	for( int c=0; c<Channels; c++ )
	{
		int Predictor = *P++;
		if( Predictor >= NumCoefs )
			Predictor = 0;		// (a damaged block: DirectSound's decoder clamps the index the same way)
		Ch[c].Coef1 = Coefs[Predictor][0];
		Ch[c].Coef2 = Coefs[Predictor][1];
	}
	for( int c=0; c<Channels; c++ ) { Ch[c].Delta = (int16_t)(P[0] | (P[1]<<8)); P += 2; }
	for( int c=0; c<Channels; c++ ) { Ch[c].Sample1 = (int16_t)(P[0] | (P[1]<<8)); P += 2; }
	for( int c=0; c<Channels; c++ ) { Ch[c].Sample2 = (int16_t)(P[0] | (P[1]<<8)); P += 2; }

	int Frames = 0;
	// The two header samples: the older (Sample2) first.
	for( int c=0; c<Channels; c++ ) Out[c] = (int16_t)Ch[c].Sample2;
	if( ++Frames >= MaxFrames ) return Frames;
	for( int c=0; c<Channels; c++ ) Out[Channels + c] = (int16_t)Ch[c].Sample1;
	if( ++Frames >= MaxFrames ) return Frames;

	const uint8_t* End = Block + BlockBytes;
	int16_t* O = Out + 2*Channels;
	if( Channels==2 )
	{
		for( ; P<End && Frames<MaxFrames; P++ )
		{
			*O++ = (int16_t)Ch[0].Expand( *P >> 4 );
			*O++ = (int16_t)Ch[1].Expand( *P & 15 );
			Frames++;
		}
	}
	else
	{
		for( ; P<End && Frames<MaxFrames; P++ )
		{
			*O++ = (int16_t)Ch[0].Expand( *P >> 4 );
			if( ++Frames >= MaxFrames ) break;
			*O++ = (int16_t)Ch[0].Expand( *P & 15 );
			Frames++;
		}
	}
	return Frames;
}

}
