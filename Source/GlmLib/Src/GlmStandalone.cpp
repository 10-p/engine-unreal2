/*=============================================================================
	GlmStandalone.cpp: functions of the stock GlmLib.dll that the parts of the
	rewrite left to the stock DLL (the hybrid build calls them by address) and
	that the standalone build (GLM_HYBRID=0) needs as its own. Written from
	the stock code; each function names the stock function it is.
	(<work folder>/analysis/glmlib/work/STANDALONE-STATE.md.)
=============================================================================*/

#include "GlmGemPrivate.h"

namespace GLM
{

/*-----------------------------------------------------------------------------
	RGemObjectDataUnknown: the data of an object of a class the library does
	not know (part 2's range; RGemObjectUnknown's data class).
-----------------------------------------------------------------------------*/

// (Stock 0x100ab870: the tree item, then an empty byte array.)
RGemObjectDataUnknown::RGemObjectDataUnknown()
{
}

// (Stock 0x100abc10: the byte array's destructor 0x10003a00, then the tree item's.)
RGemObjectDataUnknown::~RGemObjectDataUnknown()
{
}

// (Stock 0x100ac280.)
RClass* RGemObjectDataUnknown::GetClass()
{
	return StaticGetClass();
}

// The version the data had in the file. (Stock 0x100ab8c0.)
unsigned long RGemObjectDataUnknown::GemObjDataGetVersion()
{
	return mVersion;
}

// The whole data, kept as bytes. (Stock 0x100ab8d0: what FileRead answers is not looked at.)
bool RGemObjectDataUnknown::GemObjDataLoad( IFileRead* File, unsigned long Version )
{
	if( !File )
		return false;
	mVersion = Version;
	unsigned long Size = File->FileGetSize();
	if( mBytes.mCount!=Size || mBytes.mAlloc!=Size )
	{
		mBytes.mAlloc = Size;
		mBytes.mCount = Size;
		mBytes.ReallocateAs( 1 );
	}
	File->FileRead( mBytes.mData, mBytes.mCount );
	return true;
}

// (Stock 0x100ab930: the bytes as they were read.)
bool RGemObjectDataUnknown::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	if( !File )
		return false;
	File->FileWrite( mBytes.mData, mBytes.mCount );
	return true;
}

// (Stock 0x100abb30.)
RObject* RGemObjectDataUnknown::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemObjectDataUnknown) );
	if( !Memory )
		return 0;
	memset( Memory, 0, sizeof(RGemObjectDataUnknown) );
	return GlmConstruct<RGemObjectDataUnknown>( Memory );
}

// (Stock 0x100abb90; the class object is the stock's static 0x1029e1f4.)
GLM_VAR( RGemObjectDataClass*, GGemObjectDataUnknownClass, 0x1029e1f4 )
RGemObjectDataClass* RGemObjectDataUnknown::StaticGetClass()
{
	if( !GGemObjectDataUnknownClass() )
	{
		GGemObjectDataUnknownClass() = RGemObjectDataClass::StaticNew();
		GGemObjectDataUnknownClass()->ClassInit( "RGemObjectDataUnknown", RGemObjectData::StaticGetClass(), 0, StaticNew );
		GGemObjectDataUnknownClass()->AddInterface( RGemObjectData::StaticGetClass(), 0 );
	}
	return GGemObjectDataUnknownClass();
}

// Hook group "RGemObjectDataUnknown" (also selected by "RGemObjectData"): StaticGetClass registers our StaticNew,
// so with it on every unknown object's data is ours.
GLM_HOOK( 0x100abb90, RGemObjectDataUnknown::StaticGetClass )
GLM_HOOK_SYM( 0x100abb30, "?StaticNew@RGemObjectDataUnknown@GLM@@SAPAVRObject@2@XZ" )
GLM_HOOK_SYM( 0x100ab870, "??0RGemObjectDataUnknown@GLM@@QAE@XZ" )
GLM_HOOK_SYM( 0x100abc10, "??1RGemObjectDataUnknown@GLM@@UAE@XZ" )
GLM_HOOK_SYM( 0x100abbe0, "??_GRGemObjectDataUnknown@GLM@@UAEPAXI@Z" )
GLM_HOOK_SYM( 0x100ac280, "?GetClass@RGemObjectDataUnknown@GLM@@UAEPAVRClass@2@XZ" )
GLM_HOOK_SYM( 0x100ab8c0, "?GemObjDataGetVersion@RGemObjectDataUnknown@GLM@@UAEKXZ" )
GLM_HOOK_SYM( 0x100ab8d0, "?GemObjDataLoad@RGemObjectDataUnknown@GLM@@UAE_NPAVIFileRead@2@K@Z" )
GLM_HOOK_SYM( 0x100ab930, "?GemObjDataSave@RGemObjectDataUnknown@GLM@@UAE_NPAVIFileWrite@2@PAVIGemFixupTable@2@@Z" )

