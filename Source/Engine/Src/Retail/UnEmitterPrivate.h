/*=============================================================================
	UnEmitterPrivate.h: what the emitter sources (Src/Retail/UnEmitter*.cpp)
	share and nothing else uses: the particle flags and the dynamic vertex
	stream of the particles (UT2003's UnParticleSystem.h has them; the stock
	Engine.dll of build 829 has the same, its classes are not exported).
=============================================================================*/

#ifndef _INC_UNEMITTERPRIVATE
#define _INC_UNEMITTERPRIVATE

// FParticle::Flags.
enum EParticleFlags
{
	PTF_None			= 0,
	PTF_Active			= 1,
	PTF_NoTick			= 2,
	PTF_InitialSpawn	= 4
};

// The SpawnFlags of UParticleEmitter::SpawnParticle.
enum EParticleSpawnFlags
{
	PSF_None			= 0,
	PSF_NoGlobalOffset	= 1,
	PSF_NoOwnerLocation	= 2
};

//
//	FParticleVertexStream: the vertices of the particles, made on the stack for one
//	frame. Stock tables: 0x1053679c and 0x1051c480 (vertices of 24 bytes: spark,
//	beam), 0x105368b8 (sprite); the slots are the retail FVertexStream's
//	(GetCacheId 0x1043a3c0, GetRevision 0x1043bb80, GetStreamData 0x1043a3d0, ...).
//
template<class VertexClass> class FParticleVertexStream : public FVertexStream
{
public:

	TArray<VertexClass>			Vertices;
	QWORD						CacheId;

	FParticleVertexStream()
	{
		CacheId = MakeCacheID(CID_RenderVertices);
	}

	// FRenderResource interface.
	virtual QWORD GetCacheId()
	{
		return CacheId;
	}
	virtual INT GetRevision()
	{
		return 1;
	}

	// FVertexStream interface.
	virtual INT GetStride()
	{
		return sizeof(VertexClass);
	}
	virtual INT GetSize()
	{
		return Vertices.Num() * sizeof(VertexClass);
	}
	virtual INT GetComponents(FVertexComponent* OutComponents)
	{
		return VertexClass::GetComponents(OutComponents);
	}
	virtual void GetStreamData(void* Dest)
	{
		appMemcpy(Dest,&Vertices(0),Vertices.Num() * sizeof(VertexClass));
	}
	virtual void GetRawStreamData(void ** Dest, INT FirstVertex )
	{
		*Dest = &Vertices(FirstVertex);
	}
};

//
//	FParticleLineVertex: a vertex of the spark and beam emitters (24 bytes: position,
//	colour, one texture coordinate; GetComponents stock 0x1040bbb0). The stock code has
//	one such class per emitter (two instances of the stream template, of the same code).
//
class FParticleLineVertex
{
public:

	FVector	Position;
	FColor	Color;
	FLOAT	U,
			V;

	static INT GetComponents(FVertexComponent* OutComponents)
	{
		OutComponents[0].Type = CT_Float3;
		OutComponents[0].Function = FVF_Position;
		OutComponents[1].Type = CT_Color;
		OutComponents[1].Function = FVF_Diffuse;
		OutComponents[2].Type = CT_Float2;
		OutComponents[2].Function = FVF_TexCoord0;

		return 3;
	}
};

#endif

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
