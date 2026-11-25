/*=============================================================================
	GlmAgent.h: Golem's agents (part 3 of the rewrite): the gem object whose
	data is a rule tree in Legend's agent language (GAL text, parsed with
	FEAST) that picks an entity's script processes from a few input values,
	and the agent it makes for an entity (IEntAgent: the engine's channels,
	inputs and actions). Layouts from the stock constructors 0x100bb7b0,
	0x100b1360 and 0x100bb100.
=============================================================================*/

#ifndef _INC_GLMAGENT
#define _INC_GLMAGENT

namespace GLM
{

class IEntAgent;
class RGemAgent;

/*-----------------------------------------------------------------------------
	The agent's interfaces (what the engine drives). No exported names for
	their functions: the engine's view's (Engine/Inc/Retail/GlmLib.h) where it
	calls them, else mine, "(name?)". Argument counts from each function's
	`ret N` (stock tables 0x102224f8, 0x1022202c, 0x1022172c, 0x10221ff4).
-----------------------------------------------------------------------------*/

class IEntAgentAction
{
public:
	virtual const char* ActionGetName() = 0;						// 0
	virtual float ActionCall( IEntAgent* Agent ) = 0;				// 1
};

class IEntAgentChannel
{
public:
	virtual unsigned long ChannelGetIndex() = 0;					// 0
	virtual const char* ChannelGetName() = 0;						// 1
	virtual const char* ChannelGetScriptName() = 0;					// 2
	virtual float ChannelGetScriptRate() = 0;						// 3
	virtual float ChannelGetScriptBlendTime() = 0;					// 4
	virtual unsigned long ChannelGetFlags() = 0;					// 5
	virtual IEntAgentChannel* ChannelGetSyncChannel() = 0;			// 6
	virtual float ChannelGetStartFraction() = 0;					// 7
	virtual unsigned long ChannelGetNotifyCount() = 0;				// 8
	virtual float ChannelGetNotifyTime( unsigned long Index ) = 0;	// 9
	virtual const char* ChannelGetNotifyText( unsigned long Index ) = 0;	// 10
	virtual float ChannelGetBoundTime() = 0;						// 11
	virtual IEntAgentAction* ChannelGetBoundAction() = 0;			// 12
	virtual unsigned long ChannelGetBoundLevel() = 0;				// 13
	virtual bool ChannelReset() = 0;								// 14
};

class IEntAgentInput
{
public:
	virtual unsigned long InputGetIndex() = 0;						// 0 (name?)
	virtual const char* InputGetName() = 0;							// 1
	virtual unsigned long InputGetValueCount() = 0;					// 2
	virtual const char* InputGetValueName( unsigned long Index ) = 0;	// 3
	virtual bool InputSetCurValue( const char* Value ) = 0;			// 4
	virtual const char* InputGetCurValue() = 0;						// 5
	virtual bool InputSetFlags( unsigned long Flags ) = 0;			// 6: bit 0: locked
	virtual unsigned long InputGetFlags() = 0;						// 7
};

class IEntAgent
{
public:
	virtual void AgentDestroy() = 0;										// 0
	virtual REntEntity* AgentGetEntity() = 0;								// 1 (name?)
	virtual RGemAgent* AgentGetAgent() = 0;									// 2 (name?) the gem object it was made from
	virtual void AgentUpdate( float DeltaSeconds ) = 0;						// 3
	virtual bool AgentRetailSlot4( unsigned long A, unsigned long B ) = 0;	// 4 (`ret 8`; to be named)
	virtual unsigned long AgentGetChannelCount() = 0;						// 5
	virtual IEntAgentChannel* AgentGetChannel( unsigned long Index ) = 0;	// 6
	virtual IEntAgentChannel* AgentGetChannelNamed( const char* Name ) = 0;	// 7 (name?)
	virtual unsigned long AgentGetInputCount() = 0;							// 8
	virtual IEntAgentInput* AgentGetInput( unsigned long Index ) = 0;		// 9
	virtual IEntAgentInput* AgentGetInputNamed( const char* Name ) = 0;		// 10
	virtual unsigned long AgentGetActionCount() = 0;						// 11
	virtual IEntAgentAction* AgentGetAction( unsigned long Index ) = 0;		// 12
	virtual IEntAgentAction* AgentGetActionNamed( const char* Name ) = 0;	// 13
	virtual float AgentExecuteImmediateAction( const char* Text ) = 0;		// 14
	virtual bool AgentLoadState( IFileRead* File ) = 0;						// 15 (name?)
	virtual bool AgentSaveState( IFileWrite* File ) = 0;					// 16 (name?)
};

// The base of agents (0x90 bytes).
class GLM_API RGemAgentBase : public RGemObject
{
public:
	virtual IEntAgent* GemAgentCreateEntAgent( REntEntity* Entity, TDatArray<CGemRefString>& Params ) = 0;	// 22
	RGemAgentBase();
	RGemAgentBase( const RGemAgentBase& );
	virtual ~RGemAgentBase();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	RGemAgentBase& operator=( const RGemAgentBase& );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static RGemAgentBase* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

//
// An agent (0xf8 bytes): its rule tree, compiled from its data's text (stock 0x100bb2c0), at 0x90.
//
class GLM_API RGemAgent : public RGemAgentBase
{
public:
	unsigned char			mRetailUnknown90[0xf8-0x90];	// 0x90: the compiled rule tree (stock 0x100bb100 makes it)

