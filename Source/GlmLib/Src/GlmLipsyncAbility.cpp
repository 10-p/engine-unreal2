/*=============================================================================
	GlmLipsyncAbility.cpp: lip sync (part 6a of the rewrite): the data of a
	lip sync curve (RGemLipsyncCurveData: its text read into a curve of
	weights per viseme) and the ability that applies it (AApplyLipsyncCurve:
	the nodes of the viseme bone frames blended by the weights), written
	from the stock GlmLib.dll; each function names the stock function it is.
	Declarations: GlmAbilities1.h. (The curve object itself and the lexer of
	its text are part 5's: GlmLipsync.h.)

	Hook groups (GLM_HOOKS pieces): `RGemLipsyncCurveData` (with its curves,
	splines and arrays), `AApplyLipsyncCurve`.
=============================================================================*/

#include "GlmAbilities1Private.h"
#include "feast.h"

namespace GLM
{

// The lexer's text buffers (part 5's GEM_LipsyncReadInt/Float/Text write them; LoadText has the readers inline).
GLM_VAR( char[64], GLipsyncIntBuffer, 0x102b73f0 )
GLM_VAR( char[64], GLipsyncFloatBuffer, 0x102b7430 )
GLM_VAR( char[256], GLipsyncNameBuffer, 0x102b7470 )

// The visemes' names (stock table 0x1026f2d0); 0 is silence.
static const char* const GVisemeNames[16] =
{
	"", "Bump", "Cage", "Church", "Earth", "Eat", "Fave", "If", "New", "Oat", "Ox", "Roar", "Size", "Though", "Told", "Wet"
};

// The lexer's token of a minus sign (GlmLipsync.cpp).
enum { LIPTOK_Minus = 4 };

/*-----------------------------------------------------------------------------
	A viseme's curve.
-----------------------------------------------------------------------------*/

// (Stock 0x101580f0: the arrays copied, each element added and copied, as the stock array copies 0x10157360 and
// 0x10157460.)
template<class T> static void LipsyncCopyArray( TDatArray<T>& Array, const TDatArray<T>& Other )
{
	Array.mData = 0;
	Array.mCount = Other.mCount;
	Array.mAlloc = Other.mCount;
	Array.mElemSize = sizeof(T);
	Array.mData = Other.mCount ? (T*)MEM_GetAlloc()->MemMalloc( Array.mAlloc*Array.mElemSize ) : 0;
	Array.mCount = 0;
	for( unsigned long i=0; i<Other.mCount; i++ )
	{
		unsigned long Index = Array.AddUninitialized( 1 );	// (first: the array may move)
		Array.mData[Index] = Other.mData[i];
	}
}
RGemLipsyncCurveData::SSpline::SSpline( const SSpline& Other )
{
	LipsyncCopyArray( mKeys, Other.mKeys );
	LipsyncCopyArray( mPieces, Other.mPieces );
	mBuilt = Other.mBuilt;
}
GLM_HOOK_SYM( 0x101580f0, "??0SSpline@RGemLipsyncCurveData@GLM@@QAE@ABU012@@Z" )

// The destructor out of line (stock 0x10158950).
template<class T> class FLipsyncDestructor
{
public:
	void Destroy() { ((T*)this)->~T(); }
};
GLM_HOOK( 0x10158950, FLipsyncDestructor<RGemLipsyncCurveData::SSpline>::Destroy )

//
// The value at X of the piece from Keys[0] to Keys[1]: c0 + c1 d0 + c2 d0^2 + c3 d0^2 d1, d0 and d1 the distances
// from the two keys (in an array of the library, as the stock code has them). (Stock 0x10158150.)
//
float RGemLipsyncCurveData::SSpline::PieceEval( float X, const VVec3* Keys, const SPiece* Piece )
{
	TDatArray<float> D( 2 );
	D.mData[0] = AbilRound( X - Keys[0].x );
	D.mData[1] = AbilRound( X - Keys[1].x );
	float A = AbilRound( D.mData[0] * Piece->mCoefs[1] + Piece->mCoefs[0] );
	float D00 = D.mData[0] * D.mData[0];
	float Result = AbilRound( D00 * Piece->mCoefs[2] + A + D00 * D.mData[1] * Piece->mCoefs[3] );
	return Result;
}
GLM_HOOK( 0x10158150, RGemLipsyncCurveData::SSpline::PieceEval )

//
// The Newton coefficients of the Hermite cubic through Keys[0] and Keys[1] (values y, slopes z at x): the table of
// divided differences over the nodes x0, x0, x1, x1, its diagonal the coefficients. The table, its rows and the nodes
// are arrays of the library, as the stock code has them. (Stock 0x10158670.)
//
void RGemLipsyncCurveData::SSpline::PieceBuild( const VVec3* Keys, SPiece* Piece )
{
	TDatArray<float> Table( 16 );
	TDatArray<float*> F( 4 );
	F.mData[0] = &Table.mData[0];
	F.mData[1] = &Table.mData[4];
	F.mData[2] = &Table.mData[8];
	F.mData[3] = &Table.mData[12];
	TDatArray<float> Z( 4 );
	Z.mData[0] = Keys[0].x;
	Z.mData[1] = Keys[0].x;
	F.mData[0][0] = Keys[0].y;
	F.mData[1][0] = Keys[0].y;
	F.mData[1][1] = Keys[0].z;
	Z.mData[2] = Keys[1].x;
	Z.mData[3] = Keys[1].x;
	F.mData[2][0] = Keys[1].y;
	F.mData[3][0] = Keys[1].y;
	F.mData[3][1] = Keys[1].z;
	F.mData[2][1] = AbilRound( (F.mData[2][0] - F.mData[1][0]) / (Z.mData[2] - Z.mData[1]) );
	for( unsigned long i=2; i<4; i++ )
		for( unsigned long j=2; j<=i; j++ )
			F.mData[i][j] = AbilRound( (F.mData[i][j-1] - F.mData[i-1][j-1]) / (Z.mData[i] - Z.mData[i-j]) );
	Piece->mCoefs[0] = F.mData[0][0];
	Piece->mCoefs[1] = F.mData[1][1];
	Piece->mCoefs[2] = F.mData[2][2];
	Piece->mCoefs[3] = F.mData[3][3];
}
GLM_HOOK( 0x10158670, RGemLipsyncCurveData::SSpline::PieceBuild )

// (Stock 0x101593a0: at least two keys.)
bool RGemLipsyncCurveData::SSpline::SplineBuild()
{
	if( mKeys.mCount<2 )
		return false;
	unsigned long Num = mKeys.mCount - 1;
	mPieces.SetCountExact( Num );		// (stock 0x10156980)
	for( unsigned long i=0; i<Num; i++ )
		PieceBuild( &mKeys.mData[i], &mPieces.mData[i] );
	return true;
}
GLM_HOOK( 0x101593a0, RGemLipsyncCurveData::SSpline::SplineBuild )

// The piece of the first key past X (the last piece past the end). (Stock 0x101594a0.)
float RGemLipsyncCurveData::SSpline::SplineEval( float X )
{
	if( !mBuilt )
	{
		if( !SplineBuild() )
			return 0.f;
		mBuilt = true;
	}
	unsigned long Last = mPieces.mCount - 1;
	for( unsigned long i=0; i<mPieces.mCount; i++ )
		if( X < mKeys.mData[i+1].x || i==Last )
			return PieceEval( X, &mKeys.mData[i], &mPieces.mData[i] );
	return 0.f;
}
GLM_HOOK( 0x101594a0, RGemLipsyncCurveData::SSpline::SplineEval )

// The curves' arrays (stock 0x10159060 count constructor, 0x10159320 adder, 0x10159520 remover, 0x1015a650
// destructor) and the work arrays of a piece (0x101581f0 destructor of the rows).
template<class T> class FLipsyncArray : public TDatArray<T>
{
public:
	void AddNew( unsigned long Num )	{ TDatArray<T>::Add( Num ); }
};
GLM_HOOK( 0x10159060, FScriptArray<RGemLipsyncCurveData::SCurve>::Construct )
GLM_HOOK( 0x10159320, FLipsyncArray<RGemLipsyncCurveData::SCurve>::AddNew )
GLM_HOOK( 0x10159520, FScriptArray<RGemLipsyncCurveData::SCurve>::RemoveAt )
GLM_HOOK( 0x1015a650, FScriptArray<RGemLipsyncCurveData::SCurve>::Destroy )
GLM_HOOK( 0x101581f0, FScriptArray<float*>::Destroy )

//
// The frame of a node at Frame: its 16 viseme frames weighted by the curves (silence, viseme 0, takes what the others
// leave, or nothing when their weights sum to 1 or more: then they are scaled to sum 1). The translations are
// blended straight; the rotations by angles: from each frame's axes a pitch and a yaw (from its third row; no yaw when
// that row is within 1e-3 of vertical) and a roll (the first two rows turned back by the pitch and the yaw), each
// weighted and summed, then made back into axes by three rotations about the axes, each made from an axis and an
// angle by the stock's inline quaternion code (the axes made unit and 0 x, 0 y terms kept: the stock computes them).
// Scale 1. (Stock 0x101595e0. Floating point as the stock's x87 code has it: what the stock keeps in a register is a
// double here, what it stores a float; the products and sums are written out in its order, its temporaries
// numbered.)
//
VCoords3* RGemLipsyncCurveData::CCurves::CurvesBlend( VCoords3* Result, float Frame, const VCoords3* Frames )
{
	// The weights.
	TDatArray<float> Weights( 16 );
	float Sum = 0.f;
	for( unsigned long Viseme=1; Viseme<16; Viseme++ )
	{
		SCurve& Curve = mData[Viseme];
		if( Frame < Curve.mMin || Frame > Curve.mMax )
			Weights.mData[Viseme] = 0.f;
		else
			Weights.mData[Viseme] = Curve.mSpline.SplineEval( Frame );
		if( Weights.mData[Viseme] < 0.f )
			Weights.mData[Viseme] = 0.f;
		Sum = (float)((double)Sum + Weights.mData[Viseme]);
	}
	if( Sum < 1.f )
		Weights.mData[0] = (float)(1.0 - Sum);
	else
	{
		double Inv = 1.0 / Sum;
		Weights.mData[0] = 0.f;
		for( unsigned long Viseme=1; Viseme<16; Viseme++ )
			Weights.mData[Viseme] = (float)(Inv * Weights.mData[Viseme]);
	}

	// The constants the stock computes: within 1e-3 of vertical; the sine and cosine of 0; the length of a unit axis.
	float Limit = (float)(1.0 - 0.001f);
	float Sin0 = (float)AbilFsin( 0.0 );
	float Cos0 = (float)AbilFcos( 0.0 );
	double LenD = AbilFsqrt( 1.0 );
	float Len = (float)LenD;
	float InvLen = (float)(1.0 / LenD);
	float InvLen0 = (float)((double)InvLen * 0.f);

	// The sums: translation (x, y in registers, z stored), pitch and roll (in registers), yaw (stored).
	double Tx = 0.f, Ty = 0.f, Roll = 0.f, Pitch = 0.f;
	float TzSum = 0.f, YawSum = 0.f;
	for( unsigned long Viseme=0; Viseme<16; Viseme++ )
	{
		const VCoords3& F = Frames[Viseme];
		float W = Weights.mData[Viseme];
		float f2 = (float)((double)W * F.t.z);
		float f4 = (float)((double)W * F.t.y);
		Tx = (double)Tx + ((double)W * F.t.x);
		Ty = (double)Ty + f4;
		TzSum = (float)((double)TzSum + f2);
		float f14 = (float)(AbilFsqrt((((double)F.r.vZ.z * F.r.vZ.z) + ((double)F.r.vZ.x * F.r.vZ.x))));
		float f17 = (float)(-(AbilFpatan(F.r.vZ.y, f14)));
		float f21 = (float)((((double)F.r.vZ.x + F.r.vZ.z) * 0.f) + F.r.vZ.y);
		double Yaw = 0.f;
		if( __builtin_fabsf( f21 ) < Limit )
			Yaw = AbilFpatan( F.r.vZ.x, F.r.vZ.z );
		double t23 = 1.0 / Len;
		double t24 = 0.0 * t23;
		float f25 = (float)(t24);
		float f26 = (float)(t24);
		double t27 = (double)Sin0 * f25;
		float f29 = (float)((double)f26 * Sin0);
		float f31 = (float)(t23 * Sin0);
		float f33 = (float)(t27 + t27);
		float f35 = (float)((double)f29 + f29);
		float f37 = (float)((double)f31 + f31);
		float f39 = (float)((double)Cos0 + Cos0);
		float f41 = (float)((double)f33 * t27);
		float f43 = (float)((double)f29 * f35);
		float f45 = (float)((double)f31 * f37);
		float f47 = (float)((double)f35 * t27);
		float f49 = (float)((double)f37 * t27);
		float f51 = (float)((double)f39 * t27);
		double t52 = (double)f29 * f37;
		double t53 = (double)f39 * f29;
		float f55 = (float)((double)f39 * f31);
		float f58 = (float)(1.0 - ((double)f45 + f43));
		float f60 = (float)((double)f55 + f47);
		float f62 = (float)((double)f49 - t53);
		float f64 = (float)((double)f47 - f55);
		float f67 = (float)(1.0 - ((double)f45 + f41));
		float f69 = (float)(t52 + f51);
		float f71 = (float)(t53 + f49);
		float f78 = (float)((((1.0 - ((double)f43 + f41)) + f69) * 0.f) + f62);
		double t81 = (((t52 - f51) + f67) * 0.f) + f60;
		float f85 = (float)((((double)f71 + f64) * 0.f) + f58);
		float f87 = (float)(1.0 / Len);
		double t88 = (double)f87 * 0.f;
		float f89 = (float)(t88);
		float f90 = (float)(t88);
		double t91 = (double)f17 * 0.5f;
		double t92 = AbilFsin(t91);
		float f93 = (float)(t92);
		float f95 = (float)(t92 * f87);
		float f97 = (float)((double)f93 * f89);
		float f99 = (float)((double)f93 * f90);
		float f101 = (float)(AbilFcos(t91));
		float f104 = (float)((double)f97 + f97);
		float f106 = (float)((double)f99 + f99);
		float f108 = (float)((double)f101 + f101);
		float f110 = (float)(((double)f95 + f95) * f95);
		double t111 = (double)f104 * f97;
		float f113 = (float)((double)f106 * f99);
		float f115 = (float)((double)f104 * f95);
		float f117 = (float)((double)f106 * f95);
		float f119 = (float)((double)f108 * f95);
		float f121 = (float)((double)f106 * f97);
		float f123 = (float)((double)f108 * f97);
		float f125 = (float)((double)f108 * f99);
		float f128 = (float)(1.0 - ((double)f113 + t111));
		float f130 = (float)((double)f125 + f115);
		float f132 = (float)((double)f117 - f123);
		float f134 = (float)((double)f115 - f125);
		float f137 = (float)(1.0 - ((double)f113 + f110));
		float f139 = (float)((double)f121 + f119);
		float f141 = (float)((double)f123 + f117);
		float f143 = (float)((double)f121 - f119);
		float f146 = (float)(1.0 - (t111 + f110));
		float f152 = (float)((((double)f78 * f146) + (t81 * f139)) + ((double)f85 * f132));
		float f158 = (float)((((double)f78 * f143) + (t81 * f137)) + ((double)f85 * f130));
		float f164 = (float)((((double)f128 * f85) + ((double)f141 * f78)) + ((double)f134 * t81));
		double t165 = Yaw * 0.5f;
		float f166 = (float)(t165);
		double t167 = AbilFsin(t165);
		float f168 = (float)(t167);
		float f170 = (float)(t167 * InvLen0);
		float f172 = (float)((double)f168 * InvLen);
		float f174 = (float)((double)f168 * InvLen0);
		double t175 = AbilFcos(f166);
		float f178 = (float)((double)f172 + f172);
		float f180 = (float)((double)f174 + f174);
		float f182 = (float)(t175 + t175);
		float f184 = (float)(((double)f170 + f170) * f170);
		double t185 = (double)f178 * f172;
		double t186 = (double)f180 * f174;
		float f188 = (float)((double)f178 * f170);
		float f190 = (float)((double)f180 * f170);
		float f192 = (float)((double)f182 * f170);
		float f194 = (float)((double)f180 * f172);
		float f196 = (float)((double)f182 * f172);
		float f198 = (float)((double)f182 * f174);
		float f201 = (float)(1.0 - (t186 + t185));
		float f203 = (float)((double)f198 + f188);
		float f205 = (float)((double)f190 - f196);
		float f207 = (float)((double)f188 - f198);
		float f210 = (float)(1.0 - (t186 + f184));
		float f212 = (float)((double)f194 + f192);
		float f214 = (float)((double)f196 + f190);
		float f216 = (float)((double)f194 - f192);
		float f224 = (float)((((double)f152 * (1.0 - (t185 + f184))) + ((double)f158 * f212)) + ((double)f164 * f205));
		float f230 = (float)((((double)f152 * f216) + ((double)f158 * f210)) + ((double)f164 * f203));
		double t235 = (((double)f201 * f164) + ((double)f214 * f152)) + ((double)f207 * f158);
		float f236 = (float)(t235);
		double t248 = -(AbilFpatan((((t235 * F.r.vY.x) + ((double)f230 * F.r.vY.y)) + ((double)f224 * F.r.vY.z)), ((((double)f236 * F.r.vX.x) + ((double)f230 * F.r.vX.y)) + ((double)f224 * F.r.vX.z))));
		Roll = (double)Roll + (t248 * W);
		Pitch = (double)Pitch + ((double)f17 * W);
		YawSum = (float)((Yaw * W) + YawSum);
	}

	// The axes of the summed angles: the roll's rotation, then the pitch's, then the yaw's.
	double t1 = 1.0 / Len;
	double t2 = 0.0 * t1;
	float f3 = (float)(t2);
	float f4 = (float)(t1);
	double t5 = (double)Roll * 0.5f;
	float f6 = (float)(t5);
	double t7 = AbilFsin(t5);
	float f8 = (float)(t7);
	float f10 = (float)(t7 * f3);
	double t11 = t2 * f8;
	double t12 = (double)f8 * f4;
	double t13 = AbilFcos(f6);
	float f15 = (float)((double)f10 + f10);
	float f17 = (float)(t11 + t11);
	float f19 = (float)(t12 + t12);
	float f21 = (float)(t13 + t13);
	float f23 = (float)((double)f15 * f10);
	float f25 = (float)((double)f17 * t11);
	float f27 = (float)((double)f19 * t12);
	float f29 = (float)((double)f17 * f10);
	float f31 = (float)((double)f19 * f10);
	float f33 = (float)((double)f21 * f10);
	float f35 = (float)((double)f19 * t11);
	float f37 = (float)((double)f21 * t11);
	double t38 = (double)f21 * t12;
	double t40 = 1.0 - ((double)f27 + f25);
	double t41 = t38 + f29;
	float f43 = (float)((double)f31 - f37);
	float f45 = (float)((double)f29 - t38);
	float f48 = (float)(1.0 - ((double)f27 + f23));
	float f50 = (float)((double)f35 + f33);
	float f52 = (float)((double)f37 + f31);
	float f54 = (float)((double)f35 - f33);
	float f57 = (float)(1.0 - ((double)f25 + f23));
	float f59 = (float)((double)f50 * 0.f);
	double t60 = (double)f43 * 0.f;
	float f61 = (float)(t60);
	float f64 = (float)((t60 + f59) + f57);
	float f66 = (float)((double)f48 * 0.f);
	double t67 = 0.0 * t41;
	float f68 = (float)(t67);
	float f71 = (float)((t67 + f66) + f54);
	float f73 = (float)((double)f45 * 0.f);
	double t74 = t40 * 0.f;
	float f75 = (float)(t74);
	float f78 = (float)((t74 + f73) + f52);
	double t79 = (double)f57 * 0.f;
	float f80 = (float)(t79);
	float f83 = (float)((t79 + f61) + f50);
	double t84 = (double)f54 * 0.f;
	float f85 = (float)(t84);
	float f88 = (float)((t84 + f68) + f48);
	double t89 = (double)f52 * 0.f;
	float f90 = (float)(t89);
	float f93 = (float)((t89 + f75) + f45);
	float f96 = (float)(((double)f80 + f59) + f43);
	float f99 = (float)(((double)f85 + f66) + t41);
	float f102 = (float)(((double)f90 + f73) + t40);
	double t103 = 1.0 / Len;
	float f104 = (float)(t103);
	double t105 = t103 * 0.f;
	float f106 = (float)(t105);
	float f107 = (float)(t105);
	double t108 = (double)Pitch * 0.5f;
	double t109 = AbilFsin(t108);
	float f111 = (float)((double)f104 * t109);
	float f113 = (float)((double)f106 * t109);
	double t114 = t109 * f107;
	double t115 = AbilFcos(t108);
	float f118 = (float)((double)f113 + f113);
	float f120 = (float)(t114 + t114);
	float f122 = (float)(t115 + t115);
	float f124 = (float)(((double)f111 + f111) * f111);
	float f126 = (float)((double)f118 * f113);
	float f128 = (float)((double)f120 * t114);
	float f130 = (float)((double)f118 * f111);
	float f132 = (float)((double)f120 * f111);
	float f134 = (float)((double)f122 * f111);
	float f136 = (float)((double)f120 * f113);
	float f138 = (float)((double)f122 * f113);
	double t139 = t114 * f122;
	double t141 = 1.0 - ((double)f128 + f126);
	double t142 = t139 + f130;
	double t143 = (double)f132 - f138;
	float f145 = (float)((double)f130 - t139);
	float f148 = (float)(1.0 - ((double)f128 + f124));
	float f150 = (float)((double)f136 + f134);
	float f152 = (float)((double)f138 + f132);
	float f154 = (float)((double)f136 - f134);
	float f157 = (float)(1.0 - ((double)f126 + f124));
	float f163 = (float)((((double)f64 * f157) + ((double)f71 * f150)) + ((double)f78 * t143));
	float f169 = (float)((((double)f64 * f154) + ((double)f71 * f148)) + ((double)f78 * t142));
	float f175 = (float)(((t141 * f78) + ((double)f145 * f71)) + ((double)f152 * f64));
	float f181 = (float)((((double)f83 * f157) + ((double)f88 * f150)) + ((double)f93 * t143));
	float f187 = (float)((((double)f83 * f154) + ((double)f88 * f148)) + ((double)f93 * t142));
	float f193 = (float)(((t141 * f93) + ((double)f145 * f88)) + ((double)f152 * f83));
	float f199 = (float)((((double)f96 * f157) + ((double)f99 * f150)) + ((double)f102 * t143));
	float f205 = (float)((((double)f96 * f154) + ((double)f99 * f148)) + ((double)f102 * t142));
	float f211 = (float)(((t141 * f102) + ((double)f152 * f96)) + ((double)f145 * f99));
	double t212 = 1.0 / Len;
	double t213 = 0.0 * t212;
	float f214 = (float)(t213);
	float f215 = (float)(t212);
	double t216 = (double)YawSum * 0.5f;
	double t217 = AbilFsin(t216);
	float f219 = (float)((double)f214 * t217);
	float f221 = (float)((double)f215 * t217);
	float f223 = (float)(t213 * t217);
	double t224 = AbilFcos(t216);
	float f227 = (float)((double)f221 + f221);
	float f229 = (float)((double)f223 + f223);
	float f231 = (float)(t224 + t224);
	double t232 = ((double)f219 + f219) * f219;
	double t233 = (double)f221 * f227;
	double t234 = (double)f223 * f229;
	double t235 = (double)f219 * f227;
	float f237 = (float)((double)f219 * f229);
	float f239 = (float)((double)f219 * f231);
	float f241 = (float)((double)f221 * f229);
	float f243 = (float)((double)f221 * f231);
	double t244 = (double)f223 * f231;
	float f247 = (float)(1.0 - (t234 + t233));
	float f249 = (float)(t244 + t235);
	float f251 = (float)((double)f237 - f243);
	float f253 = (float)(t235 - t244);
	float f256 = (float)(1.0 - (t234 + t232));
	float f258 = (float)((double)f241 + f239);
	float f260 = (float)((double)f243 + f237);
	float f262 = (float)((double)f241 - f239);
	float f265 = (float)(1.0 - (t233 + t232));
	float f291 = (float)((((double)f181 * f262) + ((double)f187 * f256)) + ((double)f193 * f249));
	float f297 = (float)((((double)f181 * f260) + ((double)f187 * f253)) + ((double)f193 * f247));
	float f303 = (float)((((double)f199 * f265) + ((double)f258 * f205)) + ((double)f251 * f211));
	float f309 = (float)((((double)f199 * f262) + ((double)f256 * f205)) + ((double)f249 * f211));
	float f315 = (float)((((double)f199 * f260) + ((double)f247 * f211)) + ((double)f253 * f205));
	float f316 = (float)((((double)f181 * f265) + ((double)f187 * f258)) + ((double)f193 * f251));
	float f317 = (float)((((double)f163 * f260) + ((double)f169 * f253)) + ((double)f175 * f247));
	float f318 = (float)((((double)f163 * f262) + ((double)f169 * f256)) + ((double)f175 * f249));
	float f319 = (float)((((double)f163 * f265) + ((double)f169 * f258)) + ((double)f175 * f251));
	float f320 = (float)(Tx);
	float f321 = (float)(Ty);
	Result->r.vX.x = f315;
	Result->r.vX.y = f309;
	Result->r.vX.z = f303;
	Result->r.vY.x = f297;
	Result->r.vY.y = f291;
	Result->r.vY.z = f316;
	Result->r.vZ.x = f317;
	Result->r.vZ.y = f318;
	Result->r.vZ.z = f319;
	Result->t.x = f320;
	Result->t.y = f321;
	Result->t.z = TzSum;
	Result->s.x = 1.f;
	Result->s.y = 1.f;
	Result->s.z = 1.f;
	return Result;
}
GLM_HOOK( 0x101595e0, RGemLipsyncCurveData::CCurves::CurvesBlend )

/*-----------------------------------------------------------------------------
	RGemLipsyncCurveData.
-----------------------------------------------------------------------------*/

// (Stock 0x1015a750: 16 curves.)
RGemLipsyncCurveData::RGemLipsyncCurveData()
{
	((FLipsyncArray<SCurve>&)mCurves).AddNew( 16 );
}
GLM_HOOK_SYM( 0x1015a750, "??0RGemLipsyncCurveData@GLM@@QAE@XZ" )
// (Stock 0x1015a7d0.)
RGemLipsyncCurveData::~RGemLipsyncCurveData()
{}
GLM_HOOK_SYM( 0x1015a7d0, "??1RGemLipsyncCurveData@GLM@@UAE@XZ" )
GLM_HOOK( 0x1015a8e0, FScriptDeleter<RGemLipsyncCurveData>::Delete )

// (Stock 0x1015aa40.)
RGemLipsyncCurveData* RGemLipsyncCurveData::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemLipsyncCurveData) );
	memset( Memory, 0, sizeof(RGemLipsyncCurveData) );
	return Memory ? GlmConstruct<RGemLipsyncCurveData>( Memory ) : 0;
}
GLM_HOOK( 0x1015aa40, RGemLipsyncCurveData::StaticNew )