#if !GLM_HYBRID

/*-----------------------------------------------------------------------------
	Functions our code calls that the stock code has inline (reach.txt counts
	them as not reached) or that the hybrid build takes from the stock DLL's
	exports: in the standalone build they are ours. (Not hooked: the hybrid
	build keeps the stock's.)
-----------------------------------------------------------------------------*/

// A pointer to an object, with a link from the pool. (Stock 0x10071490.)
CRefPtr::CRefPtr( RObject* Object )
{
	mLink = StaticPoolAlloc();
	Set( Object );
}

// (Stock 0x100720f0.)
unsigned long RClass::StaticGetClassCount()
{
	return StaticGetClassList()->mCount;
}

// (Stock 0x10072100: no check of the index.)
RClass* RClass::StaticGetClassIndexed( unsigned long Index )
{
	return StaticGetClassList()->mData[Index];
}

// (Stock 0x10090a10: property objects are not made by class.)
REntPropertyObject* REntPropertyObject::StaticNew()
{
	return 0;
}

// The bases of the agents, blueprints, point frames: the object, then the base's table. (Stock 0x10093e30,
// 0x100976e0 (with the entity factory interface's table), 0x10093b90.)
RGemAgentBase::RGemAgentBase()
{
}
RGemBlueprintBase::RGemBlueprintBase()
{
}
RGemPointFramesBase::RGemPointFramesBase()
{
}
// (Their destructors are the object's: stock 0x10093e50, 0x10093670, 0x10093bb0.)
RGemAgentBase::~RGemAgentBase()
{
}
RGemBlueprintBase::~RGemBlueprintBase()
{
}
RGemPointFramesBase::~RGemPointFramesBase()
{
}

// (Stock 0x100a3120, 0x100a30c0, 0x100a30d0, 0x100a3100, 0x100a30e0.)
RClass* RGemAgentBase::GetClass()		{ return StaticGetClass(); }
RClass* RGemBlueprintBase::GetClass()	{ return StaticGetClass(); }
RClass* RGemModelBase::GetClass()		{ return StaticGetClass(); }
RClass* RGemPointFramesBase::GetClass()	{ return StaticGetClass(); }
RClass* RGemTrianglesBase::GetClass()	{ return StaticGetClass(); }

// The data of a bone hierarchy and of a ragdoll: the tree item, then their two arrays empty (count constructors
// with 0: stock 0x100a4060 with 0x100990b0/0x100a38e0, 0x100d65c0 with 0x100d5bc0/0x100d6010). The hybrid build
// keeps the stock constructors, as long as the data's GemObjDataSave is the stock's.
RGemBoneHierarchyData::RGemBoneHierarchyData()
{
}
RGemRagdollData::RGemRagdollData()
{
}

/*-----------------------------------------------------------------------------
	The editor's: what a game gets.
-----------------------------------------------------------------------------*/

// The editor writes a hierarchy's and a ragdoll's data back to the file (stock 0x100d23a0, 2,229 bytes, and
// 0x100d71a0, 2,084 bytes: the axes made quaternions again, normalised; reach.txt has them only through the
// classes' tables). A game never saves a .gem file: editor only, logged.
bool RGemBoneHierarchyData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	LOG_Warnf( (char*)"RGemBoneHierarchyData::GemObjDataSave: editor only, not in a game (stock 0x100d23a0)" );
	return false;
}
bool RGemRagdollData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	LOG_Warnf( (char*)"RGemRagdollData::GemObjDataSave: editor only, not in a game (stock 0x100d71a0)" );
	return false;
}

