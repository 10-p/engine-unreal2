/*=============================================================================
	GlmGemTemplates.cpp: the out-of-line pieces of the library's array
	template (TDatArray, Inc/GlmCore.h) that the stock DLL has in part 2's
	address range (10090000-100b0000), for arrays of plain elements: adding
	room, fitting the memory to the count, and the destructor. The stock
	compiler made one copy per element type; they differ only in the element
	size, so each is hooked to the template's instance for an element of that
	many bytes. The ones that construct or destroy elements are written with
	their classes.
=============================================================================*/

#include "GlmGemPrivate.h"

namespace GLM
{

// N bytes of a plain element.
template<GlmUnsignedLong N> struct FGemBytes
{
	unsigned char	mBytes[N];
};

// The array of N-byte elements, with its out-of-line pieces as members (thiscall, as the stock ones).
template<GlmUnsignedLong N> class FGemArray : public TDatArray< FGemBytes<N> >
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
	// Exactly Num elements' memory, counted (stock 0x100a4850 for 4 bytes).
	void SetCount( GlmUnsignedLong Num )
	{
		this->SetCountExact( Num );
	}
	// The constructor with a count (the elements are not made: plain ones; stock 0x100a5380 for 16 bytes).
	FGemArray* Construct( GlmUnsignedLong Num )
	{
		::new( (void*)this, GlmPlacement ) TDatArray< FGemBytes<N> >( Num );
		return this;
	}
	// The destructor (the stock ones of 128 to 135 bytes: the elements are taken out, then the memory).
	void Destroy()
	{
		this->Remove( 0, this->mCount );
		this->Shrink();
		if( this->mData )
			MEM_GetAlloc()->MemFree( this->mData );
	}
};

