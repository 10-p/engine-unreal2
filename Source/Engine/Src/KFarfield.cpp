/*============================================================================
	KFarfield.cpp (the retail Unreal II)

	XMP's own farfield (overlapping pairs of models). The retail Engine.dll has none of it: it uses the library's
	collision space (McdSpace), and McdBatchIntersectBucket/McdBatchIntersectEach of its own (stock 0x10358110,
	0x103583e0: not written yet, see KarmaSupport.cpp).
============================================================================*/

#include "EnginePrivate.h"