// The editor's dialog classes of these objects (stock 0x101026f0 (triangles), 0x100cf410 (hierarchy), 0x100d6980
// (ragdoll), cut in reach.txt): a game has no editor, so none, as RGemScripts' (GlmScripts.cpp).
WDialogClass* RGemTriangles::GemObjGetEditDialogClass( unsigned long Index )		{ return 0; }
WDialogClass* RGemBoneHierarchy::GemObjGetEditDialogClass( unsigned long Index )	{ return 0; }
WDialogClass* RGemRagdoll::GemObjGetEditDialogClass( unsigned long Index )		{ return 0; }

//
// The editor's image list of the workspace tree (as GlmGemObject.cpp declares it). The stock function (0x100a9c30)
// makes it at the first call, with Windows image lists of the editor's icons. A game has none; the one caller in
// the runtime, RGemObjectClass::GemObjClassGetImageListIndex (0x100a9cc0, the icon of a class in the editor's tree),
// looks for the class in the list's array at +0x18: here an empty array, so it finds none and answers 0.
//
class RGemImageList
{
public:
	static RGemImageList* StaticGetInstance();
};
RGemImageList* RGemImageList::StaticGetInstance()
{
	static unsigned long NoImageList[16] = { 0 };	// (an array at +0x18 with no elements)
	return (RGemImageList*)NoImageList;
}

/*-----------------------------------------------------------------------------
	The classes, registered at load.
-----------------------------------------------------------------------------*/

// (Declared in GlmFrames.cpp only: called by their linker names, static functions without arguments.)
extern "C" RGemObjectClass* GlmStandalonePointFramesClass() __asm__( "?StaticGetClass@RGemPointFrames@GLM@@SAPAVRGemObjectClass@2@XZ" );
extern "C" RGemObjectClass* GlmStandaloneQuantPointFramesClass() __asm__( "?StaticGetClass@RGemQuantPointFrames@GLM@@SAPAVRGemObjectClass@2@XZ" );

