/*============================================================================
	KDynStep.cpp (the retail Unreal II)

	XMP's own stepping of the Karma world (partitions, safe time). The retail Engine.dll has none of it: its
	KTickLevelKarma (KarmaSupport.cpp) steps the world with the library's MdtWorldStep.
============================================================================*/

#include "EnginePrivate.h"
