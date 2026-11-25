/*=============================================================================
	GlmModel.h: Golem's model data, written by hand from the stock GlmLib.dll
	(part 4 of the rewrite, <work folder>/analysis/glmlib/MAP.md): the model
	(RGemModel) and the objects it is made of, each a gem object with its data
	read from the .gem files: vertices, triangles with their levels of detail
	(RGemTrianglesData::CTriLevel), triangle primitives and links (the old
	form of a level's), level-of-detail information, texture UV frames,
	normal, point and colour frames, the bone hierarchy, bone points (the
	skin), bone frames (animation) and the ragdoll's data; and the interfaces
	the engine sees a model through (IEntModel, IEntModelLevel...).

	Layouts are the stock DLL's, checked by the static_asserts at the end;
	where a member is read is said with the stock address of the code that
	shows it. Names the stock DLL does not give are mine, "(name?)" where the
	meaning is not settled; members no reached code explains are
	RetailUnknown<offset>.
=============================================================================*/

#ifndef _INC_GLMMODEL
#define _INC_GLMMODEL

namespace GLM
{

class REntEntity;
class REntNode;
class REntMaterial;
class WDialogClass;
class RGemModel;
class RGemVertices;
class RGemVerticesData;
class RGemTriangles;
class RGemBoneHierarchy;
class RGemBonePoints;
class RGemNormalFramesBase;
class RGemColorFrames;
class RGemMaterials;

// N bytes of an element whose members no reached code explains.
template<GlmUnsignedLong N> struct FModelBytes
{
	unsigned char	mBytes[N];
};

/*-----------------------------------------------------------------------------
	What the engine sees of a model (the interfaces' names are the stock
	DLL's: the implementing classes' tables are exported "for" them; slot
	names are the implementing classes' exports).
-----------------------------------------------------------------------------*/

// A vertex of a model (8 bytes; RGemVerticesData's array, IEntModel::ModelGetVertices).
struct SEntModelVertex
{
	unsigned short	mPoint;				// 0x00: the point (position) it is at
	unsigned short	mNormal;			// 0x02
	unsigned short	mColor;				// 0x04 (name?)
	unsigned short	mRetailUnknown06;	// 0x06
};

// A triangle of a level (8 bytes).
struct SEntModelTrisTri
{
	unsigned short	mRetailUnknown00;	// 0x00 (the engine's view does not read it either)
	unsigned short	mVerts[3];			// 0x02
};

// What the render device draws of a level (sizes from the arrays of RGemTrianglesData::CTriLevel; the members are
// read by the engine, not by the library).
struct SEntModelPrimsBatch		{ GlmUnsignedLong mRetailUnknown[2]; };	// 8 bytes
struct SEntModelPrimsCommand	{ GlmUnsignedLong mRetailUnknown[3]; };	// 12 bytes
// The links of a level (connectivity for the point abilities).
struct SEntModelLinksPoint		{ GlmUnsignedLong mRetailUnknown[3]; };	// 12 bytes
struct SEntModelLinksEdge		{ GlmUnsignedLong mRetailUnknown[3]; };	// 12 bytes
struct SEntModelLinksTri		{ GlmUnsignedLong mRetailUnknown[2]; };	// 8 bytes

class IEntModelTris
{
public:
	virtual GlmUnsignedLong TrisGetTriangleCount() = 0;			// 0
	virtual SEntModelTrisTri* TrisGetTriangles() = 0;			// 1
};
class IEntModelPrims
{
public:
	virtual GlmUnsignedLong PrimsGetBatchCount() = 0;				// 0
	virtual SEntModelPrimsBatch* PrimsGetBatches() = 0;			// 1
	virtual GlmUnsignedLong PrimsGetCommandCount() = 0;			// 2
	virtual SEntModelPrimsCommand* PrimsGetCommands() = 0;		// 3
	virtual GlmUnsignedLong PrimsGetIndexCount() = 0;				// 4
	virtual unsigned short* PrimsGetIndices() = 0;				// 5
};
class IEntModelLinks
{
public:
	virtual GlmUnsignedLong LinksGetPointCount() = 0;				// 0
	virtual SEntModelLinksPoint* LinksGetPoints() = 0;			// 1
	virtual GlmUnsignedLong LinksGetEdgeCount() = 0;				// 2
	virtual SEntModelLinksEdge* LinksGetEdges() = 0;			// 3
	virtual GlmUnsignedLong LinksGetTriCount() = 0;				// 4
	virtual SEntModelLinksTri* LinksGetTris() = 0;				// 5
	virtual GlmUnsignedLong LinksGetConnectCount() = 0;			// 6
	virtual unsigned short* LinksGetConnects() = 0;				// 7
};
class IEntModelLevel
{
public:
	virtual GlmUnsignedLong LevelGetIndex() = 0;					// 0
	virtual float LevelGetDetail() = 0;							// 1
	virtual GlmUnsignedLong LevelGetVertexCount() = 0;			// 2
	virtual GlmUnsignedLong LevelGetPointCount() = 0;				// 3
	virtual GlmUnsignedLong LevelGetNormalCount() = 0;			// 4
	virtual GlmUnsignedLong LevelGetPointEvalStyle() = 0;			// 5
	virtual GlmUnsignedLong LevelGetNormalEvalStyle() = 0;		// 6
	virtual IEntModelTris* LevelGetTris() = 0;					// 7
	virtual IEntModelPrims* LevelGetPrims() = 0;				// 8
	virtual IEntModelLinks* LevelGetLinks() = 0;				// 9
};

// A bone's share of a point of the skin (8 bytes).
struct SEntModelSkinWeight
{
	GlmUnsignedLong	mBone;		// 0x00: the skin's bone (RGemBonePointsData::mBones)
	float			mWeight;	// 0x04
};
// A point of the skin (RGemBonePoints, 0x2c bytes; stock array helper 0x100cf1f0): where it is, which bones move
// it by how much, and where it is in each of those bones' frames (BonePointsBindHierarchy).
struct SEntModelSkinPoint
{
	VVec3							mPoint;		// 0x00: in the model's frame
	TDatArray<SEntModelSkinWeight>	mWeights;	// 0x0c
	TDatArray<VVec3>				mLocal;		// 0x1c: per weight
};
// A normal of the skin (0x20 bytes; stock array helper 0x100cf180): the normal, the point whose weights it takes,
// and the normal in each of those bones' frames.
struct SEntModelSkinNormal
{
	VVec3							mNormal;	// 0x00
	GlmUnsignedLong					mPoint;		// 0x0c
	TDatArray<VVec3>				mLocal;		// 0x10: per weight of the point
};
class IEntModelSkin
{
public:
	virtual GlmUnsignedLong SkinGetPointCount() = 0;				// 0
	virtual SEntModelSkinPoint* SkinGetPoints() = 0;			// 1
	virtual GlmUnsignedLong SkinGetNormalCount() = 0;				// 2
	virtual SEntModelSkinNormal* SkinGetNormals() = 0;			// 3
	virtual GlmUnsignedLong SkinGetNodeCount() = 0;				// 4
	virtual const char* SkinGetNodeName( GlmUnsignedLong Index ) = 0;	// 5
};

class IEntModel
{
public:
	virtual GlmUnsignedLong ModelGetVertexCount() = 0;			// 0
	virtual SEntModelVertex* ModelGetVertices() = 0;			// 1
	virtual GlmUnsignedLong ModelGetTextureStageCount() = 0;		// 2
	virtual unsigned short* ModelGetVertexUVs( GlmUnsignedLong Stage ) = 0;	// 3: per vertex, the index of its UV in the stage
	virtual GlmUnsignedLong ModelGetLevelCount() = 0;				// 4
	virtual IEntModelLevel* ModelGetLevel( GlmUnsignedLong Index ) = 0;	// 5
	virtual IEntModelLevel* ModelGetLevelForDetail( float Detail ) = 0;	// 6
	virtual IEntModelSkin* ModelGetSkin() = 0;					// 7
};

//
// What an entity's vertices are worked out into (REntEntity::EntityVertexEval, RGemModel::GemModelVertexEval): a
// buffer for each kind of vertex data, filled from First for Count where its flags have bit 0. (Layout from
// RGemModel::GemModelVertexEval 0x100cc780; the same as the engine's view, Engine/Inc/Retail/GlmLib.h.)
//
struct CEntVertexEvalBuffer
{
	GlmUnsignedLong	mFlags;				// 0x00: 1: to be filled
	void*			mData;				// 0x04
	void*			mData2;				// 0x08 (name?)
	GlmUnsignedLong	mFirst;				// 0x0c
	GlmUnsignedLong	mCount;				// 0x10
	GlmUnsignedLong	mEvalStyle;			// 0x14: points, normals: 1 by the heaviest bone alone, 2 (normals) the skin's as they are, else weighted (the engine leaves 0)
};
class CEntVertexEval
{
public:
	CEntVertexEvalBuffer	mPoints;		// 0x00: VVec3
	CEntVertexEvalBuffer	mNormals;		// 0x18: VVec3
	CEntVertexEvalBuffer	mColors;		// 0x30: 4 bytes (cleared to ~0 when the model has no colour frames)
	CEntVertexEvalBuffer	mTangents;		// 0x48 (name?) 24 bytes: (1,0,0),(0,1,0) when the model has no skin
	CEntVertexEvalBuffer	mTexUVs[8];		// 0x60: 8 bytes, per texture stage
	GlmUnsignedLong			mRetailUnknown120[2];	// 0x120
};

/*-----------------------------------------------------------------------------
	The model.
-----------------------------------------------------------------------------*/

//
// The base of models (not made as such; the stock StaticNew answers 0). Its own slots (22-31) are RGemModel's.
//
class GLM_API RGemModelBase : public RGemObject, public IEntModel
{
public:
	virtual GlmUnsignedLong GemModelGetNodeCount() = 0;						// 22
	virtual REntNode* GemModelGetNode( GlmUnsignedLong Index ) = 0;			// 23
	virtual REntNode* GemModelGetNodeNamed( const char* Name ) = 0;			// 24
	virtual GlmUnsignedLong GemModelGetMaterialCount() = 0;					// 25
	virtual REntMaterial* GemModelGetMaterial( GlmUnsignedLong Index ) = 0;	// 26
	virtual REntMaterial* GemModelGetMaterialNamed( const char* Name ) = 0;	// 27
	virtual GlmUnsignedLong GemModelGetColorCount() = 0;						// 28
	virtual GlmUnsignedLong GemModelGetTextureStageCount() = 0;				// 29
	virtual GlmUnsignedLong GemModelGetTexUVCount( GlmUnsignedLong Stage ) = 0;	// 30
	virtual bool GemModelVertexEval( REntEntity* Entity, CEntVertexEval& Eval ) = 0;	// 31
	RGemModelBase( const RGemModelBase& );
	RGemModelBase();
	virtual ~RGemModelBase();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemModelBase& operator=( const RGemModelBase& );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemModelBase* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

//
// A model (0xc8 bytes): the objects it is made of, by reference (its attributes Vertices, Triangles, BonePoints,
// PointFrames, ColorFrames, TexUVFrames[n], Materials[n]). (Stock constructor 0x1009fe20.)
//
class GLM_API RGemModel : public RGemModelBase
{
public:
	CRefPtr				mVertices;		// 0x94: RGemVertices
	CRefPtr				mTriangles;		// 0x98: RGemTrianglesBase
	CRefPtr				mBonePoints;	// 0x9c: RGemBonePoints (the skin)
	CRefPtr				mPointFrames;	// 0xa0: RGemPointFramesBase
	CRefPtr				mColorFrames;	// 0xa4: RGemColorFrames
	TDatArray<CRefPtr>	mTexUVFrames;	// 0xa8: RGemTexUVFrames, by texture stage
	TDatArray<CRefPtr>	mMaterials;		// 0xb8: RGemMaterials

