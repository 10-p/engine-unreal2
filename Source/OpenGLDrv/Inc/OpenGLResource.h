/*=============================================================================
	OpenGLResource.h: Unreal OpenGL resource definition.
	Copyright 2002 Epic Games, Inc. All Rights Reserved.

	Revision history:
		* Created by Daniel Vogel
=============================================================================*/

#ifndef HEADER_OPENGLRESOURCE
#define HEADER_OPENGLRESOURCE

class UOpenGLRenderDevice;

#define INITIAL_DYNAMIC_VERTEXBUFFER_SIZE	65536	// Initial size of dynamic vertex buffers, in bytes.
#define INITIAL_DYNAMIC_INDEXBUFFER_SIZE	32768	// Initial size of dynamic index buffers, in bytes.


//
//	FOpenGLResource
//
class FOpenGLResource
{
public:

	UOpenGLRenderDevice*	RenDev;
	QWORD					CacheId;
	INT						CachedRevision,
							HashIndex;

	FOpenGLResource*		NextResource;
	FOpenGLResource*		HashNext;

	INT						LastFrameUsed;

	// Constructor/destructor.
	FOpenGLResource(UOpenGLRenderDevice* InRenDev,QWORD InCacheId);
	virtual ~FOpenGLResource();

	// GetTexture
	virtual class FOpenGLTexture* GetTexture() { return NULL; }

	// GetVertexStream
	virtual class FOpenGLVertexStream* GetVertexStream() { return NULL; }

	// GetIndexBuffer
	virtual class FOpenGLIndexBuffer* GetIndexBuffer() { return NULL; }

	// GetVertexStreamEx (retail: a stream of LockDynamicStreamEx)
	virtual class FOpenGLVertexStreamEx* GetVertexStreamEx() { return NULL; }

	// CalculateFootprint
	virtual INT CalculateFootprint() { return 0; }
};


//
//	FOpenGLTexture
//
class FOpenGLTexture : public FOpenGLResource
{
public:

	GLuint					RenderTargetSurface;
	GLuint					DepthStencilSurface;

	GLuint					TextureID;
	UBOOL					IsCubemap,
							WasCubemap;

	INT						CachedWidth,
							CachedHeight,
							CachedFirstMip,
							CachedNumMips;
	ETextureFormat			CachedFormat;

	TArray<INT>				CachedChildRevision;

	// Constructor/destructor.
	FOpenGLTexture(UOpenGLRenderDevice* InRenDev,QWORD InCacheId);
	virtual ~FOpenGLTexture();

	// GetTexture
	virtual FOpenGLTexture* GetTexture() { return this; }

	// CalculateFootprint
	virtual INT CalculateFootprint();

	// Cache - Ensure that the cached texture is up to date.
	void Cache(FBaseTexture* SourceTexture);
};


//
//	FStreamDeclaration
//
struct FStreamDeclaration
{
	FVertexComponent	Components[MAX_VERTEX_COMPONENTS];
	INT					NumComponents;

	FStreamDeclaration()
	{
		NumComponents = 0;
	}

	FStreamDeclaration(FVertexStream* VertexStream)
	{
		NumComponents = VertexStream->GetComponents(Components);
	}

	UBOOL operator==(FStreamDeclaration& Other)
	{
		if(NumComponents != Other.NumComponents)
			return 0;

		for(INT ComponentIndex = 0;ComponentIndex < NumComponents;ComponentIndex++)
		{
			if(Components[ComponentIndex].Type != Other.Components[ComponentIndex].Type ||
				Components[ComponentIndex].Function != Other.Components[ComponentIndex].Function)
				return 0;
		}

		return 1;
	}
};

//
// Solving the problem of multiple resource implementations purely with OO 
// principles got really nasty so I decided to add "IsDynamicVB" which tells
// the class that it should behave like the dynamic vertex stream. It is a 
// hack but you should've seen the OO solution ;)
//