// (Stock 0x1015aaa0: class flag 1, no StaticClassInit.)
RGemObjectDataClass* RGemLipsyncCurveData::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RGemObjectDataClass::StaticNew();
		sClass->ClassInit( "RGemLipsyncCurveData", RGemObjectData::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemObjectData::StaticGetClass(), 0 );
		StaticGetClass()->mVersion = 1;
	}
	return sClass;
}
GLM_HOOK( 0x1015aaa0, RGemLipsyncCurveData::StaticGetClass )
// (Stock 0x1015ac20.)
RClass* RGemLipsyncCurveData::GetClass()		{ return StaticGetClass(); }
GLM_HOOK_SYM( 0x1015ac20, "?GetClass@RGemLipsyncCurveData@GLM@@UAEPAVRClass@2@XZ" )
// (Stock 0x1015ac00.)
GLM_HOOK( 0x1015ac00, GlmCast<RGemLipsyncCurveData> )

// The text (TextLength bytes) and its curves: a ".sync" source is read as such, anything else as an exported
// "Function Curve". (Stock 0x1015ac30.)
bool RGemLipsyncCurveData::GemObjDataLoad( IFileRead* File, unsigned long Version )
{
	if( !File )
		return false;
	if( Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GlmCast<RGemObject>( (RObject*)mParent )->mAttributes;
	long Length = Attrs->AttrGetInt( Attrs->AttrFind( "TextLength", 0 ), 0 );
	if( !Length )
		return true;
	mText.SetCountExact( Length + 1 );		// (stock 0x1006df00)
	File->FileRead( mText.mData, Length );
	mText.mData[Length] = 0;
	bool Sync = false;
	if( !_stricmp( STR_FileExt( Attrs->AttrGetString( Attrs->AttrFind( "SrcFileName", 0 ), "" ) ), "sync" ) )
		Sync = true;
	LoadText( mText.mData, Sync );
	return true;
}
GLM_HOOK_SYM( 0x1015ac30, "?GemObjDataLoad@RGemLipsyncCurveData@GLM@@UAE_NPAVIFileRead@2@K@Z" )

// (Stock 0x1015ad10: the text as it is.)
bool RGemLipsyncCurveData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	if( !File )
		return false;
	IGemAttrTable* Attrs = GlmCast<RGemObject>( (RObject*)mParent )->mAttributes;
	long Length = Attrs->AttrGetInt( Attrs->AttrFind( "TextLength", 0 ), 0 );
	if( Length )
		File->FileWrite( mText.mData, Length );
	return true;
}
GLM_HOOK_SYM( 0x1015ad10, "?GemObjDataSave@RGemLipsyncCurveData@GLM@@UAE_NPAVIFileWrite@2@PAVIGemFixupTable@2@@Z" )

