//=============================================================================
// Legend.h: Legend-specific package header
//=============================================================================

#ifndef _INC_Legend
#define _INC_Legend

#ifndef LEGEND_API
	#define LEGEND_API DLL_IMPORT
#endif

/*-----------------------------------------------------------------------------
	Dependencies.
-----------------------------------------------------------------------------*/

#include "Core.h"
#include "Engine.h"

/*-----------------------------------------------------------------------------
	Debugging.
-----------------------------------------------------------------------------*/

//#define NOTE(func) func
#define NOTE(func)
#define NOTE0(func)
#define NOTE1(func) func

/*----------------------------------------------------------------------------
	API.
----------------------------------------------------------------------------*/

#if U2_RETAIL
// The retail game's Legend package: other classes than XMP's, rewritten from the stock DLL. The class header is the
// retail exporter's; the render iterators are "noexport" and declared by hand (Retail/LegendRenderIterators.h).
#include "Retail/LegendClasses.h"
#include "Retail/LegendRenderIterators.h"
#else
#include "LegendClasses.h"
#endif

#endif //_INC_Legend

//-----------------------------------------------------------------------------
//	end of Legend.h
//-----------------------------------------------------------------------------
