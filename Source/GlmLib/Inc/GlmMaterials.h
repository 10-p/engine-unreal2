/*=============================================================================
	GlmMaterials.h: the gem objects of a model's materials and colour frames
	(part 3 of the rewrite, the materials data and colour frames lie in its
	address range): RGemMaterials with its data (the materials, as
	RGemMaterialsMat objects, GlmGemNode.h), RGemColorFrames (its data is part 4's, GlmModel.h).
	Layouts from the stock constructors (0x100a02e0, 0x100a13c0) and the
	StaticNew functions (0x10098110, 0x10097860).
=============================================================================*/

#ifndef _INC_GLMMATERIALS
#define _INC_GLMMATERIALS

namespace GLM
{

// The materials of a model (0x90 bytes: nothing of its own; the materials are its data's).
class GLM_API RGemMaterials : public RGemObject
{
public:
	RGemMaterials();
	RGemMaterials( const RGemMaterials& );
	virtual ~RGemMaterials();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	RGemMaterials& operator=( const RGemMaterials& );
	virtual bool GemObjAttributeGet( unsigned long Attr );
	virtual WDialogClass* GemObjGetEditDialogClass( unsigned long Index );
	virtual unsigned long GemObjGetEditDialogClassCount();
	virtual const char* GemObjGetEditDialogName( unsigned long Index );
	virtual void GemObjInitAttributes();
	virtual RClass* GetClass();
	REntMaterial* MaterialsGetMat( unsigned long Index );
	unsigned long MaterialsGetMatCount();
	REntMaterial* MaterialsGetMatNamed( const char* Name );
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static RGemMaterials* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

// The materials (0x48 bytes): RGemMaterialsMat objects, owned (the destructor deletes them).
class GLM_API RGemMaterialsData : public RGemObjectData
{
public:
	TDatArray<CRefPtr>		mMaterials;		// 0x38

	RGemMaterialsData();
	RGemMaterialsData( const RGemMaterialsData& );
	virtual ~RGemMaterialsData();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	RGemMaterialsData& operator=( const RGemMaterialsData& );
	virtual bool GemObjDataLoad( IFileRead* File, unsigned long Version );
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectDataClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static RGemMaterialsData* StaticNew();
private:
	GLM_DATA static RGemObjectDataClass* sClass;
};

// Colours of the vertices by frame (0x90 bytes: nothing of its own).
class GLM_API RGemColorFrames : public RGemObject
{
public:
	RGemColorFrames();
	RGemColorFrames( const RGemColorFrames& );
	virtual ~RGemColorFrames();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	RGemColorFrames& operator=( const RGemColorFrames& );
	bool ColorFramesEval( REntEntity* Entity, CEntVertexEval& Eval, float Frame );
	virtual bool GemObjAttributeGet( unsigned long Attr );
	virtual bool GemObjAttributeSet( unsigned long Attr );
	virtual void GemObjInitAttributes();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static RGemColorFrames* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

// (RGemColorFramesData is part 4's, GlmModel.h; its functions in 100b0000-100c8000 are written here.)

GLM_LAYOUT( sizeof(RGemMaterials)==0x90 && sizeof(RGemMaterialsData)==0x48 );
GLM_LAYOUT( sizeof(RGemColorFrames)==0x90 );

} // namespace GLM

#endif
