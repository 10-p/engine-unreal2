/*=============================================================================
	GlmEntityPrivate.h: what the sources of part 3 (entities, blueprints,
	agents, materials) share and nobody else needs: calls through interfaces
	other parts declare (by slot, until they are declared there), the casts
	the stock DLL has out of line, and its variables.
=============================================================================*/

#ifndef _INC_GLMENTITYPRIVATE
#define _INC_GLMENTITYPRIVATE

#include "GlmLib.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

namespace GLM
{

#if GLM_HYBRID
//
// A call through slot Slot of an object's table with the given arguments (thiscall): for interfaces nobody has
// declared with their slots yet. Each use names the slot and what it is; argument counts are the callees' (`ret N`).
// (The hybrid build's only: the stock DLL's random generator. Slot numbers are MSVC's.)
//
template<class R, class... A> inline R GlmSlot( const void* Object, GlmUnsignedLong Slot, A... Args )
{
	typedef R (__thiscall* FSlot)( const void*, A... );
	return ((FSlot)((*(void***)Object)[Slot]))( Object, Args... );
}
#endif

// The buffer of a kind of an evaluation, or 0 (inline in the stock code, e.g. 0x100c3820).
inline CEntVertexEvalBuffer* EntVertexEvalGetBuffer( CEntVertexEval& Eval, GlmUnsignedLong Kind )
{
	if( Kind==ENTVEB_Points )
		return &Eval.mPoints;
	if( Kind==ENTVEB_Normals )
		return &Eval.mNormals;
	if( Kind==ENTVEB_Colors )
		return &Eval.mColors;
	if( Kind==ENTVEB_Buffer4 )
		return &Eval.mTangents;
	if( (GlmLong)Kind>=ENTVEB_TexUV0 && (GlmLong)Kind<=ENTVEB_TexUV0+7 )
		return &Eval.mTexUVs[Kind-ENTVEB_TexUV0];
	return 0;
}


// A stock function not written yet (hybrid build; in the final build it must be written: GLM_NOT_PORTED logs it).
#if GLM_HYBRID
#define GLM_STOCK_FN(type,address) ((type)GlmStock( address ))
#endif
#define GLM_NOT_PORTED(what) LOG_Logf( (char*)"!!NOT PORTED: %s", what )

// The bits of a float as the stock code xors them.
inline GlmUnsignedLong GlmFloatBits( float F ) { union { float F; GlmUnsignedLong U; } V; V.F = F; return V.U; }
// The stock code's inline fsqrt.
inline float GlmSqrt( float X ) { return __builtin_sqrtf( X ); }
inline GlmUnsignedLong GlmRotl( GlmUnsignedLong X, int N ) { return (X << N) | (X >> (32 - N)); }

// The library's stock random generator (math_RandGen, an IMathRandGen: slot 0 is the C runtime's rand). Part 1
// has not declared the interface; it is called by slot (in the final build, rand() itself; natively the engine's
// generator, LIB_Random).
#if GLM_HYBRID
GLM_VAR( void*, GMathRandGen, 0x1026e840 )
inline GlmUnsignedLong GlmRandom() { return GlmSlot<GlmUnsignedLong>( GMathRandGen(), 0 ); }
#elif U2_STOCK_ABI
inline GlmUnsignedLong GlmRandom() { return (GlmUnsignedLong)rand(); }
#else
inline GlmUnsignedLong GlmRandom() { return (GlmUnsignedLong)LIB_Random(); }
#endif

// Degrees to radians as the stock code has it (its float constants pi, 0x10222824: 0x40490fda, one unit in the last
// place below the float nearest pi; and 1/180, 0x1021a700).
inline float GlmRadians( float Degrees ) { return Degrees * 3.1415925f * 0.0055555557f; }

// The stock code's inline fsin/fcos (the x87 instructions, not the C runtime's; natively the C library's).
#if U2_STOCK_ABI
inline float GlmFsin( float X ) { float R; __asm__( "fsin" : "=t" (R) : "0" (X) ); return R; }
inline float GlmFcos( float X ) { float R; __asm__( "fcos" : "=t" (R) : "0" (X) ); return R; }
#else
inline float GlmFsin( float X ) { return (float)__builtin_sin( (double)X ); }
inline float GlmFcos( float X ) { return (float)__builtin_cos( (double)X ); }
#endif

// The identity frame, as the stock code's inline constructor writes it.
inline void GlmCoordsIdentity( VCoords3& C )
{
	C.r.vX.x = 1.f; C.r.vX.y = 0.f; C.r.vX.z = 0.f;
	C.r.vY.x = 0.f; C.r.vY.y = 1.f; C.r.vY.z = 0.f;
	C.r.vZ.x = 0.f; C.r.vZ.y = 0.f; C.r.vZ.z = 1.f;
	C.t.x = 0.f; C.t.y = 0.f; C.t.z = 0.f;
	C.s.x = 1.f; C.s.y = 1.f; C.s.z = 1.f;
}

// The rows of the rotation of the quaternion (X, Y, Z, W), summed as the stock code's inline conversion sums them
// (GlmAxisRotation's second half; the attachment's frame, 0x100c0b80).
inline VAxes3 GlmQuatAxes( float X, float Y, float Z, float W )
{
	float X2 = X+X, Y2 = Y+Y, Z2 = Z+Z, W2 = W+W;
	float XX = X2*X, YY = Y2*Y, ZZ = Z2*Z, XY = Y2*X, XZ = Z2*X, YZ = Z2*Y, WX = W2*X, WY = W2*Y, WZ = W2*Z;
	VAxes3 R;
	R.vX.x = 1.f - (ZZ + YY);	R.vX.y = WZ + XY;			R.vX.z = XZ - WY;
	R.vY.x = XY - WZ;			R.vY.y = 1.f - (ZZ + XX);	R.vY.z = YZ + WX;
	R.vZ.x = WY + XZ;			R.vZ.y = YZ - WX;			R.vZ.z = 1.f - (YY + XX);
	return R;
}

//
// A rotation by Radians about the unit axis (AX, AY, AZ), as rows: the quaternion of the half angle made into
// rows (inline in the stock code: the blueprint's origin 0x100c40e0, an attachment's frame 0x100c0b80; the same
// formula as the entity's saved state).
//
inline VAxes3 GlmAxisRotation( float AX, float AY, float AZ, float Radians )
{
	float Half = Radians * 0.5f;
#if U2_STOCK_ABI
	float S = __builtin_sinf( Half );
	float X = S*AX, Y = S*AY, Z = S*AZ, W = __builtin_cosf( Half );
#else
	// (The stock code's fsin and fcos of the float: the double functions, rounded to float.)
	float S = GlmFsin( Half );
	float X = S*AX, Y = S*AY, Z = S*AZ, W = GlmFcos( Half );
#endif
	float X2 = X+X, Y2 = Y+Y, Z2 = Z+Z, W2 = W+W;
	float XX = X2*X, YY = Y2*Y, ZZ = Z2*Z, XY = Y2*X, XZ = Z2*X, YZ = Z2*Y, WX = W2*X, WY = W2*Y, WZ = W2*Z;
	VAxes3 R;
	R.vX.x = 1.f - (ZZ + YY);	R.vX.y = WZ + XY;			R.vX.z = XZ - WY;
	R.vY.x = XY - WZ;			R.vY.y = 1.f - (ZZ + XX);	R.vY.z = YZ + WX;
	R.vZ.x = WY + XZ;			R.vZ.y = YZ - WX;			R.vZ.z = 1.f - (YY + XX);
	return R;
}

// A's rows in B's frame (the stock code's inline product of axes).
inline VAxes3 GlmAxesMul( const VAxes3& A, const VAxes3& B )
{
	VAxes3 R;
	const VVec3* Ra[3] = { &A.vX, &A.vY, &A.vZ };
	VVec3* Rr[3] = { &R.vX, &R.vY, &R.vZ };
	for( int i=0; i<3; i++ )
	{
		Rr[i]->x = Ra[i]->x*B.vX.x + Ra[i]->y*B.vY.x + Ra[i]->z*B.vZ.x;
		Rr[i]->y = Ra[i]->x*B.vX.y + Ra[i]->y*B.vY.y + Ra[i]->z*B.vZ.y;
		Rr[i]->z = Ra[i]->x*B.vX.z + Ra[i]->y*B.vY.z + Ra[i]->z*B.vZ.z;
	}
	return R;
}

//
// The parameters an entity is made with (a blueprint's DefaultParams and the factory's text, "Name=Value, ..."):
// names and values as reference strings (0x20 bytes, on the stack of EntityFactoryNew; stock 0x100bf460 sets one,
// 0x100beab0 compares one, 0x100c0a80 is the destructor).
//
class FEntParams
{
public:
	TDatArray<CGemRefString>	mNames;		// 0x00
	TDatArray<CGemRefString>	mValues;	// 0x10
	void Set( const char* Name, const char* Value );
	bool Matches( const char* Name, const char* Value );
	void Destroy();
};
GLM_LAYOUT( sizeof(FEntParams)==0x20 );

// The frames of colour frames data: Num empty arrays more; the index of the first. (Stock 0x100bbfe0.)
class FEntColorFrames : public TDatArray< TDatArray<GlmUnsignedLong> >
{
public:
	GlmUnsignedLong Add( GlmUnsignedLong Num )
	{
		GlmUnsignedLong First = AddUninitialized( Num );		// (stock 0x10091260)
		for( GlmUnsignedLong i=First; i<First+Num; i++ )
			::new( &mData[i], GlmPlacement ) TDatArray<GlmUnsignedLong>;
		return First;
	}
};

// (GlmEntity.cpp.)
const char* __fastcall EntReadText( IFileRead* File );


} // namespace GLM

#endif
