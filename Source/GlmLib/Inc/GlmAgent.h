/*=============================================================================
	GlmAgent.h: Golem's agents (part 3 of the rewrite): the gem object whose
	data is a rule tree in Legend's agent language (GAL text, parsed with
	FEAST, compiled to a small byte code) that picks an entity's script
	processes from a few input values, and the agent it makes for an entity
	(IEntAgent: the engine's channels, inputs and actions). Layouts from the
	stock constructors 0x100bb7b0, 0x100b1360, 0x100bb100 (the rule tree),
	0x100b9c30 (the agent) and the array constructors of its parts.

	Class names: the stock DLL has no RTTI; its texts name CGemAgentScript
	(the rule tree: "CGemAgentScript::CompileAction", "::ImmediateAction")
	and CGemAgentScriptContext ("CGemAgentScriptContext::SRandom::Advance",
	what an agent keeps per entity). The other names are mine.
=============================================================================*/

#ifndef _INC_GLMAGENT
#define _INC_GLMAGENT

namespace FEAST { class IPrsNode; class ILibClient; }

namespace GLM
{

class IEntAgent;
class RGemAgent;
class CGemAgentScript;
class CGemAgentScriptContext;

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
	virtual GlmUnsignedLong ChannelGetIndex() = 0;					// 0
	virtual const char* ChannelGetName() = 0;						// 1
	virtual const char* ChannelGetScriptName() = 0;					// 2
	virtual float ChannelGetScriptRate() = 0;						// 3
	virtual float ChannelGetScriptBlendTime() = 0;					// 4
	virtual GlmUnsignedLong ChannelGetFlags() = 0;					// 5
	virtual IEntAgentChannel* ChannelGetSyncChannel() = 0;			// 6
	virtual float ChannelGetStartFraction() = 0;					// 7
	virtual GlmUnsignedLong ChannelGetNotifyCount() = 0;				// 8
	virtual float ChannelGetNotifyTime( GlmUnsignedLong Index ) = 0;	// 9
	virtual const char* ChannelGetNotifyText( GlmUnsignedLong Index ) = 0;	// 10
	virtual float ChannelGetBoundTime() = 0;						// 11
	virtual IEntAgentAction* ChannelGetBoundAction() = 0;			// 12
	virtual GlmUnsignedLong ChannelGetBoundLevel() = 0;				// 13
	virtual bool ChannelReset() = 0;								// 14
};

class IEntAgentInput
{
public:
	virtual GlmUnsignedLong InputGetIndex() = 0;						// 0 (name?)
	virtual const char* InputGetName() = 0;							// 1
	virtual GlmUnsignedLong InputGetValueCount() = 0;					// 2
	virtual const char* InputGetValueName( GlmUnsignedLong Index ) = 0;	// 3
	virtual bool InputSetCurValue( const char* Value ) = 0;			// 4
	virtual const char* InputGetCurValue() = 0;						// 5
	virtual bool InputSetFlags( GlmUnsignedLong Flags ) = 0;			// 6: bit 0: locked
	virtual GlmUnsignedLong InputGetFlags() = 0;						// 7
};

class IEntAgent
{
public:
	virtual bool AgentDestroy() = 0;										// 0
	virtual GlmUnsignedLong AgentGetSetUpCount() = 0;							// 1 (name?) how often the agent was set up
	virtual REntEntity* AgentGetEntity() = 0;								// 2 (name?)
	virtual bool AgentUpdate( float DeltaSeconds ) = 0;						// 3
	virtual bool AgentTest( const char* Name, bool Release ) = 0;			// 4 (name?) a test block's onpress/onrelease
	virtual GlmUnsignedLong AgentGetChannelCount() = 0;						// 5
	virtual IEntAgentChannel* AgentGetChannel( GlmUnsignedLong Index ) = 0;	// 6
	virtual IEntAgentChannel* AgentGetChannelNamed( const char* Name ) = 0;	// 7 (name?)
	virtual GlmUnsignedLong AgentGetInputCount() = 0;							// 8
	virtual IEntAgentInput* AgentGetInput( GlmUnsignedLong Index ) = 0;		// 9
	virtual IEntAgentInput* AgentGetInputNamed( const char* Name ) = 0;		// 10
	virtual GlmUnsignedLong AgentGetActionCount() = 0;						// 11
	virtual IEntAgentAction* AgentGetAction( GlmUnsignedLong Index ) = 0;		// 12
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
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemAgentBase& operator=( const RGemAgentBase& );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemAgentBase* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

/*-----------------------------------------------------------------------------
	The rule tree and its parts.
-----------------------------------------------------------------------------*/

//
// A stack of dwords (0x14 bytes): an array and the number of items on it (the array is not shrunk when items are
// taken off). The interpreter keeps values and channels on two of these; the compiler its random blocks.
// (Stock: push 0x100b0a10, 0x100b0ef0; pop 0x100aeff0, 0x100b06d0.)
//
struct FAgentStack
{
	TDatArray<GlmUnsignedLong>	mItems;		// 0x00
	GlmUnsignedLong				mTop;		// 0x10

