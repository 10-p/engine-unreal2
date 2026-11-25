/*=============================================================================
	GlmModelPrivate.h: what the sources of part 4 (model data) share and
	nobody else needs: the pieces the stock code has inline in every model
	data class (making the standard attributes, reading counts, reading a
	number from a file), the out-of-line array helpers of the part's address
	ranges, and the stock variables of the part.
=============================================================================*/

#ifndef _INC_GLMMODELPRIVATE
#define _INC_GLMMODELPRIVATE

#include "GlmGemPrivate.h"
#include <math.h>

namespace GLM
{

/*-----------------------------------------------------------------------------
	Attributes, as every GemObjInitAttributes and GemObjDataLoad of the
	part has them inline.
-----------------------------------------------------------------------------*/

// A standard attribute: made (with a value of Type) when the object has none of that name and index, then given
// the user flags Flags (4: GemObjAttributeGet is asked before it is read, 0x10: shown read-only (name?)).
inline void GemModelAttrInit( IGemAttrTable* Attrs, const char* Name, IGemAttrTable::EAttrType Type, GlmUnsignedLong Flags )
{
	if( !Attrs->AttrFind( Name, 0 ) )
	{
		GlmUnsignedLong Attr = Attrs->AttrAdd( Name, 0 );
		switch( Type )
		{
		case IGemAttrTable::ATTR_Int:		Attrs->AttrSetInt( Attr, 0 ); break;
		case IGemAttrTable::ATTR_Float:		Attrs->AttrSetFloat( Attr, 0.f ); break;
		case IGemAttrTable::ATTR_String:	Attrs->AttrSetString( Attr, 0 ); break;
		case IGemAttrTable::ATTR_Object:	Attrs->AttrSetObject( Attr, 0 ); break;
		default: break;
		}
	}
	if( GlmUnsignedLong Attr = Attrs->AttrFind( Name, 0 ) )
		Attrs->AttrSetUser( Attr, Attrs->AttrGetUser( Attr ) | Flags );
}

// An int attribute of the object, index 0 (0 when there is none).
inline GlmLong GemModelAttrInt( IGemAttrTable* Attrs, const char* Name )
{
	return Attrs->AttrGetInt( Attrs->AttrFind( Name, 0 ), 0 );
}

// The object a data object belongs to (its parent in the tree), as the stock code takes it.
inline RGemObject* GemModelDataObject( RGemObjectData* Data )
{
	return GlmCast<RGemObject>( Data->mParent );
}

/*-----------------------------------------------------------------------------
	Reading a number from a file, 0 when the file ends (the stock code reads
	into a variable of the DLL and takes it from there).
-----------------------------------------------------------------------------*/

GLM_VAR( GlmUnsignedLong, GGemModelReadDword, 0x102ae430 )
GLM_VAR( float, GGemModelReadFloat, 0x102ae42c )
GLM_VAR( unsigned char, GGemModelReadByte, 0x102ae434 )

inline GlmUnsignedLong GemModelReadDword( IFileRead* File )
{
	return File->FileRead( &GGemModelReadDword(), 4 ) ? GGemModelReadDword() : 0;
}
inline float GemModelReadFloat( IFileRead* File, float Default )
{
	return File->FileRead( &GGemModelReadFloat(), 4 ) ? GGemModelReadFloat() : Default;
}
inline unsigned char GemModelReadByte( IFileRead* File )
{
	return File->FileRead( &GGemModelReadByte(), 1 ) ? GGemModelReadByte() : 0;
}

/*-----------------------------------------------------------------------------
	The array template's out-of-line pieces as the stock compiler made them
	in the part's ranges, one copy per element type (the same as part 2's
	FGemArray, GlmGemTemplates.cpp): hooked to the instance for an element of
	that many bytes.
-----------------------------------------------------------------------------*/

template<GlmUnsignedLong N> class FModelArray : public TDatArray< FModelBytes<N> >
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
	// Exactly Num elements' memory, counted (the stock helpers of 122 bytes).
	void SetCount( GlmUnsignedLong Num )
	{
		this->SetCountExact( Num );
	}
	// The destructor (the stock ones of 128 to 135 bytes: the elements are taken out, then the memory).
	void Destroy()
	{
		this->Remove( 0, this->mCount );
		this->Shrink();
		if( this->mData )
			MEM_GetAlloc()->MemFree( this->mData );
	}
	// Every element taken out, the memory fitted (stock 0x100ce750 for 0x3c bytes).
	void Empty()
	{
		this->Remove( 0, this->mCount );
		this->Shrink();
	}
};

// An array of reference pointers: Num more, each to nothing; the index of the first (stock 0x100cb6f0, 0x100cb7c0,
// 0x100cec10).
class FModelRefPtrArray : public TDatArray<CRefPtr>
{
public:
	GlmUnsignedLong AddNull( GlmUnsignedLong Num )
	{
		GlmUnsignedLong Index = AddUninitialized( Num );
		for( GlmUnsignedLong i=Index; i<Index+Num; i++ )
			::new( &mData[i], GlmPlacement ) CRefPtr( (RObject*)0 );
		return Index;
	}
};