// The next token's text into the name buffer.
static void LipsyncTokenName( FEAST::ILexLexer* Lexer )
{
	FEAST::SLexToken Token;
	Lexer->LexGetToken( &Token, true );
	sprintf( GLipsyncNameBuffer(), "%0.*s", (int)Token.mLexemeLen, Token.mLexeme );
}

// The viseme of the name buffer; 0 (silence, which has no curve) when it is none.
static unsigned long LipsyncViseme()
{
	unsigned long Viseme;
	for( Viseme=0; Viseme<16; Viseme++ )
		if( !_stricmp( GLipsyncNameBuffer(), GVisemeNames[Viseme] ) )
			return Viseme;
	return 0;
}

//
// The curves from the text: either a ".sync" source (Sync: a line, then the frame rate and count, then per viseme
// its name, its count of keys and their frames, values and slopes in hundredths), or an exported "Function Curve"
// (frames in thousandths of a second at 30 frames a second). False, with a line in the log, when the text is not
// one of them. (Stock 0x101589a0, "LoadVisemeText".)
//
bool RGemLipsyncCurveData::LoadText( const char* Text, bool Sync )
{
	if( !Text || !*Text )
	{
		LOG_Warnf( (char*)"LoadVisemeText: No Text" );
		return false;
	}
	mFrameRate = 0.f;
	mFrameCount = 0.f;
	for( unsigned long i=0; i<16; i++ )
	{
		mCurves.mData[i].mMin = 3.40282347e+38f;
		mCurves.mData[i].mMax = -3.40282347e+38f;
		mCurves.mData[i].mSpline = SSpline();
	}
	FEAST::ILexLexer* Lexer = GEM_LipsyncLexer();
	Lexer->LexSetText( Text, 0, 0, 4 );
	FEAST::SLexToken Next;
	if( Sync )
	{
		while( Lexer->LexGetChar( true )!='\n' );
		mFrameRate = GEM_LipsyncReadFloat( Lexer );
		mFrameCount = GEM_LipsyncReadFloat( Lexer );
		while( Lexer->LexGetToken( &Next, false ) )
		{
			LipsyncTokenName( Lexer );
			unsigned long Viseme = LipsyncViseme();
			if( !Viseme )
			{
				LOG_Warnf( (char*)"Unrecognized viseme name \"%s\"", GLipsyncNameBuffer() );
				return false;
			}
			SCurve& Curve = mCurves.mData[Viseme];
			unsigned long Num = GEM_LipsyncReadInt( Lexer );
			Curve.mSpline.mKeys.SetCountExact( Num );		// (stock 0x10156430)
			for( unsigned long k=0; k<Num; k++ )
			{
				VVec3& Key = Curve.mSpline.mKeys.mData[k];
				Key.x = GEM_LipsyncReadFloat( Lexer );
				Key.y = GEM_LipsyncReadFloat( Lexer ) * 0.00999999978f;
				Key.z = GEM_LipsyncReadFloat( Lexer ) * 0.00999999978f;
				if( Key.x < Curve.mMin )
					Curve.mMin = Key.x;
				if( Key.x > Curve.mMax )
					Curve.mMax = Key.x;
			}
		}
		return true;
	}
	while( Lexer->LexGetChar( true )!='\n' );
	unsigned long Frames = GEM_LipsyncReadInt( Lexer );
	LipsyncTokenName( Lexer );
	const char* Word;
	if( _stricmp( GLipsyncNameBuffer(), "Function" ) || (Word = GEM_LipsyncReadText( Lexer ))==0 || _stricmp( Word, "Curve" ) )
	{
		LOG_Warnf( (char*)"LoadVisemeText: Text must be in \"Function Curve\" format" );
		return false;
	}
	unsigned long Curves = GEM_LipsyncReadInt( Lexer );
	for( unsigned long n=Curves; n; n-- )
		LipsyncTokenName( Lexer );
	for( unsigned long n=GEM_LipsyncReadInt( Lexer ); n; n-- )
		LipsyncTokenName( Lexer );
	mFrameRate = 30.f;
	mFrameCount = (float)Frames * 0.0299999993f;
	for( unsigned long Done=0; Lexer->LexGetToken( &Next, false ); Done++ )
	{
		if( Done>=Curves )
			break;
		LipsyncTokenName( Lexer );
		unsigned long Viseme = LipsyncViseme();
		if( !Viseme )
		{
			LOG_Warnf( (char*)"LoadVisemeText: Unrecognized viseme name \"%s\"", GLipsyncNameBuffer() );
			return false;
		}
		SCurve& Curve = mCurves.mData[Viseme];
		unsigned long Num = GEM_LipsyncReadInt( Lexer );
		Curve.mSpline.mKeys.SetCountExact( Num );		// (stock 0x10156430)
		for( unsigned long k=0; k<Num; k++ )
		{
			VVec3& Key = Curve.mSpline.mKeys.mData[k];
			FEAST::SLexToken Token;
			// (GEM_LipsyncReadInt, GEM_LipsyncReadFloat inline.)
			bool Minus = false;
			if( Lexer->LexGetToken( &Token, false )==LIPTOK_Minus )
			{
				Lexer->LexGetToken( &Token, true );
				Minus = true;
			}
			Lexer->LexGetToken( &Token, true );
			sprintf( GLipsyncIntBuffer(), "%0.*s", (int)Token.mLexemeLen, Token.mLexeme );
			long Milliseconds = atoi( GLipsyncIntBuffer() );
			if( Minus )
				Milliseconds = -Milliseconds;
			Key.x = (float)Milliseconds * mFrameRate * 0.00100000005f;
			Minus = false;
			if( Lexer->LexGetToken( &Token, false )==LIPTOK_Minus )
			{
				Lexer->LexGetToken( &Token, true );
				Minus = true;
			}
			Lexer->LexGetToken( &Token, true );
			sprintf( GLipsyncFloatBuffer(), "%0.*s", (int)Token.mLexemeLen, Token.mLexeme );
			double Value = atof( GLipsyncFloatBuffer() );
			Key.y = (float)(Minus ? -Value : Value);
			Minus = false;
			if( Lexer->LexGetToken( &Token, false )==LIPTOK_Minus )
			{
				Lexer->LexGetToken( &Token, true );
				Minus = true;
			}
			Lexer->LexGetToken( &Token, true );
			sprintf( GLipsyncFloatBuffer(), "%0.*s", (int)Token.mLexemeLen, Token.mLexeme );
			Value = atof( GLipsyncFloatBuffer() );
			Key.z = (float)(Minus ? -Value : Value);
			if( Key.x < Curve.mMin )
				Curve.mMin = Key.x;
			if( Key.x > Curve.mMax )
				Curve.mMax = Key.x;
		}
	}
	return true;
}
GLM_HOOK( 0x101589a0, RGemLipsyncCurveData::LoadText )