	FAgentStack() : mTop( 0 ) {}
	void Push( const GlmUnsignedLong& Item );
	GlmUnsignedLong Pop();
	GlmUnsignedLong Peek() { return mItems.mData[mTop-1]; }
	GlmUnsignedLong Count() { return mTop; }
	void Empty();
};

//
// The byte code of an action: dwords, an opcode and its operands. The disassembler's names (stock 0x100b3790,
// the tool side's): channels by their index, strings by their index in the action's strings, code positions in
// dwords from the start.
//
enum EAgentOp
{
	AGENTOP_Return			= 0x00,
	AGENTOP_PushString		= 0x01,	// PUSHS s: the action's string s
	AGENTOP_PushInput		= 0x02,	// PUSHSI i, text: input i's current value (text 0) or its text (1)
	AGENTOP_Copy			= 0x03,	// COPY: the top value again
	AGENTOP_Pop				= 0x04,	// POP
	AGENTOP_CompareEqual	= 0x05,	// CMPEQ: two strings popped, 1 if the same
	AGENTOP_CompareNotEqual	= 0x06,	// CMPNE
	AGENTOP_Jump			= 0x07,	// JMP at
	AGENTOP_JumpTrue		= 0x08,	// JT at (popped)
	AGENTOP_JumpFalse		= 0x09,	// JF at (popped)
	AGENTOP_SetBegin		= 0x0a,	// SETB channel, at (past the block), check level, bind level
	AGENTOP_SetEnd			= 0x0b,	// SETE (the channel popped)
	AGENTOP_SetKeep			= 0x0c,	// SETKEEP min, max
	AGENTOP_Call			= 0x0d,	// CALL action
	AGENTOP_Script			= 0x0e,	// SCRIPT (the name popped)
	AGENTOP_IfHas			= 0x0f,	// IFHAS (the name popped; 1 pushed if the entity has the script)
	AGENTOP_IfHasNo			= 0x10,	// IFHASNO
	AGENTOP_Blend			= 0x11,	// BLEND time
	AGENTOP_Rate			= 0x12,	// RATE rate
	AGENTOP_Duration		= 0x13,	// DURATION seconds
	AGENTOP_Looping			= 0x14,	// LOOPING on
	AGENTOP_Restart			= 0x15,	// RESTART on
	AGENTOP_WaitBlendIn		= 0x16,	// WAITBLENDIN on
	AGENTOP_WaitBlendOut	= 0x17,	// WAITBLENDOUT on
	AGENTOP_BlendIn			= 0x18,	// BLENDIN on
	AGENTOP_BlendNull		= 0x19,	// BLENDNULL on
	AGENTOP_Notify			= 0x1a,	// NOTIFY time (the text popped)
	AGENTOP_Timer			= 0x1b,	// TIMER time, action
	AGENTOP_Sync			= 0x1c,	// SYNC channel
	AGENTOP_Reset			= 0x1d,	// RESET channel
	AGENTOP_StartFrame		= 0x1e,	// SFRAME min, max
	AGENTOP_StringBegin		= 0x1f,	// STRB
	AGENTOP_StringEnd		= 0x20,	// STRE: the strings pushed since STRB joined
	AGENTOP_Random			= 0x21,	// RND[r] total
	AGENTOP_RandomCompare	= 0x22,	// RCMP chance
	AGENTOP_RandomClose		= 0x23,	// RCLOSE
	AGENTOP_RandomKeep		= 0x24,	// RKEEP[r] min, max
	AGENTOP_Bind			= 0x25,	// BIND (value and input name popped)
};

// An action of the rule tree (0x2c bytes; table 0x10221ff4, made by 0x100b6ab0/0x100b6d10).
class CGemAgentAction : public IEntAgentAction
{
public:
	CGemRefString				mName;		// 0x04
	TDatArray<CGemRefString>	mStrings;	// 0x08: what the code pushes (PUSHS)
	TDatArray<GlmUnsignedLong>	mCode;		// 0x18
	CGemAgentScript*			mScript;	// 0x28: the rule tree