//
//	FOpenGLVertexStream
//
class FOpenGLVertexStream : public FOpenGLResource
{
public:
	// Constructor/destructor.
	FOpenGLVertexStream(UOpenGLRenderDevice* InRenDev,QWORD InCacheId,UBOOL InIsDynamicVB);

	// GetVertexStream
	virtual FOpenGLVertexStream* GetVertexStream() { return this; }

	// CalculateFootprint
	virtual INT CalculateFootprint() { return CachedSize; }

	// Cache - Ensure that the cached vertex stream is up to date.
	virtual void Cache(FVertexStream* SourceStream)=0;

	// GetVertexPointer
	virtual void* GetVertexData()=0;

	// IsVAR - VAR extension requires certain mojo.
	virtual GLuint IsVAR() { return 0; }

	// rolling dynamic vertex buffer

	// Reallocate - Reallocates the dynamic vertex buffer.
	virtual void Reallocate(INT NewSize)=0;

	// AddVertices - Adds the vertices from the given stream to the end of the stream.  
	// Returns the index of the first vertex in the stream.
	virtual INT AddVertices(FVertexStream* Vertices)=0;

protected:
	INT		CachedSize;
	INT		Tail;
	UBOOL	IsDynamicVB;
};

//
//	FOpenGLVertexStreamARB_VBO
//
class FOpenGLVertexStreamARB_VBO : public FOpenGLVertexStream
{
public:
	// Constructor/destructor.
	FOpenGLVertexStreamARB_VBO(UOpenGLRenderDevice* InRenDev,QWORD InCacheId,UBOOL InIsDynamicVB)
		: FOpenGLVertexStream(InRenDev,InCacheId,InIsDynamicVB), Initialized(0), Buffer(0)
	{
		if( IsDynamicVB )
			Reallocate( INITIAL_DYNAMIC_VERTEXBUFFER_SIZE );
	}

	virtual ~FOpenGLVertexStreamARB_VBO();

	// GetVertexPointer
	virtual void* GetVertexData() { return (void*) ((PTRINT) Buffer); }

	// Cache - Ensure that the cached vertex stream is up to date.
	virtual void Cache(FVertexStream* SourceStream);

	// Reallocate - Reallocates the dynamic vertex buffer.
	virtual void Reallocate(INT NewSize);

	// AddVertices - Adds the vertices from the given stream to the end of the stream.  
	// Returns the index of the first vertex in the stream.
	virtual INT AddVertices(FVertexStream* Vertices);

protected:
	GLuint	Buffer;
	UBOOL	Initialized;
};

//
//	FOpenGLVertexStreamARB_VA
//
class FOpenGLVertexStreamARB_VA : public FOpenGLVertexStream
{
public:
	// Constructor/destructor.
	FOpenGLVertexStreamARB_VA(UOpenGLRenderDevice* InRenDev,QWORD InCacheId,UBOOL InIsDynamicVB)
		: FOpenGLVertexStream(InRenDev,InCacheId,InIsDynamicVB)
	{
		if( IsDynamicVB )
			Reallocate( INITIAL_DYNAMIC_VERTEXBUFFER_SIZE );
	}

	// GetVertexPointer
	virtual void* GetVertexData() { return &VertexData(0); }

	// Cache - Ensure that the cached vertex stream is up to date.
	virtual void Cache(FVertexStream* SourceStream);

	// Reallocate - Reallocates the dynamic vertex buffer.
	virtual void Reallocate(INT NewSize);

	// AddVertices - Adds the vertices from the given stream to the end of the stream.  
	// Returns the index of the first vertex in the stream.
	virtual INT AddVertices(FVertexStream* Vertices);

protected:
	TArray<BYTE>			VertexData;
};

