/*=============================================================================
 FStatAccumulator.cpp

 Helper class for accumulating stats so we can track the running average, min
 and max for stats. (As in the stock retail Engine.dll, 0x10350830 to
 0x10350960: the plain readers do not test for an empty accumulator, the
 "Safe" ones do.)
=============================================================================*/

#include "EnginePrivate.h"
#include "FStatAccumulator.h"

FStatAccumulator::FStatAccumulator()
{
	MinStat = FLT_MAX;
	MaxStat = FLT_MIN;
	Total = 0.0;
	NumStats = 0;
}

FStatAccumulator::~FStatAccumulator()
{
}

FLOAT FStatAccumulator::AddStat( FLOAT Val )
{
	FLOAT NewTotal = (FLOAT)Total + Val;	// (the stock code adds as floats)
	NumStats++;
	Total = NewTotal;

	if( Val > MaxStat )
		MaxStat = Val;
	if( Val < MinStat )
		MinStat = Val;

	return NewTotal / (FLOAT)NumStats;
}

FLOAT FStatAccumulator::GetStatsAvg() const
{
	return (FLOAT)Total / (FLOAT)NumStats;
}

FLOAT FStatAccumulator::GetStatsAvgSafe() const
{
	if( NumStats == 0 )
		return 0.0f;
	return (FLOAT)Total / (FLOAT)NumStats;
}

FLOAT FStatAccumulator::GetStatsMin() const
{
	return MinStat;
}

FLOAT FStatAccumulator::GetStatsMinSafe() const
{
	if( NumStats == 0 )
		return 0.0f;
	return MinStat;
}

FLOAT FStatAccumulator::GetStatsMax() const
{
	return MaxStat;
}

FLOAT FStatAccumulator::GetStatsMaxSafe() const
{
	if( NumStats == 0 )
		return 0.0f;
	return MaxStat;
}

void FStatAccumulator::ClearStats()
{
	MinStat = FLT_MAX;
	MaxStat = FLT_MIN;
	Total = 0.0;
	NumStats = 0;
}

// end of FStatAccumulator.cpp
