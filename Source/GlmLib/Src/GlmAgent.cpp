/*=============================================================================
	GlmAgent.cpp: Golem's agents (part 3 of the rewrite): the gem object
	RGemAgent and its data (the GAL text), and the making of an entity's
	agent. Written from the stock GlmLib.dll; each function names the stock
	function it is.

	Not written yet (the stock DLL's in the hybrid build, called by address;
	in the final build they are logged as not ported): the GAL compiler (stock
	0x100bb2c0 and what it calls, FEAST client code), the rule tree's
	constructor and destructor (0x100bb100, 0x100bb190), the agent object
	(IEntAgent: constructor 0x100b9c30, set-up 0x100b9580, its slots, channels,
	inputs and actions), the grammar's set-up 0x100adb70.
=============================================================================*/

#include "GlmEntityPrivate.h"

namespace GLM
{

GLM_HOOK( 0x100b8d30, GlmCast<RGemAgentData> )
GLM_HOOK( 0x100bba00, GlmCast<RGemAgent> )

// The deleting destructor of a class (the stock compiler's "vector deleting destructor": arrays of these
// objects are never deleted).
template<class T> class FAgentDeleter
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

/*-----------------------------------------------------------------------------
	RGemAgentData.
-----------------------------------------------------------------------------*/

// (Stock 0x100b7ab0.)
RGemObjectDataClass* RGemAgentData::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RGemObjectDataClass::StaticNew();
		sClass->ClassInit( "RGemAgentData", RGemObjectData::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemObjectData::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x100b7ab0, RGemAgentData::StaticGetClass )

// (Stock 0x100b8dc0.)
RClass* RGemAgentData::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100b8dc0, "?GetClass@RGemAgentData@GLM@@UAEPAVRClass@2@XZ" )

// Version 1, kept when not used (not flushable). (Stock 0x100b03e0.)
void RGemAgentData::StaticClassInit()
{
	StaticGetClass()->mVersion = 1;
	StaticGetClass()->mFlushable = false;
}
GLM_HOOK( 0x100b03e0, RGemAgentData::StaticClassInit )

// (Stock 0x100b1760: zeroed memory, the constructor.)
RGemAgentData* RGemAgentData::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemAgentData) );
	memset( Memory, 0, sizeof(RGemAgentData) );
	return Memory ? GlmConstruct<RGemAgentData>( Memory ) : 0;
}
GLM_HOOK( 0x100b1760, RGemAgentData::StaticNew )

// (Stock 0x100b1360.)
RGemAgentData::RGemAgentData()
{
}
GLM_HOOK_SYM( 0x100b1360, "??0RGemAgentData@GLM@@QAE@XZ" )

// (Stock 0x100b13b0.)
RGemAgentData::~RGemAgentData()
{
}
GLM_HOOK_SYM( 0x100b13b0, "??1RGemAgentData@GLM@@UAE@XZ" )
GLM_HOOK( 0x100b1430, FAgentDeleter<RGemAgentData>::Delete )

// The text (TextLength characters), then compiled into the agent's rule tree. (Stock 0x100bba30.)
bool RGemAgentData::GemObjDataLoad( IFileRead* File, unsigned long Version )
{
	if( !File || Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GlmCast<RGemObject>( mParent )->mAttributes;
	unsigned long Length = Attrs->AttrGetInt( Attrs->AttrFind( "TextLength", 0 ), 0 );
	if( !Length )
		return true;
	mText.SetCountExact( Length+1 );		// (stock 0x1006df00)
	File->FileRead( mText.mData, Length );
	mText.mData[Length] = 0;
	RGemObject* Object = GlmCast<RGemObject>( mParent );
	char* Text = mText.mData;
	const char* Name = Object->GemItemGetName();
	RGemAgent* Agent = GlmCast<RGemAgent>( mParent );
#if GLM_HYBRID
	bool Compiled = GLM_STOCK_FN( bool (__thiscall*)( void*, char*, const char* ), 0x100bb2c0 )( Agent->mRetailUnknown90, Text, Name );
#else
	GLM_NOT_PORTED( "the GAL compiler (stock 0x100bb2c0)" );
	bool Compiled = false;
#endif
	if( !Compiled )
		LOG_Logf( (char*)"RGemAgent::GemObjDataLoad: Unable to process GAL text" );
	return true;
}
GLM_HOOK_SYM( 0x100bba30, "?GemObjDataLoad@RGemAgentData@GLM@@UAE_NPAVIFileRead@2@K@Z" )

// (Stock 0x100b91e0.)
bool RGemAgentData::GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups )
{
	if( !File )
		return false;
	IGemAttrTable* Attrs = GlmCast<RGemObject>( mParent )->mAttributes;
	unsigned long Length = Attrs->AttrGetInt( Attrs->AttrFind( "TextLength", 0 ), 0 );
	if( Length )
		File->FileWrite( mText.mData, Length );
	return true;
}
GLM_HOOK_SYM( 0x100b91e0, "?GemObjDataSave@RGemAgentData@GLM@@UAE_NPAVIFileWrite@2@PAVIGemFixupTable@2@@Z" )