//
//	FOpenGLVertexStreamEx (retail): the device's copy of a stream of LockDynamicStreamEx (the Golem meshes' vertex
//	cache, a ring the engine keeps over frames: stock D3DDrv.dll 0x100139f0, D3DDRV-GOLEM.md section 2). The whole
//	stream stays in system memory, so a lock gives pointers into vertices the engine wrote in earlier frames, as the
//	stock driver's D3D vertex buffer locked without DISCARD does; with GL_ARB_vertex_buffer_object a buffer object
//	of the same size gets the locked range at the unlock (glBufferSubData, never orphaned). Without it the arrays
//	are client memory. (The ATI_vertex_array_object and VAR paths are not served: OpenGLDrv drops them whenever
//	ARB_vertex_buffer_object is there, and GL4ES has neither.)
//
class FOpenGLVertexStreamEx : public FOpenGLVertexStream
{
public:
	FOpenGLVertexStreamEx(UOpenGLRenderDevice* InRenDev,QWORD InCacheId);
	virtual ~FOpenGLVertexStreamEx();

	virtual FOpenGLVertexStreamEx* GetVertexStreamEx() { return this; }

	// The buffer object's name with VBOs (CommitStreams binds it), else the client memory (Swapped once the device
	// exchanges red and blue of vertex colours).
	virtual void* GetVertexData() { return Buffer ? (void*) ((PTRINT) Buffer) : Swapped.Num() ? (void*) Swapped.GetData() : (void*) Data.GetData(); }

	// Makes the storage SizeInBytes big; its contents are undefined then. Returns whether it was made again.
	UBOOL Allocate( INT SizeInBytes );
	// Remembers the range a lock hands out, sent to the buffer object at the unlock.
	BYTE* Lock( INT FirstByte, INT NumBytes );
	// Layout is the stream locked: where its colours are, for a device that exchanges red and blue (the copy GL
	// reads is then Swapped; Data keeps the engine's vertices, which a later lock hands back).
	void Unlock( FVertexStream* Layout );

	// Not used: the engine writes these streams through LockDynamicStreamEx. Copies the whole stream.
	virtual void Cache(FVertexStream* SourceStream);
	virtual void Reallocate(INT NewSize) { Allocate( NewSize ); }
	virtual INT AddVertices(FVertexStream* Vertices) { return 0; }

	TArray<BYTE>	Data;
	TArray<BYTE>	Swapped;
	GLuint			Buffer;
	INT				LockFirstByte,
					LockNumBytes;
};

#if U2_RETAIL
// Exchanges red and blue of every colour component in NumBytes of vertices laid out as Layout's.
void SwapVertexColorsRB( FVertexStream* Layout, BYTE* Data, INT NumBytes );

//
//	FOpenGLSwappedColorStream (retail): a source stream as a device without BGRA vertex arrays uploads it
//	(UOpenGLRenderDevice::SwapVertexColors): the same vertices with red and blue of the colours exchanged, in a copy
//	of the driver's own (the destination may be a write-only mapped buffer).
//
class FOpenGLSwappedColorStream : public FVertexStream
{
public:
	FVertexStream* Source;
	FOpenGLSwappedColorStream( FVertexStream* InSource ) : Source(InSource) {}
	virtual QWORD GetCacheId() { return Source->GetCacheId(); }
	virtual INT GetRevision() { return Source->GetRevision(); }
	virtual INT GetStride() { return Source->GetStride(); }
	virtual INT GetSize() { return Source->GetSize(); }
	virtual INT GetComponents(FVertexComponent* Components) { return Source->GetComponents(Components); }
	virtual void GetStreamData(void* Dest);
	virtual void GetRawStreamData(void** Dest,INT FirstVertex) { Source->GetRawStreamData( Dest, FirstVertex ); }
	virtual INT GetBaseIndex() { return Source->GetBaseIndex(); }
};
#endif

#define DYNAMIC_VERTEXBUFFER_VARSIZE (1024 * 1024)

//
//	FOpenGLVertexStreamNV_VAR
//
class FOpenGLVertexStreamNV_VAR : public FOpenGLVertexStream
{
public:
	// Constructor/destructor.
	FOpenGLVertexStreamNV_VAR(UOpenGLRenderDevice* InRenDev,QWORD InCacheId,UBOOL InIsDynamicVB)
		: FOpenGLVertexStream(InRenDev,InCacheId,InIsDynamicVB)
	{
		if( IsDynamicVB )
			Reallocate( DYNAMIC_VERTEXBUFFER_VARSIZE );
	}

