/*=============================================================================
	GlmGemNode.h: the nodes and materials of Golem's entities as the library
	makes them (part 2 of the rewrite): RGemBoneHierarchyNode (a bone of a
	hierarchy) and RGemMaterialsMat (a material), with their bases REntNode
	and REntMaterial, whose functions the stock DLL has in part 2's range.
	Layouts from the stock constructors (0x1009d590, 0x100a32c0).
=============================================================================*/

#ifndef _INC_GLMGEMNODE
#define _INC_GLMGEMNODE

namespace GLM
{

class REntEntity;
enum EEntMaterialBlend : int;
enum EEntMaterialColor : int;

//
// A box: axes, centre and half sizes (60 bytes, as VCoords3; RGemBoneHierarchyNode's constructor makes it the
// unit box). (Not declared by part 1's GlmVector.h yet.)
//
class VBox3
{
public:
	VAxes3	r;		// 0x00
	VVec3	t;		// 0x24
	VVec3	s;		// 0x30
};

//
// A node of an entity (0x34 bytes): an object in a tree of nodes. The entity's interface; the library's own
// node is RGemBoneHierarchyNode. (Destructor: stock 0x100997a0.)
//
class GLM_API REntNode : public RObject, public TDatTreeItem<REntNode>
{
public:
	virtual ~REntNode();												// 2
	virtual RClass* GetClass();											// 3
	virtual bool NodeSetEntity( REntEntity* Entity ) = 0;				// 4
	virtual REntEntity* NodeGetEntity() = 0;							// 5
	virtual bool NodeSetIndex( GlmUnsignedLong Index ) = 0;				// 6
	virtual GlmUnsignedLong NodeGetIndex() = 0;							// 7
	virtual bool NodeSetName( const char* Name ) = 0;					// 8
	virtual const char* NodeGetName() = 0;								// 9
	virtual bool NodeSetCoords( const VCoords3& Coords, bool InEntity ) = 0;	// 10: InEntity: Coords are the entity's
	virtual VCoords3 NodeGetCoords( bool InEntity ) = 0;				// 11: InEntity: through the parents
	virtual bool NodeSetBoundingBox( const VBox3& Box ) = 0;			// 12
	virtual VBox3 NodeGetBoundingBox() = 0;								// 13
	virtual bool NodeSetBlend( float Blend ) = 0;						// 14
	virtual float NodeGetBlend() = 0;									// 15
	virtual REntNode* NodeClone() = 0;									// 16

	REntNode();
	REntNode( const REntNode& );
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	REntNode& operator=( const REntNode& );
	static void StaticClassInit();
	static RClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static REntNode* StaticNew();
private:
	GLM_DATA static RClass* sClass;
};

//
// A texture stage of a material (REntMaterial::MaterialGetStage). Not an object, no destructor in the table. The
// names are mine, after the controls of the editor's materials dialog (StageTextureName, StageDisabled,
// StageNoFilter, ColorOp/ColorArg1/ColorArg2, AlphaOp/AlphaArg1/AlphaArg2, TexCoordSrcIndex, TexCoordSrcAutoGen).
//
class IEntMaterialStage
{
public:
	virtual bool StageSetTextureName( const char* Name ) = 0;								// 0
	virtual const char* StageGetTextureName() = 0;											// 1: "" for none
	virtual bool StageSetFlags( GlmUnsignedLong Flags ) = 0;									// 2
	virtual GlmUnsignedLong StageGetFlags() = 0;												// 3: bit 0 the stage is off (Engine reads it)
	virtual bool StageSetColorOp( GlmUnsignedLong Op ) = 0;									// 4 (name?) operation and arguments
	virtual GlmUnsignedLong StageGetColorOp() = 0;											// 5 (name?)
	virtual bool StageSetAlphaOp( GlmUnsignedLong Op ) = 0;									// 6 (name?)
	virtual GlmUnsignedLong StageGetAlphaOp() = 0;											// 7 (name?)
	virtual bool StageSetTexCoordSrc( unsigned char Index, unsigned char AutoGen ) = 0;		// 8 (name?)
	virtual bool StageGetTexCoordSrc( unsigned char* Index, unsigned char* AutoGen ) = 0;	// 9 (name?)
};

//
// The library's stage (0x18 bytes; table 0x1021f51c, slots stock 0x1009e060, 0x1009e080, 0x1009dfc0-0x1009e040;
// constructor 0x1009df90, copy constructor 0x1009ec00, destructor 0x1009e1a0). Eight of them in each record of a
// material (RGemMaterialsMat::SRecord).
//
class CGemMaterialStage : public IEntMaterialStage
{
public:
	GlmUnsignedLong	mFlags;				// 0x04: 1 when made (a record's first stage: 0)
	CGemRefString	mTextureName;		// 0x08
	GlmUnsignedLong	mColorOp;			// 0x0c: 0x10101 when made (name?)
	GlmUnsignedLong	mAlphaOp;			// 0x10: 0x10101 when made (name?)
	unsigned char	mTexCoordIndex;		// 0x14 (name?)
	unsigned char	mTexCoordAutoGen;	// 0x15 (name?)