/*-----------------------------------------------------------------------------
	RGemAgent.
-----------------------------------------------------------------------------*/

// (Stock 0x100bb9b0.)
RGemObjectClass* RGemAgent::StaticGetClass()
{
	if( !sClass )
	{
		sClass = RGemObjectClass::StaticNew();
		sClass->ClassInit( "RGemAgent", RGemAgentBase::StaticGetClass(), 0, (RObject* (*)())StaticNew );
		sClass->AddInterface( RGemAgentBase::StaticGetClass(), 0 );
		StaticClassInit();
	}
	return sClass;
}
GLM_HOOK( 0x100bb9b0, RGemAgent::StaticGetClass )

// (Stock 0x100bba20.)
RClass* RGemAgent::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100bba20, "?GetClass@RGemAgent@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100b80f0: the type, data class, texts and image; then the GAL grammar is set up.)
void RGemAgent::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemAgent";
	StaticGetClass()->mDataClass = RGemAgentData::StaticGetClass();
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x88;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Entity Script Agent";
	StaticGetClass()->mDescription = "These objects contain a rule tree used to determine a set of entity\nscript processes to use based on a small set of input values.\nThe agent acts as an intermediary between a client application\nand an entity's script processes, translating only a few pieces of\ninput data into choices within a potentially large set of usable\nentity scripts.\n";
#if GLM_HYBRID
	GLM_STOCK_FN( void (__cdecl*)(), 0x100adb70 )();
#else
	GLM_NOT_PORTED( "the GAL grammar's set-up (stock 0x100adb70)" );
#endif
}
GLM_HOOK( 0x100b80f0, RGemAgent::StaticClassInit )

// (Stock 0x100bb950: zeroed memory, the constructor.)
RGemAgent* RGemAgent::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemAgent) );
	memset( Memory, 0, sizeof(RGemAgent) );
	return Memory ? GlmConstruct<RGemAgent>( Memory ) : 0;
}
GLM_HOOK( 0x100bb950, RGemAgent::StaticNew )

// (Stock 0x100bb7b0: the rule tree made empty.)
RGemAgent::RGemAgent()
{
#if GLM_HYBRID
	GLM_STOCK_FN( void* (__thiscall*)( void* ), 0x100bb100 )( mRetailUnknown90 );
#else
	GLM_NOT_PORTED( "the agent's rule tree (stock 0x100bb100)" );
#endif
}
GLM_HOOK_SYM( 0x100bb7b0, "??0RGemAgent@GLM@@QAE@XZ" )

// (Stock 0x100bb800.)
RGemAgent::~RGemAgent()
{
#if GLM_HYBRID
	GLM_STOCK_FN( void (__thiscall*)( void* ), 0x100bb190 )( mRetailUnknown90 );
#else
	GLM_NOT_PORTED( "the agent's rule tree (stock 0x100bb190)" );
#endif
}
GLM_HOOK_SYM( 0x100bb800, "??1RGemAgent@GLM@@UAE@XZ" )
GLM_HOOK( 0x100bb8e0, FAgentDeleter<RGemAgent>::Delete )

//
// An agent for an entity, with the channels its script groups name (Channels), when the rule tree has actions.
// (Stock 0x100bb480.)
//
IEntAgent* RGemAgent::GemAgentCreateEntAgent( REntEntity* Entity, TDatArray<CGemRefString>& Channels )
{
	GemObjGetData( false );
	if( !*(unsigned long*)(mRetailUnknown90 + 0x24) )		// (the rule tree's actions)
		return 0;
#if GLM_HYBRID
	void* Memory = MEM_GetAlloc()->MemMalloc( 0xa0 );
	IEntAgent* Agent = Memory ? GLM_STOCK_FN( IEntAgent* (__thiscall*)( void* ), 0x100b9c30 )( Memory ) : 0;
	*(TDatArray<CGemRefString>*)((char*)Agent + 0x40) = Channels;	// (stock 0x10089dc0)
	if( !GLM_STOCK_FN( bool (__thiscall*)( IEntAgent*, void*, REntEntity* ), 0x100b9580 )( Agent, mRetailUnknown90, Entity ) )
	{
		Agent->AgentDestroy();
		return 0;
	}
	return Agent;
#else
	GLM_NOT_PORTED( "the agent object (stock 0x100b9c30, 0x100b9580)" );
	return 0;
#endif
}
GLM_HOOK_SYM( 0x100bb480, "?GemAgentCreateEntAgent@RGemAgent@GLM@@UAEPAVIEntAgent@2@PAVREntEntity@2@AAV?$TDatArray@VCGemRefString@GLM@@@2@@Z" )