	// GetVertexPointer
	virtual void* GetVertexData() { return VertexData; }

	// Cache - Ensure that the cached vertex stream is up to date.
	virtual void Cache(FVertexStream* SourceStream);

	// IsVAR - VAR requires certain mojo.
	virtual GLuint IsVAR() { return 1; }

	// Reallocate - Reallocates the dynamic vertex buffer.
	virtual void Reallocate(INT NewSize);

	// AddVertices - Adds the vertices from the given stream to the end of the stream.  
	// Returns the index of the first vertex in the stream.
	virtual INT AddVertices(FVertexStream* Vertices);

protected:
	BYTE*	VertexData;
};


//
//	FOpenGLVertexStreamATI
//
class FOpenGLVertexStreamATI_VAO : public FOpenGLVertexStream
{
public:
	// Constructor/destructor.
	FOpenGLVertexStreamATI_VAO(UOpenGLRenderDevice* InRenDev,QWORD InCacheId,UBOOL InIsDynamicVB)
		: FOpenGLVertexStream(InRenDev,InCacheId,InIsDynamicVB), Initialized(0), Buffer(0)
	{
		if( IsDynamicVB )
			Reallocate( INITIAL_DYNAMIC_VERTEXBUFFER_SIZE );
	}

	virtual ~FOpenGLVertexStreamATI_VAO();

	// GetVertexPointer
	virtual void* GetVertexData() { return (void*) ((PTRINT) Buffer); }

	// Cache - Ensure that the cached vertex stream is up to date.
	virtual void Cache(FVertexStream* SourceStream);

	// Reallocate - Reallocates the dynamic vertex buffer.
	virtual void Reallocate(INT NewSize);

	// AddVertices - Adds the vertices from the given stream to the end of the stream.  
	// Returns the index of the first vertex in the stream.
	virtual INT AddVertices(FVertexStream* Vertices);

protected:
	GLuint	Buffer;
	UBOOL	Initialized;
};


//
//	FOpenGLVertexStreamAPPLE_VAO
//
class FOpenGLVertexStreamAPPLE_VAO : public FOpenGLVertexStream
{
public:
	// Constructor/destructor.
	FOpenGLVertexStreamAPPLE_VAO(UOpenGLRenderDevice* InRenDev,QWORD InCacheId,UBOOL InIsDynamicVB)
		: FOpenGLVertexStream(InRenDev,InCacheId,InIsDynamicVB), Initialized(0), VertexData(NULL), Buffer(0)
	{
		if( IsDynamicVB )
			Reallocate( INITIAL_DYNAMIC_VERTEXBUFFER_SIZE );
	}

	virtual ~FOpenGLVertexStreamAPPLE_VAO();

	// IsVAR - VAR requires certain mojo.
	virtual GLuint IsVAR() { return Buffer; }

	// GetVertexPointer
	virtual void* GetVertexData() { return VertexData; }

	// Cache - Ensure that the cached vertex stream is up to date.
	virtual void Cache(FVertexStream* SourceStream);

	// Reallocate - Reallocates the dynamic vertex buffer.
	virtual void Reallocate(INT NewSize);

	// AddVertices - Adds the vertices from the given stream to the end of the stream.  
	// Returns the index of the first vertex in the stream.
	virtual INT AddVertices(FVertexStream* Vertices);

protected:
	GLuint	Buffer;
	BYTE*	VertexData;
	UBOOL	Initialized;
};


//
//	FShaderDeclaration
//
struct FShaderDeclaration
{
	FStreamDeclaration	Streams[16];
	INT					NumStreams;

	FShaderDeclaration()
	{
		NumStreams = 0;
	}