	RGemModel( const RGemModel& );
	RGemModel();
	virtual ~RGemModel();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemModel& operator=( const RGemModel& );
	virtual GlmUnsignedLong GemModelGetColorCount();
	virtual REntMaterial* GemModelGetMaterial( GlmUnsignedLong Index );
	virtual GlmUnsignedLong GemModelGetMaterialCount();
	virtual REntMaterial* GemModelGetMaterialNamed( const char* Name );
	virtual REntNode* GemModelGetNode( GlmUnsignedLong Index );
	virtual GlmUnsignedLong GemModelGetNodeCount();
	virtual REntNode* GemModelGetNodeNamed( const char* Name );
	virtual GlmUnsignedLong GemModelGetTexUVCount( GlmUnsignedLong Stage );
	virtual GlmUnsignedLong GemModelGetTextureStageCount();
	virtual bool GemModelVertexEval( REntEntity* Entity, CEntVertexEval& Eval );
	virtual bool GemObjAttributeSet( GlmUnsignedLong Attr );
	virtual void GemObjInitAttributes();
	virtual RClass* GetClass();
	virtual IEntModelLevel* ModelGetLevel( GlmUnsignedLong Index );
	virtual GlmUnsignedLong ModelGetLevelCount();
	virtual IEntModelLevel* ModelGetLevelForDetail( float Detail );
	virtual IEntModelSkin* ModelGetSkin();
	virtual GlmUnsignedLong ModelGetTextureStageCount();
	virtual GlmUnsignedLong ModelGetVertexCount();
	virtual unsigned short* ModelGetVertexUVs( GlmUnsignedLong Stage );
	virtual SEntModelVertex* ModelGetVertices();
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemModel* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

/*-----------------------------------------------------------------------------
	Vertices.
-----------------------------------------------------------------------------*/

// The vertices of a model (attributes VertexCount, TextureStageCount, PointCount, NormalCount, ColorCount,
// TexUVCount[stage]).
class GLM_API RGemVertices : public RGemObject
{
public:
	RGemVertices( const RGemVertices& );
	RGemVertices();
	virtual ~RGemVertices();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemVertices& operator=( const RGemVertices& );
	virtual bool GemObjAttributeGet( GlmUnsignedLong Attr );
	virtual void GemObjInitAttributes();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemVertices* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

// Their data (0x58 bytes; stock constructor 0x1009b510). In the file: VertexCount vertices, then for each texture
// stage VertexCount UV indices.
class GLM_API RGemVerticesData : public RGemObjectData
{
public:
	TDatArray<SEntModelVertex>	mVertices;	// 0x38
	TDatArray<unsigned short>	mTexUVs;	// 0x48: stage by stage, a UV index per vertex