	CGemMaterialStage();
	CGemMaterialStage( const CGemMaterialStage& Other );
	~CGemMaterialStage();
	// (Inline in the stock code: everything but the table, RGemMaterialsMat::MaterialClone 0x100a33a0.)
	CGemMaterialStage& operator=( const CGemMaterialStage& Other )
	{
		mFlags = Other.mFlags;
		mTextureName = Other.mTextureName;
		mColorOp = Other.mColorOp;
		mAlphaOp = Other.mAlphaOp;
		mTexCoordIndex = Other.mTexCoordIndex;
		mTexCoordAutoGen = Other.mTexCoordAutoGen;
		return *this;
	}
	virtual bool StageSetTextureName( const char* Name );
	virtual const char* StageGetTextureName();
	virtual bool StageSetFlags( GlmUnsignedLong Flags );
	virtual GlmUnsignedLong StageGetFlags();
	virtual bool StageSetColorOp( GlmUnsignedLong Op );
	virtual GlmUnsignedLong StageGetColorOp();
	virtual bool StageSetAlphaOp( GlmUnsignedLong Op );
	virtual GlmUnsignedLong StageGetAlphaOp();
	virtual bool StageSetTexCoordSrc( unsigned char Index, unsigned char AutoGen );
	virtual bool StageGetTexCoordSrc( unsigned char* Index, unsigned char* AutoGen );
};

// A material of an entity (0x14 bytes: an object). The library's own material is RGemMaterialsMat.
class GLM_API REntMaterial : public RObject
{
public:
	virtual ~REntMaterial();											// 2
	virtual RClass* GetClass();											// 3
	virtual bool MaterialSetEntity( REntEntity* Entity ) = 0;			// 4
	virtual REntEntity* MaterialGetEntity() = 0;						// 5
	virtual bool MaterialSetIndex( GlmUnsignedLong Index ) = 0;			// 6
	virtual GlmUnsignedLong MaterialGetIndex() = 0;						// 7
	virtual bool MaterialSetName( const char* Name ) = 0;				// 8
	virtual const char* MaterialGetName() = 0;							// 9
	virtual bool MaterialSetFlags( GlmUnsignedLong Flags ) = 0;			// 10
	virtual GlmUnsignedLong MaterialGetFlags() = 0;						// 11
	virtual bool MaterialSetPriority( unsigned char Priority ) = 0;		// 12
	virtual unsigned char MaterialGetPriority() = 0;					// 13
	virtual bool MaterialSetBlend( EEntMaterialBlend Src, EEntMaterialBlend Dst ) = 0;	// 14
	virtual EEntMaterialBlend MaterialGetSrcBlend() = 0;				// 15
	virtual EEntMaterialBlend MaterialGetDstBlend() = 0;				// 16
	virtual bool MaterialSetColor( EEntMaterialColor Which, GlmUnsignedLong Color ) = 0;	// 17
	virtual GlmUnsignedLong MaterialGetColor( EEntMaterialColor Which ) = 0;	// 18
	virtual bool MaterialSetVertexShaderName( const char* Name ) = 0;	// 19
	virtual const char* MaterialGetVertexShaderName() = 0;				// 20
	virtual bool MaterialSetPixelShaderName( const char* Name ) = 0;	// 21
	virtual const char* MaterialGetPixelShaderName() = 0;				// 22
	virtual GlmUnsignedLong MaterialGetStageCount() = 0;					// 23
	virtual IEntMaterialStage* MaterialGetStage( GlmUnsignedLong Index ) = 0;	// 24
	virtual REntMaterial* MaterialClone() = 0;							// 25

