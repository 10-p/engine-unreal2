/*=============================================================================
	GlmAbilities2Private.h: what the sources of part 6b (the abilities of
	stock 10168000-1017de60) share: part 5's helpers (GlmScriptsPrivate.h),
	the parameter reads of every AbilityInit and StaticClassInit, and the
	vector pieces the stock code has inline in the abilities: frames,
	quaternions (from rows, slerp, to rows), the packed rotations of bone
	frames.

	Floating point: the stock is x87 code. These helpers keep the stock's
	order of operations; where the stock compiler summed the same expression
	in other orders at its different inline copies, the order is a parameter
	(the caller says which copy it is).
=============================================================================*/

#ifndef _INC_GLMABILITIES2PRIVATE
#define _INC_GLMABILITIES2PRIVATE

#include "GlmScriptsPrivate.h"

extern "C" int __cdecl _finite( double X );		// (the C runtime's)

namespace GLM
{

/*-----------------------------------------------------------------------------
	Parameters.
-----------------------------------------------------------------------------*/

// The value Index of the item's parameter Name (made when missing), as every AbilityInit reads it: FindParam (stock
// 0x100f1130), then the parameter's slot 5 with Grow true.
inline AClass::IParamValue* Abil2Param( AClass::CParamList* Params, const char* Name, unsigned long Index = 0 )
{
	return Params->FindParam( Name )->ParamGetValue( Index, true );
}

// A parameter's first value set as a StaticClassInit sets defaults.
inline void Abil2SetFloat( AClass::IParam* Param, float Value )		{ Param->ParamGetValue( 0, true )->ValueSetFloat( Value ); }
inline void Abil2SetInt( AClass::IParam* Param, long Value )			{ Param->ParamGetValue( 0, true )->ValueSetInt( Value ); }
inline void Abil2SetString( AClass::IParam* Param, const char* Value )	{ Param->ParamGetValue( 0, true )->ValueSetString( Value ); }
// Three float values (the stock sets them one by one, in this order).
inline void Abil2SetFloats( AClass::IParam* Param, float X, float Y, float Z )
{
	Param->ParamGetValue( 0, true )->ValueSetFloat( X );
	Param->ParamGetValue( 1, true )->ValueSetFloat( Y );
	Param->ParamGetValue( 2, true )->ValueSetFloat( Z );
}

// The entity of the ability's thread (AAbility::AbilityGetEntity, inline in the stock code).
inline REntEntity* Abil2Entity( IEntScriptThread* Thread )
{
	return Thread->ThreadGetProcess()->ProcessGetEntity();
}

// A node's tree links (REntNode's second base; its children are walked from mChildPrev along mPrev, and the walk
// ends at the head, whose "object" is the head's mRetailUnknown18, 0).
inline TDatTreeItem<REntNode>* Abil2Tree( REntNode* Node )
{
	return static_cast<TDatTreeItem<REntNode>*>( Node );
}

/*-----------------------------------------------------------------------------
	Numbers.
-----------------------------------------------------------------------------*/

// The stock's float constants: 1e-3 (0x1022e570: 0x3a83126f), its pi (0x1022e56c: 0x40490fda, one unit in the last
// place below the float nearest pi), and 2 pi / 65536 (0x1022d218: 0x38c90fda).
#define ABIL2_EPSILON	0.001f
#define ABIL2_PI		0x1.921fb4p+1f
#define ABIL2_TURN64K	0x1.921fb4p-14f
#define ABIL2_DEG		0x1.6c16c2p-8f		// (1/180, the float 0x3bb60b61 at 0x1021a700)

// The x87 instructions the stock code has inline (not the C runtime's functions).
inline double Abil2Fsin( double X ) { double R; __asm__( "fsin" : "=t" (R) : "0" (X) ); return R; }
inline double Abil2Fcos( double X ) { double R; __asm__( "fcos" : "=t" (R) : "0" (X) ); return R; }
inline float Abil2Sqrt( float X ) { float R; __asm__( "fsqrt" : "=t" (R) : "0" (X) ); return R; }
inline double Abil2SqrtD( double X ) { double R; __asm__( "fsqrt" : "=t" (R) : "0" (X) ); return R; }
// fabs as the stock does it: the float's sign bit cleared.
inline float Abil2Abs( float X ) { union { float F; unsigned long U; } V; V.F = X; V.U &= 0x7fffffff; return V.F; }

//
// The C runtime's x87 arc cosine (_CIacos: argument and result on the x87 stack), as the stock code calls it: the
// stock DLL's import (0x1017e2e6) in the hybrid build, so that the very same code runs; the C runtime's otherwise.
//
#if !GLM_HYBRID
extern "C" void _CIacos();
#endif
inline double Abil2Acos( double X )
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

//
// The functions written from the x87 code below (ANodeReach, ABoneRotator2, the look abilities) compute in double:
// the game runs the x87 at 53 bits, so a value the stock keeps in a register is a double, and a value it stores
// (fstps) and loads again is a double set through a float cast (`const double s_xx_n = (float)(...)`, named after the
// stock's stack slot and store: generated by analysis/glmlib/work/x87/x87c.py -d). Float arithmetic in C++ would be
// kept in x87 registers too, but rounded wherever the compiler spills it.
//

// A float another function returned, rounded as the stock rounds it when it stores it (our callee may hand it back
// on the x87 stack unrounded).
inline float Abil2Round( float X )
{
	volatile float Stored = X;
	return Stored;
}

// The order in which a copy of the stock's inline "unit vector" sums the squares: (a*a + b*b) + c*c.
enum EAbil2Sum3
{
	SUM3_XYZ,
	SUM3_XZY,
	SUM3_ZYX,
};

// (X, Y, Z) made a unit vector as the stock's copies do it: the squares summed in the order given, the inverse length
// kept unrounded, each component stored.
inline void Abil2UnitRowD( double X, double Y, double Z, EAbil2Sum3 Order, double Out[3] )
{
	double Sum;
	if( Order==SUM3_XYZ )
		Sum = (X*X + Y*Y) + Z*Z;
	else if( Order==SUM3_XZY )
		Sum = (X*X + Z*Z) + Y*Y;
	else
		Sum = (Z*Z + Y*Y) + X*X;
	double Inv = 1.0 / Abil2SqrtD( Sum );
	Out[0] = (float)(X*Inv);
	Out[1] = (float)(Y*Inv);
	Out[2] = (float)(Z*Inv);
}

//
// The quaternion (x, y, z, w) of unit rows U (Shoemake's, the next-index table 1, 2, 0 of stock 0x1026f164), as the
// stock's inline copies have it, in double: every component stored (float), except, with StoredScale, the trace
// branch's x, which that copy keeps in a register (it stores the scale 0.5/S instead).
//
inline void Abil2RowsQuatD( const double U[3][3], double Q[4], bool StoredScale )
{
	double Trace = (U[2][2] + U[1][1]) + U[0][0];
	if( Trace > 0.0 )
	{
		double S = Abil2SqrtD( Trace + 1.0 );
		Q[3] = (float)(0.5 * S);
		S = 0.5 / S;
		if( StoredScale )
		{
			S = (float)S;
			Q[0] = (U[1][2] - U[2][1]) * S;
		}
		else
			Q[0] = (float)((U[1][2] - U[2][1]) * S);
		Q[1] = (float)((U[2][0] - U[0][2]) * S);
		Q[2] = (float)((U[0][1] - U[1][0]) * S);
	}
	else
	{
		static const int Next[3] = { 1, 2, 0 };
		int i = 0;
		if( U[1][1] > U[0][0] )
			i = 1;
		if( U[2][2] > U[i][i] )
			i = 2;
		int j = Next[i], k = Next[j];
		double S = Abil2SqrtD( (U[i][i] - (U[k][k] + U[j][j])) + 1.0 );
		Q[i] = (float)(0.5 * S);
		if( !(S==0.0) )
			S = 0.5 / S;
		Q[3] = (float)((U[j][k] - U[k][j]) * S);
		Q[j] = (float)((U[j][i] + U[i][j]) * S);
		Q[k] = (float)((U[i][k] + U[k][i]) * S);
	}
}

// (a0*b0 + a1*b1) + a2*b2: the stock sums three products in this order, the pairs in the order a copy has them.
inline float Abil2Dot3( float A0, float B0, float A1, float B1, float A2, float B2 )
{
	return (A0*B0 + A1*B1) + A2*B2;
}

// The identity frame, as the stock code's inline constructor writes it.
inline void Abil2Identity( VCoords3& C )
{
	C.r.vX.x = 1.f; C.r.vX.y = 0.f; C.r.vX.z = 0.f;
	C.r.vY.x = 0.f; C.r.vY.y = 1.f; C.r.vY.z = 0.f;
	C.r.vZ.x = 0.f; C.r.vZ.y = 0.f; C.r.vZ.z = 1.f;
	C.t.x = 0.f; C.t.y = 0.f; C.t.z = 0.f;
	C.s.x = 1.f; C.s.y = 1.f; C.s.z = 1.f;
}

/*-----------------------------------------------------------------------------
	Quaternions (x, y, z, w), as the stock code has them inline.
-----------------------------------------------------------------------------*/

struct FAbil2Quat
{
	float	x, y, z, w;
};

// The rows of the rotation of Q. (Every inline copy in the stock sums these the same way.)
inline void Abil2QuatAxes( const FAbil2Quat& Q, VAxes3& R )
{
	float X2 = Q.x+Q.x, Y2 = Q.y+Q.y, Z2 = Q.z+Q.z, W2 = Q.w+Q.w;
	float XX = Q.x*X2, YY = Q.y*Y2, ZZ = Q.z*Z2;
	float XY = Q.x*Y2, XZ = Q.x*Z2, XW = Q.x*W2;
	float YZ = Q.y*Z2, YW = Q.y*W2, ZW = Q.z*W2;
	R.vX.x = 1.f - (ZZ + YY);
	R.vX.y = ZW + XY;
	R.vX.z = XZ - YW;
	R.vY.x = XY - ZW;
	R.vY.y = 1.f - (ZZ + XX);
	R.vY.z = YZ + XW;
	R.vZ.x = YW + XZ;
	R.vZ.y = YZ - XW;
	R.vZ.z = 1.f - (YY + XX);
}

// How a copy of the stock's "quaternion of three rows" sums each row's squares for its length.
enum EAbil2RowSums
{
	ROWSUMS_XYZ,		// every row (x*x + y*y) + z*z
	ROWSUMS_XZY_ZYX,	// the first row (x*x + z*z) + y*y, the others (z*z + y*y) + x*x
};

// The unit vector of a row, its squares summed as Sums says (Second: the row is not the first).
inline VVec3 Abil2UnitRow( const VVec3& V, EAbil2RowSums Sums, bool Second )
{
	float Sum;
	if( Sums==ROWSUMS_XYZ )
		Sum = (V.x*V.x + V.y*V.y) + V.z*V.z;
	else if( !Second )
		Sum = (V.x*V.x + V.z*V.z) + V.y*V.y;
	else
		Sum = (V.z*V.z + V.y*V.y) + V.x*V.x;
	float Inv = 1.f / Abil2Sqrt( Sum );
	VVec3 Out;
	Out.x = V.x*Inv;
	Out.y = V.y*Inv;
	Out.z = V.z*Inv;
	return Out;
}

//
// The quaternion of a rotation given by rows (Shoemake's, with the next-index table 1, 2, 0 of stock 0x1026f164):
// each row is made a unit vector first. Inline in the stock code (AApplyBoneFrames::AbilityEval has six copies).
//
inline FAbil2Quat Abil2AxesQuat( const VAxes3& R, EAbil2RowSums Sums )
{
	VVec3 Rows[3];
	Rows[0] = Abil2UnitRow( R.vX, Sums, false );
	Rows[1] = Abil2UnitRow( R.vY, Sums, true );
	Rows[2] = Abil2UnitRow( R.vZ, Sums, true );
	const float* M[3] = { &Rows[0].x, &Rows[1].x, &Rows[2].x };
	FAbil2Quat Q;
	float Trace = (M[2][2] + M[1][1]) + M[0][0];
	if( Trace > 0.f )
	{
		float S = Abil2Sqrt( Trace + 1.f );
		Q.w = 0.5f * S;
		S = 0.5f / S;
		Q.x = (M[1][2] - M[2][1]) * S;
		Q.y = (M[2][0] - M[0][2]) * S;
		Q.z = (M[0][1] - M[1][0]) * S;
	}
	else
	{
		static const int Next[3] = { 1, 2, 0 };
		float* V = &Q.x;
		int i = 0;
		if( M[1][1] > M[0][0] )
			i = 1;
		if( M[2][2] > M[i][i] )
			i = 2;
		int j = Next[i], k = Next[j];
		float S = Abil2Sqrt( (M[i][i] - (M[k][k] + M[j][j])) + 1.f );
		V[i] = 0.5f * S;
		if( !(S==0.f) )
			S = 0.5f / S;
		Q.w = (M[j][k] - M[k][j]) * S;
		V[j] = (M[j][i] + M[i][j]) * S;
		V[k] = (M[i][k] + M[k][i]) * S;
	}
	return Q;
}

// How a copy of the stock's slerp sums the dot product and, when it falls back to a straight blend, the length.
enum EAbil2SlerpSums
{
	SLERPSUMS_XZYW,		// dot ((x + z) + y) + w; length ((x + y) + z) + w
	SLERPSUMS_ZYXW,		// dot ((z + y) + x) + w; length ((z + y) + w) + x
};

//
// The blend of quaternions A (weight WA) and B (weight WB), inline in the stock code: A itself when every
// component is within 1e-3; else B is turned to A's side, and the blend is a slerp, or (when the angle is within
// 1e-3 of 0 or pi, or not finite) a straight blend made unit. The comparisons are the stock's, NaN included.
//
inline FAbil2Quat Abil2Slerp( const FAbil2Quat& A, const FAbil2Quat& B, float WA, float WB, EAbil2SlerpSums Sums )
{
	if( Abil2Abs( A.w - B.w ) <= ABIL2_EPSILON && Abil2Abs( A.x - B.x ) <= ABIL2_EPSILON
	&&	Abil2Abs( A.y - B.y ) <= ABIL2_EPSILON && Abil2Abs( A.z - B.z ) <= ABIL2_EPSILON )
		return A;
	float Cos;
	if( Sums==SLERPSUMS_XZYW )
		Cos = ((A.x*B.x + A.z*B.z) + A.y*B.y) + A.w*B.w;
	else
		Cos = ((A.z*B.z + A.y*B.y) + A.x*B.x) + A.w*B.w;
	FAbil2Quat C = B;
	if( (double)Cos < 0.0 )
	{
		Cos = -Cos;
		C.x = -B.x;
		C.y = -B.y;
		C.z = -B.z;
		C.w = -B.w;
	}
	FAbil2Quat Out;
	if( 1.f - Cos > ABIL2_EPSILON )
	{
		float Angle = (float)acos( (double)Cos );
		if( Angle >= ABIL2_EPSILON && ABIL2_PI - Angle >= ABIL2_EPSILON && _finite( (double)Angle ) )
		{
			double Inv = 1.0 / Abil2Fsin( Angle );
			double SA = Abil2Fsin( (double)Angle * (double)WA ) * Inv;
			double SB = Abil2Fsin( (double)Angle * (double)WB ) * Inv;
			Out.w = (float)(C.w*SB + A.w*SA);
			Out.z = (float)(A.z*SA) + (float)(C.z*SB);
			Out.y = (float)(A.y*SA) + (float)(C.y*SB);
			Out.x = (float)(A.x*SA) + (float)(C.x*SB);
			return Out;
		}
	}
	float W = A.w*WA + C.w*WB;
	float Z = A.z*WA + C.z*WB;
	float Y = A.y*WA + C.y*WB;
	float X = A.x*WA + C.x*WB;
	float Sum;
	if( Sums==SLERPSUMS_XZYW )
		Sum = ((X*X + Y*Y) + Z*Z) + W*W;
	else
		Sum = ((Z*Z + Y*Y) + W*W) + X*X;
	float Inv = 1.f / Abil2Sqrt( Sum );
	Out.x = X*Inv;
	Out.y = Y*Inv;
	Out.z = Z*Inv;
	Out.w = W*Inv;
	return Out;
}

/*-----------------------------------------------------------------------------
	Bone frames data (RGemBoneFramesData, GlmModel.h).
-----------------------------------------------------------------------------*/

// A frame's record (16 bytes): where its translations, rotations and scales begin in the data's arrays.
struct FAbil2FrameRecord
{
	unsigned long	mRetailUnknown0;	// 0x00
	unsigned long	mTranslation;		// 0x04: in mTranslations
	unsigned long	mRotation;			// 0x08: in mRotations (5 bytes each)
	unsigned long	mScale;				// 0x0c: in mScales
};
GLM_LAYOUT( sizeof(FAbil2FrameRecord)==0x10 );

//
// A packed unit vector (the low 24 bits of a dword; stock 0x101639d0, register arguments, inline here): x 10 bits
// (11-20, sign bit 23), y 11 bits (0-10, sign bit 22), z what remains of 0x7fe (sign bit 21), made unit.
//
inline VVec3 Abil2UnpackNormal( unsigned long Bits )
{
	long A = (Bits >> 11) & 0x3ff;
	long B = Bits & 0x7ff;
	if( A + B >= 0x7ff )
	{
		A = 0x7ff - A;
		B = 0x7ff - B;
	}
	float X = (float)A;
	float Y = (float)B;
	float Z = (float)(0x7fe - B - A);
	if( Bits & 0x800000 )
		X = -X;
	if( Bits & 0x400000 )
		Y = -Y;
	if( Bits & 0x200000 )
		Z = -Z;
	float Inv = 1.f / Abil2Sqrt( (Z*Z + Y*Y) + X*X );
	VVec3 Out;
	Out.x = X*Inv;
	Out.y = Y*Inv;
	Out.z = Z*Inv;
	return Out;
}

//
// A rotation of a bone frame (5 bytes: a packed axis, then the angle in 65536ths of a turn) as a quaternion (stock
// 0x10163ac0, register arguments, inline here).
//
inline FAbil2Quat Abil2UnpackRotation( const unsigned char* Packed )
{
	unsigned long Bits = (unsigned long)Packed[0] | ((unsigned long)Packed[1] << 8) | ((unsigned long)Packed[2] << 16);
	VVec3 Axis = Abil2UnpackNormal( Bits );
	unsigned long Angle = (unsigned long)Packed[3] | ((unsigned long)Packed[4] << 8);
	double Half = (double)(long)Angle * (double)ABIL2_TURN64K * 0.5;
	float HalfF = (float)Half;
	float S = (float)Abil2Fsin( Half );
	FAbil2Quat Q;
	Q.x = Axis.x*S;
	Q.y = Axis.y*S;
	Q.z = Axis.z*S;
	Q.w = (float)Abil2Fcos( HalfF );
	return Q;
}

} // namespace GLM

#endif