	RGemVerticesData( const RGemVerticesData& );
	RGemVerticesData();
	virtual ~RGemVerticesData();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemVerticesData& operator=( const RGemVerticesData& );
	virtual bool GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version );
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectDataClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemVerticesData* StaticNew();
private:
	GLM_DATA static RGemObjectDataClass* sClass;
};

/*-----------------------------------------------------------------------------
	Frames: texture UVs, normals, points, colours. The data of each is an
	array of frames, a frame an array of values (or a record holding one).
-----------------------------------------------------------------------------*/

struct VTexUV
{
	float	u, v;
};

// Texture UV frames of a texture stage (attributes FrameCount, TexUVCount).
class GLM_API RGemTexUVFrames : public RGemObject
{
public:
	RGemTexUVFrames( const RGemTexUVFrames& );
	RGemTexUVFrames();
	virtual ~RGemTexUVFrames();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemTexUVFrames& operator=( const RGemTexUVFrames& );
	virtual bool GemObjAttributeGet( GlmUnsignedLong Attr );
	virtual bool GemObjAttributeSet( GlmUnsignedLong Attr );
	virtual void GemObjInitAttributes();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemTexUVFrames* StaticNew();
	bool TexUVFramesEval( REntEntity* Entity, CEntVertexEval& Eval, float Time, GlmUnsignedLong Stage );
private:
	GLM_DATA static RGemObjectClass* sClass;
};

class GLM_API RGemTexUVFramesData : public RGemObjectData
{
public:
	TDatArray< TDatArray<VTexUV> >	mFrames;	// 0x38

	RGemTexUVFramesData( const RGemTexUVFramesData& );
	RGemTexUVFramesData();
	virtual ~RGemTexUVFramesData();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemTexUVFramesData& operator=( const RGemTexUVFramesData& );
	virtual bool GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version );
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectDataClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemTexUVFramesData* StaticNew();
private:
	GLM_DATA static RGemObjectDataClass* sClass;
};

// Normal frames: RGemNormalFramesBase (an RGemObject) and its two classes, registered and named in the models'
// attributes, but no model file of the game has one and nothing reaches their objects' functions: only their
// class registrations are declared here (not their bases and tables; nothing makes them but the stock DLL).
class GLM_API RGemNormalFramesBase
{
public:
	static RGemObjectClass* StaticGetClass();
	static RGemNormalFramesBase* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};
class GLM_API RGemNormalFrames
{
public:
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static RGemNormalFrames* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};
class GLM_API RGemQuantNormalFrames
{
public:
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static RGemQuantNormalFrames* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

class GLM_API RGemNormalFramesData : public RGemObjectData
{
public:
	TDatArray< TDatArray<VVec3> >	mFrames;	// 0x38

	RGemNormalFramesData( const RGemNormalFramesData& );
	RGemNormalFramesData();
	virtual ~RGemNormalFramesData();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemNormalFramesData& operator=( const RGemNormalFramesData& );
	virtual bool GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version );
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectDataClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemNormalFramesData* StaticNew();
private:
	GLM_DATA static RGemObjectDataClass* sClass;
};

class GLM_API RGemQuantNormalFramesData : public RGemObjectData
{
public:
	TDatArray< TDatArray<unsigned short> >	mFrames;	// 0x38