	UBOOL operator==(FShaderDeclaration& Other)
	{
		if(NumStreams != Other.NumStreams)
			return 0;

		for(INT StreamIndex = 0;StreamIndex < NumStreams;StreamIndex++)
			if(!(Streams[StreamIndex] == Other.Streams[StreamIndex]))
				return 0;

		return 1;
	}
};


//
//	FOpenGLVertexShader
//
class FOpenGLVertexShader
{
public:

	EVertexShader			Type;
	FShaderDeclaration		Declaration;
	TArray<DWORD>			OpenGLDeclaration;

	DWORD					Handle;

	UOpenGLRenderDevice*	RenDev;
	FOpenGLVertexShader*	NextVertexShader;

	// Constructor/destructor.
	FOpenGLVertexShader(UOpenGLRenderDevice* InRenDev,FShaderDeclaration& InDeclaration);
	~FOpenGLVertexShader();
};


//
//	FOpenGLFixedVertexShader
//
class FOpenGLFixedVertexShader : public FOpenGLVertexShader
{
public:

	// Constructor/destructor.
	FOpenGLFixedVertexShader(UOpenGLRenderDevice* InRenDev,FShaderDeclaration& InDeclaration);
};


//
//	FOpenGLIndexBuffer
//
class FOpenGLIndexBuffer : public FOpenGLResource
{
public:

	// Constructor/destructor.
	FOpenGLIndexBuffer(UOpenGLRenderDevice* InRenDev,QWORD InCacheId,UBOOL InIsDynamicIB);

	// GetIndexBuffer
	virtual FOpenGLIndexBuffer* GetIndexBuffer() { return this; }

	// GetIndexData
	virtual void* GetIndexData()=0;

	// CalculateFootprint
	virtual INT CalculateFootprint() { return CachedSize; }

	// Cache - Ensure the cached index buffer is up to date.
	virtual void Cache(FIndexBuffer* SourceIndexBuffer)=0;

	// Reallocate - Reallocates the dynamic index buffer.
	virtual void Reallocate(INT NewSize)=0;

	// AddIndices - Adds the indices from the given buffer to the end of this buffer.  Returns the old tail.
	virtual INT AddIndices(FIndexBuffer* Indices)=0;

protected:
	INT		CachedSize;
	INT		Tail;
	UBOOL	IsDynamicIB;
};



//
//	FOpenGLIndexBufferARB
//
class FOpenGLIndexBufferARB : public FOpenGLIndexBuffer
{
public:
	// Constructor/destructor.
	FOpenGLIndexBufferARB(UOpenGLRenderDevice* InRenDev,QWORD InCacheId,UBOOL InIsDynamicIB)
		: FOpenGLIndexBuffer(InRenDev,InCacheId,InIsDynamicIB)
	{
		if( IsDynamicIB )
			Reallocate( INITIAL_DYNAMIC_INDEXBUFFER_SIZE );
	}

	// GetIndexData
	virtual void* GetIndexData() { return &IndexData(0); }
	
	// Cache - Ensure the cached index buffer is up to date.
	virtual void Cache(FIndexBuffer* SourceIndexBuffer);

	// Reallocate - Reallocates the dynamic index buffer.
	virtual void Reallocate(INT NewSize);

	// AddIndices - Adds the indices from the given buffer to the end of this buffer.  Returns the old tail.
	virtual INT AddIndices(FIndexBuffer* Indices);

protected:
	TArray<BYTE> IndexData;
};


//
//	FOpenGLIndexBufferATI
//
class FOpenGLIndexBufferATI : public FOpenGLIndexBuffer
{
public:
	// Constructor/destructor.
	FOpenGLIndexBufferATI(UOpenGLRenderDevice* InRenDev,QWORD InCacheId,UBOOL InIsDynamicIB)
		: FOpenGLIndexBuffer(InRenDev,InCacheId,InIsDynamicIB),Initialized(0)
	{
		if( IsDynamicIB )
			Reallocate( INITIAL_DYNAMIC_INDEXBUFFER_SIZE );
	}

