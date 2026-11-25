/*=============================================================================
	GlmVector.cpp: Golem's vector types (GlmVector.h; part 1 of the rewrite):
	the few out-of-line pieces of the stock code the game reaches, and the
	out-of-line array functions of the vector module (stock 10063960-
	1006c280). Written from the stock GlmLib.dll; each function names the
	stock function it is.

	The stock vector constructor iterator (0x10065c50, the C++ runtime's
	"eh vector constructor iterator" that stock code calls with these
	constructors) is the compiler's, not written.
=============================================================================*/

#include "GlmLib.h"

namespace GLM
{

// (Stock 0x100643b0.)
VAxes3::VAxes3()
{
	vX.x = 1.f; vX.y = 0.f; vX.z = 0.f;
	vY.x = 0.f; vY.y = 1.f; vY.z = 0.f;
	vZ.x = 0.f; vZ.y = 0.f; vZ.z = 1.f;
}
GLM_HOOK_SYM( 0x100643b0, "??0VAxes3@GLM@@QAE@XZ" )

// (Stock 0x100648a0.)
VCoords3::VCoords3()
{
	t.x = 0.f; t.y = 0.f; t.z = 0.f;
	s.x = 1.f; s.y = 1.f; s.z = 1.f;
}
GLM_HOOK_SYM( 0x100648a0, "??0VCoords3@GLM@@QAE@XZ" )

// The identity frame and room for the six planes of the frustum (BuildFrustum fills them). (Stock 0x1006bfa0.)
VCamera3::VCamera3()
{
	mFrustum.AddUninitialized( 6 );
}
GLM_HOOK_SYM( 0x1006bfa0, "??0VCamera3@GLM@@QAE@XZ" )

// The size of a number. (Stock 0x10063bf0: an inline function's out-of-line copy; the name is mine.)
static float MathAbs( float Value )
{
	return Value < 0.f ? -Value : Value;
}
GLM_HOOK( 0x10063bf0, MathAbs )

/*-----------------------------------------------------------------------------
	The out-of-line array functions of the vector module. The element types of
	those that only move memory are given by their size: what they do does
	not depend on more.
-----------------------------------------------------------------------------*/

template TDatArray<VPlane3>::~TDatArray();
template TDatArray<VVec3>::~TDatArray();
template TDatArray<GlmUnsignedLong>::~TDatArray();
GLM_HOOK( 0x10063960, TDatArray<VPlane3>::AddUninitialized )
GLM_HOOK( 0x100639f0, TDatArray<VPlane3>::Shrink )
GLM_HOOK_SYM( 0x1006bd60, "??1?$TDatArray@VVPlane3@GLM@@@GLM@@QAE@XZ" )
GLM_HOOK( 0x10063a60, TDatArray<VVec3>::Shrink )
GLM_HOOK_SYM( 0x1006bdf0, "??1?$TDatArray@VVVec3@GLM@@@GLM@@QAE@XZ" )
GLM_HOOK( 0x10063ad0, TDatArray<unsigned long>::Shrink )
GLM_HOOK( 0x1006be80, TDatArray<unsigned long>::Empty )
GLM_HOOK_SYM( 0x1006bf10, "??1?$TDatArray@K@GLM@@QAE@XZ" )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