	RGemQuantNormalFramesData( const RGemQuantNormalFramesData& );
	RGemQuantNormalFramesData();
	virtual ~RGemQuantNormalFramesData();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemQuantNormalFramesData& operator=( const RGemQuantNormalFramesData& );
	virtual bool GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version );
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectDataClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemQuantNormalFramesData* StaticNew();
private:
	GLM_DATA static RGemObjectDataClass* sClass;
};

// A frame of point frames (0x28 bytes; stock array constructor 0x1009ba00).
struct SGemPointFrame
{
	TDatArray<VVec3>	mPoints;				// 0x00
	unsigned char		mRetailUnknown10[0x18];	// 0x10 (not made by the constructor)
};
// A frame of quantised point frames (0x38 bytes; stock array constructor 0x1009e240).
struct SGemQuantPointFrame
{
	TDatArray<GlmUnsignedLong>	mPoints;				// 0x00
	TDatArray< FModelBytes<0x18> >	mRetailUnknown10;	// 0x10
	unsigned char				mRetailUnknown20[0x18];	// 0x20 (not made by the constructor)
};

// The data of point frames (part 5 writes its functions in 100e8000-100f8000).
class GLM_API RGemPointFramesData : public RGemObjectData
{
public:
	TDatArray<SGemPointFrame>	mFrames;	// 0x38

	RGemPointFramesData( const RGemPointFramesData& );
	RGemPointFramesData();
	virtual ~RGemPointFramesData();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemPointFramesData& operator=( const RGemPointFramesData& );
	virtual bool GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version );
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectDataClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemPointFramesData* StaticNew();
private:
	GLM_DATA static RGemObjectDataClass* sClass;
};

class GLM_API RGemQuantPointFramesData : public RGemObjectData
{
public:
	TDatArray<SGemQuantPointFrame>	mFrames;	// 0x38

	RGemQuantPointFramesData( const RGemQuantPointFramesData& );
	RGemQuantPointFramesData();
	virtual ~RGemQuantPointFramesData();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemQuantPointFramesData& operator=( const RGemQuantPointFramesData& );
	virtual bool GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version );
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectDataClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemQuantPointFramesData* StaticNew();
private:
	GLM_DATA static RGemObjectDataClass* sClass;
};

// The data of colour frames (part 3 writes its functions in 100b0000-100c8000).
class GLM_API RGemColorFramesData : public RGemObjectData
{
public:
	TDatArray< TDatArray<GlmUnsignedLong> >	mFrames;	// 0x38

	RGemColorFramesData( const RGemColorFramesData& );
	RGemColorFramesData();
	virtual ~RGemColorFramesData();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemColorFramesData& operator=( const RGemColorFramesData& );
	virtual bool GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version );
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectDataClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemColorFramesData* StaticNew();
private:
	GLM_DATA static RGemObjectDataClass* sClass;
};

/*-----------------------------------------------------------------------------
	Triangles and levels of detail.
-----------------------------------------------------------------------------*/

// The base of triangles (not made as such).
class GLM_API RGemTrianglesBase : public RGemObject
{
public:
	virtual GlmUnsignedLong TrisGetLevelCount() = 0;							// 22
	virtual IEntModelLevel* TrisGetLevel( GlmUnsignedLong Index ) = 0;		// 23
	virtual IEntModelLevel* TrisGetLevelForDetail( float Detail ) = 0;		// 24
	RGemTrianglesBase( const RGemTrianglesBase& );
	RGemTrianglesBase();
	virtual ~RGemTrianglesBase();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemTrianglesBase& operator=( const RGemTrianglesBase& );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemTrianglesBase* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

// The triangles of a model, in levels of detail (attributes LevelCount, MaterialCount...).
class GLM_API RGemTriangles : public RGemTrianglesBase
{
public:
	RGemTriangles( const RGemTriangles& );
	RGemTriangles();
	virtual ~RGemTriangles();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemTriangles& operator=( const RGemTriangles& );
	virtual bool GemObjAttributeGet( GlmUnsignedLong Attr );
	virtual WDialogClass* GemObjGetEditDialogClass( GlmUnsignedLong Index );
	virtual GlmUnsignedLong GemObjGetEditDialogClassCount();
	virtual const char* GemObjGetEditDialogName( GlmUnsignedLong Index );
	virtual void GemObjInitAttributes();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemTriangles* StaticNew();
	virtual IEntModelLevel* TrisGetLevel( GlmUnsignedLong Index );
	virtual GlmUnsignedLong TrisGetLevelCount();
	virtual IEntModelLevel* TrisGetLevelForDetail( float Detail );
private:
	GLM_DATA static RGemObjectClass* sClass;
};

class GLM_API RGemTrianglesData : public RGemObjectData
{
public:
	//
	// A level of detail (0xac bytes; stock constructor 0x1009b660): what the engine renders, through four
	// interfaces at 0, 4, 8, 0xc.
	//
	class CTriLevel : public IEntModelLevel, public IEntModelTris, public IEntModelPrims, public IEntModelLinks
	{
	public:
		GlmUnsignedLong						mIndex;				// 0x10
		float								mDetail;			// 0x14
		GlmUnsignedLong						mVertexCount;		// 0x18
		GlmUnsignedLong						mPointCount;		// 0x1c
		GlmUnsignedLong						mNormalCount;		// 0x20
		GlmUnsignedLong						mPointEvalStyle;	// 0x24
		GlmUnsignedLong						mNormalEvalStyle;	// 0x28
		TDatArray<SEntModelTrisTri>			mTris;				// 0x2c
		TDatArray<SEntModelPrimsBatch>		mBatches;			// 0x3c
		TDatArray<SEntModelPrimsCommand>	mCommands;			// 0x4c
		TDatArray<unsigned short>			mIndices;			// 0x5c
		TDatArray<SEntModelLinksPoint>		mLinkPoints;		// 0x6c
		TDatArray<SEntModelLinksEdge>		mLinkEdges;			// 0x7c
		TDatArray<SEntModelLinksTri>		mLinkTris;			// 0x8c
		TDatArray<unsigned short>			mLinkConnects;		// 0x9c