//
// Every class registers itself when the stock DLL loads: 460 static initialisers (stock 0x1026e004-0x1026e730) call
// the classes' StaticGetClass, which puts each on RClass's list, where the library finds them by name (a .gem
// file's object types, the scripts' abilities). Here the runtime's classes, in the stock order. Left out: the
// tool side's classes (windows, dialogs, menus, source control, the editor's image list), and the commands the
// initialisers register for the editor's classes (RGemFile, RGemFolder, RGemObject, RGemScripts, RGemRagdoll...:
// reached by nothing in the game, work/registered-callbacks.txt).
//
static struct FGlmStandaloneClasses
{
	FGlmStandaloneClasses()
	{
		RObject::StaticGetClass();						// 0x1026e034
		RClass::StaticGetClass();
		REntNode::StaticGetClass();						// 0x1026e150
		REntMaterial::StaticGetClass();
		REntAttachment::StaticGetClass();
		REntPropertyObject::StaticGetClass();
		REntEntity::StaticGetClass();
		RGemObjectDataUnknown::StaticGetClass();		// 0x1026e168
		RGemObjectUnknown::StaticGetClass();
		RGemObjectDataClass::StaticGetClass();
		RGemObjectClass::StaticGetClass();
		RGemTreeItem::StaticGetClass();
		RGemObjectData::StaticGetClass();
		RGemObject::StaticGetClass();
		RGemFile::StaticGetClass();						// 0x1026e188
		RGemFolder::StaticGetClass();
		RGemWorkspaceFolder::StaticGetClass();
		RGemAgentBase::StaticGetClass();
		RGemAgent::StaticGetClass();
		RGemAgentData::StaticGetClass();
		RGemColorFrames::StaticGetClass();				// 0x1026e1b8
		RGemColorFramesData::StaticGetClass();
		RGemEntityAttachment::StaticGetClass();
		RGemEntity::StaticGetClass();
		RGemBlueprint::StaticGetClass();
		RGemMaterials::StaticGetClass();				// 0x1026e298
		RGemMaterialsData::StaticGetClass();
		RGemModel::StaticGetClass();					// 0x1026e2a4
		RGemBoneHierarchy::StaticGetClass();
		RGemBoneHierarchyData::StaticGetClass();
		RGemBonePoints::StaticGetClass();
		RGemBonePointsData::StaticGetClass();
		RGemBoneFrames::StaticGetClass();
		RGemBoneFramesData::StaticGetClass();
		RGemNormalFrames::StaticGetClass();
		RGemNormalFramesData::StaticGetClass();
		RGemQuantNormalFrames::StaticGetClass();
		RGemQuantNormalFramesData::StaticGetClass();
		RGemBlueprintBase::StaticGetClass();			// 0x1026e2d8
		RGemModelBase::StaticGetClass();
		RGemTrianglesBase::StaticGetClass();
		RGemPointFramesBase::StaticGetClass();
		RGemNormalFramesBase::StaticGetClass();
		RGemScriptsBase::StaticGetClass();
		RGemBoneHierarchyNode::StaticGetClass();
		RGemMaterialsMat::StaticGetClass();
		RGemRagdoll::StaticGetClass();					// 0x1026e308
		RGemRagdollData::StaticGetClass();
		GlmStandalonePointFramesClass();				// 0x1026e328
		RGemPointFramesData::StaticGetClass();
		GlmStandaloneQuantPointFramesClass();
		RGemQuantPointFramesData::StaticGetClass();
		AClass::StaticGetClass();						// 0x1026e338
		AAbility::StaticGetClass();
		RGemScripts::StaticGetClass();					// 0x1026e370
		RGemScriptsData::StaticGetClass();
		RGemTexUVFrames::StaticGetClass();
		RGemTexUVFramesData::StaticGetClass();
		RGemTriPrims::StaticGetClass();
		RGemTriPrimsData::StaticGetClass();
		RGemTriLinks::StaticGetClass();
		RGemTriLinksData::StaticGetClass();
		RGemLodInfo::StaticGetClass();
		RGemLodInfoData::StaticGetClass();
		RGemTriangles::StaticGetClass();				// 0x1026e3cc
		RGemTrianglesData::StaticGetClass();
		RGemVertices::StaticGetClass();
		RGemVerticesData::StaticGetClass();
		RKarmaSetupProp::StaticGetClass();				// 0x1026e678
		RKarmaImpulseProp::StaticGetClass();
		RKarmaEntityState::StaticGetClass();
		AKarmaDriver::StaticGetClass();
		AKarmaImpulse::StaticGetClass();
		RGemLipsyncCurveData::StaticGetClass();
		RGemLipsyncCurve::StaticGetClass();
		AApplyLipsyncCurve::StaticGetClass();			// 0x1026e698
		AExecChildScript::StaticGetClass();
		RAbilHideEntityProp::StaticGetClass();
		AHideEntity::StaticGetClass();
		RSurfaceWalkerAttachment::StaticGetClass();
		ASurfaceWalkers::StaticGetClass();
		AMaterialColorTest::StaticGetClass();
		AMaterialAlphaFader::StaticGetClass();
		APlaySound::StaticGetClass();
		AApplyBoneFrames::StaticGetClass();				// 0x1026e6c4
		ANodeActivate::StaticGetClass();
		ABoneRotator::StaticGetClass();
		ABoneRotator2::StaticGetClass();
		ABoneTranslator::StaticGetClass();
		ABoneOscillatorTest::StaticGetClass();
		ABoneNoiseTest::StaticGetClass();
		ANodeScale::StaticGetClass();
		ANodeGravity::StaticGetClass();
		ANodeReach::StaticGetClass();
		ANodeLook::StaticGetClass();
		ANodeLook2::StaticGetClass();
		APointGravity::StaticGetClass();				// 0x1026e6f4
		APointShockwave::StaticGetClass();
		APointRippler::StaticGetClass();
		APointFlattener::StaticGetClass();
		APointPlumper::StaticGetClass();				// 0x1026e704
	}
} GGlmStandaloneClasses;

#endif

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