	CGemAgentAction();
	~CGemAgentAction();
	virtual const char* ActionGetName();
	virtual float ActionCall( IEntAgent* Agent );
};

// A value an input can have: its name and its text (the name when the GAL gives none).
struct SAgentInputValue
{
	CGemRefString	mName;		// 0x00
	CGemRefString	mText;		// 0x04
};

//
// An input of the rule tree (0x28 bytes, made by 0x100b85e0/0x100b8840): its name and values, and the actions run
// when the input goes from one value to another (Values x Values names, from by rows; none when there is no
// transition block).
//
struct SAgentInputDef
{
	CGemRefString					mName;			// 0x00
	TDatArray<SAgentInputValue>		mValues;		// 0x04
	TDatArray<CGemRefString>		mTransitions;	// 0x14
	GlmUnsignedLong					mFlags;			// 0x24: 2 for an input written ".Name" (name?)

	SAgentInputDef();
	~SAgentInputDef();
};

// What a test does: call an action (mAction), or bind an input to a value.
struct SAgentTestItem
{
	CGemRefString	mAction;	// 0x00 (none for a bind)
	CGemRefString	mInput;		// 0x04
	CGemRefString	mValue;		// 0x08
};

// A test of the rule tree (0x18 bytes, made by 0x100b88e0/0x100b8b30): "onpress"/"onrelease" a name.
struct SAgentTest
{
	CGemRefString				mName;		// 0x00
	bool						mRelease;	// 0x04
	TDatArray<SAgentTestItem>	mItems;		// 0x08

	SAgentTest();
	~SAgentTest();
};

//
// The rule tree (0x68 bytes, RGemAgent + 0x90; constructor 0x100bb100, destructor 0x100bb190): channels, inputs,
// actions and tests compiled from the GAL text (0x100bb2c0), and the agents made from it (each is set up again
// when the text is compiled again).
//
class CGemAgentScript
{
public:
	TDatArray<CGemRefString>			mChannels;		// 0x00
	TDatArray<SAgentInputDef>			mInputs;		// 0x10
	TDatArray<CGemAgentAction>			mActions;		// 0x20
	TDatArray<SAgentTest>				mTests;			// 0x30
	FAgentStack							mRandomBlocks;	// 0x40: the compiler's open "random" blocks
	GlmUnsignedLong						mRandomCount;	// 0x54: random blocks of all actions
	TDatArray<CGemAgentScriptContext*>	mAgents;		// 0x58

	CGemAgentScript();
	~CGemAgentScript();
	// The compiler.
	bool Compile( const char* Text, const char* Name );
	bool CompileChannels( FEAST::IPrsNode* Root );
	bool CompileInputs( FEAST::IPrsNode* Root );
	bool CompileActions( FEAST::IPrsNode* Root );
	bool CompileTransitions( FEAST::IPrsNode* Root );
	bool CompileTests( FEAST::IPrsNode* Root );
	bool CompileAction( CGemAgentAction* Action, FEAST::IPrsNode* Body, IFileReadWrite* Code, bool Top );
	void SetUpAgents();
	// The interpreter.
	bool InterpretAction( CGemAgentAction* Action, CGemAgentScriptContext* Agent, GlmUnsignedLong* Channel );
	bool RecursiveInterpretAction( CGemAgentAction* Action, CGemAgentScriptContext* Agent, FAgentStack* Values, FAgentStack* Channels, GlmLong* StringStart, GlmUnsignedLong* Channel );
	bool ImmediateAction( const char* Text, CGemAgentScriptContext* Agent, GlmUnsignedLong* Channel );
};

/*-----------------------------------------------------------------------------
	The agent: what an entity keeps of a rule tree.
-----------------------------------------------------------------------------*/

// A channel of an agent (0x54 bytes; table 0x1022202c, made by 0x100b76c0/0x100b7770, destructor 0x100b73a0).
class CGemAgentChannel : public IEntAgentChannel
{
public:
	struct SNotify
	{
		float			mTime;
		CGemRefString	mText;
	};
	CGemRefString				mName;			// 0x04
	GlmUnsignedLong				mIndex;			// 0x08
	GlmUnsignedLong				mBoundLevel;	// 0x0c
	float						mBoundTime;		// 0x10
	CGemRefString				mScriptName;	// 0x14
	float						mBlendTime;		// 0x18
	float						mRate;			// 0x1c
	GlmUnsignedLong				mFlags;			// 0x20
	TDatArray<SNotify>			mNotifies;		// 0x24
	TDatArray<GlmUnsignedLong>	mFollowers;		// 0x34: the channels that took this one's binding (SETE)
	IEntAgentAction*			mBoundAction;	// 0x44
	IEntAgentChannel*			mSyncChannel;	// 0x48
	float						mStartFraction;	// 0x4c
	GlmLong						mLeader;		// 0x50: the channel whose binding this one took, or -1