/*-----------------------------------------------------------------------------
	The agent objects' slots written so far (GlmAgent.h's views).
-----------------------------------------------------------------------------*/

// (Stock 0x100b9d10.)
REntEntity* CEntAgentView::AgentGetEntity()
{
	return mEntity;
}
GLM_HOOK( 0x100b9d10, CEntAgentView::AgentGetEntity )

// (Stock 0x100b9d20.)
RGemAgent* CEntAgentView::AgentGetAgent()
{
	return mGemAgent;
}
GLM_HOOK( 0x100b9d20, CEntAgentView::AgentGetAgent )

// (Stock 0x100b9d30.)
unsigned long CEntAgentView::AgentGetChannelCount()
{
	return mChannels.mCount;
}
GLM_HOOK( 0x100b9d30, CEntAgentView::AgentGetChannelCount )

// (Stock 0x100b9d40.)
CEntAgentChannelView* CEntAgentView::AgentGetChannel( unsigned long Index )
{
	if( Index>=mChannels.mCount )
		return 0;
	return &mChannels[Index];
}
GLM_HOOK( 0x100b9d40, CEntAgentView::AgentGetChannel )

// (Stock 0x100b9d60.)
unsigned long CEntAgentView::AgentGetInputCount()
{
	return mInputs.mCount;
}
GLM_HOOK( 0x100b9d60, CEntAgentView::AgentGetInputCount )

// (Stock 0x100b9d70.)
CEntAgentInputView* CEntAgentView::AgentGetInput( unsigned long Index )
{
	if( Index>=mInputs.mCount )
		return 0;
	return &mInputs[Index];
}
GLM_HOOK( 0x100b9d70, CEntAgentView::AgentGetInput )

// The rule tree's actions. (Stock 0x100b9d90.)
unsigned long CEntAgentView::AgentGetActionCount()
{
	return mTree ? mTree->mActions.mCount : 0;
}
GLM_HOOK( 0x100b9d90, CEntAgentView::AgentGetActionCount )

// (Stock 0x100b9da0.)
CEntAgentActionView* CEntAgentView::AgentGetAction( unsigned long Index )
{
	if( !mTree || Index>=mTree->mActions.mCount )
		return 0;
	return &mTree->mActions[Index];
}
GLM_HOOK( 0x100b9da0, CEntAgentView::AgentGetAction )

// (Stock 0x100b7230.)
unsigned long CEntAgentChannelView::ChannelGetIndex()
{
	return mIndex;
}
GLM_HOOK( 0x100b7230, CEntAgentChannelView::ChannelGetIndex )

// (Stock 0x100b72f0.)
const char* CEntAgentChannelView::ChannelGetName()
{
	return *mName;
}
GLM_HOOK( 0x100b72f0, CEntAgentChannelView::ChannelGetName )

// (Stock 0x100b7320.)
const char* CEntAgentChannelView::ChannelGetScriptName()
{
	return *mScriptName;
}
GLM_HOOK( 0x100b7320, CEntAgentChannelView::ChannelGetScriptName )

// (Stock 0x100b7240.)
float CEntAgentChannelView::ChannelGetScriptRate()
{
	return mRate;
}
GLM_HOOK( 0x100b7240, CEntAgentChannelView::ChannelGetScriptRate )

// (Stock 0x100b7250.)
float CEntAgentChannelView::ChannelGetScriptBlendTime()
{
	return mBlendTime;
}
GLM_HOOK( 0x100b7250, CEntAgentChannelView::ChannelGetScriptBlendTime )

// (Stock 0x100b7260.)
unsigned long CEntAgentChannelView::ChannelGetFlags()
{
	return mFlags;
}
GLM_HOOK( 0x100b7260, CEntAgentChannelView::ChannelGetFlags )