	virtual ~FOpenGLIndexBufferATI();

	// GetIndexData
	virtual void* GetIndexData() { return (void*) ((PTRINT) Buffer); }
	
	// Cache - Ensure the cached index buffer is up to date.
	virtual void Cache(FIndexBuffer* SourceIndexBuffer);

	// Reallocate - Reallocates the dynamic index buffer.
	virtual void Reallocate(INT NewSize);

	// AddIndices - Adds the indices from the given buffer to the end of this buffer.  Returns the old tail.
	virtual INT AddIndices(FIndexBuffer* Indices);

protected:
	
	GLuint	Buffer;
	UBOOL	Initialized;
};


//
//	FOpenGLIndexBufferARB_VBO
//
class FOpenGLIndexBufferARB_VBO : public FOpenGLIndexBuffer
{
public:
	// Constructor/destructor.
	FOpenGLIndexBufferARB_VBO(UOpenGLRenderDevice* InRenDev,QWORD InCacheId,UBOOL InIsDynamicIB)
		: FOpenGLIndexBuffer(InRenDev,InCacheId,InIsDynamicIB),Initialized(0)
	{
		if( IsDynamicIB )
			Reallocate( INITIAL_DYNAMIC_INDEXBUFFER_SIZE );
	}

	virtual ~FOpenGLIndexBufferARB_VBO();

	// GetIndexData
	virtual void* GetIndexData() { return (void*) ((PTRINT) Buffer); }
	
	// Cache - Ensure the cached index buffer is up to date.
	virtual void Cache(FIndexBuffer* SourceIndexBuffer);

	// Reallocate - Reallocates the dynamic index buffer.
	virtual void Reallocate(INT NewSize);

	// AddIndices - Adds the indices from the given buffer to the end of this buffer.  Returns the old tail.
	virtual INT AddIndices(FIndexBuffer* Indices);

protected:
	
	GLuint	Buffer;
	UBOOL	Initialized;
};

//
// DE's additions to the renderer
//

//
//	FQuadIndexBuffer
//
class FQuadIndexBuffer : public FIndexBuffer
{
public:
	QWORD			CacheId;
	enum { MAX_QUADS = 5461 };
    int             MaxVertIndex;

    // Constructor.
	FQuadIndexBuffer()
	{
        CacheId = MakeCacheID(CID_RenderIndices);
	}

	// FRenderResource interface.
	virtual INT GetRevision() { return 1; }
	virtual QWORD GetCacheId() { return CacheId; }

	// FIndexBuffer interface.
	virtual INT GetSize() { return 6 * MAX_QUADS * sizeof(_WORD); }
	XMP_VIRTUAL INT GetIndexSize() { return sizeof(_WORD); }
	virtual void GetContents(INDEXDATA* Data)
	{
        int numIdx = MAX_QUADS;

		_WORD* pIndex = (_WORD*)Data;
		int c = 0;
		for ( int i=0; i<numIdx; i++, c+=4 )
		{
			*pIndex++ = c+0;
			*pIndex++ = c+1;
			*pIndex++ = c+2;
			*pIndex++ = c+0;
			*pIndex++ = c+2;
			*pIndex++ = c+3;
		}
        MaxVertIndex = c;
	}
};


//
//	FOpenGLDynVertStream
//
class FOpenGLDynVertStream : public FVertexStream
{
public:
	QWORD		    CacheId;
    int             Revision;
    int             ByteSize;
    int             ByteStride;
    DWORD           ComponentFlags;
    TArray<BYTE>    ScratchBytes;

    void Init(BYTE** pOutBuffer, int numVerts, int stride, DWORD components)
    {
        ByteSize = numVerts * stride;
        ByteStride = stride;
        ComponentFlags = components;
        if( ByteSize > ScratchBytes.Num() )
        {
            ScratchBytes.Add( ByteSize - ScratchBytes.Num() );
        }
        (*pOutBuffer) = &ScratchBytes(0);
        Revision++;
    }