		CTriLevel( const CTriLevel& );
		CTriLevel();
		~CTriLevel();
		CTriLevel& operator=( const CTriLevel& );
		bool LevelBuildTriLinks( RGemVerticesData* Vertices );
		bool LevelBuildTriPrims();
		// IEntModelLevel.
		virtual GlmUnsignedLong LevelGetIndex();
		virtual float LevelGetDetail();
		virtual GlmUnsignedLong LevelGetVertexCount();
		virtual GlmUnsignedLong LevelGetPointCount();
		virtual GlmUnsignedLong LevelGetNormalCount();
		virtual GlmUnsignedLong LevelGetPointEvalStyle();
		virtual GlmUnsignedLong LevelGetNormalEvalStyle();
		virtual IEntModelTris* LevelGetTris();
		virtual IEntModelPrims* LevelGetPrims();
		virtual IEntModelLinks* LevelGetLinks();
		// IEntModelTris.
		virtual GlmUnsignedLong TrisGetTriangleCount();
		virtual SEntModelTrisTri* TrisGetTriangles();
		// IEntModelPrims.
		virtual GlmUnsignedLong PrimsGetBatchCount();
		virtual SEntModelPrimsBatch* PrimsGetBatches();
		virtual GlmUnsignedLong PrimsGetCommandCount();
		virtual SEntModelPrimsCommand* PrimsGetCommands();
		virtual GlmUnsignedLong PrimsGetIndexCount();
		virtual unsigned short* PrimsGetIndices();
		// IEntModelLinks.
		virtual GlmUnsignedLong LinksGetPointCount();
		virtual SEntModelLinksPoint* LinksGetPoints();
		virtual GlmUnsignedLong LinksGetEdgeCount();
		virtual SEntModelLinksEdge* LinksGetEdges();
		virtual GlmUnsignedLong LinksGetTriCount();
		virtual SEntModelLinksTri* LinksGetTris();
		virtual GlmUnsignedLong LinksGetConnectCount();
		virtual unsigned short* LinksGetConnects();
	};

	TDatArray<CTriLevel>	mLevels;	// 0x38

	RGemTrianglesData( const RGemTrianglesData& );
	RGemTrianglesData();
	virtual ~RGemTrianglesData();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemTrianglesData& operator=( const RGemTrianglesData& );
	virtual bool GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version );
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectDataClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemTrianglesData* StaticNew();
private:
	GLM_DATA static RGemObjectDataClass* sClass;
};

// Triangle primitives: the old (data version below 3) form of level 0's batches, commands and indices.
class GLM_API RGemTriPrims : public RGemObject
{
public:
	RGemTriPrims( const RGemTriPrims& );
	RGemTriPrims();
	virtual ~RGemTriPrims();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemTriPrims& operator=( const RGemTriPrims& );
	virtual bool GemObjAttributeGet( GlmUnsignedLong Attr );
	virtual void GemObjInitAttributes();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemTriPrims* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

class GLM_API RGemTriPrimsData : public RGemObjectData
{
public:
	TDatArray<SEntModelPrimsBatch>		mBatches;	// 0x38
	TDatArray<SEntModelPrimsCommand>	mCommands;	// 0x48
	TDatArray<unsigned short>			mIndices;	// 0x58

	RGemTriPrimsData( const RGemTriPrimsData& );
	RGemTriPrimsData();
	virtual ~RGemTriPrimsData();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemTriPrimsData& operator=( const RGemTriPrimsData& );
	virtual bool GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version );
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectDataClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemTriPrimsData* StaticNew();
private:
	GLM_DATA static RGemObjectDataClass* sClass;
};

// Triangle links: the old form of level 0's links.
class GLM_API RGemTriLinks : public RGemObject
{
public:
	RGemTriLinks( const RGemTriLinks& );
	RGemTriLinks();
	virtual ~RGemTriLinks();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemTriLinks& operator=( const RGemTriLinks& );
	virtual bool GemObjAttributeGet( GlmUnsignedLong Attr );
	virtual void GemObjInitAttributes();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemTriLinks* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

class GLM_API RGemTriLinksData : public RGemObjectData
{
public:
	TDatArray<SEntModelLinksPoint>	mPoints;	// 0x38
	TDatArray<SEntModelLinksEdge>	mEdges;		// 0x48
	TDatArray<SEntModelLinksTri>	mTris;		// 0x58
	TDatArray<unsigned short>		mConnects;	// 0x68

	RGemTriLinksData( const RGemTriLinksData& );
	RGemTriLinksData();
	virtual ~RGemTriLinksData();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemTriLinksData& operator=( const RGemTriLinksData& );
	virtual bool GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version );
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectDataClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemTriLinksData* StaticNew();
private:
	GLM_DATA static RGemObjectDataClass* sClass;
};

// Level-of-detail information: how a model's levels were made (the editor's; the game reads it only).
class GLM_API RGemLodInfo : public RGemObject
{
public:
	RGemLodInfo( const RGemLodInfo& );
	RGemLodInfo();
	virtual ~RGemLodInfo();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemLodInfo& operator=( const RGemLodInfo& );
	virtual void GemObjInitAttributes();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemLodInfo* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

struct SLodCollapse;

class GLM_API RGemLodInfoData : public RGemObjectData
{
public:
	// A point of the level-of-detail computation (0x3c bytes; stock array constructor 0x100ff620, destructor
	// 0x100fe4f0).
	struct SPoint
	{
		unsigned char				mRetailUnknown00[0xc];	// 0x00
		TDatArray<GlmUnsignedLong>	mRetailUnknown0c;		// 0x0c
		TDatArray<GlmUnsignedLong>	mRetailUnknown1c;		// 0x1c
		TDatArray<GlmUnsignedLong>	mRetailUnknown2c;		// 0x2c
	};
	// A collapse as the file has it (0x20 bytes; stock array constructor 0x100ff910, destructor 0x100fe550). In the
	// file: the count of the second array, its values, the count of the first, its values.
	struct SCollapse
	{
		TDatArray<GlmUnsignedLong>	mRetailUnknown00;		// 0x00
		TDatArray<GlmUnsignedLong>	mRetailUnknown10;		// 0x10
	};
	// The new order of the model's vertices, points and normals (0x30 bytes; stock destructor 0x100fefa0).
	struct SReorder
	{
		TDatArray<GlmUnsignedLong>	mVertices;				// 0x00: LodVertexCount
		TDatArray<GlmUnsignedLong>	mPoints;				// 0x10: LodPointCount
		TDatArray<GlmUnsignedLong>	mNormals;				// 0x20: LodNormalCount
	};