// (Stock 0x100b7270.)
IEntAgentChannel* CEntAgentChannelView::ChannelGetSyncChannel()
{
	return mSyncChannel;
}
GLM_HOOK( 0x100b7270, CEntAgentChannelView::ChannelGetSyncChannel )

// (Stock 0x100b7280.)
float CEntAgentChannelView::ChannelGetStartFraction()
{
	return mStartFraction;
}
GLM_HOOK( 0x100b7280, CEntAgentChannelView::ChannelGetStartFraction )

// (Stock 0x100b72c0.)
unsigned long CEntAgentChannelView::ChannelGetNotifyCount()
{
	return mNotifies.mCount;
}
GLM_HOOK( 0x100b72c0, CEntAgentChannelView::ChannelGetNotifyCount )

// (Stock 0x100b72d0: 0 past the end.)
float CEntAgentChannelView::ChannelGetNotifyTime( unsigned long Index )
{
	if( Index>=mNotifies.mCount )
		return 0.f;
	return mNotifies[Index].mTime;
}
GLM_HOOK( 0x100b72d0, CEntAgentChannelView::ChannelGetNotifyTime )

// (Stock 0x100b7350.)
const char* CEntAgentChannelView::ChannelGetNotifyText( unsigned long Index )
{
	if( Index>=mNotifies.mCount )
		return 0;
	return *mNotifies[Index].mText;
}
GLM_HOOK( 0x100b7350, CEntAgentChannelView::ChannelGetNotifyText )

// (Stock 0x100b7290.)
float CEntAgentChannelView::ChannelGetBoundTime()
{
	return mBoundTime;
}
GLM_HOOK( 0x100b7290, CEntAgentChannelView::ChannelGetBoundTime )

// (Stock 0x100b72a0.)
IEntAgentAction* CEntAgentChannelView::ChannelGetBoundAction()
{
	return mBoundAction;
}
GLM_HOOK( 0x100b72a0, CEntAgentChannelView::ChannelGetBoundAction )

// (Stock 0x100b72b0.)
unsigned long CEntAgentChannelView::ChannelGetBoundLevel()
{
	return mBoundLevel;
}
GLM_HOOK( 0x100b72b0, CEntAgentChannelView::ChannelGetBoundLevel )

// (Stock 0x100b7390: the channel's binding let go of, 0x100b5920, not written yet.)
bool CEntAgentChannelView::ChannelReset()
{
#if GLM_HYBRID
	GLM_STOCK_FN( void (__thiscall*)( void* ), 0x100b5920 )( this );
#else
	GLM_NOT_PORTED( "an agent channel's reset (stock 0x100b5920)" );
#endif
	return true;
}
GLM_HOOK( 0x100b7390, CEntAgentChannelView::ChannelReset )

// (Stock 0x100b1c60.)
unsigned long CEntAgentInputView::InputGetIndex()
{
	return mIndex;
}
GLM_HOOK( 0x100b1c60, CEntAgentInputView::InputGetIndex )

// The name of the tree's input. (Stock 0x100b1cb0.)
const char* CEntAgentInputView::InputGetName()
{
	return *mAgent->mTree->mInputs[mIndex].mName;
}
GLM_HOOK( 0x100b1cb0, CEntAgentInputView::InputGetName )

// (Stock 0x100b1c90.)
unsigned long CEntAgentInputView::InputGetValueCount()
{
	return mAgent->mTree->mInputs[mIndex].mValues.mCount;
}
GLM_HOOK( 0x100b1c90, CEntAgentInputView::InputGetValueCount )

// (Stock 0x100b1fc0.)
const char* CEntAgentInputView::InputGetCurValue()
{
	return *mCurValue;
}
GLM_HOOK( 0x100b1fc0, CEntAgentInputView::InputGetCurValue )

// (Stock 0x100b1c70.)
bool CEntAgentInputView::InputSetFlags( unsigned long Flags )
{
	mFlags = Flags;
	return true;
}
GLM_HOOK( 0x100b1c70, CEntAgentInputView::InputSetFlags )

// (Stock 0x100b1c80.)
unsigned long CEntAgentInputView::InputGetFlags()
{
	return mFlags;
}
GLM_HOOK( 0x100b1c80, CEntAgentInputView::InputGetFlags )

// (Stock 0x100b57a0.)
const char* CEntAgentActionView::ActionGetName()
{
	return *mName;
}
GLM_HOOK( 0x100b57a0, CEntAgentActionView::ActionGetName )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
