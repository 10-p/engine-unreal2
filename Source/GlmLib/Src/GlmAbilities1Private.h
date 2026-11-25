/*=============================================================================
	GlmAbilities1Private.h: what the sources of part 6a (the abilities of
	stock 10158000-10168000) share: part 5's helpers (arrays, deleting
	destructors, calls by slot: GlmScriptsPrivate.h), the parameter reads
	every ability's AbilityInit makes, and the library's random numbers.
=============================================================================*/

#ifndef _INC_GLMABILITIES1PRIVATE
#define _INC_GLMABILITIES1PRIVATE

#include "GlmScriptsPrivate.h"

extern "C" int __cdecl _finite( double X );		// (the C runtime's)

namespace GLM
{

// The value Index of the item's parameter Name (made when missing), as every AbilityInit reads it: FindParam (stock
// 0x100f1130), then the parameter's slot 5 with Grow true.
inline AClass::IParamValue* AbilParam( AClass::CParamList* Params, const char* Name, unsigned long Index = 0 )
{
	return Params->FindParam( Name )->ParamGetValue( Index, true );
}

// A float as the stock code stores it before it uses it again (fstps): rounded to float. Our x87 code keeps float
// values in registers at full precision unless it is made to store them.
inline float AbilRound( float X )
{
	volatile float Stored = X;
	return Stored;
}

// The entity of the ability's thread (AAbility::AbilityGetEntity, inline in the stock code).
inline REntEntity* AbilEntity( IEntScriptThread* Thread )
{
	return Thread->ThreadGetProcess()->ProcessGetEntity();
}

//
// The x87 instructions the stock code has inline, on values as the x87 holds them: the game runs the x87 at 53 bits,
// so a value the stock code keeps in a register is a double here, one it stores (fstps) a float.
//
inline double AbilFsqrt( double X ) { double R; __asm__( "fsqrt" : "=t" (R) : "0" (X) ); return R; }
inline double AbilFsin( double X ) { double R; __asm__( "fsin" : "=t" (R) : "0" (X) ); return R; }
inline double AbilFcos( double X ) { double R; __asm__( "fcos" : "=t" (R) : "0" (X) ); return R; }
// The arc tangent of Y/X in the quadrant of (X, Y) (fpatan).
inline double AbilFpatan( double Y, double X ) { double R; __asm__( "fpatan" : "=t" (R) : "0" (X), "u" (Y) : "st(1)" ); return R; }

//
// The C runtime's x87 arc cosine (_CIacos: argument and result on the x87 stack): the stock DLL's import of it in the
// hybrid build (0x1017e2e6, so that the very same code runs), the C runtime's in the final build.
//
#if !GLM_HYBRID
extern "C" void _CIacos();
#endif
inline double AbilAcos( double X )
{
#if GLM_HYBRID
	void* Function = GlmStock( 0x1017e2e6 );
#else
	void* Function = (void*)&_CIacos;
#endif
	double R;
	__asm__ volatile( "call *%2" : "=t" (R) : "0" (X), "S" (Function)
		: "eax", "ecx", "edx", "memory", "cc", "st(1)", "st(2)", "st(3)", "st(4)", "st(5)", "st(6)", "st(7)" );
	return R;
}

// A quaternion (x, y, z, w), as the stock code has them inline.
struct FAbilQuat
{
	float	x, y, z, w;
};

//
// A packed unit vector (the low 24 bits of a dword): x 10 bits (11-20, sign bit 23), y 11 bits (0-10, sign bit 22), z
// what remains of 0x7fe (sign bit 21), made unit. (Stock 0x101639d0, and its copy 0x10156cb0 in the lip sync module:
// register arguments, ESI the bits, EAX the result; written as an ordinary function its callers call.)
//
VVec3 AbilUnpackNormal( unsigned long Bits );
//
// A packed rotation of a bone frame (5 bytes: a packed axis, then the angle in 65536ths of a turn) as a quaternion.
// (Stock 0x10163ac0, and its copy 0x10156da0: register arguments, EBX the bytes, EDI the result.)
//
FAbilQuat AbilUnpackRotation( const unsigned char* Packed );

//
// A random number from 0 to 1 (stock 0x100ae4f0, part 2's range, inline here: the stock function is called by the
// abilities): (rand & mask) / max of the library's generator, math_RandGen (its stock default: the C runtime's
// rand, mask and max 0x7fff; slot 0 rand, slot 2 the maximum; the order of the calls is the stock's).
//
#if GLM_HYBRID
GLM_VAR( void*, GAbilRandGen, 0x1026e840 )
inline float AbilRandomUnit()
{
	unsigned long Mask = GlmSlot<unsigned long>( GAbilRandGen(), 8 );
	unsigned long Max = GlmSlot<unsigned long>( GAbilRandGen(), 8 );
	unsigned long Rand = GlmSlot<unsigned long>( GAbilRandGen(), 0 );
	return (float)(Rand & Mask) / (float)Max;
}
#else
inline float AbilRandomUnit()
{
	unsigned long Rand = (unsigned long)rand();
	return (float)(Rand & 0x7fff) / (float)0x7fff;
}
#endif

} // namespace GLM

#endif