	CGemAgentChannel();
	~CGemAgentChannel();
	void Reset();
	virtual GlmUnsignedLong ChannelGetIndex();
	virtual const char* ChannelGetName();
	virtual const char* ChannelGetScriptName();
	virtual float ChannelGetScriptRate();
	virtual float ChannelGetScriptBlendTime();
	virtual GlmUnsignedLong ChannelGetFlags();
	virtual IEntAgentChannel* ChannelGetSyncChannel();
	virtual float ChannelGetStartFraction();
	virtual GlmUnsignedLong ChannelGetNotifyCount();
	virtual float ChannelGetNotifyTime( GlmUnsignedLong Index );
	virtual const char* ChannelGetNotifyText( GlmUnsignedLong Index );
	virtual float ChannelGetBoundTime();
	virtual IEntAgentAction* ChannelGetBoundAction();
	virtual GlmUnsignedLong ChannelGetBoundLevel();
	virtual bool ChannelReset();
};

// An input of an agent (0x18 bytes; table 0x1022172c, made by 0x100b48e0).
class CGemAgentInput : public IEntAgentInput
{
public:
	CGemAgentScriptContext*		mAgent;			// 0x04
	GlmUnsignedLong				mIndex;			// 0x08: of the rule tree's input
	GlmUnsignedLong				mFlags;			// 0x0c: bit 0 locked, 1 (the tree's flag 2), 2 in a transition
	CGemRefString				mCurValue;		// 0x10
	CGemRefString				mCurText;		// 0x14

	CGemAgentInput();
	~CGemAgentInput();
	virtual GlmUnsignedLong InputGetIndex();
	virtual const char* InputGetName();
	virtual GlmUnsignedLong InputGetValueCount();
	virtual const char* InputGetValueName( GlmUnsignedLong Index );
	virtual bool InputSetCurValue( const char* Value );
	virtual const char* InputGetCurValue();
	virtual bool InputSetFlags( GlmUnsignedLong Flags );
	virtual GlmUnsignedLong InputGetFlags();
};

//
// A random block's state (0x1c bytes; made by 0x100b1550/0x100b15e0): the choice made, how long it is kept, and
// the order the choices come in (a shuffled 0..total-1, gone through and shuffled again).
//
struct SAgentRandom
{
	GlmUnsignedLong				mValue;		// 0x00
	float						mKeepTime;	// 0x04
	GlmUnsignedLong				mNext;		// 0x08
	TDatArray<unsigned char>	mOrder;		// 0x0c

	SAgentRandom();
	void Shuffle( GlmUnsignedLong Times );
	void Advance( GlmUnsignedLong Total );
};

//
// An immediate action, compiled from its text and kept (0x30 bytes; 4 of them, the least recently used compiled
// again; made by 0x100b6e80/0x100b6f20, destructor 0x100b59f0). The agent's list of them has a head of this type.
//
struct SAgentImmediate : public TDatListItem<SAgentImmediate>
{
	CGemRefString				mText;			// 0x08
	TDatArray<CGemRefString>	mStrings;		// 0x0c
	TDatArray<GlmUnsignedLong>	mCode;			// 0x1c
	GlmUnsignedLong				mRandomCount;	// 0x2c: the tree's random blocks with this action's

	SAgentImmediate();
	~SAgentImmediate();
};

// A timer of an agent: the action called when it runs out.
struct SAgentTimer
{
	GlmUnsignedLong	mAction;
	float			mTime;
};

//
// An agent (0xa0 bytes; table 0x102224f8, constructor 0x100b9c30, destructor 0x100bb700): the entity, the rule
// tree, the channels (the tree's, then those the entity's script groups name), inputs, random blocks, immediate
// actions and timers.
//
class CGemAgentScriptContext : public IEntAgent
{
public:
	REntEntity*						mEntity;		// 0x04
	CGemAgentScript*				mScript;		// 0x08
	GlmUnsignedLong					mSetUpCount;	// 0x0c
	TDatArray<CGemAgentChannel>		mChannels;		// 0x10
	TDatArray<CGemAgentInput>		mInputs;		// 0x20
	TDatArray<SAgentRandom>			mRandoms;		// 0x30
	TDatArray<CGemRefString>		mChannelNames;	// 0x40: channels besides the tree's
	TDatArray<SAgentImmediate>		mImmediates;	// 0x50
	SAgentImmediate					mImmediateList;	// 0x60: the head of their list, least recently used first
	TDatArray<SAgentTimer>			mTimers;		// 0x90

