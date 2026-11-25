/*=============================================================================
	GlmGemClasses.cpp: the class registrations of Golem's gem object and data
	classes that the stock DLL has in part 2's address range (10090000-
	100b0000): StaticGetClass, GetClass and StaticNew of the classes whose
	other functions are other parts' (models, frames, materials, blueprints,
	entity nodes...). Written from the stock GlmLib.dll; each names the stock
	function it is. The StaticNew functions make the object with the class's
	constructor (the stock DLL's export until its part writes it), so they
	need no more of the class than its size, given here as the stock has it.

	Not written: the registrations of classes nothing declares yet
	(RGemNormalFramesBase 0x100a21c0, RGemPointFrames 0x100a23a0,
	RGemQuantPointFrames 0x100a24a0, RGemNormalFrames 0x100a25a0,
	RGemQuantNormalFrames 0x100a26a0) and the tool side's (RVssDatabaseConcrete
	0x10090170, RGemImageList 0x100a9be0).
=============================================================================*/

#include "GlmGemPrivate.h"

namespace GLM
{

// The class object, made at the first call (every StaticGetClass of the library has this shape).
#define GEM_STATIC_GET_CLASS(Type,Class,Maker,Super,Init) \
	Type* Class::StaticGetClass() \
	{ \
		if( !sClass ) \
		{ \
			sClass = Maker::StaticNew(); \
			sClass->ClassInit( #Class, Super::StaticGetClass(), 0, (RObject* (*)())StaticNew ); \
			sClass->AddInterface( Super::StaticGetClass(), 0 ); \
			Init; \
		} \
		return sClass; \
	}

// An object of the class, in zeroed memory of the class's size, made by its constructor (called by its linker
// name: some of the generated declarations are abstract. Natively by C++: every class below is declared whole now,
// and MSVC's linker names mean nothing there; the size is the compiler's, Size the stock's.)
#if !U2_STOCK_ABI
#define GEM_STATIC_NEW(Class,Size) \
	Class* Class::StaticNew() \
	{ \
		void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(Class) ); \
		memset( Memory, 0, sizeof(Class) ); \
		return Memory ? ::new( Memory, GlmPlacement ) Class : 0; \
	}
#else
#define GEM_STATIC_NEW(Class,Size) \
	extern "C" char GemCtor_##Class __asm__( "??0" #Class "@GLM@@QAE@XZ" ); \
	Class* Class::StaticNew() \
	{ \
		void* Memory = MEM_GetAlloc()->MemMalloc( Size ); \
		memset( Memory, 0, Size ); \
		return Memory ? (Class*)((void* (__thiscall*)( void* ))&GemCtor_##Class)( Memory ) : 0; \
	}
#endif

/*-----------------------------------------------------------------------------
	StaticGetClass.
-----------------------------------------------------------------------------*/

// (Stock 0x100a1e40.)
GEM_STATIC_GET_CLASS( RClass, REntNode, RClass, RObject, (void)0 )
GLM_HOOK( 0x100a1e40, REntNode::StaticGetClass )

// (Stock 0x100a1e90.)
GEM_STATIC_GET_CLASS( RClass, REntMaterial, RClass, RObject, (void)0 )
GLM_HOOK( 0x100a1e90, REntMaterial::StaticGetClass )

// (Stock 0x100a1ee0.)
GEM_STATIC_GET_CLASS( RClass, REntAttachment, RClass, RObject, (void)0 )
GLM_HOOK( 0x100a1ee0, REntAttachment::StaticGetClass )

// (Stock 0x100a1f30.)
GEM_STATIC_GET_CLASS( RClass, REntPropertyObject, RClass, RObject, (void)0 )
GLM_HOOK( 0x100a1f30, REntPropertyObject::StaticGetClass )

// (Stock 0x100a1f80.)
GEM_STATIC_GET_CLASS( RClass, REntEntity, RClass, RObject, (void)0 )
GLM_HOOK( 0x100a1f80, REntEntity::StaticGetClass )

// (Stock 0x100a20d0.)
GEM_STATIC_GET_CLASS( RGemObjectClass, RGemBlueprintBase, RGemObjectClass, RGemObject, (void)0 )
GLM_HOOK( 0x100a20d0, RGemBlueprintBase::StaticGetClass )

// (Stock 0x100a2120.)
GEM_STATIC_GET_CLASS( RGemObjectClass, RGemModelBase, RGemObjectClass, RGemObject, (void)0 )
GLM_HOOK( 0x100a2120, RGemModelBase::StaticGetClass )

// (Stock 0x100a2170.)
GEM_STATIC_GET_CLASS( RGemObjectClass, RGemTrianglesBase, RGemObjectClass, RGemObject, (void)0 )
GLM_HOOK( 0x100a2170, RGemTrianglesBase::StaticGetClass )

// (RGemNormalFramesBase::StaticGetClass, stock 0x100a21c0: not declared, not written)

// (Stock 0x100a2210.)
GEM_STATIC_GET_CLASS( RGemObjectClass, RGemPointFramesBase, RGemObjectClass, RGemObject, (void)0 )
GLM_HOOK( 0x100a2210, RGemPointFramesBase::StaticGetClass )

// (Stock 0x100a2260.)
GEM_STATIC_GET_CLASS( RGemObjectClass, RGemScriptsBase, RGemObjectClass, RGemObject, (void)0 )
GLM_HOOK( 0x100a2260, RGemScriptsBase::StaticGetClass )

// (Stock 0x100a22b0.)
GEM_STATIC_GET_CLASS( RGemObjectClass, RGemAgentBase, RGemObjectClass, RGemObject, (void)0 )
GLM_HOOK( 0x100a22b0, RGemAgentBase::StaticGetClass )

// (Stock 0x100a2300.)
GEM_STATIC_GET_CLASS( RGemObjectClass, RGemBlueprint, RGemObjectClass, RGemBlueprintBase, StaticClassInit() )
GLM_HOOK( 0x100a2300, RGemBlueprint::StaticGetClass )

// (Stock 0x100a2350.)
GEM_STATIC_GET_CLASS( RGemObjectClass, RGemModel, RGemObjectClass, RGemModelBase, StaticClassInit() )
GLM_HOOK( 0x100a2350, RGemModel::StaticGetClass )

// (RGemPointFrames::StaticGetClass, stock 0x100a23a0: not declared, not written)

// (Stock 0x100a2450.)
GEM_STATIC_GET_CLASS( RGemObjectDataClass, RGemPointFramesData, RGemObjectDataClass, RGemObjectData, StaticClassInit() )
GLM_HOOK( 0x100a2450, RGemPointFramesData::StaticGetClass )

// (RGemQuantPointFrames::StaticGetClass, stock 0x100a24a0: not declared, not written)

// (Stock 0x100a2550.)
GEM_STATIC_GET_CLASS( RGemObjectDataClass, RGemQuantPointFramesData, RGemObjectDataClass, RGemObjectData, StaticClassInit() )
GLM_HOOK( 0x100a2550, RGemQuantPointFramesData::StaticGetClass )

// (RGemNormalFrames::StaticGetClass, stock 0x100a25a0: not declared, not written)

// (Stock 0x100a2650.)
GEM_STATIC_GET_CLASS( RGemObjectDataClass, RGemNormalFramesData, RGemObjectDataClass, RGemObjectData, StaticClassInit() )
GLM_HOOK( 0x100a2650, RGemNormalFramesData::StaticGetClass )

// (RGemQuantNormalFrames::StaticGetClass, stock 0x100a26a0: not declared, not written)

// (Stock 0x100a2750.)
GEM_STATIC_GET_CLASS( RGemObjectDataClass, RGemQuantNormalFramesData, RGemObjectDataClass, RGemObjectData, StaticClassInit() )
GLM_HOOK( 0x100a2750, RGemQuantNormalFramesData::StaticGetClass )

// (Stock 0x100a27a0.)
GEM_STATIC_GET_CLASS( RGemObjectClass, RGemColorFrames, RGemObjectClass, RGemObject, StaticClassInit() )
GLM_HOOK( 0x100a27a0, RGemColorFrames::StaticGetClass )

// (Stock 0x100a2850.)
GEM_STATIC_GET_CLASS( RGemObjectDataClass, RGemColorFramesData, RGemObjectDataClass, RGemObjectData, StaticClassInit() )
GLM_HOOK( 0x100a2850, RGemColorFramesData::StaticGetClass )

// (Stock 0x100a28a0.)
GEM_STATIC_GET_CLASS( RGemObjectClass, RGemTexUVFrames, RGemObjectClass, RGemObject, StaticClassInit() )
GLM_HOOK( 0x100a28a0, RGemTexUVFrames::StaticGetClass )

// (Stock 0x100a2950.)
GEM_STATIC_GET_CLASS( RGemObjectDataClass, RGemTexUVFramesData, RGemObjectDataClass, RGemObjectData, StaticClassInit() )
GLM_HOOK( 0x100a2950, RGemTexUVFramesData::StaticGetClass )

// (Stock 0x100a29a0.)
GEM_STATIC_GET_CLASS( RGemObjectClass, RGemVertices, RGemObjectClass, RGemObject, StaticClassInit() )
GLM_HOOK( 0x100a29a0, RGemVertices::StaticGetClass )

// (Stock 0x100a29f0.)
GEM_STATIC_GET_CLASS( RGemObjectDataClass, RGemVerticesData, RGemObjectDataClass, RGemObjectData, StaticClassInit() )
GLM_HOOK( 0x100a29f0, RGemVerticesData::StaticGetClass )

// (Stock 0x100a2a40.)
GEM_STATIC_GET_CLASS( RGemObjectClass, RGemTriangles, RGemObjectClass, RGemTrianglesBase, StaticClassInit() )
GLM_HOOK( 0x100a2a40, RGemTriangles::StaticGetClass )

// (Stock 0x100a2af0.)
GEM_STATIC_GET_CLASS( RGemObjectDataClass, RGemTrianglesData, RGemObjectDataClass, RGemObjectData, StaticClassInit() )
GLM_HOOK( 0x100a2af0, RGemTrianglesData::StaticGetClass )

// (Stock 0x100a2b40.)
GEM_STATIC_GET_CLASS( RClass, RGemBoneHierarchyNode, RClass, REntNode, (void)0 )
GLM_HOOK( 0x100a2b40, RGemBoneHierarchyNode::StaticGetClass )

// (Stock 0x100a2b90.)
GEM_STATIC_GET_CLASS( RGemObjectClass, RGemBoneHierarchy, RGemObjectClass, RGemObject, StaticClassInit() )
GLM_HOOK( 0x100a2b90, RGemBoneHierarchy::StaticGetClass )

// (Stock 0x100a2be0.)
GEM_STATIC_GET_CLASS( RGemObjectClass, RGemBonePoints, RGemObjectClass, RGemObject, StaticClassInit() )
GLM_HOOK( 0x100a2be0, RGemBonePoints::StaticGetClass )

// (Stock 0x100a2c90.)
GEM_STATIC_GET_CLASS( RGemObjectDataClass, RGemBonePointsData, RGemObjectDataClass, RGemObjectData, StaticClassInit() )
GLM_HOOK( 0x100a2c90, RGemBonePointsData::StaticGetClass )

// (Stock 0x100a2ce0.)
GEM_STATIC_GET_CLASS( RGemObjectClass, RGemBoneFrames, RGemObjectClass, RGemObject, StaticClassInit() )
GLM_HOOK( 0x100a2ce0, RGemBoneFrames::StaticGetClass )

// (Stock 0x100a2d90.)
GEM_STATIC_GET_CLASS( RGemObjectDataClass, RGemBoneFramesData, RGemObjectDataClass, RGemObjectData, StaticClassInit() )
GLM_HOOK( 0x100a2d90, RGemBoneFramesData::StaticGetClass )

// (Stock 0x100a2de0.)
GEM_STATIC_GET_CLASS( RGemObjectClass, RGemMaterials, RGemObjectClass, RGemObject, StaticClassInit() )
GLM_HOOK( 0x100a2de0, RGemMaterials::StaticGetClass )

// (Stock 0x100a2e30.)
GEM_STATIC_GET_CLASS( RGemObjectDataClass, RGemMaterialsData, RGemObjectDataClass, RGemObjectData, StaticClassInit() )
GLM_HOOK( 0x100a2e30, RGemMaterialsData::StaticGetClass )

// (Stock 0x100a3db0.)
GEM_STATIC_GET_CLASS( RClass, RGemMaterialsMat, RClass, REntMaterial, (void)0 )
GLM_HOOK( 0x100a3db0, RGemMaterialsMat::StaticGetClass )

// (Stock 0x100a4470.)
GEM_STATIC_GET_CLASS( RGemObjectDataClass, RGemBoneHierarchyData, RGemObjectDataClass, RGemObjectData, StaticClassInit() )
GLM_HOOK( 0x100a4470, RGemBoneHierarchyData::StaticGetClass )


/*-----------------------------------------------------------------------------
	GetClass (each the same code as its StaticGetClass).
-----------------------------------------------------------------------------*/

// (Stock 0x100a3020.)
RClass* REntPropertyObject::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a3020, "?GetClass@REntPropertyObject@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a3110.)
RClass* RGemScriptsBase::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a3110, "?GetClass@RGemScriptsBase@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a3130.)
RClass* RGemBlueprint::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a3130, "?GetClass@RGemBlueprint@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a3140.)
RClass* RGemModel::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a3140, "?GetClass@RGemModel@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a3160.)
RClass* RGemPointFramesData::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a3160, "?GetClass@RGemPointFramesData@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a3180.)
RClass* RGemQuantPointFramesData::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a3180, "?GetClass@RGemQuantPointFramesData@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a31a0.)
RClass* RGemNormalFramesData::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a31a0, "?GetClass@RGemNormalFramesData@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a31c0.)
RClass* RGemQuantNormalFramesData::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a31c0, "?GetClass@RGemQuantNormalFramesData@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a31d0.)
RClass* RGemColorFrames::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a31d0, "?GetClass@RGemColorFrames@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a31e0.)
RClass* RGemColorFramesData::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a31e0, "?GetClass@RGemColorFramesData@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a31f0.)
RClass* RGemTexUVFrames::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a31f0, "?GetClass@RGemTexUVFrames@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a3200.)
RClass* RGemTexUVFramesData::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a3200, "?GetClass@RGemTexUVFramesData@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a3210.)
RClass* RGemVertices::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a3210, "?GetClass@RGemVertices@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a3220.)
RClass* RGemVerticesData::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a3220, "?GetClass@RGemVerticesData@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a3230.)
RClass* RGemTriangles::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a3230, "?GetClass@RGemTriangles@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a3240.)
RClass* RGemTrianglesData::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a3240, "?GetClass@RGemTrianglesData@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a3250.)
RClass* RGemBoneHierarchyNode::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a3250, "?GetClass@RGemBoneHierarchyNode@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a3270.)
RClass* RGemBoneHierarchy::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a3270, "?GetClass@RGemBoneHierarchy@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a3280.)
RClass* RGemBonePoints::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a3280, "?GetClass@RGemBonePoints@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a3290.)
RClass* RGemBonePointsData::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a3290, "?GetClass@RGemBonePointsData@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a32a0.)
RClass* RGemBoneFrames::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a32a0, "?GetClass@RGemBoneFrames@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a32b0.)
RClass* RGemBoneFramesData::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a32b0, "?GetClass@RGemBoneFramesData@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a38a0.)
RClass* RGemMaterials::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a38a0, "?GetClass@RGemMaterials@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a38b0.)
RClass* RGemMaterialsData::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a38b0, "?GetClass@RGemMaterialsData@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a3e30.)
RClass* RGemMaterialsMat::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a3e30, "?GetClass@RGemMaterialsMat@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100a44c0.)
RClass* RGemBoneHierarchyData::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100a44c0, "?GetClass@RGemBoneHierarchyData@GLM@@UAEPAVRClass@2@XZ" )


/*-----------------------------------------------------------------------------
	StaticNew.
-----------------------------------------------------------------------------*/

// (Stock 0x100905d0: not made as such.)
REntNode* REntNode::StaticNew()
{
	return 0;
}
GLM_HOOK( 0x100905d0, REntNode::StaticNew )

// (Stock 0x100906b0: not made as such.)
REntMaterial* REntMaterial::StaticNew()
{
	return 0;
}
GLM_HOOK( 0x100906b0, REntMaterial::StaticNew )

// (Stock 0x10090860: not made as such.)
REntAttachment* REntAttachment::StaticNew()
{
	return 0;
}
GLM_HOOK( 0x10090860, REntAttachment::StaticNew )

// (Stock 0x10090bc0: not made as such.)
REntEntity* REntEntity::StaticNew()
{
	return 0;
}
GLM_HOOK( 0x10090bc0, REntEntity::StaticNew )

// (Stock 0x100935f0: not made as such.)
RGemBlueprintBase* RGemBlueprintBase::StaticNew()
{
	return 0;
}
GLM_HOOK( 0x100935f0, RGemBlueprintBase::StaticNew )

// (Stock 0x10093740: not made as such.)
RGemModelBase* RGemModelBase::StaticNew()
{
	return 0;
}
GLM_HOOK( 0x10093740, RGemModelBase::StaticNew )

// (Stock 0x10093890: not made as such.)
RGemTrianglesBase* RGemTrianglesBase::StaticNew()
{
	return 0;
}
GLM_HOOK( 0x10093890, RGemTrianglesBase::StaticNew )

// (Stock 0x10093b10: not made as such.)
RGemPointFramesBase* RGemPointFramesBase::StaticNew()
{
	return 0;
}
GLM_HOOK( 0x10093b10, RGemPointFramesBase::StaticNew )

// (Stock 0x10093c70: not made as such.)
RGemScriptsBase* RGemScriptsBase::StaticNew()
{
	return 0;
}
GLM_HOOK( 0x10093c70, RGemScriptsBase::StaticNew )

// (Stock 0x10093db0: not made as such.)
RGemAgentBase* RGemAgentBase::StaticNew()
{
	return 0;
}
GLM_HOOK( 0x10093db0, RGemAgentBase::StaticNew )

// (Stock 0x10097860, the constructor inline there.)
GEM_STATIC_NEW( RGemColorFrames, 0x90 )
GLM_HOOK( 0x10097860, RGemColorFrames::StaticNew )

// (Stock 0x100978d0, the constructor inline there.)
GEM_STATIC_NEW( RGemTexUVFrames, 0x90 )
GLM_HOOK( 0x100978d0, RGemTexUVFrames::StaticNew )

// (Stock 0x10097940, the constructor inline there.)
GEM_STATIC_NEW( RGemVertices, 0x90 )
GLM_HOOK( 0x10097940, RGemVertices::StaticNew )

// (Stock 0x100979b0, the constructor inline there.)
GEM_STATIC_NEW( RGemTriangles, 0x90 )
GLM_HOOK( 0x100979b0, RGemTriangles::StaticNew )

// (Stock 0x100980a0, the constructor inline there.)
GEM_STATIC_NEW( RGemBoneHierarchy, 0x90 )
GLM_HOOK( 0x100980a0, RGemBoneHierarchy::StaticNew )

// (Stock 0x10098110, the constructor inline there.)
GEM_STATIC_NEW( RGemMaterials, 0x90 )
GLM_HOOK( 0x10098110, RGemMaterials::StaticNew )

// (Stock 0x1009b940.)
GEM_STATIC_NEW( RGemBonePoints, 0x98 )
GLM_HOOK( 0x1009b940, RGemBonePoints::StaticNew )

// (Stock 0x1009b9a0.)
GEM_STATIC_NEW( RGemBoneFrames, 0x94 )
GLM_HOOK( 0x1009b9a0, RGemBoneFrames::StaticNew )

// (Stock 0x1009d420.)
GEM_STATIC_NEW( RGemVerticesData, 0x58 )
GLM_HOOK( 0x1009d420, RGemVerticesData::StaticNew )

// (Stock 0x1009f370.)
GEM_STATIC_NEW( RGemBoneHierarchyNode, 0xbc )
GLM_HOOK( 0x1009f370, RGemBoneHierarchyNode::StaticNew )

// (Stock 0x100a0730.)
GEM_STATIC_NEW( RGemBlueprint, 0xa8 )
GLM_HOOK( 0x100a0730, RGemBlueprint::StaticNew )

// (Stock 0x100a0790.)
GEM_STATIC_NEW( RGemModel, 0xc8 )
GLM_HOOK( 0x100a0790, RGemModel::StaticNew )

// (Stock 0x100a0890.)
GEM_STATIC_NEW( RGemMaterialsData, 0x48 )
GLM_HOOK( 0x100a0890, RGemMaterialsData::StaticNew )

// (Stock 0x100a23f0.)
GEM_STATIC_NEW( RGemPointFramesData, 0x48 )
GLM_HOOK( 0x100a23f0, RGemPointFramesData::StaticNew )

// (Stock 0x100a24f0.)
GEM_STATIC_NEW( RGemQuantPointFramesData, 0x48 )
GLM_HOOK( 0x100a24f0, RGemQuantPointFramesData::StaticNew )

// (Stock 0x100a25f0.)
GEM_STATIC_NEW( RGemNormalFramesData, 0x48 )
GLM_HOOK( 0x100a25f0, RGemNormalFramesData::StaticNew )

// (Stock 0x100a26f0.)
GEM_STATIC_NEW( RGemQuantNormalFramesData, 0x48 )
GLM_HOOK( 0x100a26f0, RGemQuantNormalFramesData::StaticNew )

// (Stock 0x100a27f0.)
GEM_STATIC_NEW( RGemColorFramesData, 0x48 )
GLM_HOOK( 0x100a27f0, RGemColorFramesData::StaticNew )

// (Stock 0x100a28f0.)
GEM_STATIC_NEW( RGemTexUVFramesData, 0x48 )
GLM_HOOK( 0x100a28f0, RGemTexUVFramesData::StaticNew )

// (Stock 0x100a2a90.)
GEM_STATIC_NEW( RGemTrianglesData, 0x48 )
GLM_HOOK( 0x100a2a90, RGemTrianglesData::StaticNew )

// (Stock 0x100a2c30.)
GEM_STATIC_NEW( RGemBonePointsData, 0xa8 )
GLM_HOOK( 0x100a2c30, RGemBonePointsData::StaticNew )

// (Stock 0x100a2d30.)
GEM_STATIC_NEW( RGemBoneFramesData, 0xb8 )
GLM_HOOK( 0x100a2d30, RGemBoneFramesData::StaticNew )

// (Stock 0x100a3d50.)
GEM_STATIC_NEW( RGemMaterialsMat, 0x38 )
GLM_HOOK( 0x100a3d50, RGemMaterialsMat::StaticNew )

// (Stock 0x100a4410.)
GEM_STATIC_NEW( RGemBoneHierarchyData, 0x58 )
GLM_HOOK( 0x100a4410, RGemBoneHierarchyData::StaticNew )


/*-----------------------------------------------------------------------------
	The deleting destructors of the classes above (the stock compiler's
	"vector deleting destructor": the class's destructor, then the memory;
	arrays of these objects are never deleted). The destructor is the class's
	own (the stock DLL's export until its part writes it).
-----------------------------------------------------------------------------*/

template<class T> class FGemDeleter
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

GLM_HOOK( 0x10090b60, FGemDeleter<REntPropertyObject>::Delete )
GLM_HOOK( 0x10094340, FGemDeleter<RGemColorFrames>::Delete )
GLM_HOOK( 0x100944b0, FGemDeleter<RGemTexUVFrames>::Delete )
GLM_HOOK( 0x10094620, FGemDeleter<RGemVertices>::Delete )
GLM_HOOK( 0x10094790, FGemDeleter<RGemTriangles>::Delete )
GLM_HOOK( 0x10094d50, FGemDeleter<RGemBoneHierarchy>::Delete )
GLM_HOOK( 0x10095290, FGemDeleter<RGemMaterials>::Delete )
GLM_HOOK( 0x10097800, FGemDeleter<RGemScriptsBase>::Delete )
GLM_HOOK( 0x1009a470, FGemDeleter<RGemBonePoints>::Delete )
GLM_HOOK( 0x1009a600, FGemDeleter<RGemBoneFrames>::Delete )
GLM_HOOK( 0x1009b600, FGemDeleter<RGemVerticesData>::Delete )
GLM_HOOK( 0x1009fdc0, FGemDeleter<RGemBlueprint>::Delete )
GLM_HOOK( 0x100a0280, FGemDeleter<RGemModel>::Delete )
GLM_HOOK( 0x100a0eb0, FGemDeleter<RGemPointFramesData>::Delete )
GLM_HOOK( 0x100a1040, FGemDeleter<RGemQuantPointFramesData>::Delete )
GLM_HOOK( 0x100a11d0, FGemDeleter<RGemNormalFramesData>::Delete )
GLM_HOOK( 0x100a1360, FGemDeleter<RGemQuantNormalFramesData>::Delete )
GLM_HOOK( 0x100a14f0, FGemDeleter<RGemColorFramesData>::Delete )
GLM_HOOK( 0x100a1680, FGemDeleter<RGemTexUVFramesData>::Delete )
GLM_HOOK( 0x100a1810, FGemDeleter<RGemTrianglesData>::Delete )
GLM_HOOK( 0x100a1ae0, FGemDeleter<RGemBonePointsData>::Delete )
GLM_HOOK( 0x100a1de0, FGemDeleter<RGemBoneFramesData>::Delete )
GLM_HOOK( 0x100a3840, FGemDeleter<RGemMaterialsMat>::Delete )
GLM_HOOK( 0x100a3f90, FGemDeleter<RGemMaterialsData>::Delete )
GLM_HOOK( 0x100a43b0, FGemDeleter<RGemBoneHierarchyData>::Delete )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