	REntMaterial();
	REntMaterial( const REntMaterial& );
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	REntMaterial& operator=( const REntMaterial& );
	static void StaticClassInit();
	static RClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static REntMaterial* StaticNew();
private:
	GLM_DATA static RClass* sClass;
};

//
// A bone of a hierarchy (0xbc bytes): its frame relative to its parent, its box, its blend weight. The engine
// makes them too (a class of its own derived from this, for a character's satellites).
//
class GLM_API RGemBoneHierarchyNode : public REntNode
{
public:
	CRefPtr			mEntity;		// 0x34
	GlmUnsignedLong	mIndex;			// 0x38
	CGemRefString	mName;			// 0x3c
	VCoords3		mCoords;		// 0x40: in the parent's frame
	VBox3			mBox;			// 0x7c
	float			mBlend;			// 0xb8: 1

	RGemBoneHierarchyNode();
	RGemBoneHierarchyNode( const RGemBoneHierarchyNode& );
	virtual ~RGemBoneHierarchyNode();
	virtual RClass* GetClass();
	virtual bool NodeSetEntity( REntEntity* Entity );
	virtual REntEntity* NodeGetEntity();
	virtual bool NodeSetIndex( GlmUnsignedLong Index );
	virtual GlmUnsignedLong NodeGetIndex();
	virtual bool NodeSetName( const char* Name );
	virtual const char* NodeGetName();
	virtual bool NodeSetCoords( const VCoords3& Coords, bool InEntity );
	virtual VCoords3 NodeGetCoords( bool InEntity );
	virtual bool NodeSetBoundingBox( const VBox3& Box );
	virtual VBox3 NodeGetBoundingBox();
	virtual bool NodeSetBlend( float Blend );
	virtual float NodeGetBlend();
	virtual REntNode* NodeClone();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemBoneHierarchyNode& operator=( const RGemBoneHierarchyNode& );
	static void StaticClassInit();
	static RClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemBoneHierarchyNode* StaticNew();
private:
	GLM_DATA static RClass* sClass;
};

//
// A material of a model (0x38 bytes). Its settings are a record of 0xe4 bytes, the first of an array (the materials
// data reads one or more per material; everything uses the first). (Stock constructor 0x100a32c0, destructor
// 0x100a36b0.)
//
class GLM_API RGemMaterialsMat : public REntMaterial
{
public:
	// (Stock constructor 0x1009f4e0, copy constructor 0x1009f8d0, destructor 0x1009f240.)
	struct SRecord
	{
		GlmUnsignedLong		mFlags;				// 0x00
		unsigned short		mSrcBlend;			// 0x04: 1 when made
		unsigned short		mDstBlend;			// 0x06
		GlmUnsignedLong		mColors[5];			// 0x08: by EEntMaterialColor (0xffffffff, then 0xff000000)
		CGemRefString		mVertexShader;		// 0x1c
		CGemRefString		mPixelShader;		// 0x20
		CGemMaterialStage	mStages[8];			// 0x24