	CGemAgentScriptContext();
	~CGemAgentScriptContext();
	bool SetUp( CGemAgentScript* Script, REntEntity* Entity );
	bool Update( float DeltaSeconds );
	virtual bool AgentDestroy();
	virtual GlmUnsignedLong AgentGetSetUpCount();
	virtual REntEntity* AgentGetEntity();
	virtual bool AgentUpdate( float DeltaSeconds );
	virtual bool AgentTest( const char* Name, bool Release );
	virtual GlmUnsignedLong AgentGetChannelCount();
	virtual IEntAgentChannel* AgentGetChannel( GlmUnsignedLong Index );
	virtual IEntAgentChannel* AgentGetChannelNamed( const char* Name );
	virtual GlmUnsignedLong AgentGetInputCount();
	virtual IEntAgentInput* AgentGetInput( GlmUnsignedLong Index );
	virtual IEntAgentInput* AgentGetInputNamed( const char* Name );
	virtual GlmUnsignedLong AgentGetActionCount();
	virtual IEntAgentAction* AgentGetAction( GlmUnsignedLong Index );
	virtual IEntAgentAction* AgentGetActionNamed( const char* Name );
	virtual float AgentExecuteImmediateAction( const char* Text );
	virtual bool AgentLoadState( IFileRead* File );
	virtual bool AgentSaveState( IFileWrite* File );
};

/*-----------------------------------------------------------------------------
	The gem objects.
-----------------------------------------------------------------------------*/

//
// An agent (0xf8 bytes): its rule tree, compiled from its data's text (stock 0x100bb2c0), at 0x90.
//
class GLM_API RGemAgent : public RGemAgentBase
{
public:
	CGemAgentScript			mScript;	// 0x90

	RGemAgent();
	RGemAgent( RGemAgent& );
	virtual ~RGemAgent();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemAgent& operator=( RGemAgent& );
	virtual IEntAgent* GemAgentCreateEntAgent( REntEntity* Entity, TDatArray<CGemRefString>& Params );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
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
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemAgentData& operator=( const RGemAgentData& );
	virtual bool GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version );
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectDataClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemAgentData* StaticNew();
private:
	GLM_DATA static RGemObjectDataClass* sClass;
};

GLM_LAYOUT( sizeof(RGemAgentBase)==0x90 && sizeof(RGemAgent)==0xf8 && sizeof(RGemAgentData)==0x48 );
GLM_LAYOUT( sizeof(FAgentStack)==0x14 && sizeof(CGemAgentAction)==0x2c && __builtin_offsetof(CGemAgentAction,mScript)==0x28 );
GLM_LAYOUT( sizeof(SAgentInputDef)==0x28 && __builtin_offsetof(SAgentInputDef,mFlags)==0x24 && sizeof(SAgentInputValue)==8 );
GLM_LAYOUT( sizeof(SAgentTest)==0x18 && sizeof(SAgentTestItem)==0xc );
GLM_LAYOUT( sizeof(CGemAgentScript)==0x68 && __builtin_offsetof(CGemAgentScript,mRandomCount)==0x54 && __builtin_offsetof(CGemAgentScript,mAgents)==0x58 );
GLM_LAYOUT( sizeof(CGemAgentChannel)==0x54 && __builtin_offsetof(CGemAgentChannel,mNotifies)==0x24 );
GLM_LAYOUT( __builtin_offsetof(CGemAgentChannel,mBoundAction)==0x44 && __builtin_offsetof(CGemAgentChannel,mLeader)==0x50 );
GLM_LAYOUT( sizeof(CGemAgentInput)==0x18 && sizeof(SAgentRandom)==0x1c && sizeof(SAgentImmediate)==0x30 );
GLM_LAYOUT( sizeof(CGemAgentScriptContext)==0xa0 && __builtin_offsetof(CGemAgentScriptContext,mInputs)==0x20 );
GLM_LAYOUT( __builtin_offsetof(CGemAgentScriptContext,mImmediateList)==0x60 && __builtin_offsetof(CGemAgentScriptContext,mTimers)==0x90 );

} // namespace GLM

#endif