	TDatArray<SPoint>					mPoints;			// 0x38 (name?) the computation's (Construct; not reached)
	TDatArray< FModelBytes<0x20> >		mRetailUnknown48;	// 0x48 (SLodCollapse? the computation's)
	TDatArray<unsigned char>			mRetailUnknown58;	// 0x58
	GlmUnsignedLong						mRetailUnknown68;	// 0x68 (not made by the constructor)
	TDatArray< FModelBytes<8> >			mTris;				// 0x6c: LodTriCount
	TDatArray<SCollapse>				mCollapses;			// 0x7c: LodCollapseCount
	SReorder							mReorder;			// 0x8c

	RGemLodInfoData( const RGemLodInfoData& );
	RGemLodInfoData();
	virtual ~RGemLodInfoData();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemLodInfoData& operator=( const RGemLodInfoData& );
protected:
	SLodCollapse* AddCollapse( GlmUnsignedLong, GlmUnsignedLong );
	bool ApplyReorderToBonePoints( RGemBonePoints* );
	bool ApplyReorderToTriangles( RGemTriangles*, RGemVertices*, GlmUnsignedLong, bool, bool );
	bool ApplyReorderToVertices( RGemVertices* );
	float ComputePointCollapseCost( GlmUnsignedLong, GlmUnsignedLong );
	bool ComputeReorder( GlmUnsignedLong );
	bool ComputeVertexCollapse( GlmUnsignedLong );
	float ComputeVertexCollapseCost( GlmUnsignedLong, GlmUnsignedLong );
public:
	bool Construct( RGemModel* );
protected:
	GlmUnsignedLong FindAddTri( GlmUnsignedLong*, GlmUnsignedLong );
	bool FindBestVertexCollapse( GlmUnsignedLong&, GlmUnsignedLong& );
public:
	virtual bool GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version );
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups );
	virtual RClass* GetClass();
	bool Imprint( RGemTriangles*, RGemVertices*, GlmUnsignedLong, GlmUnsignedLong );
protected:
	bool InitModel( RGemModel* );
	GlmUnsignedLong PerformCollapse( SLodCollapse* );
public:
	static void StaticClassInit();
	static RGemObjectDataClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemLodInfoData* StaticNew();
protected:
	void UpdatePointAdjacents( GlmUnsignedLong );
private:
	GLM_DATA static RGemObjectDataClass* sClass;
};

/*-----------------------------------------------------------------------------
	Bones: the hierarchy, the points it moves (the skin), its animation.
-----------------------------------------------------------------------------*/

// A bone hierarchy (attribute NodeCount): its nodes are its data's.
class GLM_API RGemBoneHierarchy : public RGemObject
{
public:
	RGemBoneHierarchy( const RGemBoneHierarchy& );
	RGemBoneHierarchy();
	virtual ~RGemBoneHierarchy();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemBoneHierarchy& operator=( const RGemBoneHierarchy& );
	virtual bool GemObjAttributeGet( GlmUnsignedLong Attr );
	virtual WDialogClass* GemObjGetEditDialogClass( GlmUnsignedLong Index );
	virtual GlmUnsignedLong GemObjGetEditDialogClassCount();
	virtual const char* GemObjGetEditDialogName( GlmUnsignedLong Index );
	virtual void GemObjInitAttributes();
	virtual RClass* GetClass();
	REntNode* HierGetNode( GlmUnsignedLong Index );
	GlmUnsignedLong HierGetNodeCount();
	REntNode* HierGetNodeNamed( const char* Name );
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemBoneHierarchy* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

class GLM_API RGemBoneHierarchyData : public RGemObjectData
{
public:
	// A value of a relay (8 bytes): a name and a number (name?).
	struct SRelayAdjust
	{
		CGemRefString	mName;		// 0x00
		GlmUnsignedLong	mValue;		// 0x04
	};
	// A relay (0x14 bytes; stock constructor 0x100a2f00): an object and its values (no model file of the game has
	// one: RelayCount is 0 in all).
	struct SRelay
	{
		CRefPtr						mObject;	// 0x00
		TDatArray<SRelayAdjust>		mAdjusts;	// 0x04
		SRelay() : mObject( (RObject*)0 ) {}
	};

	TDatArray<CRefPtr>			mNodes;		// 0x38: RGemBoneHierarchyNode, in the order of the file (index = NodeGetIndex)
	TDatArray<SRelay>			mRelays;	// 0x48

	RGemBoneHierarchyData( const RGemBoneHierarchyData& );
	RGemBoneHierarchyData();
	virtual ~RGemBoneHierarchyData();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemBoneHierarchyData& operator=( const RGemBoneHierarchyData& );
	virtual bool GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version );
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectDataClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemBoneHierarchyData* StaticNew();
private:
	GLM_DATA static RGemObjectDataClass* sClass;
};

// Bone points: the skin of a model (0x98 bytes; stock constructor 0x1009a370).
class GLM_API RGemBonePoints : public RGemObject, public IEntModelSkin
{
public:
	CRefPtr		mHierarchy;		// 0x94: RGemBoneHierarchy

