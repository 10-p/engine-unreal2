/*=============================================================================
	GlmScriptsPrivate.h: what the sources of part 5 (scripts, ragdoll, lip
	sync) share and nobody else needs: the array helpers the stock compiler
	made out of line in the part's ranges, calls through the tables of classes
	other parts declare, reading numbers from a file as the stock code does,
	and the stock variables of the part.
=============================================================================*/

#ifndef _INC_GLMSCRIPTSPRIVATE
#define _INC_GLMSCRIPTSPRIVATE

#include "GlmLib.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

namespace GLM
{

/*-----------------------------------------------------------------------------
	Arrays: the stock compiler's out-of-line copies of TDatArray's members,
	one per element type. Each is hooked to the instance of this template
	for its element type (or, for plain elements, for an element of that
	many bytes), so that their names say what they are (GLM_HOOKS: the
	piece "FScriptArray").
-----------------------------------------------------------------------------*/

// N bytes of a plain element.
template<GlmUnsignedLong N> struct FScriptBytes
{
	unsigned char	mBytes[N];
};

template<class T> class FScriptArray : public TDatArray<T>
{
public:
	// Num elements more, not constructed; the index of the first (the stock helpers of 143 bytes).
	GlmUnsignedLong Add( GlmUnsignedLong Num )
	{
		return this->AddUninitialized( Num );
	}
	// Num elements more, constructed; the index of the first.
	GlmUnsignedLong AddNew( GlmUnsignedLong Num )
	{
		return TDatArray<T>::Add( Num );
	}
	// The memory made the count's (the stock helpers of 107 bytes).
	void Fit()
	{
		this->Shrink();
	}
	// Exactly Num elements' memory, counted, not constructed (the stock helpers of 122 bytes).
	void SetCount( GlmUnsignedLong Num )
	{
		this->SetCountExact( Num );
	}
	// Num elements from Index destroyed and taken out.
	void RemoveAt( GlmUnsignedLong Index, GlmUnsignedLong Num )
	{
		this->Remove( Index, Num );
	}
	// The constructor with a count (the elements constructed).
	FScriptArray* Construct( GlmUnsignedLong Num )
	{
		::new( (void*)this, GlmPlacement ) TDatArray<T>( Num );
		return this;
	}
	// The destructor.
	void Destroy()
	{
		this->~FScriptArray();
	}
	// A copy of Other (the elements there were are forgotten, as TDatArray's operator=).
	FScriptArray* Assign( const TDatArray<T>& Other )
	{
		TDatArray<T>::operator=( Other );
		return this;
	}
};

// The deleting destructor of a class (the stock compiler's "vector deleting destructor": the destructor, then
// the memory; arrays of these objects are never deleted).
template<class T> class FScriptDeleter
{
public:
	void* Delete( unsigned int Flags )
	{
		T* Object = (T*)this;
		Object->T::~T();
		if( Flags & 1 )
			MEM_GetAlloc()->MemFree( Object );
		return Object;
	}
};

/*-----------------------------------------------------------------------------
	Calls through the table of an object of a class another part declares
	(REntEntity: part 3), by the slot's offset; argument counts from the
	callee's `ret N`.
-----------------------------------------------------------------------------*/

#if GLM_HYBRID
// (The hybrid build's only: the stock DLL's random generator, GlmAbilities1Private.h. Offsets are MSVC's.)
template<class R, class... A> inline R GlmSlot( const void* Object, GlmUnsignedLong Offset, A... Args )
{
	typedef R (__thiscall* FSlot)( const void*, A... );
	return ((FSlot)(*(void* const* const*)Object)[Offset/4])( Object, Args... );
}
#endif

/*-----------------------------------------------------------------------------
	Reading a number from a file as the stock code does: into a variable of
	the DLL, and 0 when the file ends.
-----------------------------------------------------------------------------*/

GLM_VAR( GlmUnsignedLong, GScriptReadDword, 0x102ae430 )
GLM_VAR( float, GScriptReadFloat, 0x102ae42c )
GLM_VAR( unsigned short, GScriptReadWord, 0x102ae868 )

inline GlmUnsignedLong ScriptReadDword( IFileRead* File )
{
	return File->FileRead( &GScriptReadDword(), 4 ) ? GScriptReadDword() : 0;
}
inline GlmUnsignedLong ScriptReadWord( IFileRead* File )
{
	return File->FileRead( &GScriptReadWord(), 2 ) ? GScriptReadWord() : 0;
}
inline float ScriptReadFloat( IFileRead* File )
{
	return File->FileRead( &GScriptReadFloat(), 4 ) ? GScriptReadFloat() : 0.f;
}

// The text of a reference string's index (the stock code inlines CGemRefString's operator*).
inline const char* ScriptRefText( GlmUnsignedLong Index )
{
	CGemRefStringTable* Table = CGemRefString::StaticGetGlobalTable();
	if( !Index || !Table->mEntries.mData[Index-1]->mText.mData )
		return "";
	return Table->mEntries.mData[Index-1]->mText.mData;
}

/*-----------------------------------------------------------------------------
	A stock function not written yet: it says so in the log, once, and does
	nothing (grep GLM_NOT_PORTED). It is not hooked: in the hybrid build the
	stock function runs.
-----------------------------------------------------------------------------*/

#define GLM_NOT_PORTED(Name) \
	{ static bool NotPortedSaid = false; if( !NotPortedSaid ) { NotPortedSaid = true; LOG_Warnf( (char*)"GlmLib: not ported from the stock DLL yet: %s", Name ); } }

} // namespace GLM

#endif