/*-----------------------------------------------------------------------------
	Vector pieces the stock code has inline. Floating point in the stock
	order (the stock is x87: a value it keeps on the FPU stack is not
	rounded to a float in between; ours may be, or not, as clang allocates).
-----------------------------------------------------------------------------*/

// The axes of a rotation given as a quaternion (x, y, z, w): rows. (Inline in RGemBoneHierarchyData's load.)
inline void GemModelQuatAxes( const float* Q, VAxes3& R )
{
	float X2 = Q[0]+Q[0], Y2 = Q[1]+Q[1], Z2 = Q[2]+Q[2], W2 = Q[3]+Q[3];
	float XX = Q[0]*X2, YY = Q[1]*Y2, ZZ = Q[2]*Z2;
	float XY = Q[0]*Y2, XZ = Q[0]*Z2, XW = Q[0]*W2;
	float YZ = Q[1]*Z2, YW = Q[1]*W2, ZW = Q[2]*W2;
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

//
// The other way: the quaternion (x, y, z, w) of a rotation given by rows, each row made unit first (Shoemake's,
// the next-index table 1, 2, 0 of stock 0x1026f164; inline in the hierarchy's and the ragdoll's GemObjDataSave,
// the editor's). ZYXRows: bit r set, row r's squares are summed (z z + y y) + x x, else (x x + z z) + y y, as
// that copy of the stock code sums them. Float arithmetic (the stock's x87 keeps some intermediates wider).
//
inline void GemModelAxesQuat( const VAxes3& R, float* Q, GlmUnsignedLong ZYXRows )
{
	static const int Next[3] = { 1, 2, 0 };
	const VVec3* Rows[3] = { &R.vX, &R.vY, &R.vZ };
	float M[3][3];
	for( int r=0; r<3; r++ )
	{
		float x = Rows[r]->x, y = Rows[r]->y, z = Rows[r]->z;
		float Inv = 1.f / sqrtf( (ZYXRows & (1 << r)) ? (z*z + y*y) + x*x : (x*x + z*z) + y*y );
		M[r][0] = Inv*x;
		M[r][1] = Inv*y;
		M[r][2] = Inv*z;
	}
	float Trace = (M[2][2] + M[1][1]) + M[0][0];
	if( Trace>0.f )
	{
		float S = sqrtf( Trace + 1.f );
		Q[3] = 0.5f*S;
		S = 0.5f/S;
		Q[0] = (M[1][2] - M[2][1])*S;
		Q[1] = (M[2][0] - M[0][2])*S;
		Q[2] = (M[0][1] - M[1][0])*S;
	}
	else
	{
		int i = 0;
		if( M[1][1]>M[0][0] )
			i = 1;
		if( M[2][2]>M[i][i] )
			i = 2;
		int j = Next[i], k = Next[j];
		float S = sqrtf( M[i][i] - (M[k][k] + M[j][j]) + 1.f );
		Q[i] = 0.5f*S;
		if( S!=0.f )
			S = 0.5f/S;
		Q[3] = (M[j][k] - M[k][j])*S;
		Q[j] = (M[j][i] + M[i][j])*S;
		Q[k] = (M[i][k] + M[k][i])*S;
	}
}

// A vector by the rows of R: each component (y + z) + x, as the stock sums them.
inline VVec3 GemModelRotate( const VVec3& V, const VAxes3& R )
{
	VVec3 Out;
	Out.x = V.y*R.vX.y + V.z*R.vX.z + V.x*R.vX.x;
	Out.y = V.y*R.vY.y + V.z*R.vY.z + V.x*R.vY.x;
	Out.z = V.y*R.vZ.y + V.z*R.vZ.z + V.x*R.vZ.x;
	return Out;
}

// An array of arrays (the frames of the frames data): Num more, each an empty array (stock helpers of 101 bytes).
template<class T> class FModelArrayOfArrays : public TDatArray< TDatArray<T> >
{
public:
	void Add( GlmUnsignedLong Num )
	{
		TDatArray< TDatArray<T> >::Add( Num );
	}
};

// An array of elements that are made and destroyed: its constructor with a count and its destructor as the stock
// compiler made them out of line (thiscall).
template<class T> class FModelArrayOf : public TDatArray<T>
{
public:
	FModelArrayOf* Construct( GlmUnsignedLong Num )
	{
		::new( (void*)this, GlmPlacement ) TDatArray<T>( Num );
		return this;
	}
	void Destroy()
	{
		TDatArray<T>* Array = this;
		Array->~TDatArray<T>();
	}
};

// The destructor of a record (of no class with a table) as a function.
template<class T> class FModelRecord : public T
{
public:
	T* Construct()
	{
		return ::new( (void*)this, GlmPlacement ) T;
	}
	void Destroy()
	{
		T* Record = this;
		Record->~T();
	}
};

// The "vector deleting destructor" of a class (the stock ones of 91 to 96 bytes): the destructor, then the
// memory (arrays of these objects are never deleted).
template<class T> class FModelDeleter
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

// The empty CRefPtr the stock constructors make inline (CRefPtr( 0 )).
#define GEM_NULL_REFPTR ((RObject*)0)

} // namespace GLM

#endif
