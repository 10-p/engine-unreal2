/*=============================================================================
	GlmEntityTemplates.cpp: the out-of-line pieces of the library's array
	template (TDatArray, Inc/GlmCore.h) that the stock DLL has in part 3's
	address range (100b0000-100c8000), and the like: the stock compiler made
	one copy per element type and use; each is hooked here to the template's
	piece for that element (plain elements by their size).
=============================================================================*/

#include "GlmEntityPrivate.h"

namespace GLM
{

// N bytes of a plain element.
template<GlmUnsignedLong N> struct FEntBytes
{
	unsigned char	mBytes[N];
};

// An array of N-byte plain elements, with its out-of-line pieces as members (thiscall, as the stock ones).
template<GlmUnsignedLong N> class FEntArray : public TDatArray< FEntBytes<N> >
{
public:
	// Num elements more, not constructed; the index of the first (the stock helpers of 143 bytes).
	GlmUnsignedLong Add( GlmUnsignedLong Num )
	{
		return this->AddUninitialized( Num );
	}
	// The memory made the count's (the stock helpers of 107 bytes).
	void Fit()
	{
		this->Shrink();
	}
	// The destructor (the stock helpers of 129 bytes).
	void Destroy()
	{
		this->Remove( 0, this->mCount );
		this->Shrink();
		if( this->mData )
			MEM_GetAlloc()->MemFree( this->mData );
	}
};

GLM_HOOK( 0x100bc870, FEntArray<4>::Fit )
GLM_HOOK( 0x100bc8e0, FEntArray<4>::Add )
GLM_HOOK( 0x100bc9e0, FEntArray<4>::Add )
GLM_HOOK( 0x100bca70, FEntArray<4>::Fit )
GLM_HOOK( 0x100bcc30, FEntArray<4>::Add )
GLM_HOOK( 0x100bcd30, FEntArray<4>::Fit )
GLM_HOOK( 0x100bcda0, FEntArray<4>::Add )
GLM_HOOK( 0x100bce30, FEntArray<4>::Fit )
GLM_HOOK( 0x100bda20, FEntArray<4>::Destroy )
GLM_HOOK( 0x100bdae0, FEntArray<8>::Destroy )
GLM_HOOK( 0x100bde30, FEntArray<4>::Destroy )
GLM_HOOK( 0x100bdec0, FEntArray<4>::Destroy )
GLM_HOOK( 0x100c27b0, FEntArray<8>::Add )
GLM_HOOK( 0x100c28f0, FEntArray<8>::Add )
GLM_HOOK( 0x100c2be0, FEntArray<4>::Add )
GLM_HOOK( 0x100c2fa0, FEntArray<4>::Add )

// An array of reference pointers (each made pointing at nothing).
class FEntRefArray : public TDatArray<CRefPtr>
{
public:
	// The constructor with a count (stock: the helpers of 231 bytes).
	FEntRefArray* Construct( GlmUnsignedLong Num )
	{
		mData = 0;
		mCount = Num;
		mAlloc = Num;
		mElemSize = sizeof(CRefPtr);
		mData = Num ? (CRefPtr*)MEM_GetAlloc()->MemMalloc( mAlloc * mElemSize ) : 0;
		for( GlmUnsignedLong i=0; i<Num; i++ )
			::new( &mData[i], GlmPlacement ) CRefPtr( (RObject*)0 );
		return this;
	}
	// Num elements more; the index of the first (the helpers of 200 bytes).
	GlmUnsignedLong Add( GlmUnsignedLong Num )
	{
		GlmUnsignedLong First = AddUninitialized( Num );
		for( GlmUnsignedLong i=First; i<First+Num; i++ )
			::new( &mData[i], GlmPlacement ) CRefPtr( (RObject*)0 );
		return First;
	}
	// Num elements from Index destroyed and taken out (the helpers of 97 bytes).
	void Take( GlmUnsignedLong Index, GlmUnsignedLong Num )
	{
		Remove( Index, Num );
	}
};

GLM_HOOK( 0x100bd3a0, FEntRefArray::Construct )
GLM_HOOK( 0x100bd490, FEntRefArray::Construct )
GLM_HOOK( 0x100bdc20, FEntRefArray::Construct )
GLM_HOOK( 0x100bdd40, FEntRefArray::Construct )
GLM_HOOK( 0x100bd6f0, FEntRefArray::Add )
GLM_HOOK( 0x100bd800, FEntRefArray::Add )
GLM_HOOK( 0x100c2b10, FEntRefArray::Add )
GLM_HOOK( 0x100c2ed0, FEntRefArray::Add )
GLM_HOOK( 0x100c6540, FEntRefArray::Add )
GLM_HOOK( 0x100bdf50, FEntRefArray::Take )
GLM_HOOK( 0x100bdfc0, FEntRefArray::Take )
GLM_HOOK( 0x100be030, FEntRefArray::Take )
GLM_HOOK( 0x100be1e0, FEntRefArray::Take )

// (Stock 0x100bd270, 0x100bd5a0, 0x100bda10: jumps to the reference pointer's destructor, the elements' destructor.)
GLM_HOOK_SYM( 0x100bd270, "??1CRefPtr@GLM@@QAE@XZ" )
GLM_HOOK_SYM( 0x100bd5a0, "??1CRefPtr@GLM@@QAE@XZ" )
GLM_HOOK_SYM( 0x100bda10, "??1CRefPtr@GLM@@QAE@XZ" )

// The entity's channel owners (pairs of reference pointers).
class FEntChannelOwner : public RGemEntity::SChannelOwner
{
public:
	// (Stock 0x100bd5d0.)
	FEntChannelOwner* Construct()
	{
		::new( &mEntity[0], GlmPlacement ) CRefPtr( (RObject*)0 );
		::new( &mEntity[1], GlmPlacement ) CRefPtr( (RObject*)0 );
		return this;
	}
	// (Stock 0x100bd9f0.)
	void Destroy()
	{
		mEntity[1].~CRefPtr();
		mEntity[0].~CRefPtr();
	}
	// The owner of the old or the current process. (Stock 0x100c2840.)
	void SetEntity( bool Old, RObject* Entity )
	{
		if( Old )
			mEntity[0].Set( Entity );
		else
			mEntity[1].Set( Entity );
	}
};
GLM_HOOK( 0x100bd5d0, FEntChannelOwner::Construct )
GLM_HOOK( 0x100bd9f0, FEntChannelOwner::Destroy )
GLM_HOOK( 0x100c2840, FEntChannelOwner::SetEntity )

class FEntChannelOwnerArray : public TDatArray<RGemEntity::SChannelOwner>
{
public:
	// (Stock 0x100bdb70.)
	FEntChannelOwnerArray* Construct( GlmUnsignedLong Num )
	{
		mData = 0;
		mCount = Num;
		mAlloc = Num;
		mElemSize = sizeof(RGemEntity::SChannelOwner);
		mData = Num ? (RGemEntity::SChannelOwner*)MEM_GetAlloc()->MemMalloc( mAlloc * mElemSize ) : 0;
		for( GlmUnsignedLong i=0; i<Num; i++ )
			((FEntChannelOwner*)&mData[i])->Construct();
		return this;
	}
	// (Stock 0x100c2870.)
	GlmUnsignedLong Add( GlmUnsignedLong Num )
	{
		GlmUnsignedLong First = AddUninitialized( Num );
		for( GlmUnsignedLong i=First; i<First+Num; i++ )
			((FEntChannelOwner*)&mData[i])->Construct();
		return First;
	}
	// (Stock 0x100be170.)
	void Take( GlmUnsignedLong Index, GlmUnsignedLong Num )
	{
		Remove( Index, Num );
	}
};
GLM_HOOK( 0x100bdb70, FEntChannelOwnerArray::Construct )
GLM_HOOK( 0x100c2870, FEntChannelOwnerArray::Add )
GLM_HOOK( 0x100be170, FEntChannelOwnerArray::Take )

// (Stock 0x100bbfe0; GlmEntityPrivate.h.)
GLM_HOOK( 0x100bbfe0, FEntColorFrames::Add )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
