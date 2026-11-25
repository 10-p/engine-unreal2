/*=============================================================================
	GlmNative.cpp: what the native build (no U2_STOCK_ABI: Linux, Android, the
	web) needs of Golem that the Windows DLL takes from the generated stubs
	(GlmToolStubs*.cpp: bound by MSVC linker pragmas, /alternatename, which
	only the DLL build has; the native build leaves them out):

	- the storage of the classes' class objects (sClass: zero, made at the
	  first StaticGetClass) that no source of a part defines;
	- the classes' operator delete (the allocator's MemFree, as every stock
	  one: e.g. 0x10162810 AApplyBoneFrames);
	- StaticNew of the classes the game never makes (their registrations
	  name them): the stock functions are not written, so these log and make
	  nothing, as the DLL's stubs make nothing.

	(RGemPointFrames, RGemQuantPointFrames: GlmFrames.cpp, where they are
	declared; RGemImageList::sInstance: GlmGemTree.cpp.) A part that writes
	one of these for real takes it out of here: the link says so.
=============================================================================*/

#include "GlmLib.h"
#include "GlmGemPrivate.h"

#if !U2_STOCK_ABI && !GLM_HYBRID

// (A stock function not written: said once in the log, as the DLL's stubs say it.)
#define GLM_NATIVE_NOT_PORTED(what) \
	do { static bool Said = false; if( !Said ) LOG_Logf( (char*)"!!NOT PORTED: %s", what ); Said = true; } while( 0 )

namespace GLM
{

/*-----------------------------------------------------------------------------
	Class objects.
-----------------------------------------------------------------------------*/

AClass* AAbility::sClass = 0;
AClass* AApplyBoneFrames::sClass = 0;
AClass* AApplyLipsyncCurve::sClass = 0;
AClass* ABoneNoiseTest::sClass = 0;
AClass* ABoneOscillatorTest::sClass = 0;
AClass* ABoneRotator2::sClass = 0;
AClass* ABoneRotator::sClass = 0;
AClass* ABoneTranslator::sClass = 0;
RClass* AClass::sClass = 0;
AClass* AExecChildScript::sClass = 0;
AClass* AHideEntity::sClass = 0;
AClass* AKarmaDriver::sClass = 0;
AClass* AKarmaImpulse::sClass = 0;
AClass* AMaterialAlphaFader::sClass = 0;
AClass* AMaterialColorTest::sClass = 0;
AClass* ANodeActivate::sClass = 0;
AClass* ANodeGravity::sClass = 0;
AClass* ANodeLook2::sClass = 0;
AClass* ANodeLook::sClass = 0;
AClass* ANodeReach::sClass = 0;
AClass* ANodeScale::sClass = 0;
AClass* APlaySound::sClass = 0;
AClass* APointFlattener::sClass = 0;
AClass* APointGravity::sClass = 0;
AClass* APointPlumper::sClass = 0;
AClass* APointRippler::sClass = 0;
AClass* APointShockwave::sClass = 0;
AClass* ASurfaceWalkers::sClass = 0;
RClass* RAbilHideEntityProp::sClass = 0;
RClass* RClass::sClass = 0;
RClass* REntAttachment::sClass = 0;
RClass* REntEntity::sClass = 0;
RClass* REntMaterial::sClass = 0;
RClass* REntNode::sClass = 0;
RClass* REntPropertyObject::sClass = 0;
RGemObjectClass* RGemAgentBase::sClass = 0;
RGemObjectDataClass* RGemAgentData::sClass = 0;
RGemObjectClass* RGemAgent::sClass = 0;
RGemObjectClass* RGemBlueprintBase::sClass = 0;
RGemObjectClass* RGemBlueprint::sClass = 0;
RGemObjectDataClass* RGemBoneFramesData::sClass = 0;
RGemObjectClass* RGemBoneFrames::sClass = 0;
RGemObjectDataClass* RGemBoneHierarchyData::sClass = 0;
RClass* RGemBoneHierarchyNode::sClass = 0;
RGemObjectClass* RGemBoneHierarchy::sClass = 0;
RGemObjectDataClass* RGemBonePointsData::sClass = 0;
RGemObjectClass* RGemBonePoints::sClass = 0;
RGemObjectDataClass* RGemColorFramesData::sClass = 0;
RGemObjectClass* RGemColorFrames::sClass = 0;
RClass* RGemFile::sClass = 0;
RClass* RGemFolder::sClass = 0;
RGemObjectDataClass* RGemLipsyncCurveData::sClass = 0;
RGemObjectClass* RGemLipsyncCurve::sClass = 0;
RGemObjectDataClass* RGemLodInfoData::sClass = 0;
RGemObjectClass* RGemLodInfo::sClass = 0;
RGemObjectDataClass* RGemMaterialsData::sClass = 0;
RClass* RGemMaterialsMat::sClass = 0;
RGemObjectClass* RGemMaterials::sClass = 0;
RGemObjectClass* RGemModelBase::sClass = 0;
RGemObjectClass* RGemModel::sClass = 0;
RGemObjectClass* RGemNormalFramesBase::sClass = 0;
RGemObjectDataClass* RGemNormalFramesData::sClass = 0;
RGemObjectClass* RGemNormalFrames::sClass = 0;
RClass* RGemObjectClass::sClass = 0;
RClass* RGemObjectDataClass::sClass = 0;
RGemObjectDataClass* RGemObjectData::sClass = 0;
RGemObjectClass* RGemObject::sClass = 0;
RGemObjectClass* RGemPointFramesBase::sClass = 0;
RGemObjectDataClass* RGemPointFramesData::sClass = 0;
RGemObjectDataClass* RGemQuantNormalFramesData::sClass = 0;
RGemObjectClass* RGemQuantNormalFrames::sClass = 0;
RGemObjectDataClass* RGemQuantPointFramesData::sClass = 0;
RGemObjectDataClass* RGemRagdollData::sClass = 0;
RGemObjectClass* RGemRagdoll::sClass = 0;
RGemObjectClass* RGemScriptsBase::sClass = 0;
RGemObjectDataClass* RGemScriptsData::sClass = 0;
RGemObjectClass* RGemScripts::sClass = 0;
RGemObjectDataClass* RGemTexUVFramesData::sClass = 0;
RGemObjectClass* RGemTexUVFrames::sClass = 0;
RClass* RGemTreeItem::sClass = 0;
RGemObjectClass* RGemTrianglesBase::sClass = 0;
RGemObjectDataClass* RGemTrianglesData::sClass = 0;
RGemObjectClass* RGemTriangles::sClass = 0;
RGemObjectDataClass* RGemTriLinksData::sClass = 0;
RGemObjectClass* RGemTriLinks::sClass = 0;
RGemObjectDataClass* RGemTriPrimsData::sClass = 0;
RGemObjectClass* RGemTriPrims::sClass = 0;
RGemObjectDataClass* RGemVerticesData::sClass = 0;
RGemObjectClass* RGemVertices::sClass = 0;
RClass* RGemWorkspaceFolder::sClass = 0;
RClass* RKarmaImpulseProp::sClass = 0;
RClass* RKarmaSetupProp::sClass = 0;
RClass* RObject::sClass = 0;

/*-----------------------------------------------------------------------------
	The classes' allocators: operator delete.
-----------------------------------------------------------------------------*/

void AApplyBoneFrames::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void AApplyLipsyncCurve::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void ABoneNoiseTest::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void ABoneOscillatorTest::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void ABoneRotator2::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void ABoneRotator::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void ABoneTranslator::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void AExecChildScript::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void AHideEntity::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void AKarmaDriver::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void AKarmaImpulse::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void AMaterialAlphaFader::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void ANodeActivate::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void ANodeLook2::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void ANodeLook::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void ANodeReach::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void ANodeScale::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void APlaySound::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void APointFlattener::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void APointGravity::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void APointPlumper::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void APointRippler::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void APointShockwave::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void ASurfaceWalkers::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RAbilHideEntityProp::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void REntAttachment::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void REntEntity::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void REntMaterial::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void REntNode::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void REntPropertyObject::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemAgentBase::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemAgentData::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemAgent::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemBlueprintBase::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemBlueprint::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemBoneFramesData::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemBoneFrames::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemBoneHierarchyData::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemBoneHierarchy::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemBonePointsData::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemBonePoints::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemColorFramesData::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemColorFrames::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemLipsyncCurveData::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemLodInfoData::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemLodInfo::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemMaterialsData::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemMaterials::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemModelBase::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemModel::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemNormalFramesData::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemPointFramesBase::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemPointFramesData::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemQuantNormalFramesData::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemQuantPointFramesData::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemRagdollData::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemRagdoll::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemScriptsBase::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemTexUVFramesData::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemTexUVFrames::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemTrianglesBase::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemTrianglesData::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemTriangles::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemTriLinksData::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemTriLinks::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemTriPrimsData::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemTriPrims::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemVerticesData::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
void RGemVertices::operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }

/*-----------------------------------------------------------------------------
	Classes the game never makes (registered all the same).
-----------------------------------------------------------------------------*/

// (Stock 0x1015f350, 0x10166240, 0x100939d0, 0x1009b450, 0x1009b4b0: not written, not reached by the game.)
AMaterialColorTest* AMaterialColorTest::StaticNew()				{ GLM_NATIVE_NOT_PORTED( "AMaterialColorTest::StaticNew" ); return 0; }
ANodeGravity* ANodeGravity::StaticNew()							{ GLM_NATIVE_NOT_PORTED( "ANodeGravity::StaticNew" ); return 0; }
RGemNormalFramesBase* RGemNormalFramesBase::StaticNew()			{ return 0; }	// (the stock's too: a base class)
RGemNormalFrames* RGemNormalFrames::StaticNew()					{ GLM_NATIVE_NOT_PORTED( "RGemNormalFrames::StaticNew" ); return 0; }
RGemQuantNormalFrames* RGemQuantNormalFrames::StaticNew()		{ GLM_NATIVE_NOT_PORTED( "RGemQuantNormalFrames::StaticNew" ); return 0; }

/*-----------------------------------------------------------------------------
	For the engine, whose view of the library's classes (Engine/Inc/Retail/
	GlmLib.h) does not declare these members: where the stock engine read
	them at Visual C++'s offsets (+0x90, +0x6c).
-----------------------------------------------------------------------------*/

// A blueprint as the maker of its entities.
void* GemBlueprintGetFactory( RGemBlueprintBase* Blueprint )	{ return static_cast<IEntEntityFactory*>( Blueprint ); }
// A model's own attributes.
void* GemModelGetAttributes( RGemModel* Model )					{ return Model->mAttributes; }

} // namespace GLM

#endif

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
