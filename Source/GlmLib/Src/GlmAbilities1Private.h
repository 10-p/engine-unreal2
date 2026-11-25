/*=============================================================================
	GlmAbilities1Private.h: what the sources of part 6a (the abilities of
	stock 10158000-10168000) share: part 5's helpers (arrays, deleting
	destructors, calls by slot: GlmScriptsPrivate.h), the parameter reads
	every ability's AbilityInit makes, and the library's random numbers.
=============================================================================*/

#ifndef _INC_GLMABILITIES1PRIVATE
#define _INC_GLMABILITIES1PRIVATE

#include "GlmScriptsPrivate.h"

#if defined(_WIN32)
extern "C" int __cdecl _finite( double X );		// (the C runtime's; natively GlmPlatform.h's)
#endif

namespace GLM
{

// The value Index of the item's parameter Name (made when missing), as every AbilityInit reads it: FindParam (stock
// 0x100f1130), then the parameter's slot 5 with Grow true.
inline AClass::IParamValue* AbilParam( AClass::CParamList* Params, const char* Name, GlmUnsignedLong Index = 0 )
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
// so a value the stock code keeps in a register is a double here, one it stores (fstps) a float. (Natively, the C
// library's functions in double: the same values but for rounding in the last places.)
//
#if !U2_STOCK_ABI
inline double AbilFsqrt( double X ) { return __builtin_sqrt( X ); }
inline double AbilFsin( double X ) { return __builtin_sin( X ); }
inline double AbilFcos( double X ) { return __builtin_cos( X ); }
inline double AbilFpatan( double Y, double X ) { return __builtin_atan2( Y, X ); }
inline double AbilAcos( double X ) { return __builtin_acos( X ); }
inline double AbilFmod( double X, double Y ) { return __builtin_fmod( X, Y ); }
#else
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

// The C runtime's x87 remainder (_CIfmod: X in st(1), Y in st(0), the result in st(0)): the stock DLL's import of it
// in the hybrid build (0x1017e2c8), the C runtime's in the final build.
#if !GLM_HYBRID
extern "C" void _CIfmod();
#endif
inline double AbilFmod( double X, double Y )
{
#if GLM_HYBRID
	void* Function = GlmStock( 0x1017e2c8 );
#else
	void* Function = (void*)&_CIfmod;
#endif
	double R;
	__asm__ volatile( "call *%3" : "=t" (R) : "0" (Y), "u" (X), "S" (Function)
		: "eax", "ecx", "edx", "memory", "cc", "st(1)", "st(2)", "st(3)", "st(4)", "st(5)", "st(6)", "st(7)" );
	return R;
}
#endif

// A quaternion (x, y, z, w), as the stock code has them inline.
struct FAbilQuat
{
	float	x, y, z, w;
};

/*-----------------------------------------------------------------------------
	Rotations as the stock code has them inline (AApplyLipsyncCurve's bone
	frames, the surface walkers): quaternions to rows and back, slerp. The
	copies differ in which values stay in x87 registers and in the order
	sums are made; the parameters say which copy it is.
-----------------------------------------------------------------------------*/

// A quaternion some of whose components may still be in x87 registers (doubles); z is always stored.
struct FAbilHeldQuat
{
	double	x, y;
	float	z;
	double	w;
};

//
// The rows of a quaternion's rotation: the doubled components (the doubled w stored), each product of two stored but
// those of Held (ABILQ_), which stay in registers, then the sums.
//
enum
{
	ABILQ_HeldYZ	= 1,
	ABILQ_HeldYW	= 2,
	ABILQ_HeldZW	= 4,
};
inline void AbilQuatAxes( double X, double Y, double Z, double W, VAxes3& R, GlmUnsignedLong Held )
{
	double Y2 = Y + Y;
	double Z2 = Z + Z;
	double W2 = (float)(W + W);
	float XX = (float)((X + X) * X);
	float YY = (float)(Y * Y2);
	float ZZ = (float)(Z * Z2);
	float XY = (float)(X * Y2);
	float XZ = (float)(X * Z2);
	float XW = (float)(X * W2);
	double YZ = Y * Z2;
	double YW = Y * W2;
	double ZW = Z * W2;
	if( !(Held & ABILQ_HeldYZ) )
		YZ = (float)YZ;
	if( !(Held & ABILQ_HeldYW) )
		YW = (float)YW;
	if( !(Held & ABILQ_HeldZW) )
		ZW = (float)ZW;
	R.vX.x = (float)(1.0 - ((double)ZZ + YY));
	R.vX.y = (float)(ZW + XY);
	R.vX.z = (float)((double)XZ - YW);
	R.vY.x = (float)((double)XY - ZW);
	R.vY.y = (float)(1.0 - ((double)ZZ + XX));
	R.vY.z = (float)(YZ + XW);
	R.vZ.x = (float)(YW + XZ);
	R.vZ.y = (float)(YZ - XW);
	R.vZ.z = (float)(1.0 - ((double)YY + XX));
}

//
// The quaternion of a rotation given by rows (Shoemake's; the next-index table 1, 2, 0 of stock 0x1026f164), each row
// made unit first. Style (ABILAQ_): how each row's squares are summed (bit set: (z z + y y) + x x, else (x x + z z) +
// y y); whether the first row's y and z are multiplied by its inverse length stored (else, as its x, by the one the
// x87 holds); First: the copy that stores the factor of the positive-trace case and keeps that case's x in a register.
//
enum
{
	ABILAQ_Sums000		= 0,
	ABILAQ_Sums011		= 6,
	ABILAQ_Sums111		= 7,
	ABILAQ_Row0YZStored	= 8,
	ABILAQ_First		= 16,
};
inline FAbilHeldQuat AbilAxesQuat( const VAxes3& R, GlmUnsignedLong Style )
{
	const VVec3* Rows[3] = { &R.vX, &R.vY, &R.vZ };
	float M[3][3];
	for( int Row=0; Row<3; Row++ )
	{
		double x = Rows[Row]->x, y = Rows[Row]->y, z = Rows[Row]->z;
		double Inv = 1.0 / AbilFsqrt( (Style & (1 << Row)) ? (z*z + y*y) + x*x : (x*x + z*z) + y*y );
		double InvYZ = (!Row && (Style & ABILAQ_Row0YZStored)) ? (double)(float)Inv : Inv;
		M[Row][0] = (float)(Inv * x);
		M[Row][1] = (float)(InvYZ * y);
		M[Row][2] = (float)(InvYZ * z);
	}
	FAbilHeldQuat Q;
	double Trace = ((double)M[0][0] + M[2][2]) + M[1][1];
	if( Trace > 0.0 )
	{
		double S = AbilFsqrt( Trace + 1.0 );
		Q.w = (float)(0.5 * S);
		double F = 0.5 / S;
		if( Style & ABILAQ_First )
			F = (float)F;
		Q.x = ((double)M[1][2] - M[2][1]) * F;
		if( !(Style & ABILAQ_First) )
			Q.x = (float)Q.x;
		Q.y = (float)(((double)M[2][0] - M[0][2]) * F);
		Q.z = (float)(((double)M[0][1] - M[1][0]) * F);
		return Q;
	}
	static const int Next[3] = { 1, 2, 0 };
	int i = 0;
	if( M[1][1] > M[0][0] )
		i = 1;
	if( M[2][2] > M[i][i] )
		i = 2;
	int j = Next[i], k = Next[j];
	double S = AbilFsqrt( ((double)M[i][i] - ((double)M[k][k] + M[j][j])) + 1.0 );
	float V[3];
	V[i] = (float)(0.5 * S);
	if( !(S==0.0) )
		S = 0.5 / S;
	Q.w = (float)(((double)M[j][k] - M[k][j]) * S);
	V[j] = (float)(((double)M[j][i] + M[i][j]) * S);
	V[k] = (float)(((double)M[i][k] + M[k][i]) * S);
	Q.x = V[0];
	Q.y = V[1];
	Q.z = V[2];
	return Q;
}

//
// The blend of rotations A (weight WA; its components stored) and B (weight WB; its x may be held): A when every
// component is within 1e-3; else B turned to A's side, and a slerp, or (when the angle is within 1e-3 of 0 or pi, or
// not finite) a straight blend made unit; the comparisons are the stock's, NaN included. The straight blend's length
// sums ((x x + z z) + y y) + w w, or with ZFirst ((z z + y y) + x x) + w w, z then squared as held times stored.
//
inline FAbilHeldQuat AbilSlerp( const FAbilHeldQuat& A, const FAbilHeldQuat& B, float WA, float WB, bool ZFirst )
{
	const float Epsilon = 0.001f;		// (stock 0x1022d158, 0x1022da9c)
	float Ax = (float)A.x, Ay = (float)A.y, Az = A.z, Aw = (float)A.w;
	double Bx = B.x;
	float By = (float)B.y, Bz = B.z, Bw = (float)B.w;
	FAbilHeldQuat Q;
	if( __builtin_fabsf( (float)((double)Aw - Bw) ) <= Epsilon && __builtin_fabsf( (float)((double)Ax - Bx) ) <= Epsilon
	&&	__builtin_fabsf( (float)((double)Ay - By) ) <= Epsilon && __builtin_fabsf( (float)((double)Az - Bz) ) <= Epsilon )
	{
		Q.x = Ax;
		Q.y = Ay;
		Q.z = Az;
		Q.w = Aw;
		return Q;
	}
	double Cos = (((double)Ax*Bx + (double)Az*Bz) + (double)Ay*By) + (double)Aw*Bw;
	float CosR = (float)Cos;
	double CxD = Bx;
	float Cy = By, Cz = Bz, Cw = Bw;
	if( Cos < 0.0 )
	{
		CosR = -CosR;
		CxD = -Bx;
		Cy = -By;
		Cz = -Bz;
		Cw = -Bw;
	}
	float Cx = (float)CxD;
	if( 1.0 - CosR > Epsilon )
	{
		double AngleD = AbilAcos( CosR );
		float Angle = (float)AngleD;
		if( AngleD >= Epsilon && (double)0x1.921fb4p+1f - Angle >= Epsilon && _finite( Angle ) )	// (pi: stock 0x1022d154)
		{
			double Inv = 1.0 / AbilFsin( Angle );
			double SA = AbilFsin( (double)Angle * WA ) * Inv;
			double SB = AbilFsin( (double)Angle * WB ) * Inv;
			Q.w = (float)(SA*Aw + (double)Cw*SB);
			float CxSB = (float)(Cx*SB), CySB = (float)(Cy*SB), CzSB = (float)(SB*Cz);
			float AxSA = (float)(Ax*SA), AySA = (float)(Ay*SA);
			Q.x = (double)AxSA + CxSB;
			Q.y = (float)((double)AySA + CySB);
			Q.z = (float)(SA*Az + CzSB);
			return Q;
		}
	}
	float W = (float)((double)Cw*WB + (double)Aw*WA);
	double CxW = (double)Cx*WB, CyW = (double)Cy*WB;
	float CzW = (float)((double)Cz*WB);
	double AxW = (double)Ax*WA;
	float AyW = (float)((double)Ay*WA), AzW = (float)((double)Az*WA);
	float X = (float)(AxW + CxW);
	float Y = (float)((double)AyW + CyW);
	double ZH = (double)AzW + CzW;
	float Z = (float)ZH;
	double Sum = ZFirst ? ((ZH*Z + (double)Y*Y) + (double)X*X) + (double)W*W : (((double)X*X + (double)Z*Z) + (double)Y*Y) + (double)W*W;
	float Inv = (float)(1.0 / AbilFsqrt( Sum ));
	Q.x = (double)X*Inv;
	Q.y = (double)Inv*Y;
	Q.z = (float)((double)Inv*Z);
	Q.w = (double)Inv*W;
	return Q;
}

//
// A packed unit vector (the low 24 bits of a dword): x 10 bits (11-20, sign bit 23), y 11 bits (0-10, sign bit 22), z
// what remains of 0x7fe (sign bit 21), made unit. (Stock 0x101639d0, and its copy 0x10156cb0 in the lip sync module:
// register arguments, ESI the bits, EAX the result; written as an ordinary function its callers call.)
//
VVec3 AbilUnpackNormal( GlmUnsignedLong Bits );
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
	GlmUnsignedLong Mask = GlmSlot<GlmUnsignedLong>( GAbilRandGen(), 8 );
	GlmUnsignedLong Max = GlmSlot<GlmUnsignedLong>( GAbilRandGen(), 8 );
	GlmUnsignedLong Rand = GlmSlot<GlmUnsignedLong>( GAbilRandGen(), 0 );
	return (float)(Rand & Mask) / (float)Max;
}
// The generator's next number (its slot 0; the surface walkers call it inline).
inline GlmUnsignedLong AbilRand()
{
	return GlmSlot<GlmUnsignedLong>( GAbilRandGen(), 0 );
}
#elif U2_STOCK_ABI
inline GlmUnsignedLong AbilRand()
{
	return (GlmUnsignedLong)rand();
}
inline float AbilRandomUnit()
{
	GlmUnsignedLong Rand = (GlmUnsignedLong)rand();
	return (float)(Rand & 0x7fff) / (float)0x7fff;
}
#else
// (Natively the engine's generator, LIB_Random: the same range as the Visual C++ runtime's rand.)
inline GlmUnsignedLong AbilRand()
{
	return (GlmUnsignedLong)LIB_Random();
}
inline float AbilRandomUnit()
{
	GlmUnsignedLong Rand = (GlmUnsignedLong)LIB_Random();
	return (float)(Rand & 0x7fff) / (float)0x7fff;
}
#endif

} // namespace GLM

#endif
