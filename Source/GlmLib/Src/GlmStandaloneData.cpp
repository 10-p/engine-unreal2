/*=============================================================================
	GlmStandaloneData.cpp: the exported static members of Golem's classes
	that are objects (made by the stock DLL's static initialisers), for the
	standalone build (GLM_HYBRID=0; in the hybrid build they are the stock
	DLL's). The class objects' pointers (sClass) need no constructor: they
	are zeroed variables of GlmToolStubsRuntime.cpp until a part defines them.

	Made before every other static initialiser (init_seg lib), as the stock
	made them among its first: the classes' registrations at load
	(GlmStandalone.cpp) may use them.
=============================================================================*/

#include "GlmLib.h"

#if !GLM_HYBRID

#pragma init_seg(lib)

namespace GLM
{

// The pool of free reference pointer links: an empty list. (Stock 0x1029a960, made by 0x10215ad0 with the
// constructor 0x10070090.)
CRefPtrLink CRefPtr::sFreeList;

// The share list head of scripts objects that share nothing. (Stock 0x102b6608, made by 0x10216c40 with
// CShareLink( 0 ), 0x10093c50.)
RGemScriptsBase::CShareLink RGemScriptsBase::sShareDummy( 0 );

// The editor's categories of ability classes: none at load. (Stock 0x102b6c9c, made by 0x10216e30 with the
// array's count constructor 0x100f0890 and 0.)
TDatArray<AClass::SCategory> AClass::sCategories;

} // namespace GLM

#endif

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