// (Stock address, piece, element size.)
GLM_HOOK( 0x10090730, FGemArray<12>::Add )
GLM_HOOK( 0x10090da0, FGemArray<4>::Add )
GLM_HOOK( 0x10090e50, FGemArray<4>::Add )
GLM_HOOK( 0x10090f00, FGemArray<40>::Add )
GLM_HOOK( 0x10090fb0, FGemArray<56>::Add )
GLM_HOOK( 0x10091060, FGemArray<16>::Add )
GLM_HOOK( 0x10091100, FGemArray<2>::Add )
GLM_HOOK( 0x100911b0, FGemArray<16>::Add )
GLM_HOOK( 0x10091260, FGemArray<16>::Add )
GLM_HOOK( 0x10091310, FGemArray<16>::Add )
GLM_HOOK( 0x100913c0, FGemArray<8>::Add )
GLM_HOOK( 0x10091460, FGemArray<8>::Add )
GLM_HOOK( 0x10091500, FGemArray<8>::Add )
GLM_HOOK( 0x100915a0, FGemArray<12>::Add )
GLM_HOOK( 0x10091640, FGemArray<12>::Add )
GLM_HOOK( 0x100916e0, FGemArray<12>::Add )
GLM_HOOK( 0x10091780, FGemArray<8>::Add )
GLM_HOOK( 0x10091850, FGemArray<172>::Add )
GLM_HOOK( 0x100918f0, FGemArray<4>::Add )
GLM_HOOK( 0x100919a0, FGemArray<20>::Add )
GLM_HOOK( 0x10091a50, FGemArray<44>::Add )
GLM_HOOK( 0x10091b00, FGemArray<32>::Add )
GLM_HOOK( 0x10091bb0, FGemArray<44>::Add )
GLM_HOOK( 0x10091c60, FGemArray<4>::Add )
GLM_HOOK( 0x10091d10, FGemArray<16>::Add )
GLM_HOOK( 0x10091dc0, FGemArray<228>::Add )
GLM_HOOK( 0x10091e60, FGemArray<4>::Add )
GLM_HOOK( 0x10091f60, FGemArray<8>::Add )
GLM_HOOK( 0x100920a0, FGemArray<4>::Fit )
GLM_HOOK( 0x10092110, FGemArray<4>::Fit )
GLM_HOOK( 0x10092180, FGemArray<4>::Fit )
GLM_HOOK( 0x100921f0, FGemArray<40>::Fit )
GLM_HOOK( 0x100923c0, FGemArray<56>::Fit )
GLM_HOOK( 0x10092430, FGemArray<16>::Fit )
GLM_HOOK( 0x100924a0, FGemArray<2>::Fit )
GLM_HOOK( 0x10092510, FGemArray<16>::Fit )
GLM_HOOK( 0x10092580, FGemArray<16>::Fit )
GLM_HOOK( 0x100926a0, FGemArray<16>::Fit )
GLM_HOOK( 0x10092710, FGemArray<8>::Fit )
GLM_HOOK( 0x10092780, FGemArray<8>::Fit )
GLM_HOOK( 0x100927f0, FGemArray<8>::Fit )
GLM_HOOK( 0x10092860, FGemArray<12>::Fit )
GLM_HOOK( 0x100928d0, FGemArray<12>::Fit )
GLM_HOOK( 0x10092940, FGemArray<12>::Fit )
GLM_HOOK( 0x100929b0, FGemArray<8>::Fit )
GLM_HOOK( 0x10092a20, FGemArray<172>::Fit )
GLM_HOOK( 0x10092ab0, FGemArray<8>::Add )
GLM_HOOK( 0x10092c20, FGemArray<44>::Fit )
GLM_HOOK( 0x10092c90, FGemArray<32>::Fit )
GLM_HOOK( 0x10092d00, FGemArray<44>::Fit )
GLM_HOOK( 0x10092d70, FGemArray<4>::Fit )
GLM_HOOK( 0x10092de0, FGemArray<16>::Fit )
GLM_HOOK( 0x10092e50, FGemArray<228>::Fit )
GLM_HOOK( 0x10092ec0, FGemArray<4>::Fit )
GLM_HOOK( 0x10092f30, FGemArray<8>::Fit )
GLM_HOOK( 0x10092fa0, FGemArray<24>::Fit )
GLM_HOOK( 0x10093010, FGemArray<4>::Fit )
GLM_HOOK( 0x10093080, FGemArray<24>::Fit )
GLM_HOOK( 0x10093130, FGemArray<8>::Fit )
GLM_HOOK( 0x10093390, FGemArray<8>::Fit )
GLM_HOOK( 0x1009a680, FGemArray<2>::Destroy )
GLM_HOOK( 0x1009a700, FGemArray<8>::Destroy )
GLM_HOOK( 0x1009a790, FGemArray<8>::Destroy )
GLM_HOOK( 0x1009a820, FGemArray<8>::Destroy )
GLM_HOOK( 0x1009a8b0, FGemArray<12>::Destroy )
GLM_HOOK( 0x1009a940, FGemArray<12>::Destroy )
GLM_HOOK( 0x1009a9d0, FGemArray<12>::Destroy )
GLM_HOOK( 0x1009aa60, FGemArray<8>::Destroy )
GLM_HOOK( 0x1009aaf0, FGemArray<4>::Destroy )
GLM_HOOK( 0x1009ab80, FGemArray<16>::Destroy )
GLM_HOOK( 0x1009ad80, FGemArray<8>::Destroy )
GLM_HOOK( 0x1009ae10, FGemArray<24>::Destroy )
GLM_HOOK( 0x1009aea0, FGemArray<4>::Destroy )
GLM_HOOK( 0x1009af30, FGemArray<24>::Destroy )
GLM_HOOK( 0x1009afc0, FGemArray<8>::Destroy )
GLM_HOOK( 0x100a48f0, FGemArray<32>::Fit )
GLM_HOOK( 0x100a4a40, FGemArray<32>::Add )
GLM_HOOK( 0x100a4ae0, FGemArray<4>::Add )
GLM_HOOK( 0x100a4bd0, FGemArray<64>::Add )
GLM_HOOK( 0x100a4c60, FGemArray<16>::Add )
GLM_HOOK( 0x100a4cf0, FGemArray<16>::Fit )
GLM_HOOK( 0x100a4d60, FGemArray<16>::Add )
GLM_HOOK( 0x100a4df0, FGemArray<4>::Fit )
GLM_HOOK( 0x100a4e60, FGemArray<64>::Fit )
GLM_HOOK( 0x100a4ed0, FGemArray<16>::Fit )
GLM_HOOK( 0x100a5df0, FGemArray<16>::Destroy )
GLM_HOOK( 0x100a5e80, FGemArray<4>::Destroy )
GLM_HOOK( 0x100a5f10, FGemArray<64>::Destroy )
GLM_HOOK( 0x100a5fa0, FGemArray<16>::Destroy )
GLM_HOOK( 0x100af120, FGemArray<8>::Add )
GLM_HOOK( 0x100af1b0, FGemArray<12>::Add )
GLM_HOOK( 0x100af250, FGemArray<4>::Fit )
GLM_HOOK( 0x100af2c0, FGemArray<4>::Add )
GLM_HOOK( 0x100af360, FGemArray<40>::Fit )
GLM_HOOK( 0x100af3d0, FGemArray<40>::Add )
GLM_HOOK( 0x100af470, FGemArray<44>::Fit )
GLM_HOOK( 0x100af4e0, FGemArray<44>::Add )
GLM_HOOK( 0x100af580, FGemArray<24>::Fit )
GLM_HOOK( 0x100af5f0, FGemArray<24>::Add )
GLM_HOOK( 0x100af6b0, FGemArray<4>::Add )
GLM_HOOK( 0x100af7c0, FGemArray<8>::Fit )
GLM_HOOK( 0x100af830, FGemArray<8>::Add )
GLM_HOOK( 0x100af8c0, FGemArray<84>::Fit )
GLM_HOOK( 0x100af930, FGemArray<84>::Add )
GLM_HOOK( 0x100af9c0, FGemArray<24>::Fit )
GLM_HOOK( 0x100afa30, FGemArray<24>::Add )
GLM_HOOK( 0x100afac0, FGemArray<28>::Fit )
GLM_HOOK( 0x100afb30, FGemArray<28>::Add )
GLM_HOOK( 0x100afbc0, FGemArray<48>::Fit )
GLM_HOOK( 0x100afc30, FGemArray<48>::Add )
GLM_HOOK( 0x100afcf0, FGemArray<8>::Fit )
GLM_HOOK( 0x100afd60, FGemArray<8>::Add )
GLM_HOOK( 0x100afee0, FGemArray<4>::Fit )
GLM_HOOK( 0x100aff50, FGemArray<4>::Add )
GLM_HOOK( 0x100a4850, FGemArray<4>::SetCount )
GLM_HOOK( 0x100a5380, FGemArray<16>::Construct )

// The arrays of part 2's own element types (GlmGem.h).
GLM_HOOK_SYM( 0x100a6d80, "??0SLink@RGemFile@GLM@@QAE@XZ" )
GLM_HOOK( 0x100a7030, TDatArray<RGemFile::SLink>::Add )
GLM_HOOK( 0x100a6d00, TDatArray<CGemAttrTable::SAttr>::Add )
GLM_HOOK( 0x100a70b0, TDatArray<CGemAttrTable::SAttr>::Remove )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