/*-----------------------------------------------------------------------------
	AApplyLipsyncCurve.
-----------------------------------------------------------------------------*/

// (Stock 0x101582d0.)
AApplyLipsyncCurve::AApplyLipsyncCurve()
:	mCurve( 0 )
,	mBoneFrames( 0 )
{}
GLM_HOOK_SYM( 0x101582d0, "??0AApplyLipsyncCurve@GLM@@QAE@XZ" )
// (Stock 0x101583e0.)
AApplyLipsyncCurve::~AApplyLipsyncCurve()
{}
GLM_HOOK_SYM( 0x101583e0, "??1AApplyLipsyncCurve@GLM@@UAE@XZ" )
GLM_HOOK( 0x10158540, FScriptDeleter<AApplyLipsyncCurve>::Delete )
GLM_HOOK( 0x10158060, FScriptArray<AApplyLipsyncCurve::SBoneFrames>::Destroy )

// (Stock 0x10159000.)
AApplyLipsyncCurve* AApplyLipsyncCurve::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(AApplyLipsyncCurve) );
	memset( Memory, 0, sizeof(AApplyLipsyncCurve) );
	return Memory ? GlmConstruct<AApplyLipsyncCurve>( Memory ) : 0;
}
GLM_HOOK( 0x10159000, AApplyLipsyncCurve::StaticNew )

