/*=============================================================================
	GlmVector.h: Golem's vector types (part 1 of the rewrite), as far as the
	stock code shows their layouts. The stock DLL exports VVec3's and
	VCamera3's members; the game reaches none of them but VCamera3's
	constructor: the vector code it runs is inline in its callers. Member
	names follow the engine's view of the same types (Engine/Inc/Retail/
	GlmLib.h: r, t, s).
=============================================================================*/

#ifndef _INC_GLMVECTOR
#define _INC_GLMVECTOR

namespace GLM
{

class VVec3
{
public:
	float	x, y, z;
};

//
// Three axes (36 bytes), the identity when made (stock 0x100643b0, the constructor the stock code hands to the
// vector constructor iterator for its arrays).
//
class VAxes3
{
public:
	VVec3	vX, vY, vZ;		// rows
	VAxes3();
};

//
// A frame: axes, origin and scale (60 bytes), the identity when made (stock 0x100648a0).
//
class VCoords3
{
public:
	VAxes3	r;		// 0x00
	VVec3	t;		// 0x24
	VVec3	s;		// 0x30
	VCoords3();
};

// A plane (16 bytes: VCamera3's frustum is an array of them, 0x1006bfa0).
class VPlane3
{
public:
	VVec3	n;
	float	d;
};

//
// A camera: its frame and the six planes of its frustum (76 bytes; stock constructor 0x1006bfa0).
//
class VCamera3 : public VCoords3
{
public:
	TDatArray<VPlane3>	mFrustum;	// 0x3c
	VCamera3();
};

GLM_LAYOUT( sizeof(VVec3)==12 && sizeof(VAxes3)==36 && sizeof(VCoords3)==0x3c && sizeof(VPlane3)==16 );
GLM_LAYOUT( sizeof(VCamera3)==0x4c && __builtin_offsetof(VCamera3,mFrustum)==0x3c );

} // namespace GLM

#endif