	RGemAgent();
	RGemAgent( RGemAgent& );
	virtual ~RGemAgent();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	RGemAgent& operator=( RGemAgent& );
	virtual IEntAgent* GemAgentCreateEntAgent( REntEntity* Entity, TDatArray<CGemRefString>& Params );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static RGemAgent* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

// An agent's data (0x48 bytes): the GAL text (its length is the object's attribute "TextLength").
class GLM_API RGemAgentData : public RGemObjectData
{
public:
	CDatString				mText;		// 0x38

	RGemAgentData();
	RGemAgentData( const RGemAgentData& );
	virtual ~RGemAgentData();
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	RGemAgentData& operator=( const RGemAgentData& );
	virtual bool GemObjDataLoad( IFileRead* File, unsigned long Version );
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectDataClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static RGemAgentData* StaticNew();
private:
	GLM_DATA static RGemObjectDataClass* sClass;
};

//
// The library's agent objects, as far as their layouts are read: they are made by the stock code (the agent's
// constructor 0x100b9c30 is not written yet), so their tables are the stock ones; these views name the members
// and carry the slot functions written so far, hooked at their stock addresses. (Not yet the classes themselves:
// they become the implementations of IEntAgent and friends once every slot is written.)
//
// A channel of an agent (0x54 bytes; table 0x1022202c, made by 0x100b76c0).
struct CEntAgentChannelView
{
	struct SNotify
	{
		float			mTime;
		CGemRefString	mText;
	};
	void*					mTable;			// 0x00
	CGemRefString			mName;			// 0x04
	unsigned long			mIndex;			// 0x08
	unsigned long			mBoundLevel;	// 0x0c
	float					mBoundTime;		// 0x10
	CGemRefString			mScriptName;	// 0x14
	float					mBlendTime;		// 0x18
	float					mRate;			// 0x1c
	unsigned long			mFlags;			// 0x20
	TDatArray<SNotify>		mNotifies;		// 0x24
	TDatArray<unsigned long> mRetailUnknown34;	// 0x34
	IEntAgentAction*		mBoundAction;	// 0x44
	IEntAgentChannel*		mSyncChannel;	// 0x48
	float					mStartFraction;	// 0x4c
	unsigned long			mRetailUnknown50;	// 0x50

	unsigned long ChannelGetIndex();					// (stock 0x100b7230)
	const char* ChannelGetName();						// (0x100b72f0)
	const char* ChannelGetScriptName();					// (0x100b7320)
	float ChannelGetScriptRate();						// (0x100b7240)
	float ChannelGetScriptBlendTime();					// (0x100b7250)
	unsigned long ChannelGetFlags();					// (0x100b7260)
	IEntAgentChannel* ChannelGetSyncChannel();			// (0x100b7270)
	float ChannelGetStartFraction();					// (0x100b7280)
	unsigned long ChannelGetNotifyCount();				// (0x100b72c0)
	float ChannelGetNotifyTime( unsigned long Index );	// (0x100b72d0)
	const char* ChannelGetNotifyText( unsigned long Index );	// (0x100b7350)
	float ChannelGetBoundTime();						// (0x100b7290)
	IEntAgentAction* ChannelGetBoundAction();			// (0x100b72a0)
	unsigned long ChannelGetBoundLevel();				// (0x100b72b0)
	bool ChannelReset();								// (0x100b7390)
};

// An input of the agent's rule tree (0x28 bytes, made by 0x100b85e0): its name and values.
struct SEntAgentInputDef
{
	struct SValue
	{
		unsigned long		mName;			// (a reference string's index)
		unsigned long		mRetailUnknown04;
	};
	CGemRefString			mName;			// 0x00
	TDatArray<SValue>		mValues;		// 0x04
	TDatArray<unsigned long> mRetailUnknown14;	// 0x14
	unsigned long			mRetailUnknown24;	// 0x24
};

// An input of an agent (0x18 bytes; table 0x1022172c).
struct CEntAgentInputView
{
	void*					mTable;			// 0x00
	struct CEntAgentView*	mAgent;			// 0x04
	unsigned long			mIndex;			// 0x08
	unsigned long			mFlags;			// 0x0c
	CGemRefString			mCurValue;		// 0x10
	unsigned long			mRetailUnknown14;	// 0x14