		SRecord();
		SRecord( const SRecord& Other );
		~SRecord();
		// (Inline in the stock code, RGemMaterialsMat::MaterialClone 0x100a33a0.)
		SRecord& operator=( const SRecord& Other )
		{
			mFlags = Other.mFlags;
			mSrcBlend = Other.mSrcBlend;
			mDstBlend = Other.mDstBlend;
			for( int i=0; i<5; i++ )
				mColors[i] = Other.mColors[i];
			mVertexShader = Other.mVertexShader;
			mPixelShader = Other.mPixelShader;
			for( int i=0; i<8; i++ )
				mStages[i] = Other.mStages[i];
			return *this;
		}
	};

	CRefPtr				mEntity;			// 0x14
	GlmUnsignedLong		mIndex;				// 0x18
	CGemRefString		mName;				// 0x1c
	GlmUnsignedLong		mRetailUnknown20;	// 0x20
	GlmUnsignedLong		mPriority;			// 0x24
	TDatArray<SRecord>	mRecords;			// 0x28: one

	RGemMaterialsMat();
	RGemMaterialsMat( const RGemMaterialsMat& );
	virtual ~RGemMaterialsMat();
	virtual RClass* GetClass();
	virtual bool MaterialSetEntity( REntEntity* Entity );
	virtual REntEntity* MaterialGetEntity();
	virtual bool MaterialSetIndex( GlmUnsignedLong Index );
	virtual GlmUnsignedLong MaterialGetIndex();
	virtual bool MaterialSetName( const char* Name );
	virtual const char* MaterialGetName();
	virtual bool MaterialSetFlags( GlmUnsignedLong Flags );
	virtual GlmUnsignedLong MaterialGetFlags();
	virtual bool MaterialSetPriority( unsigned char Priority );
	virtual unsigned char MaterialGetPriority();
	virtual bool MaterialSetBlend( EEntMaterialBlend Src, EEntMaterialBlend Dst );
	virtual EEntMaterialBlend MaterialGetSrcBlend();
	virtual EEntMaterialBlend MaterialGetDstBlend();
	virtual bool MaterialSetColor( EEntMaterialColor Which, GlmUnsignedLong Color );
	virtual GlmUnsignedLong MaterialGetColor( EEntMaterialColor Which );
	virtual bool MaterialSetVertexShaderName( const char* Name );
	virtual const char* MaterialGetVertexShaderName();
	virtual bool MaterialSetPixelShaderName( const char* Name );
	virtual const char* MaterialGetPixelShaderName();
	virtual GlmUnsignedLong MaterialGetStageCount();
	virtual IEntMaterialStage* MaterialGetStage( GlmUnsignedLong Index );
	virtual REntMaterial* MaterialClone();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemMaterialsMat& operator=( const RGemMaterialsMat& );
	static void StaticClassInit();
	static RClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemMaterialsMat* StaticNew();
private:
	GLM_DATA static RClass* sClass;
};

GLM_LAYOUT( sizeof(VBox3)==0x3c && sizeof(REntNode)==0x34 && sizeof(REntMaterial)==0x14 );
GLM_LAYOUT( sizeof(RGemBoneHierarchyNode)==0xbc && __builtin_offsetof(RGemBoneHierarchyNode,mName)==0x3c );
GLM_LAYOUT( __builtin_offsetof(RGemBoneHierarchyNode,mCoords)==0x40 && __builtin_offsetof(RGemBoneHierarchyNode,mBox)==0x7c );
GLM_LAYOUT( __builtin_offsetof(RGemBoneHierarchyNode,mBlend)==0xb8 );
GLM_LAYOUT( sizeof(CGemMaterialStage)==0x18 && __builtin_offsetof(CGemMaterialStage,mTexCoordAutoGen)==0x15 );
GLM_LAYOUT( __builtin_offsetof(RGemMaterialsMat::SRecord,mStages)==0x24 );
GLM_LAYOUT( sizeof(RGemMaterialsMat::SRecord)==0xe4 && sizeof(RGemMaterialsMat)==0x38 );
GLM_LAYOUT( __builtin_offsetof(RGemMaterialsMat,mPriority)==0x24 && __builtin_offsetof(RGemMaterialsMat,mRecords)==0x28 );

} // namespace GLM

#endif