// (Stock 0x1015ab70.)
AClass* AApplyLipsyncCurve::StaticGetClass()
{
	if( !sClass )
	{
		sClass = AClass::StaticNew();
		sClass->ClassInit( "AApplyLipsyncCurve", AAbility::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( AAbility::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x1015ab70, AApplyLipsyncCurve::StaticGetClass )
// (Stock 0x1015ca30.)
RClass* AApplyLipsyncCurve::GetClass()		{ return StaticGetClass(); }
GLM_HOOK_SYM( 0x1015ca30, "?GetClass@AApplyLipsyncCurve@GLM@@UAEPAVRClass@2@XZ" )
// (Stock 0x1015ca40, 0x1015aa20.)
GLM_HOOK( 0x1015ca40, GlmCast<RGemLipsyncCurve> )
GLM_HOOK( 0x1015aa20, GlmCast<RGemBoneFrames> )

// (Stock 0x1015a940.)
void AApplyLipsyncCurve::StaticClassInit()
{
	AClass* Class = StaticGetClass();
	Class->mNames[0] = "ApplyLipsyncCurve";
	Class->mNames[1] = "Apply Lipsync Curve";
	StaticGetClass()->AbilityClassSetCategoryName( "Node Abilities" );
	StaticGetClass()->mDescription = "Applies viseme frame transforms based on a lipsync curve object";
	StaticGetClass()->AbilityClassAddParamObject( "LipsyncCurve", 1, "Lipsinc Curve object to apply" );
	StaticGetClass()->AbilityClassAddParamObject( "VisemeBoneFrames", 1, "Bone frames object with viseme base poses" );
	StaticGetClass()->AbilityClassAddParamFloat( "RateMultiplier", 1, "Multiplies the script playrate by this amount to determine sequence playrate" )->ParamGetValue( 0, true )->ValueSetFloat( 1.f );
	StaticGetClass()->AbilityClassAddParamFloat( "StartFrame", 1, "Frame from which to start playing the animation sequence" )->ParamGetValue( 0, true )->ValueSetFloat( 0.f );
}
GLM_HOOK( 0x1015a940, AApplyLipsyncCurve::StaticClassInit )

//
// The curve and the viseme bone frames (16 frames, a pose each), and for each bone of the frames the entity's node of
// that name with its frame in each pose. (Stock 0x1015caa0.)
//
bool AApplyLipsyncCurve::AbilityInit()
{
	mCurve.Set( GlmCast<RGemLipsyncCurve>( AbilParam( mParams, "LipsyncCurve" )->ValueGetObject() ) );
	mBoneFrames.Set( (RObject*)0 );
	if( GlmCast<RGemLipsyncCurve>( mCurve.mLink->mObject ) )
		mBoneFrames.Set( GlmCast<RGemBoneFrames>( AbilParam( mParams, "VisemeBoneFrames" )->ValueGetObject() ) );
	mRate = AbilParam( mParams, "RateMultiplier" )->ValueGetFloat();
	mStartFrame = AbilParam( mParams, "StartFrame" )->ValueGetFloat();
	if( !GlmCast<RGemBoneFrames>( mBoneFrames.mLink->mObject ) )
		return false;
	if( !AbilEntity( mThread ) )
		return false;
	IGemAttrTable* Attrs = GlmCast<RGemBoneFrames>( mBoneFrames.mLink->mObject )->mAttributes;
	if( Attrs->AttrGetInt( Attrs->AttrFind( "FrameCount", 0 ), 0 ) < 16 )
	{
		LOG_Warnf( (char*)"Viseme animation needs %d frames", 16 );
		return false;
	}
	RGemBoneFramesData* Data = GlmCast<RGemBoneFramesData>( GlmCast<RGemBoneFrames>( mBoneFrames.mLink->mObject )->GemObjGetData( false ) );
	if( !Data )
		return false;
	((FLipsyncArray<SBoneFrames>&)mNodes).AddNew( Data->mBones.mCount );		// (stock 0x10157d30)
	for( unsigned long i=0; i<mNodes.mCount; i++ )
	{
		mNodes.mData[i].mNode = (unsigned long)-1;
		REntEntity* Entity = AbilEntity( mThread );
		REntNode* Node = Entity->EntityGetNodeNamed( ScriptRefText( Data->mBones.mData[i].mIndex ), false );
		if( Node )
		{
			mNodes.mData[i].mNode = Node->NodeGetIndex();
			mNodes.mData[i].mWeight = 1.f;
		}
	}
	TDatArray<VCoords3> Coords( 0 );		// (stock 0x100cdda0)
	for( unsigned long Pose=0; Pose<16; Pose++ )
	{
		if( !BoneFramesEval( (float)Pose, Coords ) )
			continue;
		for( unsigned long i=0; i<mNodes.mCount; i++ )
			if( mNodes.mData[i].mNode!=(unsigned long)-1 )
				mNodes.mData[i].mCoords[Pose] = Coords.mData[mNodes.mData[i].mNode];
	}
	return true;
}
GLM_HOOK_SYM( 0x1015caa0, "?AbilityInit@AApplyLipsyncCurve@GLM@@UAE_NXZ" )

//
// Each node's frame of the curve's weights at the thread's frame (looped over the curve object's FrameCount), put
// on the node's own frame (scaled by its scale, then turned and moved by it). False when there is no curve or it
// has no frames. (Stock 0x1015ce20.)
//
bool AApplyLipsyncCurve::AbilityEval()
{
	REntEntity* Entity = AbilEntity( mThread );
	if( !Entity )
		return false;
	if( !GlmCast<RGemLipsyncCurve>( mCurve.mLink->mObject ) )
		return false;
	RGemLipsyncCurveData* Data = GlmCast<RGemLipsyncCurveData>( GlmCast<RGemLipsyncCurve>( mCurve.mLink->mObject )->GemObjGetData( false ) );
	if( !Data )
		return false;
	if( Data->mFrameCount < 0.f || Data->mFrameCount == 0.f )
		return false;
	float Time = AbilRound( mThread->ThreadGetTime() * mRate + mStartFrame );
	IGemAttrTable* Attrs = GlmCast<RGemLipsyncCurve>( mCurve.mLink->mObject )->mAttributes;
	double Frames = Time;
	long FrameCount = Attrs->AttrGetInt( Attrs->AttrFind( "FrameCount", 0 ), 1 );
	float Frame = (float)fmod( Frames, (double)FrameCount );
	for( unsigned long i=0; i<mNodes.mCount; i++ )
	{
		SBoneFrames& Bone = mNodes.mData[i];
		if( Bone.mNode==(unsigned long)-1 )
			continue;
		REntNode* Node = Entity->EntityGetNode( Bone.mNode, false );
		if( !Node || !Entity->EntityGetNode( mNodes.mData[i].mNode, true ) )
			continue;
		VCoords3 V;
		Data->mCurves.CurvesBlend( &V, Frame, mNodes.mData[i].mCoords );
		VCoords3 C = Node->NodeGetCoords( false );
		VCoords3 R;
		R.s.x = V.s.x * C.s.x;
		R.s.y = V.s.y * C.s.y;
		R.s.z = V.s.z * C.s.z;
		float Tx = V.t.x * C.s.x;
		float Ty = V.t.y * C.s.y;
		float Tz = V.t.z * C.s.z;
		float Ax = AbilRound( Tz*C.r.vZ.x + Ty*C.r.vY.x + Tx*C.r.vX.x );
		float Ay = AbilRound( Tx*C.r.vX.y + Tz*C.r.vZ.y + Ty*C.r.vY.y );
		float Az = AbilRound( Tx*C.r.vX.z + Tz*C.r.vZ.z + Ty*C.r.vY.z );
		R.t.x = Ax + C.t.x;
		R.t.y = Ay + C.t.y;
		R.t.z = Az + C.t.z;
		R.r.vZ.x = V.r.vZ.x*C.r.vX.x + V.r.vZ.y*C.r.vY.x + V.r.vZ.z*C.r.vZ.x;
		R.r.vZ.y = V.r.vZ.x*C.r.vX.y + V.r.vZ.y*C.r.vY.y + V.r.vZ.z*C.r.vZ.y;
		R.r.vZ.z = V.r.vZ.x*C.r.vX.z + V.r.vZ.y*C.r.vY.z + V.r.vZ.z*C.r.vZ.z;
		R.r.vY.x = V.r.vY.x*C.r.vX.x + V.r.vY.y*C.r.vY.x + V.r.vY.z*C.r.vZ.x;
		R.r.vY.y = V.r.vY.x*C.r.vX.y + V.r.vY.y*C.r.vY.y + V.r.vY.z*C.r.vZ.y;
		R.r.vY.z = V.r.vY.x*C.r.vX.z + V.r.vY.y*C.r.vY.z + V.r.vY.z*C.r.vZ.z;
		R.r.vX.x = V.r.vX.x*C.r.vX.x + V.r.vX.y*C.r.vY.x + V.r.vX.z*C.r.vZ.x;
		R.r.vX.y = V.r.vX.x*C.r.vX.y + V.r.vX.y*C.r.vY.y + V.r.vX.z*C.r.vZ.y;
		R.r.vX.z = V.r.vX.x*C.r.vX.z + V.r.vX.y*C.r.vY.z + V.r.vX.z*C.r.vZ.z;
		Node->NodeSetCoords( R, false );
	}
	return true;
}
GLM_HOOK_SYM( 0x1015ce20, "?AbilityEval@AApplyLipsyncCurve@GLM@@UAE_NXZ" )

/*-----------------------------------------------------------------------------
	The viseme poses: a frame of the bone frames object (BoneFramesEval).
	Floating point as the stock's x87 code has it: a value the stock keeps
	in a register is a double here, one it stores a float.
-----------------------------------------------------------------------------*/

//
// The rows of a quaternion's rotation, as the stock code has them inline: the doubled components (the doubled w
// stored), the products stored but one, then the sums. The copies of a bone frame keep y z in a register; the copy
// of the result (Final) keeps y w.
//
static void LipQuatAxes( double X, double Y, double Z, double W, VAxes3& R, bool Final )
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
	float ZW = (float)(Z * W2);
	double YZ = Y * Z2;
	double YW = Y * W2;
	if( Final )
		YZ = (float)YZ;
	else
		YW = (float)YW;
	R.vX.x = (float)(1.0 - ((double)ZZ + YY));
	R.vX.y = (float)((double)ZW + XY);
	R.vX.z = (float)((double)XZ - YW);
	R.vY.x = (float)((double)XY - ZW);
	R.vY.y = (float)(1.0 - ((double)ZZ + XX));
	R.vY.z = (float)(YZ + XW);
	R.vZ.x = (float)(YW + XZ);
	R.vZ.y = (float)(YZ - XW);
	R.vZ.z = (float)(1.0 - ((double)YY + XX));
}

// A quaternion whose x may still be in an x87 register.
struct FLipQuat
{
	double	x;
	float	y, z, w;
};

//
// The quaternion of a rotation given by rows (Shoemake's; the next-index table 1, 2, 0 of stock 0x1026f164), each row
// made unit first, as the stock code has it inline. Its two copies here differ: the first (First: frame B's) sums a
// row's squares (x x + z z) + y y, stores the factor of the positive-trace case and keeps that case's x in a register;
// the second sums (z z + y y) + x x. Both multiply the first row's x by the inverse length as the x87 holds it, its y
// and z by the inverse stored.
//
static FLipQuat LipAxesQuat( const VAxes3& R, bool First )
{
	const VVec3* Rows[3] = { &R.vX, &R.vY, &R.vZ };
	float M[3][3];
	for( int Row=0; Row<3; Row++ )
	{
		double x = Rows[Row]->x, y = Rows[Row]->y, z = Rows[Row]->z;
		double Inv = 1.0 / AbilFsqrt( First ? (x*x + z*z) + y*y : (z*z + y*y) + x*x );
		double InvYZ = Row ? Inv : (double)(float)Inv;
		M[Row][0] = (float)(Inv * x);
		M[Row][1] = (float)(InvYZ * y);
		M[Row][2] = (float)(InvYZ * z);
	}
	FLipQuat Q;
	double Trace = ((double)M[0][0] + M[2][2]) + M[1][1];
	if( Trace > 0.0 )
	{
		double S = AbilFsqrt( Trace + 1.0 );
		Q.w = (float)(0.5 * S);
		double F = 0.5 / S;
		if( First )
			F = (float)F;
		Q.x = ((double)M[1][2] - M[2][1]) * F;
		if( !First )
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
// The frame of one bone at one frame of the data, as the stock code builds it: the values the frame has (a bit per
// bone and kind in the data's masks), each read from the frame's place in the data's arrays; the cursors move past
// what is read.
//
struct FLipFrameCursor
{
	const unsigned char*	mTranslateBits;
	const unsigned char*	mRotateBits;
	const unsigned char*	mScaleBits;
	const VVec3*			mTranslations;
	const unsigned char*	mRotations;
	const VVec3*			mScales;

	void Start( RGemBoneFramesData* Data, unsigned long Frame, unsigned long BytesPerFrame )
	{
		unsigned long Offset = BytesPerFrame * Frame;
		mTranslateBits = Data->mTranslateBits.mData + Offset;
		mRotateBits = Data->mRotateBits.mData + Offset;
		mScaleBits = Data->mScaleBits.mData + Offset;
		const unsigned long* Record = (const unsigned long*)&Data->mFrames.mData[Frame];	// (16 bytes: 0, then the starts)
		mTranslations = Data->mTranslations.mData + Record[1];
		mRotations = Data->mRotations.mData + Record[2]*5;
		mScales = Data->mScales.mData + Record[3];
	}
	void Apply( VCoords3& C, unsigned long Byte, unsigned char Mask )
	{
		if( mTranslateBits[Byte] & Mask )
			C.t = *mTranslations++;
		if( mRotateBits[Byte] & Mask )
		{
			FAbilQuat Q = AbilUnpackRotation( mRotations );		// (the stock's copy 0x10156da0)
			LipQuatAxes( Q.x, Q.y, Q.z, Q.w, C.r, false );
			mRotations += 5;
		}
		if( mScaleBits[Byte] & Mask )
			C.s = *mScales++;
	}
};

//
// Coords: the frame of each of the entity's nodes, its model node's frame (the identity when it has none); the
// nodes of the bones of the viseme bone frames at Frame (from the frames before and after, the frame-0 values
// where a frame has none) get their bone's frame, translations blended straight and rotations by slerp, scale 1.
// False when there is no entity or no bone frames data. (Stock 0x1015afa0; the stock keeps the three frames of a
// bone in function statics 0x102b75e8, 0x102b75ac, 0x102b7570, written afresh for every bone: locals here. It asks
// for the frame of each bone's model node and does not use it.)
//
bool AApplyLipsyncCurve::BoneFramesEval( float Frame, TDatArray<VCoords3>& Coords )
{
	REntEntity* Entity = AbilEntity( mThread );
	if( !Entity || !GlmCast<RGemBoneFrames>( mBoneFrames.mLink->mObject ) )
		return false;
	RGemBoneFramesData* Data = GlmCast<RGemBoneFramesData>( GlmCast<RGemBoneFrames>( mBoneFrames.mLink->mObject )->GemObjGetData( false ) );
	if( !Data )
		return false;
	Coords.Empty();		// (stock 0x100ce750)
	((FScriptArray<VCoords3>&)Coords).AddNew( Entity->EntityGetNodeCount() );		// (stock 0x1014eb60)
	for( unsigned long i=0; i<Entity->EntityGetNodeCount(); i++ )
	{
		REntNode* Node = Entity->EntityGetNode( i, true );
		if( Node )
			Coords.mData[i] = Node->NodeGetCoords( false );
		else
			Coords.mData[i] = VCoords3();
	}

	// The frames around Frame (unsigned, as the stock), and their weights.
	unsigned long FrameCount = Data->mFrames.mCount;
	unsigned long Whole = (unsigned long)(long long)Frame;		// (stock __ftol 0x1017df80)
	if( !FrameCount )
		return true;
	unsigned long FrameA = Whole % FrameCount;
	unsigned long FrameB = (Whole + 1) % FrameCount;
	float WeightB = (float)((double)Frame - (double)Whole);
	float WeightA = (float)(1.0 - WeightB);
	unsigned long BoneCount = mNodes.mCount;
	if( !BoneCount )
		return true;
	unsigned long BytesPerFrame = ((BoneCount - 1) >> 3) + 1;
	FLipFrameCursor CursorA, CursorB, Cursor0;
	CursorA.Start( Data, FrameA, BytesPerFrame );
	CursorB.Start( Data, FrameB, BytesPerFrame );
	Cursor0.Start( Data, 0, BytesPerFrame );

	for( unsigned long Bone=0; Bone<BoneCount; Bone++ )
	{
		unsigned long Byte = Bone >> 3;
		unsigned char Mask = (unsigned char)(1 << (Bone & 7));
		VCoords3 Z;
		Cursor0.Apply( Z, Byte, Mask );
		VCoords3 A = Z;
		CursorA.Apply( A, Byte, Mask );
		VCoords3 B = Z;
		CursorB.Apply( B, Byte, Mask );

		unsigned long NodeIndex = mNodes.mData[Bone].mNode;
		if( NodeIndex==(unsigned long)-1 || !Entity->EntityGetNode( NodeIndex, false ) )
			continue;
		REntNode* ModelNode = Entity->EntityGetNode( NodeIndex, true );
		if( !ModelNode )
			continue;
		ModelNode->NodeGetCoords( false );

		// The translation.
		float Tx = (float)((double)A.t.x*WeightA + (double)B.t.x*WeightB);
		float Ty = (float)((double)(float)((double)A.t.y*WeightA) + (double)B.t.y*WeightB);
		float Tz = (float)((double)(float)((double)A.t.z*WeightA) + (double)(float)((double)B.t.z*WeightB));

		// The rotations as quaternions (B's first), blended: A's when every component is within 1e-3; else B turned to
		// A's side, a slerp, or (when the angle is within 1e-3 of 0 or pi, or not finite) a straight blend made unit.
		FLipQuat QB = LipAxesQuat( B.r, true );
		FLipQuat QA = LipAxesQuat( A.r, false );
		float Ax = (float)QA.x, Ay = QA.y, Az = QA.z, Aw = QA.w;
		double Bx = QB.x;
		float By = QB.y, Bz = QB.z, Bw = QB.w;
		double X, Y, W;
		float Zq;
		const double Epsilon = 0.001f;		// (stock 0x1022d158)
		if( __builtin_fabsf( (float)((double)Aw - Bw) ) <= 0.001f && __builtin_fabsf( (float)((double)Ax - Bx) ) <= 0.001f
		&&	__builtin_fabsf( (float)((double)Ay - By) ) <= 0.001f && __builtin_fabsf( (float)((double)Az - Bz) ) <= 0.001f )
		{
			X = Ax;
			Y = Ay;
			Zq = Az;
			W = Aw;
		}
		else
		{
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
			bool Straight = true;
			if( 1.0 - CosR > Epsilon )
			{
				double AngleD = AbilAcos( CosR );
				float Angle = (float)AngleD;
				if( AngleD >= Epsilon && (double)0x1.921fb4p+1f - Angle >= Epsilon && _finite( Angle ) )	// (pi: stock 0x1022d154)
				{
					double Inv = 1.0 / AbilFsin( Angle );
					double SA = AbilFsin( (double)Angle * WeightA ) * Inv;
					double SB = AbilFsin( (double)Angle * WeightB ) * Inv;
					W = (float)(SA*Aw + (double)Cw*SB);
					float CxSB = (float)(Cx*SB), CySB = (float)(Cy*SB), CzSB = (float)(SB*Cz);
					float AxSA = (float)(Ax*SA), AySA = (float)(Ay*SA);
					X = (double)AxSA + CxSB;
					Y = (float)((double)AySA + CySB);
					Zq = (float)(SA*Az + CzSB);
					Straight = false;
				}
			}
			if( Straight )
			{
				float Wb = (float)((double)Cw*WeightB + (double)Aw*WeightA);
				double CxW = (double)Cx*WeightB, CyW = (double)Cy*WeightB;
				float CzW = (float)((double)Cz*WeightB);
				double AxW = (double)Ax*WeightA;
				float AyW = (float)((double)Ay*WeightA), AzW = (float)((double)Az*WeightA);
				float Xb = (float)(AxW + CxW);
				float Yb = (float)((double)AyW + CyW);
				float Zb = (float)((double)AzW + CzW);
				float Inv = (float)(1.0 / AbilFsqrt( (((double)Xb*Xb + (double)Zb*Zb) + (double)Yb*Yb) + (double)Wb*Wb ));
				X = (double)Xb*Inv;
				Y = (double)Inv*Yb;
				Zq = (float)((double)Inv*Zb);
				W = (double)Inv*Wb;
			}
		}

		VCoords3& Out = Coords.mData[NodeIndex];
		LipQuatAxes( X, Y, Zq, W, Out.r, true );
		Out.t.x = Tx;
		Out.t.y = Ty;
		Out.t.z = Tz;
		Out.s.x = 1.f;
		Out.s.y = 1.f;
		Out.s.z = 1.f;
	}
	return true;
}
GLM_HOOK_SYM( 0x1015afa0, "?BoneFramesEval@AApplyLipsyncCurve@GLM@@IAE_NMAAV?$TDatArray@VVCoords3@GLM@@@2@@Z" )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