	unsigned long InputGetIndex();						// (stock 0x100b1c60)
	const char* InputGetName();							// (0x100b1cb0)
	unsigned long InputGetValueCount();					// (0x100b1c90)
	const char* InputGetCurValue();						// (0x100b1fc0)
	bool InputSetFlags( unsigned long Flags );			// (0x100b1c70)
	unsigned long InputGetFlags();						// (0x100b1c80)
};

// An action of the agent's rule tree (0x2c bytes; table 0x10221ff4, made by 0x100b6ab0).
struct CEntAgentActionView
{
	void*					mTable;			// 0x00
	CGemRefString			mName;			// 0x04
	unsigned char			mRetailUnknown08[0x2c-0x08];

	const char* ActionGetName();						// (stock 0x100b57a0)
};

// The agent's compiled rule tree (0x68 bytes, RGemAgent + 0x90; made by 0x100bb100).
struct CGemAgentTreeView
{
	TDatArray<unsigned long>	mRetailUnknown00;	// 0x00
	TDatArray<SEntAgentInputDef> mInputs;		// 0x10
	TDatArray<CEntAgentActionView> mActions;	// 0x20
	unsigned char				mRetailUnknown30[0x68-0x30];
};

// An agent (0xa0 bytes; table 0x102224f8, made by 0x100b9c30).
struct CEntAgentView
{
	void*					mTable;			// 0x00
	RGemAgent*				mGemAgent;		// 0x04
	CGemAgentTreeView*		mTree;			// 0x08
	REntEntity*				mEntity;		// 0x0c
	TDatArray<CEntAgentChannelView>	mChannels;	// 0x10
	TDatArray<CEntAgentInputView>	mInputs;	// 0x20
	unsigned char			mRetailUnknown30[0xa0-0x30];

	REntEntity* AgentGetEntity();									// (stock 0x100b9d10)
	RGemAgent* AgentGetAgent();										// (0x100b9d20)
	unsigned long AgentGetChannelCount();							// (0x100b9d30)
	CEntAgentChannelView* AgentGetChannel( unsigned long Index );	// (0x100b9d40)
	unsigned long AgentGetInputCount();								// (0x100b9d60)
	CEntAgentInputView* AgentGetInput( unsigned long Index );		// (0x100b9d70)
	unsigned long AgentGetActionCount();							// (0x100b9d90)
	CEntAgentActionView* AgentGetAction( unsigned long Index );		// (0x100b9da0)
};

GLM_LAYOUT( sizeof(RGemAgentBase)==0x90 && sizeof(RGemAgent)==0xf8 && sizeof(RGemAgentData)==0x48 );
GLM_LAYOUT( sizeof(CEntAgentChannelView)==0x54 && __builtin_offsetof(CEntAgentChannelView,mNotifies)==0x24 );
GLM_LAYOUT( __builtin_offsetof(CEntAgentChannelView,mBoundAction)==0x44 && __builtin_offsetof(CEntAgentChannelView,mStartFraction)==0x4c );
GLM_LAYOUT( sizeof(SEntAgentInputDef)==0x28 && sizeof(CEntAgentInputView)==0x18 && sizeof(CEntAgentActionView)==0x2c );
GLM_LAYOUT( sizeof(CGemAgentTreeView)==0x68 && __builtin_offsetof(CGemAgentTreeView,mActions)==0x20 );
GLM_LAYOUT( sizeof(CEntAgentView)==0xa0 && __builtin_offsetof(CEntAgentView,mInputs)==0x20 );

} // namespace GLM

#endif