	FOpenGLDynVertStream()
	{
		CacheId = MakeCacheID(CID_RenderVertices);
        Revision = 1;
	}

	virtual QWORD GetCacheId()
	{
		return CacheId;
	}

	virtual INT GetRevision()
	{
		return Revision;
	}

	virtual INT GetSize()
	{
        return ByteSize;
	}

	virtual INT GetStride()
	{
		return ByteStride;
	}

	virtual INT GetComponents(FVertexComponent* OutComponents)
	{
        int numComps = 0;
        if( ComponentFlags & VF_Position )
        {
            OutComponents[numComps] = FVertexComponent(CT_Float3,FVF_Position);
            numComps++;
        }
        if( ComponentFlags & VF_Normal )
        {
            OutComponents[numComps] = FVertexComponent(CT_Float3,FVF_Normal);
            numComps++;
        }
        if( ComponentFlags & VF_Diffuse )
        {
            OutComponents[numComps] = FVertexComponent(CT_Color,FVF_Diffuse);
            numComps++;
        }
        if( ComponentFlags & VF_Specular )
        {
            OutComponents[numComps] = FVertexComponent(CT_Color,FVF_Specular);
            numComps++;
        }
        if( ComponentFlags & VF_Tex1 )
        {
            OutComponents[numComps] = FVertexComponent(CT_Float2,FVF_TexCoord0);
            numComps++;
        }
        if( ComponentFlags & VF_Tex2 )
        {
            OutComponents[numComps] = FVertexComponent(CT_Float2,FVF_TexCoord1);
            numComps++;
        }
        return numComps;
	}

	virtual void GetStreamData(void* Dest)
	{
        appMemcpy( Dest, &ScratchBytes(0), ByteSize );
	}

	virtual void GetRawStreamData(void ** Dest, INT FirstVertex )
	{
		*Dest = NULL;
	}
};


//
//	FOpenGLMaterialStateStage
//
struct FOpenGLMaterialStateStage
{
	FOpenGLTexture*		Texture;
	DWORD				TextureAddressU,
						TextureAddressV,
						TextureAddressW;
    FLOAT               TextureMipLODBias; // sjs
	DWORD		 		ColorOp,
						AlphaOp;
	DWORD				ColorArg0,
						ColorArg1,
						ColorArg2,
						AlphaArg0,
						AlphaArg1,
						AlphaArg2,
						ResultArg;
	DWORD				ColorMod0,
						ColorMod1,
						ColorMod2,
						AlphaMod0,
						AlphaMod1,
						AlphaMod2;

	UBOOL				UseNVCombine4;

	FLOAT				ColorScale,
						AlphaScale;

	DWORD				TexCoordIndex;
	DWORD				TexCoordCount;
	UBOOL				TextureTransformsEnabled;
	FMatrix				TextureTransformMatrix;

	DWORD				TexGenMode;
	UBOOL				TexGenProjected;
	UBOOL				UseTexGenMatrix;

	// The stage reads the lightmap (HandleLightmap_SP, HandleLighting_MP).
	UBOOL				IsLightmap;
	// The coordinate generation SetMaterialBlending last set for the stage: the GL mode and the
	// number of components (from s) it generates.
	DWORD				TexGenModeApplied;
	INT					TexGenCountApplied;

	FOpenGLMaterialStateStage();
};

enum EPixelShader
{
	PS_None					=0,
	PS_Terrain3Layer		=1,
	PS_Terrain4Layer		=2,
};


//
//	FOpenGLPixelShader
//
class FOpenGLPixelShader
{
public:
	ANSICHAR*			Source;
	GLuint				Handle;
	EPixelShader		Type;

	UOpenGLRenderDevice*	RenDev;
	FOpenGLPixelShader*	NextPixelShader;

	// Constructor/destructor.
	FOpenGLPixelShader(UOpenGLRenderDevice* InRenDev, EPixelShader InType, ANSICHAR* InSource);
	~FOpenGLPixelShader();
};

#endif