	RGemBonePoints( const RGemBonePoints& );
	RGemBonePoints();
	virtual ~RGemBonePoints();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemBonePoints& operator=( const RGemBonePoints& );
	bool BonePointsEval( REntEntity* Entity, CEntVertexEval& Eval );
	virtual bool GemObjAttributeGet( GlmUnsignedLong Attr );
	virtual bool GemObjAttributeSet( GlmUnsignedLong Attr );
	virtual void GemObjInitAttributes();
	virtual RClass* GetClass();
	virtual GlmUnsignedLong SkinGetNodeCount();
	virtual const char* SkinGetNodeName( GlmUnsignedLong Index );
	virtual GlmUnsignedLong SkinGetNormalCount();
	virtual SEntModelSkinNormal* SkinGetNormals();
	virtual GlmUnsignedLong SkinGetPointCount();
	virtual SEntModelSkinPoint* SkinGetPoints();
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemBonePoints* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

class GLM_API RGemBonePointsData : public RGemObjectData
{
public:
	// A tangent frame of the skin (0x2c bytes; stock array helper 0x100cf270): two vectors, the point whose weights it
	// takes, and the vectors in each of those bones' frames.
	struct STangent
	{
		VVec3							mVectors[2];	// 0x00
		GlmUnsignedLong					mPoint;			// 0x18
		TDatArray< FModelBytes<0x18> >	mLocal;			// 0x1c: per weight of the point, the two vectors
	};
	// The runtime programs (BonePointsBuildRuntimeWeights, run by RGemBonePoints::BonePointsEval): dwords; an
	// operation's first byte says what it is.
	enum
	{
		BONEOP_End		= 0,	// the end of the program
		BONEOP_Weight	= 1,	// byte 1 the bone, word 1 the weight (65535: 1)
		BONEOP_Point	= 2,	// a point (normal): byte 1 its heaviest bone, word 1 0xffff; the next 3 dwords its vector
	};

	TDatArray<CGemRefString>			mBones;			// 0x38: the names of the bones (BoneCount)
	TDatArray<SEntModelSkinPoint>		mPoints;		// 0x48
	TDatArray<SEntModelSkinNormal>		mNormals;		// 0x58
	TDatArray<STangent>					mTangents;		// 0x68
	TDatArray<GlmUnsignedLong>			mBoneNodes;		// 0x78: per bone, the index of its node in the hierarchy; ~0 none
	TDatArray<GlmUnsignedLong>			mPointProgram;	// 0x88
	TDatArray<GlmUnsignedLong>			mNormalProgram;	// 0x98

	RGemBonePointsData( const RGemBonePointsData& );
	RGemBonePointsData();
	virtual ~RGemBonePointsData();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemBonePointsData& operator=( const RGemBonePointsData& );
	bool BonePointsBindHierarchy();
	bool BonePointsBuildRuntimeWeights();
	virtual bool GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version );
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectDataClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemBonePointsData* StaticNew();
private:
	GLM_DATA static RGemObjectDataClass* sClass;
};

// Bone frames: an animation of a hierarchy (0x94 bytes; stock constructor 0x1009a4d0).
class GLM_API RGemBoneFrames : public RGemObject
{
public:
	CRefPtr		mHierarchy;		// 0x90: RGemBoneHierarchy

	RGemBoneFrames( const RGemBoneFrames& );
	RGemBoneFrames();
	virtual ~RGemBoneFrames();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemBoneFrames& operator=( const RGemBoneFrames& );
	virtual bool GemObjAttributeGet( GlmUnsignedLong Attr );
	virtual bool GemObjAttributeSet( GlmUnsignedLong Attr );
	virtual void GemObjInitAttributes();
	virtual RClass* GetClass();
protected:
	void SetHierarchy( RGemBoneHierarchy* Hierarchy );
public:
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemBoneFrames* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

// Their data (0xb8 bytes; stock constructor 0x100a1b40).
class GLM_API RGemBoneFramesData : public RGemObjectData
{
public:
	TDatArray<CGemRefString>		mBones;				// 0x38: the bones animated (UsedBoneCount)
	TDatArray<unsigned char>		mTranslateBits;		// 0x48 (name?) per frame a bit per bone
	TDatArray<unsigned char>		mRotateBits;		// 0x58 (name?)
	TDatArray<unsigned char>		mScaleBits;			// 0x68 (name?)
	TDatArray< FModelBytes<0x10> >	mFrames;			// 0x78: FrameCount
	TDatArray<VVec3>				mTranslations;		// 0x88: TranslateCount
	TDatArray<unsigned char>		mRotations;			// 0x98: RotateCount, 5 bytes each
	TDatArray<VVec3>				mScales;			// 0xa8: ScaleCount

	RGemBoneFramesData( const RGemBoneFramesData& );
	RGemBoneFramesData();
	virtual ~RGemBoneFramesData();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemBoneFramesData& operator=( const RGemBoneFramesData& );
	virtual bool GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version );
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectDataClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemBoneFramesData* StaticNew();
private:
	GLM_DATA static RGemObjectDataClass* sClass;
};

/*-----------------------------------------------------------------------------
	The ragdoll's data (its Karma side is part 5's).
-----------------------------------------------------------------------------*/

class GLM_API RGemRagdoll : public RGemObject
{
public:
	RGemRagdoll( const RGemRagdoll& );
	RGemRagdoll();
	virtual ~RGemRagdoll();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemRagdoll& operator=( const RGemRagdoll& );
	virtual bool GemObjAttributeGet( GlmUnsignedLong Attr );
	virtual bool GemObjAttributeSet( GlmUnsignedLong Attr );
	virtual WDialogClass* GemObjGetEditDialogClass( GlmUnsignedLong Index );
	virtual GlmUnsignedLong GemObjGetEditDialogClassCount();
	virtual const char* GemObjGetEditDialogName( GlmUnsignedLong Index );
	virtual void GemObjInitAttributes();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemRagdoll* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

class GLM_API RGemRagdollData : public RGemObjectData
{
public:
	// A solid of the ragdoll (0x58 bytes; stock array constructor 0x100d5bc0, destructor 0x100d59b0). In the file
	// (128 bytes): the two dwords, the name, the frame (translation, rotation as a quaternion, scale), a float,
	// three floats, 60 bytes not read.
	struct SSolid
	{
		GlmUnsignedLong	mRetailUnknown00;	// 0x00
		GlmUnsignedLong	mRetailUnknown04;	// 0x04
		CGemRefString	mName;				// 0x08 (name?) a bone of the hierarchy
		VCoords3		mCoords;			// 0x0c: identity when made
		float			mRetailUnknown48;	// 0x48: 1 when made
		VVec3			mRetailUnknown4c;	// 0x4c: (1,1,1) when made
		SSolid();
	};
	// A joint of the ragdoll (0x88 bytes; stock constructor 0x100d5af0, destructor 0x100d59e0). In the file (160
	// bytes): the two dwords, the name, the frame, eight floats, two vectors, the two solids' names, 44 bytes not read.
	struct SJoint
	{
		GlmUnsignedLong	mRetailUnknown00;	// 0x00
		GlmUnsignedLong	mRetailUnknown04;	// 0x04
		CGemRefString	mName;				// 0x08
		VCoords3		mCoords;			// 0x0c: identity when made
		float			mLimits[2];			// 0x48 (name?) -180, 180 when made
		float			mRetailUnknown50[2];	// 0x50: FLT_MAX when made
		float			mRetailUnknown58[4];	// 0x58: 0 when made
		VVec3			mAxes[2];			// 0x68 (name?) (1,0,0), (0,1,0) when made
		CGemRefString	mSolids[2];			// 0x80 (name?)
		SJoint();
	};

