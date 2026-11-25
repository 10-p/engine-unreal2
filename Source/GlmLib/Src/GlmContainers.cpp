/*=============================================================================
	GlmContainers.cpp: the out-of-line copies of the containers' functions
	(TDatArray, GlmCore.h) that the stock linker put in part 1's addresses
	for the arrays of other parts' classes, and the like: reference pointer
	copies and typed casts (part 1 of the rewrite). The functions are the
	template's; here they are only made and put in place, each at the
	stock address of its copy.

	Where the stock callers do not show an element's type and only its size
	matters (memory is moved, nothing constructed), the element is named by
	its size: TDatArray<unsigned long> is "an array of 4-byte elements".
=============================================================================*/

#include "GlmLib.h"

namespace GLM
{

/*-----------------------------------------------------------------------------
	Reference pointers and casts.
-----------------------------------------------------------------------------*/

// A second pointer to Other's object (its own link from the pool). (Stock 0x10071460, the export, and 0x10087a50, a
// copy of it the linker kept.)
CRefPtr::CRefPtr( const CRefPtr& Other )
{
	mLink = StaticPoolAlloc();
	Set( Other.mLink->mObject );
}
GLM_HOOK_SYM( 0x10071460, "??0CRefPtr@GLM@@QAE@ABV01@@Z" )
GLM_HOOK_SYM( 0x10087a50, "??0CRefPtr@GLM@@QAE@ABV01@@Z" )

// The library's cast (GlmCast, GlmGem.h): its out-of-line copies in part 1's addresses.
GLM_HOOK( 0x1008b180, GlmCast<RGemObjectDataClass> )
GLM_HOOK( 0x1008b1a0, GlmCast<RGemObject> )
GLM_HOOK( 0x1008b1c0, GlmCast<RGemObjectClass> )
GLM_HOOK( 0x1008b1e0, GlmCast<RGemFile> )
GLM_HOOK( 0x1008b200, GlmCast<RGemFolder> )

/*-----------------------------------------------------------------------------
	Arrays of the core's types in other parts' classes.
-----------------------------------------------------------------------------*/

// Reference pointers (RGemFile's objects).
template TDatArray<CRefPtr>::~TDatArray();
GLM_HOOK_SYM( 0x10089ed0, "??1?$TDatArray@VCRefPtr@GLM@@@GLM@@QAE@XZ" )
GLM_HOOK( 0x10088510, TDatArray<CRefPtr>::Remove )
GLM_HOOK( 0x10085f40, TDatArray<CRefPtr>::Shrink )

// Names (RGemFile's names, the data classes' name lists).
template TDatArray<CGemRefString>::~TDatArray();
GLM_HOOK_SYM( 0x1008ab90, "??1?$TDatArray@VCGemRefString@GLM@@@GLM@@QAE@XZ" )
GLM_HOOK( 0x1008a410, TDatArray<CGemRefString>::Remove )
GLM_HOOK( 0x10085ed0, TDatArray<CGemRefString>::Shrink )
GLM_HOOK( 0x100858e0, TDatArray<CGemRefString>::AddUninitialized )
GLM_HOOK( 0x10089dc0, TDatArray<CGemRefString>::operator= )

// Plug-in modules (PLG_Init's list, made by a static initialiser).
template TDatArray<void*>::TDatArray( GlmUnsignedLong );
GLM_HOOK_SYM( 0x10087960, "??0?$TDatArray@PAX@GLM@@QAE@K@Z" )

/*-----------------------------------------------------------------------------
	Arrays of part 2's types (GlmGem.h).
-----------------------------------------------------------------------------*/

// (The element sizes the stock copies below were made for.)
GLM_LAYOUT( sizeof(RGemObjectClass::SStdAttr)==0x14 && sizeof(RGemFile::SLink)==0x1c && sizeof(CGemRefString)==4 && sizeof(CRefPtr)==4 );

// RGemObjectClass's standard attributes.
template TDatArray<RGemObjectClass::SStdAttr>::TDatArray( GlmUnsignedLong );
template TDatArray<RGemObjectClass::SStdAttr>::~TDatArray();
GLM_HOOK_SYM( 0x10088ce0, "??0?$TDatArray@USStdAttr@RGemObjectClass@GLM@@@GLM@@QAE@K@Z" )
GLM_HOOK_SYM( 0x1008a790, "??1?$TDatArray@USStdAttr@RGemObjectClass@GLM@@@GLM@@QAE@XZ" )
GLM_HOOK( 0x10089fe0, TDatArray<RGemObjectClass::SStdAttr>::Remove )
GLM_HOOK( 0x10085da0, TDatArray<RGemObjectClass::SStdAttr>::Shrink )
GLM_HOOK( 0x10088f80, TDatArray<RGemObjectClass::SStdAttr>::Add )
GLM_HOOK( 0x10085790, TDatArray<RGemObjectClass::SStdAttr>::AddUninitialized )

// RGemFile's links (an element's destructor, 0x1008a0b0, is inline here).
template TDatArray<RGemFile::SLink>::~TDatArray();
GLM_HOOK_SYM( 0x1008b110, "??1?$TDatArray@USLink@RGemFile@GLM@@@GLM@@QAE@XZ" )
GLM_HOOK( 0x1008a540, TDatArray<RGemFile::SLink>::Remove )
GLM_HOOK( 0x10085fb0, TDatArray<RGemFile::SLink>::Shrink )
GLM_HOOK( 0x10085a40, TDatArray<RGemFile::SLink>::AddUninitialized )

// A link's places.
template TDatArray<GlmUnsignedLong*>::~TDatArray();
GLM_HOOK_SYM( 0x10088a20, "??1?$TDatArray@PAK@GLM@@QAE@XZ" )
GLM_HOOK( 0x10086180, TDatArray<unsigned long*>::Shrink )
GLM_HOOK( 0x10085e40, TDatArray<unsigned long*>::AddUninitialized )

// The workspace's event spies and loaded files.
template TDatArray<RGemWorkspaceFolder::IGemItemEventSpy*>::~TDatArray();
template TDatArray<RGemFile*>::~TDatArray();
GLM_HOOK_SYM( 0x10088830, "??1?$TDatArray@PAVIGemItemEventSpy@RGemWorkspaceFolder@GLM@@@GLM@@QAE@XZ" )
GLM_HOOK( 0x10086020, TDatArray<RGemWorkspaceFolder::IGemItemEventSpy*>::Shrink )
GLM_HOOK( 0x10085af0, TDatArray<RGemWorkspaceFolder::IGemItemEventSpy*>::AddUninitialized )
GLM_HOOK_SYM( 0x100888c0, "??1?$TDatArray@PAVRGemFile@GLM@@@GLM@@QAE@XZ" )
GLM_HOOK( 0x10086090, TDatArray<RGemFile*>::Shrink )

// The list and tree items (GlmCore.h) of part 2's classes: their exported copies.
template void TDatListItem<RGemObject::CFlushLink>::ListLinkAfter( RGemObject::CFlushLink* );
template void TDatTreeItem<RGemTreeItem>::TreeSetParent( RGemTreeItem*, bool );
GLM_HOOK_SYM( 0x10087670, "?ListLinkAfter@?$TDatListItem@VCFlushLink@RGemObject@GLM@@@GLM@@QAEXPAVCFlushLink@RGemObject@2@@Z" )
GLM_HOOK_SYM( 0x10088050, "?TreeSetParent@?$TDatTreeItem@VRGemTreeItem@GLM@@@GLM@@QAEXPAVRGemTreeItem@2@_N@Z" )

/*-----------------------------------------------------------------------------
	Arrays of 4-byte elements whose type the callers do not show (bone point
	data, the point abilities, part 2's unnamed helpers 0x100a5bb0 and
	0x100a5360).
-----------------------------------------------------------------------------*/

GLM_HOOK( 0x1007b000, TDatArray<unsigned long>::AddUninitialized )
GLM_HOOK( 0x10085990, TDatArray<unsigned long>::AddUninitialized )
GLM_HOOK( 0x10085ba0, TDatArray<unsigned long>::AddUninitialized )
GLM_HOOK( 0x1007c2c0, TDatArray<unsigned long>::AddItem )
GLM_HOOK( 0x1007c2e0, TDatArray<unsigned long>::AddZeroed )
GLM_HOOK( 0x10080000, TDatArray<unsigned long>::operator= )

// An array's memory for an element size given by the caller (any element type: the stock copy serves them all).
GLM_HOOK( 0x100010d0, TDatArray<unsigned char>::ReallocateAs )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
