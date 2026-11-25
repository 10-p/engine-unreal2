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
class IEntMaterialStage;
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
	virtual bool NodeSetIndex( unsigned long Index ) = 0;				// 6
	virtual unsigned long NodeGetIndex() = 0;							// 7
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
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	REntNode& operator=( const REntNode& );
	static void StaticClassInit();
	static RClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static REntNode* StaticNew();
private:
	GLM_DATA static RClass* sClass;
};

// A material of an entity (0x14 bytes: an object). The library's own material is RGemMaterialsMat.
class GLM_API REntMaterial : public RObject
{
public:
	virtual ~REntMaterial();											// 2
	virtual RClass* GetClass();											// 3
	virtual bool MaterialSetEntity( REntEntity* Entity ) = 0;			// 4
	virtual REntEntity* MaterialGetEntity() = 0;						// 5
	virtual bool MaterialSetIndex( unsigned long Index ) = 0;			// 6
	virtual unsigned long MaterialGetIndex() = 0;						// 7
	virtual bool MaterialSetName( const char* Name ) = 0;				// 8
	virtual const char* MaterialGetName() = 0;							// 9
	virtual bool MaterialSetFlags( unsigned long Flags ) = 0;			// 10
	virtual unsigned long MaterialGetFlags() = 0;						// 11
	virtual bool MaterialSetPriority( unsigned char Priority ) = 0;		// 12
	virtual unsigned char MaterialGetPriority() = 0;					// 13
	virtual bool MaterialSetBlend( EEntMaterialBlend Src, EEntMaterialBlend Dst ) = 0;	// 14
	virtual EEntMaterialBlend MaterialGetSrcBlend() = 0;				// 15
	virtual EEntMaterialBlend MaterialGetDstBlend() = 0;				// 16
	virtual bool MaterialSetColor( EEntMaterialColor Which, unsigned long Color ) = 0;	// 17
	virtual unsigned long MaterialGetColor( EEntMaterialColor Which ) = 0;	// 18
	virtual bool MaterialSetVertexShaderName( const char* Name ) = 0;	// 19
	virtual const char* MaterialGetVertexShaderName() = 0;				// 20
	virtual bool MaterialSetPixelShaderName( const char* Name ) = 0;	// 21
	virtual const char* MaterialGetPixelShaderName() = 0;				// 22
	virtual unsigned long MaterialGetStageCount() = 0;					// 23
	virtual IEntMaterialStage* MaterialGetStage( unsigned long Index ) = 0;	// 24
	virtual REntMaterial* MaterialClone() = 0;							// 25

	REntMaterial();
	REntMaterial( const REntMaterial& );
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	REntMaterial& operator=( const REntMaterial& );
	static void StaticClassInit();
	static RClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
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
	unsigned long	mIndex;			// 0x38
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
	virtual bool NodeSetIndex( unsigned long Index );
	virtual unsigned long NodeGetIndex();
	virtual bool NodeSetName( const char* Name );
	virtual const char* NodeGetName();
	virtual bool NodeSetCoords( const VCoords3& Coords, bool InEntity );
	virtual VCoords3 NodeGetCoords( bool InEntity );
	virtual bool NodeSetBoundingBox( const VBox3& Box );
	virtual VBox3 NodeGetBoundingBox();
	virtual bool NodeSetBlend( float Blend );
	virtual float NodeGetBlend();
	virtual REntNode* NodeClone();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	RGemBoneHierarchyNode& operator=( const RGemBoneHierarchyNode& );
	static void StaticClassInit();
	static RClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static RGemBoneHierarchyNode* StaticNew();
private:
	GLM_DATA static RClass* sClass;
};

//
// A material of a model (0x38 bytes). Its settings are a record of 0xe4 bytes, the first of an array (the record
// type is the materials data's: its constructor and destructor are not written yet, and with them this class's).
//
class GLM_API RGemMaterialsMat : public REntMaterial
{
public:
	struct SRecord
	{
		unsigned long	mFlags;				// 0x00
		unsigned short	mSrcBlend;			// 0x04
		unsigned short	mDstBlend;			// 0x06
		unsigned long	mColors[5];			// 0x08: by EEntMaterialColor
		CGemRefString	mVertexShader;		// 0x1c
		CGemRefString	mPixelShader;		// 0x20
		unsigned char	mStages[8][0x18];	// 0x24: IEntMaterialStage objects
	};

	CRefPtr				mEntity;			// 0x14
	unsigned long		mIndex;				// 0x18
	CGemRefString		mName;				// 0x1c
	unsigned long		mRetailUnknown20;	// 0x20
	unsigned long		mPriority;			// 0x24
	TDatArray<SRecord>	mRecords;			// 0x28: one

	RGemMaterialsMat();
	RGemMaterialsMat( const RGemMaterialsMat& );
	virtual ~RGemMaterialsMat();
	virtual RClass* GetClass();
	virtual bool MaterialSetEntity( REntEntity* Entity );
	virtual REntEntity* MaterialGetEntity();
	virtual bool MaterialSetIndex( unsigned long Index );
	virtual unsigned long MaterialGetIndex();
	virtual bool MaterialSetName( const char* Name );
	virtual const char* MaterialGetName();
	virtual bool MaterialSetFlags( unsigned long Flags );
	virtual unsigned long MaterialGetFlags();
	virtual bool MaterialSetPriority( unsigned char Priority );
	virtual unsigned char MaterialGetPriority();
	virtual bool MaterialSetBlend( EEntMaterialBlend Src, EEntMaterialBlend Dst );
	virtual EEntMaterialBlend MaterialGetSrcBlend();
	virtual EEntMaterialBlend MaterialGetDstBlend();
	virtual bool MaterialSetColor( EEntMaterialColor Which, unsigned long Color );
	virtual unsigned long MaterialGetColor( EEntMaterialColor Which );
	virtual bool MaterialSetVertexShaderName( const char* Name );
	virtual const char* MaterialGetVertexShaderName();
	virtual bool MaterialSetPixelShaderName( const char* Name );
	virtual const char* MaterialGetPixelShaderName();
	virtual unsigned long MaterialGetStageCount();
	virtual IEntMaterialStage* MaterialGetStage( unsigned long Index );
	virtual REntMaterial* MaterialClone();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	RGemMaterialsMat& operator=( const RGemMaterialsMat& );
	static void StaticClassInit();
	static RClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static RGemMaterialsMat* StaticNew();
private:
	GLM_DATA static RClass* sClass;
};

GLM_LAYOUT( sizeof(VBox3)==0x3c && sizeof(REntNode)==0x34 && sizeof(REntMaterial)==0x14 );
GLM_LAYOUT( sizeof(RGemBoneHierarchyNode)==0xbc && __builtin_offsetof(RGemBoneHierarchyNode,mName)==0x3c );
GLM_LAYOUT( __builtin_offsetof(RGemBoneHierarchyNode,mCoords)==0x40 && __builtin_offsetof(RGemBoneHierarchyNode,mBox)==0x7c );
GLM_LAYOUT( __builtin_offsetof(RGemBoneHierarchyNode,mBlend)==0xb8 );
GLM_LAYOUT( sizeof(RGemMaterialsMat::SRecord)==0xe4 && sizeof(RGemMaterialsMat)==0x38 );
GLM_LAYOUT( __builtin_offsetof(RGemMaterialsMat,mPriority)==0x24 && __builtin_offsetof(RGemMaterialsMat,mRecords)==0x28 );

} // namespace GLM

#endif