	TDatArray<SSolid>	mSolids;	// 0x38
	TDatArray<SJoint>	mJoints;	// 0x48

	RGemRagdollData( const RGemRagdollData& );
	RGemRagdollData();
	virtual ~RGemRagdollData();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemRagdollData& operator=( const RGemRagdollData& );
	virtual bool GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version );
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectDataClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemRagdollData* StaticNew();
private:
	GLM_DATA static RGemObjectDataClass* sClass;
};

/*-----------------------------------------------------------------------------
	The layouts, as the stock code has them.
-----------------------------------------------------------------------------*/

GLM_LAYOUT( sizeof(SEntModelVertex)==8 && sizeof(SEntModelTrisTri)==8 && sizeof(VTexUV)==8 );
GLM_LAYOUT( sizeof(CEntVertexEvalBuffer)==0x18 && __builtin_offsetof(CEntVertexEval,mTexUVs)==0x60 );
GLM_LAYOUT( sizeof(RGemModelBase)==0x94 && sizeof(RGemModel)==0xc8 );
GLM_LAYOUT( __builtin_offsetof(RGemModel,mVertices)==0x94 && __builtin_offsetof(RGemModel,mColorFrames)==0xa4 );
GLM_LAYOUT( __builtin_offsetof(RGemModel,mTexUVFrames)==0xa8 && __builtin_offsetof(RGemModel,mMaterials)==0xb8 );
GLM_LAYOUT( sizeof(RGemVertices)==0x90 && sizeof(RGemVerticesData)==0x58 && __builtin_offsetof(RGemVerticesData,mTexUVs)==0x48 );
GLM_LAYOUT( sizeof(RGemTexUVFrames)==0x90 && sizeof(RGemTexUVFramesData)==0x48 );
GLM_LAYOUT( sizeof(RGemNormalFramesData)==0x48 && sizeof(RGemQuantNormalFramesData)==0x48 );
GLM_LAYOUT( sizeof(SGemPointFrame)==0x28 && sizeof(SGemQuantPointFrame)==0x38 );
GLM_LAYOUT( sizeof(RGemPointFramesData)==0x48 && sizeof(RGemQuantPointFramesData)==0x48 && sizeof(RGemColorFramesData)==0x48 );
GLM_LAYOUT( sizeof(RGemTriangles)==0x90 && sizeof(RGemTrianglesData)==0x48 );
GLM_LAYOUT( sizeof(RGemTrianglesData::CTriLevel)==0xac && __builtin_offsetof(RGemTrianglesData::CTriLevel,mIndex)==0x10 );
GLM_LAYOUT( __builtin_offsetof(RGemTrianglesData::CTriLevel,mTris)==0x2c && __builtin_offsetof(RGemTrianglesData::CTriLevel,mLinkConnects)==0x9c );
GLM_LAYOUT( sizeof(RGemTriPrims)==0x90 && sizeof(RGemTriPrimsData)==0x68 );
GLM_LAYOUT( sizeof(RGemTriLinks)==0x90 && sizeof(RGemTriLinksData)==0x78 );
GLM_LAYOUT( sizeof(RGemLodInfo)==0x90 && sizeof(RGemLodInfoData)==0xbc && sizeof(RGemLodInfoData::SPoint)==0x3c );
GLM_LAYOUT( __builtin_offsetof(RGemLodInfoData,mRetailUnknown68)==0x68 && __builtin_offsetof(RGemLodInfoData,mReorder)==0x8c );
GLM_LAYOUT( sizeof(RGemLodInfoData::SCollapse)==0x20 && sizeof(RGemLodInfoData::SReorder)==0x30 );
GLM_LAYOUT( sizeof(RGemBoneHierarchy)==0x90 && sizeof(RGemBoneHierarchyData)==0x58 && sizeof(RGemBoneHierarchyData::SRelay)==0x14 );
GLM_LAYOUT( sizeof(SEntModelSkinWeight)==8 && sizeof(SEntModelSkinPoint)==0x2c && sizeof(SEntModelSkinNormal)==0x20 );
GLM_LAYOUT( sizeof(RGemBonePoints)==0x98 && __builtin_offsetof(RGemBonePoints,mHierarchy)==0x94 );
GLM_LAYOUT( sizeof(RGemBonePointsData)==0xa8 && sizeof(RGemBonePointsData::STangent)==0x2c && __builtin_offsetof(RGemBonePointsData,mNormalProgram)==0x98 );
GLM_LAYOUT( sizeof(RGemBoneFrames)==0x94 && sizeof(RGemBoneFramesData)==0xb8 && __builtin_offsetof(RGemBoneFramesData,mScales)==0xa8 );
GLM_LAYOUT( sizeof(RGemRagdoll)==0x90 && sizeof(RGemRagdollData)==0x58 );
GLM_LAYOUT( sizeof(RGemRagdollData::SSolid)==0x58 && sizeof(RGemRagdollData::SJoint)==0x88 );
GLM_LAYOUT( __builtin_offsetof(RGemRagdollData::SJoint,mAxes)==0x68 && __builtin_offsetof(RGemRagdollData::SJoint,mSolids)==0x80 );

} // namespace GLM

#endif
