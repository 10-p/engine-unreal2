/*=============================================================================
	GlmAgent.cpp: Golem's agents (part 3 of the rewrite): the gem object
	RGemAgent and its data (the GAL text), the rule tree (CGemAgentScript:
	the compiler of the GAL text to byte code, and its interpreter), and the
	agent an entity keeps (CGemAgentScriptContext: channels, inputs, random
	blocks, immediate actions, timers; its saved state). Written from the
	stock GlmLib.dll; each function names the stock function it is.

	The array rule: an element is never stored through an array's data
	pointer taken in the same expression as the array grows (GlmScripts.cpp).
=============================================================================*/

#include "GlmEntityPrivate.h"
#include "feast.h"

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
	Small pieces: the library's random numbers as the agent takes them, the
	saved state's numbers and texts, the out-of-line array pieces.
-----------------------------------------------------------------------------*/

// The largest number the library's generator gives (its slot 2; the C runtime's RAND_MAX in the final build).
#if GLM_HYBRID
static inline GlmUnsignedLong AgentRandomMax() { return GlmSlot<GlmUnsignedLong>( GMathRandGen(), 2 ); }
#elif U2_STOCK_ABI
static inline GlmUnsignedLong AgentRandomMax() { return RAND_MAX; }
#else
static inline GlmUnsignedLong AgentRandomMax() { return 0x7fff; }		// (LIB_Random's, Visual C++'s RAND_MAX)
#endif

// A random number from 0 to 1: (rand & max) / max, the mask and the divisor asked for first. (Stock 0x100ae4f0, in
// part 2's range.)
static float __cdecl AgentRandomFloat()
{
	GlmUnsignedLong Mask = AgentRandomMax();
	GlmUnsignedLong Max = AgentRandomMax();
	GlmUnsignedLong Random = GlmRandom() & Mask;
	return (float)Random / (float)Max;
}
GLM_HOOK( 0x100ae4f0, AgentRandomFloat )

// Memory of an agent given back (stock 0x100ad8a0, in part 2's range).
static void __cdecl AgentFree( void* Memory )
{
	MEM_GetAlloc()->MemFree( Memory );
}
GLM_HOOK( 0x100ad8a0, AgentFree )

// The saved state's numbers are read through the library's statics (stock 0x102ae430, 0x102ae42c): 0 when the
// file ends.
GLM_VAR( GlmUnsignedLong, GAgentReadDword, 0x102ae430 )
GLM_VAR( float, GAgentReadFloat, 0x102ae42c )
static inline GlmUnsignedLong AgentReadDword( IFileRead* File )
{
	return File->FileRead( &GAgentReadDword(), 4 ) ? GAgentReadDword() : 0;
}
static inline float AgentReadFloat( IFileRead* File )
{
	return File->FileRead( &GAgentReadFloat(), 4 ) ? GAgentReadFloat() : 0.f;
}

// A text and its terminator written (just a terminator for none). (Stock 0x100ba700: thiscall on the file.)
struct FAgentStateFile
{
	bool WriteText( const char* Text )
	{
		IFileWrite* File = (IFileWrite*)this;
		if( !Text )
		{
			char Zero = 0;
			return File->FileWrite( &Zero, 1 );
		}
		return File->FileWrite( Text, strlen( Text )+1 );
	}
};
GLM_HOOK( 0x100ba700, FAgentStateFile::WriteText )
static inline bool AgentWriteText( IFileWrite* File, const char* Text )	{ return ((FAgentStateFile*)File)->WriteText( Text ); }
static inline bool AgentWriteDword( IFileWrite* File, GlmUnsignedLong V )	{ return File->FileWrite( &V, 4 ); }
static inline bool AgentWriteFloat( IFileWrite* File, const float& V )	{ return File->FileWrite( &V, 4 ); }	// (the bits)

// N bytes of a plain element.
template<GlmUnsignedLong N> struct FAgentBytes
{
	unsigned char	mBytes[N];
};

// An array of N-byte plain elements with its out-of-line pieces (thiscall, as the stock ones).
template<GlmUnsignedLong N> class FAgentPlainArray : public TDatArray< FAgentBytes<N> >
{
public:
	// The memory made the count's (the stock helpers of 107 bytes).
	void Fit()
	{
		this->Shrink();
	}
	// The destructor (the stock helpers of 129 bytes).
	void Destroy()
	{
		this->Remove( 0, this->mCount );
		this->Shrink();
		if( this->mData )
			MEM_GetAlloc()->MemFree( this->mData );
	}
	// A copy of another array (bytes; stock 0x100b04b0).
	FAgentPlainArray* Assign( const FAgentPlainArray& Other )
	{
		if( this==&Other )
			return this;
		this->mCount = 0;
		this->mAlloc = Other.mCount;
		this->mElemSize = N;
		this->Reallocate();
		for( GlmUnsignedLong i=0; i<Other.mCount; i++ )
		{
			GlmUnsignedLong Index = this->AddUninitialized( 1 );
			this->mData[Index] = Other.mData[i];
		}
		return this;
	}
};
GLM_HOOK( 0x100b0020, FAgentPlainArray<4>::Fit )
GLM_HOOK( 0x100b00a0, FAgentPlainArray<8>::Fit )
GLM_HOOK( 0x100b0110, FAgentPlainArray<12>::Fit )
GLM_HOOK( 0x100b04b0, FAgentPlainArray<1>::Assign )
GLM_HOOK( 0x100b0f20, FAgentPlainArray<4>::Destroy )
GLM_HOOK( 0x100b0ff0, FAgentPlainArray<8>::Destroy )
GLM_HOOK( 0x100b12d0, FAgentPlainArray<4>::Destroy )

// An array of dwords used as a set.
class FAgentDwordArray : public TDatArray<GlmUnsignedLong>
{
public:
	// Item added unless it is there (stock 0x100b0560, 0x100b0fb0).
	void AddUnique( const GlmUnsignedLong& Item )
	{
		for( GlmUnsignedLong i=0; i<mCount; i++ )
			if( mData[i]==Item )
				return;
		GlmUnsignedLong Index = AddUninitialized( 1 );
		mData[Index] = Item;
	}
	// Every Item taken out; how many were (stock 0x100b08a0).
	GlmUnsignedLong RemoveItem( const GlmUnsignedLong& Item )
	{
		GlmUnsignedLong Count = mCount;
		for( GlmUnsignedLong i=0; i<mCount; i++ )
		{
			if( mData[i]==Item )
			{
				__builtin_memmove( &mData[i], &mData[i+1], (mCount-i)*4 - 4 );
				mCount--;
				i--;
			}
		}
		return Count - mCount;
	}
};
GLM_HOOK( 0x100b0560, FAgentDwordArray::AddUnique )
GLM_HOOK( 0x100b0fb0, FAgentDwordArray::AddUnique )
GLM_HOOK( 0x100b08a0, FAgentDwordArray::RemoveItem )

// An array of the agent's element classes with its out-of-line pieces (thiscall, as the stock ones).
template<class T> class FAgentArray : public TDatArray<T>
{
public:
	// The constructor with a count, each element constructed.
	FAgentArray* Construct( GlmUnsignedLong Num )
	{
		this->mData = 0;
		this->mCount = Num;
		this->mAlloc = Num;
		this->mElemSize = sizeof(T);
		if( !Num )
			this->mData = 0;
		else
		{
			this->mData = (T*)MEM_GetAlloc()->MemMalloc( this->mAlloc * this->mElemSize );
			for( GlmUnsignedLong i=0; i<Num; i++ )
				GlmConstruct<T>( &this->mData[i] );
		}
		return this;
	}
	// Num elements more, constructed; the index of the first.
	GlmUnsignedLong Add( GlmUnsignedLong Num )
	{
		return TDatArray<T>::Add( Num );
	}
	// Num elements from Index on destroyed and taken out.
	void Remove( GlmUnsignedLong Index, GlmUnsignedLong Num )
	{
		TDatArray<T>::Remove( Index, Num );
	}
	// The destructor.
	void Destroy()
	{
		this->Remove( 0, this->mCount );
		this->Shrink();
		if( this->mData )
			MEM_GetAlloc()->MemFree( this->mData );
	}
};

// The destructor of an element without one of its own (thiscall on the element).
template<class T> struct FAgentDestructor
{
	void Destroy()
	{
		((T*)this)->~T();
	}
};
GLM_HOOK( 0x100b12c0, FAgentDestructor<SAgentRandom>::Destroy )
GLM_HOOK( 0x100b18b0, FAgentDestructor<CGemRefString>::Destroy )
GLM_HOOK( 0x100b1ac0, FAgentDestructor<CGemAgentChannel::SNotify>::Destroy )
GLM_HOOK( 0x100b1af0, FAgentDestructor<SAgentInputValue>::Destroy )
GLM_HOOK( 0x100b1b80, FAgentDestructor<SAgentTestItem>::Destroy )

GLM_HOOK( 0x100b1550, FAgentArray<SAgentRandom>::Construct )
GLM_HOOK( 0x100b15e0, FAgentArray<SAgentRandom>::Add )
GLM_HOOK( 0x100b17c0, FAgentArray<SAgentRandom>::Remove )
GLM_HOOK( 0x100b5310, FAgentArray<SAgentRandom>::Destroy )
GLM_HOOK( 0x100b47c0, FAgentArray<CGemRefString>::Add )
GLM_HOOK( 0x100b52a0, FAgentArray<CGemRefString>::Remove )
GLM_HOOK( 0x100b56a0, FAgentArray<CGemRefString>::Destroy )
GLM_HOOK( 0x100b4850, FAgentArray<CGemAgentChannel::SNotify>::Add )
GLM_HOOK( 0x100b5390, FAgentArray<CGemAgentChannel::SNotify>::Remove )
GLM_HOOK( 0x100b6da0, FAgentArray<CGemAgentChannel::SNotify>::Destroy )
GLM_HOOK( 0x100b4500, FAgentArray<SAgentInputValue>::Add )
GLM_HOOK( 0x100b5480, FAgentArray<SAgentInputValue>::Remove )
GLM_HOOK( 0x100b6fd0, FAgentArray<SAgentInputValue>::Destroy )
GLM_HOOK( 0x100b4540, FAgentArray<SAgentTestItem>::Add )
GLM_HOOK( 0x100b54f0, FAgentArray<SAgentTestItem>::Remove )
GLM_HOOK( 0x100b7040, FAgentArray<SAgentTestItem>::Destroy )
GLM_HOOK( 0x100b48e0, FAgentArray<CGemAgentInput>::Add )
GLM_HOOK( 0x100b5400, FAgentArray<CGemAgentInput>::Remove )
GLM_HOOK( 0x100b6e10, FAgentArray<CGemAgentInput>::Destroy )
GLM_HOOK( 0x100b6ab0, FAgentArray<CGemAgentAction>::Construct )
GLM_HOOK( 0x100b6d10, FAgentArray<CGemAgentAction>::Add )
GLM_HOOK( 0x100b7640, FAgentArray<CGemAgentAction>::Remove )
GLM_HOOK( 0x100b93a0, FAgentArray<CGemAgentAction>::Destroy )
GLM_HOOK( 0x100b6e80, FAgentArray<SAgentImmediate>::Construct )
GLM_HOOK( 0x100b6f20, FAgentArray<SAgentImmediate>::Add )
GLM_HOOK( 0x100b7990, FAgentArray<SAgentImmediate>::Remove )
GLM_HOOK( 0x100b9510, FAgentArray<SAgentImmediate>::Destroy )
GLM_HOOK( 0x100b76c0, FAgentArray<CGemAgentChannel>::Construct )
GLM_HOOK( 0x100b7770, FAgentArray<CGemAgentChannel>::Add )
GLM_HOOK( 0x100b8cb0, FAgentArray<CGemAgentChannel>::Remove )
GLM_HOOK( 0x100b9bc0, FAgentArray<CGemAgentChannel>::Destroy )
GLM_HOOK( 0x100b85e0, FAgentArray<SAgentInputDef>::Construct )
GLM_HOOK( 0x100b8840, FAgentArray<SAgentInputDef>::Add )
GLM_HOOK( 0x100b8bb0, FAgentArray<SAgentInputDef>::Remove )
GLM_HOOK( 0x100b9ae0, FAgentArray<SAgentInputDef>::Destroy )
GLM_HOOK( 0x100b88e0, FAgentArray<SAgentTest>::Construct )
GLM_HOOK( 0x100b8b30, FAgentArray<SAgentTest>::Add )
GLM_HOOK( 0x100b8c30, FAgentArray<SAgentTest>::Remove )
GLM_HOOK( 0x100b9b50, FAgentArray<SAgentTest>::Destroy )

/*-----------------------------------------------------------------------------
	The value stack.
-----------------------------------------------------------------------------*/

// Room is made only when every slot is in use. (Stock 0x100b0a10; 0x100b0ef0 is the same.)
void FAgentStack::Push( const GlmUnsignedLong& Item )
{
	GlmUnsignedLong Index = mTop;
	if( Index==mItems.mCount )
		Index = mItems.AddUninitialized( 1 );
	mItems.mData[Index] = Item;
	mTop++;
}
GLM_HOOK( 0x100b0a10, FAgentStack::Push )
GLM_HOOK( 0x100b0ef0, FAgentStack::Push )

// 0 when empty. (Stock 0x100aeff0, in part 2's range; 0x100b06d0 is the same.)
GlmUnsignedLong FAgentStack::Pop()
{
	if( !mTop )
		return 0;
	return mItems.mData[--mTop];
}
GLM_HOOK( 0x100aeff0, FAgentStack::Pop )
GLM_HOOK( 0x100b06d0, FAgentStack::Pop )

/*-----------------------------------------------------------------------------
	The parts of the rule tree.
-----------------------------------------------------------------------------*/

// (Stock: inline in 0x100b6ab0/0x100b6d10.)
CGemAgentAction::CGemAgentAction()
{
}

// (Stock 0x100b5860.)
CGemAgentAction::~CGemAgentAction()
{
}
GLM_HOOK_SYM( 0x100b5860, "??1CGemAgentAction@GLM@@QAE@XZ" )

// (Stock 0x100b57a0.)
const char* CGemAgentAction::ActionGetName()
{
	return *mName;
}
GLM_HOOK_SYM( 0x100b57a0, "?ActionGetName@CGemAgentAction@GLM@@UAEPBDXZ" )

// The action run for an agent: the bound time of the first channel it binds, else 0. (Stock 0x100b6a60.)
float CGemAgentAction::ActionCall( IEntAgent* Agent )
{
	if( !Agent )
		return 0.f;
	GlmUnsignedLong Channel = ~0u;
	if( !mScript->InterpretAction( this, (CGemAgentScriptContext*)Agent, &Channel ) || Channel==~0u )
		return 0.f;
	return ((CGemAgentScriptContext*)Agent)->mChannels.mData[Channel].mBoundTime;
}
GLM_HOOK_SYM( 0x100b6a60, "?ActionCall@CGemAgentAction@GLM@@UAEMPAVIEntAgent@2@@Z" )

// (Stock: inline in 0x100b85e0/0x100b8840.)
SAgentInputDef::SAgentInputDef()
{
}

// (Stock 0x100b70e0.)
SAgentInputDef::~SAgentInputDef()
{
}
GLM_HOOK_SYM( 0x100b70e0, "??1SAgentInputDef@GLM@@QAE@XZ" )

// (Stock: inline in 0x100b88e0/0x100b8b30.)
SAgentTest::SAgentTest()
{
}

// (Stock 0x100b7160.)
SAgentTest::~SAgentTest()
{
}
GLM_HOOK_SYM( 0x100b7160, "??1SAgentTest@GLM@@QAE@XZ" )

// The rule tree made empty. (Stock 0x100bb100.)
CGemAgentScript::CGemAgentScript()
:	mRandomCount( 0 )
{
}
GLM_HOOK_SYM( 0x100bb100, "??0CGemAgentScript@GLM@@QAE@XZ" )

// (Stock 0x100bb190.)
CGemAgentScript::~CGemAgentScript()
{
}
GLM_HOOK_SYM( 0x100bb190, "??1CGemAgentScript@GLM@@QAE@XZ" )

// Every agent made from the tree set up again (after the text was compiled again). (Stock 0x100b9ab0.)
void CGemAgentScript::SetUpAgents()
{
	for( GlmUnsignedLong i=0; i<mAgents.mCount; i++ )
		mAgents.mData[i]->SetUp( this, mAgents.mData[i]->mEntity );
}
GLM_HOOK( 0x100b9ab0, CGemAgentScript::SetUpAgents )

/*-----------------------------------------------------------------------------
	The interpreter.
-----------------------------------------------------------------------------*/

// A string of an action's: the index of its entry, added when it is not there yet. (Stock 0x100b2120: thiscall
// on the tree, which it does not use.)
static GlmUnsignedLong __stdcall AgentAddActionString( CGemAgentAction* Action, const CGemRefString& String )
{
	for( GlmUnsignedLong i=0; i<Action->mStrings.mCount; i++ )
		if( Action->mStrings.mData[i].mIndex==String.mIndex )
			return i;
	GlmUnsignedLong Index = Action->mStrings.Add( 1 );
	Action->mStrings.mData[Index] = String;
	return Index;
}
GLM_HOOK( 0x100b2120, AgentAddActionString )

//
// How long the channel's script plays, in seconds at the channel's rate (frames over frame rate, over the rate when
// it has one); Found false when the entity has no such script. Inline in the stock interpreter (SETKEEP, TIMER,
// RKEEP), the quotient kept on the x87 stack.
//
static inline float AgentScriptDuration( CGemAgentScriptContext* Agent, CGemAgentChannel& Channel, bool& Found )
{
	Found = false;
	if( !Agent->mEntity || !Channel.mScriptName.mIndex )
		return 0.f;
	IEntScript* Script = Agent->mEntity->EntityGetAnimNamed( *Channel.mScriptName );
	if( !Script || !(Script->EntScriptGetFrameRate() > 0.f) )
		return 0.f;
	float Frames = Script->EntScriptGetFrameCount();
	float Seconds = Frames / Script->EntScriptGetFrameRate();
	if( Channel.mRate > 0.f )
		Seconds = Seconds / Channel.mRate;
	Found = true;
	return Seconds;
}

//
// An action's code run for an agent: values (string indices, numbers) on Values, the channels of the open SETB
// blocks on Channels, STRB's position in StringStart; Channel gets the first channel bound. Called actions run on
// the same stacks. (Stock 0x100b5a80, `ret 0x18`.)
//
bool CGemAgentScript::RecursiveInterpretAction( CGemAgentAction* Action, CGemAgentScriptContext* Agent, FAgentStack* Values, FAgentStack* Channels, GlmLong* StringStart, GlmUnsignedLong* Channel )
{
	if( !Action || !Agent || !Action->mCode.mCount )
		return false;
	GlmUnsignedLong* Op = Action->mCode.mData;
	CGemAgentChannel* AgentChannels;
	#define AGENT_TOP_CHANNEL	Agent->mChannels.mData[Channels->Peek()]
	while( *Op )
	{
		switch( *Op )
		{
			case AGENTOP_PushString:
			{
				GlmUnsignedLong Value = Action->mStrings.mData[Op[1]].mIndex;
				Values->Push( Value );
				Op += 2;
				break;
			}
			case AGENTOP_PushInput:
			{
				GlmUnsignedLong Value = Op[2] ? Agent->mInputs.mData[Op[1]].mCurText.mIndex : Agent->mInputs.mData[Op[1]].mCurValue.mIndex;
				Values->Push( Value );
				Op += 3;
				break;
			}
			case AGENTOP_Copy:
			{
				// (The stock code passes a pointer into the stack's array, read after the array may have grown.)
				GlmUnsignedLong Value = Values->mItems.mData[Values->mTop-1];
				Values->Push( Value );
				Op++;
				break;
			}
			case AGENTOP_Pop:
				Values->Pop();
				Op++;
				break;
			case AGENTOP_CompareEqual:
			{
				CGemRefString A( Values->Pop() );
				CGemRefString B( Values->Pop() );
				GlmUnsignedLong Result = B.mIndex==A.mIndex;
				Values->Push( Result );
				Op++;
				break;
			}
			case AGENTOP_CompareNotEqual:
			{
				CGemRefString A( Values->Pop() );
				CGemRefString B( Values->Pop() );
				GlmUnsignedLong Result = B.mIndex!=A.mIndex;
				Values->Push( Result );
				Op++;
				break;
			}
			case AGENTOP_Jump:
				Op = Action->mCode.mData + Op[1];
				break;
			case AGENTOP_JumpTrue:
				if( Values->Pop() )
					Op = Action->mCode.mData + Op[1];
				else
					Op += 2;
				break;
			case AGENTOP_JumpFalse:
				if( Values->Pop() )
					Op += 2;
				else
					Op = Action->mCode.mData + Op[1];
				break;
			case AGENTOP_SetBegin:
			{
				GlmUnsignedLong Index = Op[1];
				GlmUnsignedLong Bind = Op[4];
				CGemAgentChannel& Bound = Agent->mChannels.mData[Index];
				if( Bound.mBoundLevel<Op[3] )
				{
					if( *Channel==~0u )
						*Channel = Index;
					Bound.Reset();
					for( GlmUnsignedLong i=0; i<Bound.mFollowers.mCount; i++ )
					{
						CGemAgentChannel& Follower = Agent->mChannels.mData[Bound.mFollowers.mData[i]];
						if( Follower.mLeader==(GlmLong)Index )
							Follower.Reset();
					}
					Bound.mFollowers.Empty();
					Bound.mBoundAction = Action;
					Bound.mBoundLevel = Bind;
					Channels->Push( Index );
					Op += 5;
				}
				else
					Op = Action->mCode.mData + Op[2];
				break;
			}
			case AGENTOP_SetEnd:
			{
				GlmUnsignedLong Index = Channels->Pop();
				AgentChannels = Agent->mChannels.mData;
				if( Channels->mTop )
				{
					GlmUnsignedLong Leader = Channels->mItems.mData[0];
					CGemAgentChannel& Lead = AgentChannels[Leader];
					CGemAgentChannel& Bound = AgentChannels[Index];
					Bound.mBoundTime = Lead.mBoundTime;
					Bound.mBoundLevel = Lead.mBoundLevel;
					Bound.mBoundAction = Lead.mBoundAction;
					Bound.mLeader = Leader;
					((FAgentDwordArray&)Lead.mFollowers).AddUnique( Index );
				}
				Op++;
				break;
			}
			case AGENTOP_SetKeep:
				if( Channels->mTop )
				{
					float Min = *(float*)&Op[1];
					float Max = *(float*)&Op[2];
					float Random = AgentRandomFloat();
					CGemAgentChannel& Bound = AGENT_TOP_CHANNEL;
					Bound.mBoundTime = (1.f - Random)*Min + Random*Max;
					bool Found;
					float Seconds = AgentScriptDuration( Agent, Bound, Found );
					if( Found && Seconds<120.f )
						Bound.mBoundTime = Seconds * Bound.mBoundTime;
				}
				Op += 3;
				break;
			case AGENTOP_Call:
				RecursiveInterpretAction( &mActions.mData[Op[1]], Agent, Values, Channels, StringStart, Channel );
				Op += 2;
				break;
			case AGENTOP_Script:
			{
				CGemRefString Name( Values->Pop() );
				if( Channels->mTop )
					AGENT_TOP_CHANNEL.mScriptName = Name;
				Op++;
				break;
			}
			case AGENTOP_IfHas:
			case AGENTOP_IfHasNo:
			{
				GlmUnsignedLong Result = 0;
				CGemRefString Name( Values->Pop() );
				if( Agent->mEntity && Name.mIndex )
				{
					IEntScript* Script = Agent->mEntity->EntityGetAnimNamed( *Name );
					if( Script && Script->EntScriptGetFrameRate()>0.f )
						Result = 1;
				}
				if( *Op==AGENTOP_IfHasNo )
					Result ^= 1;
				Values->Push( Result );
				Op++;
				break;
			}
			case AGENTOP_Blend:
				if( Channels->mTop )
					*(GlmUnsignedLong*)&AGENT_TOP_CHANNEL.mBlendTime = Op[1];
				Op += 2;
				break;
			case AGENTOP_Rate:
				if( Channels->mTop )
					*(GlmUnsignedLong*)&AGENT_TOP_CHANNEL.mRate = Op[1];
				Op += 2;
				break;
			case AGENTOP_Duration:
				if( Channels->mTop )
				{
					float Seconds = *(float*)&Op[1];
					CGemAgentChannel& Bound = AGENT_TOP_CHANNEL;
					if( Seconds<=0.f )
						Seconds = 1.f;
					float Rate = 1.f;
					if( Agent->mEntity && Bound.mScriptName.mIndex )
					{
						IEntScript* Script = Agent->mEntity->EntityGetAnimNamed( *Bound.mScriptName );
						if( Script && Script->EntScriptGetFrameRate()>0.f )
						{
							float Frames = Script->EntScriptGetFrameCount();
							Rate = Frames / Script->EntScriptGetFrameRate() / Seconds;
						}
					}
					Bound.mRate = Rate;
				}
				Op += 2;
				break;
			case AGENTOP_Looping:
			case AGENTOP_Restart:
			case AGENTOP_WaitBlendIn:
			case AGENTOP_WaitBlendOut:
				if( Channels->mTop )
				{
					static const GlmUnsignedLong Bits[4] = { 1, 2, 8, 0x40 };
					GlmUnsignedLong Bit = Bits[*Op-AGENTOP_Looping];
					if( Op[1] )
						AGENT_TOP_CHANNEL.mFlags |= Bit;
					else
						AGENT_TOP_CHANNEL.mFlags &= ~Bit;
				}
				Op += 2;
				break;
			case AGENTOP_BlendIn:
			case AGENTOP_BlendNull:
				if( Channels->mTop )
				{
					GlmUnsignedLong Bit = *Op==AGENTOP_BlendIn ? 0x10 : 0x20;
					if( Op[1] )
						AGENT_TOP_CHANNEL.mFlags &= ~Bit;
					else
						AGENT_TOP_CHANNEL.mFlags |= Bit;
				}
				Op += 2;
				break;
			case AGENTOP_Notify:
			{
				CGemRefString Text( Values->Pop() );
				if( Channels->mTop )
				{
					CGemAgentChannel& Bound = AGENT_TOP_CHANNEL;
					GlmUnsignedLong Index = Bound.mNotifies.Add( 1 );
					*(GlmUnsignedLong*)&Bound.mNotifies.mData[Index].mTime = Op[1];
					Bound.mNotifies.mData[Index].mText = Text;
				}
				Op += 2;
				break;
			}
			case AGENTOP_Timer:
			{
				GlmUnsignedLong Index = Agent->mTimers.AddUninitialized( 1 );
				SAgentTimer* Timer = &Agent->mTimers.mData[Index];
				*(GlmUnsignedLong*)&Timer->mTime = Op[1];
				Timer->mAction = Op[2];
				if( Channels->mTop )
				{
					CGemAgentChannel& Bound = AGENT_TOP_CHANNEL;
					bool Found;
					float Seconds = AgentScriptDuration( Agent, Bound, Found );
					if( Found && Seconds<120.f )
						Timer->mTime = Seconds * Timer->mTime;
				}
				Op += 3;
				break;
			}
			case AGENTOP_Sync:
				if( Channels->mTop )
					AGENT_TOP_CHANNEL.mSyncChannel = &Agent->mChannels.mData[Op[1]];
				Op += 2;
				break;
			case AGENTOP_Reset:
				Agent->mChannels.mData[Op[1]].Reset();
				Op += 2;
				break;
			case AGENTOP_StartFrame:
				if( Channels->mTop )
				{
					float Min = *(float*)&Op[1];
					float Max = *(float*)&Op[2];
					float Random = AgentRandomFloat();
					float Fraction = (1.f - Random)*Min + Random*Max;
					if( Fraction<0.f )
						Fraction = 0.f;
					else if( Fraction>1.f )
						Fraction = 1.f;
					AGENT_TOP_CHANNEL.mStartFraction = Fraction;
				}
				Op += 3;
				break;
			case AGENTOP_StringBegin:
				*StringStart = Values->mTop;
				Op++;
				break;
			case AGENTOP_StringEnd:
				if( *StringStart!=-1 )
				{
					CDatString Text;
					while( Values->mTop!=(GlmUnsignedLong)*StringStart )
					{
						CGemRefString Piece( Values->Pop() );
						CDatString Joined;
						Joined.Printf( (char*)"%s%s", *Piece, *Text );
						Text = Joined;
					}
					CGemRefString Result( *Text );
					AgentAddActionString( Action, Result );		// (it keeps the string)
					GlmUnsignedLong Value = Result.mIndex;
					Values->Push( Value );
					*StringStart = -1;
				}
				Op++;
				break;
			case AGENTOP_Random:
			{
				SAgentRandom& Random = Agent->mRandoms.mData[Op[1]];
				if( !(Random.mKeepTime>0.f) )
					Random.Advance( Op[2] );
				GlmUnsignedLong Value = Random.mValue;
				Values->Push( Value );
				Op += 3;
				break;
			}
			case AGENTOP_RandomCompare:
			{
				GlmUnsignedLong& Top = Values->mItems.mData[Values->mTop-1];
				GlmUnsignedLong Result;
				if( Top<Op[1] )
					Result = 1;
				else
				{
					Top -= Op[1];
					Result = 0;
				}
				Values->Push( Result );
				Op += 2;
				break;
			}
			case AGENTOP_RandomClose:
				Values->mItems.mData[Values->mTop-1] = ~0u;
				Op++;
				break;
			case AGENTOP_RandomKeep:
			{
				SAgentRandom& Random = Agent->mRandoms.mData[Op[1]];
				if( Random.mKeepTime<=0.f )
				{
					float Min = *(float*)&Op[2];
					float Max = *(float*)&Op[3];
					float R = AgentRandomFloat();
					Random.mKeepTime = (1.f - R)*Min + R*Max;
					if( Channels->mTop )
					{
						bool Found;
						float Seconds = AgentScriptDuration( Agent, AGENT_TOP_CHANNEL, Found );
						if( Found && Seconds<120.f )
							Random.mKeepTime = Seconds * Random.mKeepTime;
					}
				}
				Op += 4;
				break;
			}
			case AGENTOP_Bind:
			{
				CGemRefString Value( Values->Pop() );
				CGemRefString Name( Values->Pop() );
				if( IEntAgentInput* Input = Agent->AgentGetInputNamed( *Name ) )
				{
					Input->InputSetFlags( Input->InputGetFlags() & ~2 );
					Input->InputSetCurValue( *Value );
					Input->InputSetFlags( Input->InputGetFlags() | 2 );
				}
				Op++;
				break;
			}
			default:
				LOG_Logf( (char*)"RecursiveInterpretAction: UNKNOWN OPCODE %d", *Op );
				Op++;
				break;
		}
	}
	#undef AGENT_TOP_CHANNEL
	return true;
}
GLM_HOOK( 0x100b5a80, CGemAgentScript::RecursiveInterpretAction )

// An action run with empty stacks. (Stock 0x100b69a0.)
bool CGemAgentScript::InterpretAction( CGemAgentAction* Action, CGemAgentScriptContext* Agent, GlmUnsignedLong* Channel )
{
	FAgentStack Values;
	FAgentStack Channels;
	GlmLong StringStart = -1;
	return RecursiveInterpretAction( Action, Agent, &Values, &Channels, &StringStart, Channel );
}
GLM_HOOK( 0x100b69a0, CGemAgentScript::InterpretAction )

/*-----------------------------------------------------------------------------
	The agent's channels, inputs and random blocks.
-----------------------------------------------------------------------------*/

// (Stock 0x100b71d0; the other members are set when the channel is reset.)
CGemAgentChannel::CGemAgentChannel()
{
}
GLM_HOOK_SYM( 0x100b71d0, "??0CGemAgentChannel@GLM@@QAE@XZ" )

// (Stock 0x100b73a0.)
CGemAgentChannel::~CGemAgentChannel()
{
}
GLM_HOOK_SYM( 0x100b73a0, "??1CGemAgentChannel@GLM@@QAE@XZ" )

// Nothing bound, the script played once at rate 1 (the followers are kept). (Stock 0x100b5920.)
void CGemAgentChannel::Reset()
{
	mBoundLevel = 0;
	mBoundTime = 0.f;
	mScriptName = GlmUnsignedLong( 0 );
	mBlendTime = 0.f;
	mRate = 1.f;
	mFlags = 1;
	mNotifies.Empty();
	mBoundAction = 0;
	mSyncChannel = 0;
	mStartFraction = 0.f;
	mLeader = -1;
}
GLM_HOOK( 0x100b5920, CGemAgentChannel::Reset )

// (Stock 0x100b7230.)
GlmUnsignedLong CGemAgentChannel::ChannelGetIndex()			{ return mIndex; }
GLM_HOOK_SYM( 0x100b7230, "?ChannelGetIndex@CGemAgentChannel@GLM@@UAEKXZ" )
// (Stock 0x100b72f0.)
const char* CGemAgentChannel::ChannelGetName()				{ return *mName; }
GLM_HOOK_SYM( 0x100b72f0, "?ChannelGetName@CGemAgentChannel@GLM@@UAEPBDXZ" )
// (Stock 0x100b7320.)
const char* CGemAgentChannel::ChannelGetScriptName()		{ return *mScriptName; }
GLM_HOOK_SYM( 0x100b7320, "?ChannelGetScriptName@CGemAgentChannel@GLM@@UAEPBDXZ" )
// (Stock 0x100b7240.)
float CGemAgentChannel::ChannelGetScriptRate()				{ return mRate; }
GLM_HOOK_SYM( 0x100b7240, "?ChannelGetScriptRate@CGemAgentChannel@GLM@@UAEMXZ" )
// (Stock 0x100b7250.)
float CGemAgentChannel::ChannelGetScriptBlendTime()			{ return mBlendTime; }
GLM_HOOK_SYM( 0x100b7250, "?ChannelGetScriptBlendTime@CGemAgentChannel@GLM@@UAEMXZ" )
// (Stock 0x100b7260.)
GlmUnsignedLong CGemAgentChannel::ChannelGetFlags()			{ return mFlags; }
GLM_HOOK_SYM( 0x100b7260, "?ChannelGetFlags@CGemAgentChannel@GLM@@UAEKXZ" )
// (Stock 0x100b7270.)
IEntAgentChannel* CGemAgentChannel::ChannelGetSyncChannel()	{ return mSyncChannel; }
GLM_HOOK_SYM( 0x100b7270, "?ChannelGetSyncChannel@CGemAgentChannel@GLM@@UAEPAVIEntAgentChannel@2@XZ" )
// (Stock 0x100b7280.)
float CGemAgentChannel::ChannelGetStartFraction()			{ return mStartFraction; }
GLM_HOOK_SYM( 0x100b7280, "?ChannelGetStartFraction@CGemAgentChannel@GLM@@UAEMXZ" )
// (Stock 0x100b72c0.)
GlmUnsignedLong CGemAgentChannel::ChannelGetNotifyCount()		{ return mNotifies.mCount; }
GLM_HOOK_SYM( 0x100b72c0, "?ChannelGetNotifyCount@CGemAgentChannel@GLM@@UAEKXZ" )

// (Stock 0x100b72d0: 0 past the end.)
float CGemAgentChannel::ChannelGetNotifyTime( GlmUnsignedLong Index )
{
	if( Index>=mNotifies.mCount )
		return 0.f;
	return mNotifies.mData[Index].mTime;
}
GLM_HOOK_SYM( 0x100b72d0, "?ChannelGetNotifyTime@CGemAgentChannel@GLM@@UAEMK@Z" )

// (Stock 0x100b7350.)
const char* CGemAgentChannel::ChannelGetNotifyText( GlmUnsignedLong Index )
{
	if( Index>=mNotifies.mCount )
		return 0;
	return *mNotifies.mData[Index].mText;
}
GLM_HOOK_SYM( 0x100b7350, "?ChannelGetNotifyText@CGemAgentChannel@GLM@@UAEPBDK@Z" )

// (Stock 0x100b7290.)
float CGemAgentChannel::ChannelGetBoundTime()				{ return mBoundTime; }
GLM_HOOK_SYM( 0x100b7290, "?ChannelGetBoundTime@CGemAgentChannel@GLM@@UAEMXZ" )
// (Stock 0x100b72a0.)
IEntAgentAction* CGemAgentChannel::ChannelGetBoundAction()	{ return mBoundAction; }
GLM_HOOK_SYM( 0x100b72a0, "?ChannelGetBoundAction@CGemAgentChannel@GLM@@UAEPAVIEntAgentAction@2@XZ" )
// (Stock 0x100b72b0.)
GlmUnsignedLong CGemAgentChannel::ChannelGetBoundLevel()		{ return mBoundLevel; }
GLM_HOOK_SYM( 0x100b72b0, "?ChannelGetBoundLevel@CGemAgentChannel@GLM@@UAEKXZ" )

// (Stock 0x100b7390.)
bool CGemAgentChannel::ChannelReset()
{
	Reset();
	return true;
}
GLM_HOOK_SYM( 0x100b7390, "?ChannelReset@CGemAgentChannel@GLM@@UAE_NXZ" )

// (Stock: inline in 0x100b48e0.)
CGemAgentInput::CGemAgentInput()
{
}

// (Stock 0x100b1ff0.)
CGemAgentInput::~CGemAgentInput()
{
}
GLM_HOOK_SYM( 0x100b1ff0, "??1CGemAgentInput@GLM@@QAE@XZ" )

// (Stock 0x100b1c60.)
GlmUnsignedLong CGemAgentInput::InputGetIndex()				{ return mIndex; }
GLM_HOOK_SYM( 0x100b1c60, "?InputGetIndex@CGemAgentInput@GLM@@UAEKXZ" )
// The name of the tree's input. (Stock 0x100b1cb0.)
const char* CGemAgentInput::InputGetName()					{ return *mAgent->mScript->mInputs.mData[mIndex].mName; }
GLM_HOOK_SYM( 0x100b1cb0, "?InputGetName@CGemAgentInput@GLM@@UAEPBDXZ" )
// (Stock 0x100b1c90.)
GlmUnsignedLong CGemAgentInput::InputGetValueCount()			{ return mAgent->mScript->mInputs.mData[mIndex].mValues.mCount; }
GLM_HOOK_SYM( 0x100b1c90, "?InputGetValueCount@CGemAgentInput@GLM@@UAEKXZ" )

// (Stock 0x100b1ce0.)
const char* CGemAgentInput::InputGetValueName( GlmUnsignedLong Index )
{
	SAgentInputDef& Def = mAgent->mScript->mInputs.mData[mIndex];
	if( Index>=Def.mValues.mCount )
		return 0;
	return *Def.mValues.mData[Index].mName;
}
GLM_HOOK_SYM( 0x100b1ce0, "?InputGetValueName@CGemAgentInput@GLM@@UAEPBDK@Z" )

//
// A value of the input's made current, unless the input is locked or bound (flags 3). When the tree has a
// transition block for the input, its action from the old value to the new one is called first (not when the
// change comes from such an action). (Stock 0x100b1d30.)
//
bool CGemAgentInput::InputSetCurValue( const char* Value )
{
	if( mFlags & 3 )
		return false;
	CGemRefString New( Value );
	if( mCurValue.mIndex==New.mIndex )
		return true;
	SAgentInputDef& Def = mAgent->mScript->mInputs.mData[mIndex];
	GlmUnsignedLong Count = Def.mValues.mCount;
	GlmUnsignedLong To;
	for( To=0; To<Count; To++ )
		if( New.mIndex==Def.mValues.mData[To].mName.mIndex )
			break;
	if( To>=Count )
		return false;
	if( Def.mTransitions.mCount && !(mFlags & 4) )
	{
		GlmUnsignedLong From;
		for( From=0; From<Count; From++ )
			if( mCurValue.mIndex==Def.mValues.mData[From].mName.mIndex )
				break;
		CGemRefString Transition( Def.mTransitions.mData[Count*From + To] );
		if( Transition.mIndex )
		{
			if( IEntAgentAction* Action = mAgent->AgentGetActionNamed( *Transition ) )
			{
				mFlags |= 4;
				Action->ActionCall( mAgent );
				mFlags &= ~4;
			}
		}
	}
	mCurValue = New;
	mCurText = Def.mValues.mData[To].mText;
	return true;
}
GLM_HOOK_SYM( 0x100b1d30, "?InputSetCurValue@CGemAgentInput@GLM@@UAE_NPBD@Z" )

// (Stock 0x100b1fc0.)
const char* CGemAgentInput::InputGetCurValue()				{ return *mCurValue; }
GLM_HOOK_SYM( 0x100b1fc0, "?InputGetCurValue@CGemAgentInput@GLM@@UAEPBDXZ" )
// (Stock 0x100b1c70.)
bool CGemAgentInput::InputSetFlags( GlmUnsignedLong Flags )	{ mFlags = Flags; return true; }
GLM_HOOK_SYM( 0x100b1c70, "?InputSetFlags@CGemAgentInput@GLM@@UAE_NK@Z" )
// (Stock 0x100b1c80.)
GlmUnsignedLong CGemAgentInput::InputGetFlags()				{ return mFlags; }
GLM_HOOK_SYM( 0x100b1c80, "?InputGetFlags@CGemAgentInput@GLM@@UAEKXZ" )

// (Stock: inline in 0x100b1550/0x100b15e0: the rest is set when the agent is set up.)
SAgentRandom::SAgentRandom()
{
}

// The order shuffled Times times: each place swapped with a random one. (Stock 0x100b01c0.)
void SAgentRandom::Shuffle( GlmUnsignedLong Times )
{
	for( ; Times; Times-- )
	{
		for( GlmUnsignedLong i=0; i<mOrder.mCount; i++ )
		{
			unsigned char Other = (unsigned char)( GlmRandom() % mOrder.mCount );
			unsigned char Swap = mOrder.mData[i];
			mOrder.mData[i] = mOrder.mData[Other];
			mOrder.mData[Other] = Swap;
		}
	}
}
GLM_HOOK( 0x100b01c0, SAgentRandom::Shuffle )

// The next choice of Total (the order is made at the first). (Stock 0x100b0d30.)
void SAgentRandom::Advance( GlmUnsignedLong Total )
{
	if( !mOrder.mCount )
	{
		mOrder.SetCountExact( Total );
		for( GlmUnsignedLong i=0; i<Total; i++ )
			mOrder.mData[i] = (unsigned char)i;
		Shuffle( 3 );
	}
	if( mOrder.mCount!=Total )
	{
		LOG_Logf( (char*)"CGemAgentScriptContext::SRandom::Advance : Chance total mismatch" );
		return;
	}
	if( mOrder.mCount<=mNext )
	{
		Shuffle( 1 );
		mNext = 0;
	}
	mValue = mOrder.mData[mNext];
	mNext++;
}
GLM_HOOK( 0x100b0d30, SAgentRandom::Advance )

// (Stock: inline in 0x100b6e80/0x100b6f20.)
SAgentImmediate::SAgentImmediate()
{
}

// (Stock 0x100b59f0: the members, then out of the list; the order does not matter.)
SAgentImmediate::~SAgentImmediate()
{
	ListUnlink();
}
GLM_HOOK_SYM( 0x100b59f0, "??1SAgentImmediate@GLM@@QAE@XZ" )

/*-----------------------------------------------------------------------------
	The agent.
-----------------------------------------------------------------------------*/

// Not set up yet. (Stock 0x100b9c30.)
CGemAgentScriptContext::CGemAgentScriptContext()
:	mEntity( 0 )
,	mScript( 0 )
,	mSetUpCount( 0 )
{
}
GLM_HOOK_SYM( 0x100b9c30, "??0CGemAgentScriptContext@GLM@@QAE@XZ" )

// (Stock 0x100bb700.)
CGemAgentScriptContext::~CGemAgentScriptContext()
{
	SetUp( 0, 0 );
}
GLM_HOOK_SYM( 0x100bb700, "??1CGemAgentScriptContext@GLM@@QAE@XZ" )

//
// The agent made the tree's for the entity: everything it had let go of; channels (the tree's, then the names the
// entity's script groups gave), inputs at their first values, random blocks, the immediate actions' four places.
// False without a tree. (Stock 0x100b9580, `ret 8`.)
//
bool CGemAgentScriptContext::SetUp( CGemAgentScript* Script, REntEntity* Entity )
{
	bool Moved = false;
	if( Script!=mScript )
	{
		Moved = true;
		if( mScript )
		{
			CGemAgentScriptContext* This = this;
			((FAgentDwordArray&)mScript->mAgents).RemoveItem( (GlmUnsignedLong&)This );
		}
	}
	mScript = Script;
	mEntity = Entity;
	mSetUpCount++;
	mChannels.Empty();
	mInputs.Empty();
	mRandoms.Empty();
	mImmediateList.ListUnlink();
	mImmediates.Empty();
	mTimers.Empty();
	if( !mScript )
		return false;
	if( Moved )
	{
		CGemAgentScriptContext* This = this;
		((FAgentDwordArray&)mScript->mAgents).AddUnique( (GlmUnsignedLong&)This );
	}
	if( mScript->mChannels.mCount )
	{
		mChannels.Add( mScript->mChannels.mCount );
		for( GlmUnsignedLong i=0; i<mChannels.mCount; i++ )
		{
			CGemAgentChannel& Channel = mChannels.mData[i];
			Channel.mName = mScript->mChannels.mData[i];
			Channel.mIndex = i;
			Channel.Reset();
		}
	}
	if( mChannelNames.mCount )
	{
		GlmUnsignedLong First = mChannels.Add( mChannelNames.mCount );
		for( GlmUnsignedLong i=0; i<mChannelNames.mCount; i++ )
		{
			CGemAgentChannel& Channel = mChannels.mData[First+i];
			Channel.mName = mChannelNames.mData[i];
			Channel.mIndex = First+i;
			Channel.Reset();
		}
	}
	if( mScript->mInputs.mCount )
	{
		mInputs.Add( mScript->mInputs.mCount );
		for( GlmUnsignedLong i=0; i<mInputs.mCount; i++ )
		{
			CGemAgentInput& Input = mInputs.mData[i];
			SAgentInputDef& Def = mScript->mInputs.mData[i];
			Input.mAgent = this;
			Input.mIndex = i;
			Input.mFlags = Def.mFlags;
			Input.mCurValue = Def.mValues.mData[0].mName;
			Input.mCurText = Def.mValues.mData[0].mText;
		}
	}
	if( mScript->mRandomCount )
	{
		mRandoms.Add( mScript->mRandomCount );
		for( GlmUnsignedLong i=0; i<mRandoms.mCount; i++ )
		{
			mRandoms.mData[i].mValue = 0;
			mRandoms.mData[i].mKeepTime = 0.f;
			mRandoms.mData[i].mNext = 0;
		}
	}
	mImmediates.Add( 4 );
	for( GlmUnsignedLong i=0; i<mImmediates.mCount; i++ )
		mImmediates.mData[i].ListLinkBefore( &mImmediateList );
	return true;
}
GLM_HOOK( 0x100b9580, CGemAgentScriptContext::SetUp )

//
// Time passes: restarting channels toggle their flag 4; bound times, random blocks' keep times and timers run down;
// a channel whose time is out is reset, a timer's action is called. False without a tree. (Stock 0x100ba750; the
// table's slot 3, 0x100ba740, jumps here.)
//
bool CGemAgentScriptContext::Update( float DeltaSeconds )
{
	if( !mScript )
		return false;
	for( GlmUnsignedLong i=0; i<mChannels.mCount; i++ )
	{
		CGemAgentChannel& Channel = mChannels.mData[i];
		if( Channel.mFlags & 2 )
			Channel.mFlags = ( Channel.mFlags & 4 ) ? Channel.mFlags & ~6 : Channel.mFlags | 4;
		if( Channel.mBoundTime>0.f )
		{
			Channel.mBoundTime = Channel.mBoundTime - DeltaSeconds;
			if( Channel.mBoundTime<0.f )
				Channel.mBoundTime = 0.f;
		}
		if( Channel.mBoundTime<=0.f )
			Channel.Reset();
	}
	for( GlmUnsignedLong i=0; i<mRandoms.mCount; i++ )
	{
		SAgentRandom& Random = mRandoms.mData[i];
		if( Random.mKeepTime>0.f )
		{
			Random.mKeepTime = Random.mKeepTime - DeltaSeconds;
			if( Random.mKeepTime<0.f )
				Random.mKeepTime = 0.f;
		}
	}
	for( GlmUnsignedLong i=0; i<mTimers.mCount; i++ )
	{
		mTimers.mData[i].mTime = mTimers.mData[i].mTime - DeltaSeconds;
		if( mTimers.mData[i].mTime<=0.f )
		{
			IEntAgentAction* Action = &mScript->mActions.mData[mTimers.mData[i].mAction];
			Action->ActionCall( this );
			__builtin_memmove( &mTimers.mData[i], &mTimers.mData[i+1], (mTimers.mCount-i)*8 - 8 );
			mTimers.mCount--;
			i--;
		}
	}
	return true;
}
GLM_HOOK( 0x100ba750, CGemAgentScriptContext::Update )

// (Stock 0x100bb6e0.)
bool CGemAgentScriptContext::AgentDestroy()
{
	if( this )
	{
		this->~CGemAgentScriptContext();
		AgentFree( this );
	}
	return true;
}
GLM_HOOK_SYM( 0x100bb6e0, "?AgentDestroy@CGemAgentScriptContext@GLM@@UAE_NXZ" )

// (Stock 0x100b9d10.)
GlmUnsignedLong CGemAgentScriptContext::AgentGetSetUpCount()	{ return mSetUpCount; }
GLM_HOOK_SYM( 0x100b9d10, "?AgentGetSetUpCount@CGemAgentScriptContext@GLM@@UAEKXZ" )
// (Stock 0x100b9d20.)
REntEntity* CGemAgentScriptContext::AgentGetEntity()		{ return mEntity; }
GLM_HOOK_SYM( 0x100b9d20, "?AgentGetEntity@CGemAgentScriptContext@GLM@@UAEPAVREntEntity@2@XZ" )

// (Stock 0x100ba740.)
bool CGemAgentScriptContext::AgentUpdate( float DeltaSeconds )
{
	return Update( DeltaSeconds );
}
GLM_HOOK_SYM( 0x100ba740, "?AgentUpdate@CGemAgentScriptContext@GLM@@UAE_NM@Z" )

//
// The tree's test for Name (onpress, or onrelease with Release): its binds and calls, in order. False when there is
// none. (Stock 0x100b9dc0, `ret 8`.)
//
bool CGemAgentScriptContext::AgentTest( const char* Name, bool Release )
{
	CGemRefString Key( Name );
	for( GlmUnsignedLong i=0; i<mScript->mTests.mCount; i++ )
	{
		SAgentTest& Test = mScript->mTests.mData[i];
		if( Test.mName.mIndex!=Key.mIndex || Test.mRelease!=Release )
			continue;
		for( GlmUnsignedLong j=0; j<Test.mItems.mCount; j++ )
		{
			SAgentTestItem& Item = Test.mItems.mData[j];
			if( !Item.mAction.mIndex )
			{
				if( IEntAgentInput* Input = AgentGetInputNamed( *Item.mInput ) )
					Input->InputSetCurValue( *Item.mValue );
			}
			else if( IEntAgentAction* Action = AgentGetActionNamed( *Item.mAction ) )
				Action->ActionCall( this );
		}
		return true;
	}
	return false;
}
GLM_HOOK_SYM( 0x100b9dc0, "?AgentTest@CGemAgentScriptContext@GLM@@UAE_NPBD_N@Z" )

// (Stock 0x100b9d30.)
GlmUnsignedLong CGemAgentScriptContext::AgentGetChannelCount()	{ return mChannels.mCount; }
GLM_HOOK_SYM( 0x100b9d30, "?AgentGetChannelCount@CGemAgentScriptContext@GLM@@UAEKXZ" )

// (Stock 0x100b9d40.)
IEntAgentChannel* CGemAgentScriptContext::AgentGetChannel( GlmUnsignedLong Index )
{
	if( Index>=mChannels.mCount )
		return 0;
	return &mChannels.mData[Index];
}
GLM_HOOK_SYM( 0x100b9d40, "?AgentGetChannel@CGemAgentScriptContext@GLM@@UAEPAVIEntAgentChannel@2@K@Z" )

// (Stock 0x100b9fa0.)
IEntAgentChannel* CGemAgentScriptContext::AgentGetChannelNamed( const char* Name )
{
	CGemRefString Key( Name );
	for( GlmUnsignedLong i=0; i<mChannels.mCount; i++ )
		if( mChannels.mData[i].mName.mIndex==Key.mIndex )
			return &mChannels.mData[i];
	return 0;
}
GLM_HOOK_SYM( 0x100b9fa0, "?AgentGetChannelNamed@CGemAgentScriptContext@GLM@@UAEPAVIEntAgentChannel@2@PBD@Z" )

// (Stock 0x100b9d60.)
GlmUnsignedLong CGemAgentScriptContext::AgentGetInputCount()	{ return mInputs.mCount; }
GLM_HOOK_SYM( 0x100b9d60, "?AgentGetInputCount@CGemAgentScriptContext@GLM@@UAEKXZ" )

// (Stock 0x100b9d70.)
IEntAgentInput* CGemAgentScriptContext::AgentGetInput( GlmUnsignedLong Index )
{
	if( Index>=mInputs.mCount )
		return 0;
	return &mInputs.mData[Index];
}
GLM_HOOK_SYM( 0x100b9d70, "?AgentGetInput@CGemAgentScriptContext@GLM@@UAEPAVIEntAgentInput@2@K@Z" )

// By the tree's names of the inputs. (Stock 0x100ba0a0.)
IEntAgentInput* CGemAgentScriptContext::AgentGetInputNamed( const char* Name )
{
	CGemRefString Key( Name );
	for( GlmUnsignedLong i=0; i<mInputs.mCount; i++ )
		if( mScript->mInputs.mData[i].mName.mIndex==Key.mIndex )
			return &mInputs.mData[i];
	return 0;
}
GLM_HOOK_SYM( 0x100ba0a0, "?AgentGetInputNamed@CGemAgentScriptContext@GLM@@UAEPAVIEntAgentInput@2@PBD@Z" )

// The tree's actions. (Stock 0x100b9d90.)
GlmUnsignedLong CGemAgentScriptContext::AgentGetActionCount()
{
	return mScript ? mScript->mActions.mCount : 0;
}
GLM_HOOK_SYM( 0x100b9d90, "?AgentGetActionCount@CGemAgentScriptContext@GLM@@UAEKXZ" )

// (Stock 0x100b9da0.)
IEntAgentAction* CGemAgentScriptContext::AgentGetAction( GlmUnsignedLong Index )
{
	if( !mScript || Index>=mScript->mActions.mCount )
		return 0;
	return &mScript->mActions.mData[Index];
}
GLM_HOOK_SYM( 0x100b9da0, "?AgentGetAction@CGemAgentScriptContext@GLM@@UAEPAVIEntAgentAction@2@K@Z" )

// (Stock 0x100ba1a0.)
IEntAgentAction* CGemAgentScriptContext::AgentGetActionNamed( const char* Name )
{
	if( !mScript )
		return 0;
	CGemRefString Key( Name );
	for( GlmUnsignedLong i=0; i<mScript->mActions.mCount; i++ )
		if( mScript->mActions.mData[i].mName.mIndex==Key.mIndex )
			return &mScript->mActions.mData[i];
	return 0;
}
GLM_HOOK_SYM( 0x100ba1a0, "?AgentGetActionNamed@CGemAgentScriptContext@GLM@@UAEPAVIEntAgentAction@2@PBD@Z" )

// An action given as text, compiled (and kept) and run: the bound time of the first channel it binds. (Stock
// 0x100bb0a0.)
float CGemAgentScriptContext::AgentExecuteImmediateAction( const char* Text )
{
	GlmUnsignedLong Channel = ~0u;
	if( !mScript->ImmediateAction( Text, this, &Channel ) )
		LOG_Logf( (char*)"EntAgentExecuteImmediateAction: CGemAgentScript::ImmediateAction failed" );
	else if( Channel!=~0u )
		return mChannels.mData[Channel].mBoundTime;
	return 0.f;
}
GLM_HOOK_SYM( 0x100bb0a0, "?AgentExecuteImmediateAction@CGemAgentScriptContext@GLM@@UAEMPBD@Z" )

//
// The saved state (version 2): the channels by name (binding, script, blend, rate, flags, notifies, followers,
// bound action, sync channel, start fraction, leader), the inputs' values and lock bits, the timers by action
// name. (Stock 0x100ba2b0.)
//
bool CGemAgentScriptContext::AgentSaveState( IFileWrite* File )
{
	if( !File )
		return false;
	AgentWriteDword( File, 2 );
	GlmUnsignedLong ChannelCount = mChannels.mCount;
	AgentWriteDword( File, ChannelCount );
	for( GlmUnsignedLong i=0; i<ChannelCount; i++ )
	{
		CGemAgentChannel& Channel = mChannels.mData[i];
		AgentWriteText( File, *Channel.mName );
		AgentWriteDword( File, Channel.mBoundLevel );
		AgentWriteFloat( File, Channel.mBoundTime );
		AgentWriteText( File, *Channel.mScriptName );
		AgentWriteFloat( File, Channel.mBlendTime );
		AgentWriteFloat( File, Channel.mRate );
		AgentWriteDword( File, Channel.mFlags );
		GlmUnsignedLong NotifyCount = Channel.mNotifies.mCount;
		AgentWriteDword( File, NotifyCount );
		for( GlmUnsignedLong j=0; j<NotifyCount; j++ )
		{
			AgentWriteFloat( File, Channel.mNotifies.mData[j].mTime );
			AgentWriteText( File, *Channel.mNotifies.mData[j].mText );
		}
		GlmUnsignedLong FollowerCount = Channel.mFollowers.mCount;
		AgentWriteDword( File, FollowerCount );
		for( GlmUnsignedLong j=0; j<FollowerCount; j++ )
			AgentWriteText( File, *mChannels.mData[Channel.mFollowers.mData[j]].mName );
		CDatString ActionName;
		if( Channel.mBoundAction )
			ActionName = Channel.mBoundAction->ActionGetName();
		AgentWriteText( File, *ActionName );
		CDatString SyncName;
		if( Channel.mSyncChannel )
			SyncName = Channel.mSyncChannel->ChannelGetName();
		AgentWriteText( File, *SyncName );
		AgentWriteFloat( File, Channel.mStartFraction );
		AgentWriteText( File, Channel.mLeader<0 ? 0 : *mChannels.mData[Channel.mLeader].mName );
	}
	GlmUnsignedLong InputCount = mInputs.mCount;
	AgentWriteDword( File, InputCount );
	for( GlmUnsignedLong i=0; i<InputCount; i++ )
	{
		CGemAgentInput& Input = mInputs.mData[i];
		AgentWriteText( File, Input.InputGetName() );
		AgentWriteText( File, *Input.mCurValue );
		AgentWriteDword( File, Input.mFlags & 1 );
	}
	GlmUnsignedLong TimerCount = mTimers.mCount;
	AgentWriteDword( File, TimerCount );
	for( GlmUnsignedLong i=0; i<TimerCount; i++ )
	{
		AgentWriteText( File, *mScript->mActions.mData[mTimers.mData[i].mAction].mName );
		AgentWriteFloat( File, mTimers.mData[i].mTime );
	}
	return true;
}
GLM_HOOK_SYM( 0x100ba2b0, "?AgentSaveState@CGemAgentScriptContext@GLM@@UAE_NPAVIFileWrite@2@@Z" )

//
// The saved state read back (versions 1 and 2; 1 has no leaders). Channels, inputs and actions the agent does not
// have are read into a channel and an input of the stack and dropped. (Stock 0x100ba900.)
//
bool CGemAgentScriptContext::AgentLoadState( IFileRead* File )
{
	if( !File || !File->FileRead( &GAgentReadDword(), 4 ) )
		return false;
	GlmUnsignedLong Version = GAgentReadDword();
	if( !Version || Version>2 )
		return false;
	CGemAgentChannel Dropped;
	GlmUnsignedLong ChannelCount = AgentReadDword( File );
	for( GlmUnsignedLong i=0; i<ChannelCount; i++ )
	{
		CGemAgentChannel* Channel = (CGemAgentChannel*)AgentGetChannelNamed( EntReadText( File ) );
		if( !Channel )
			Channel = &Dropped;
		Channel->mBoundLevel = AgentReadDword( File );
		Channel->mBoundTime = AgentReadFloat( File );
		Channel->mScriptName = EntReadText( File );
		Channel->mBlendTime = AgentReadFloat( File );
		Channel->mRate = AgentReadFloat( File );
		Channel->mFlags = AgentReadDword( File );
		GlmUnsignedLong NotifyCount = AgentReadDword( File );
		Channel->mNotifies.Empty();
		if( NotifyCount )
		{
			Channel->mNotifies.Add( NotifyCount );
			for( GlmUnsignedLong j=0; j<NotifyCount; j++ )
			{
				CGemAgentChannel::SNotify* Notify = &Channel->mNotifies.mData[j];
				Notify->mTime = AgentReadFloat( File );
				Notify->mText = EntReadText( File );
			}
		}
		GlmUnsignedLong FollowerCount = AgentReadDword( File );
		Channel->mFollowers.Empty();
		for( ; FollowerCount; FollowerCount-- )
		{
			if( CGemAgentChannel* Follower = (CGemAgentChannel*)AgentGetChannelNamed( EntReadText( File ) ) )
			{
				GlmUnsignedLong Index = Channel->mFollowers.AddUninitialized( 1 );
				Channel->mFollowers.mData[Index] = Follower->mIndex;
			}
		}
		Channel->mBoundAction = 0;
		CDatString ActionName;
		ActionName = EntReadText( File );
		if( ActionName.mCount && ActionName.mCount-1 )
			Channel->mBoundAction = AgentGetActionNamed( *ActionName );
		Channel->mSyncChannel = 0;
		CDatString SyncName;
		SyncName = EntReadText( File );
		if( SyncName.mCount && SyncName.mCount-1 )
			Channel->mSyncChannel = AgentGetChannelNamed( *SyncName );
		Channel->mStartFraction = AgentReadFloat( File );
		Channel->mLeader = -1;
		if( Version>=2 )
		{
			CDatString LeaderName;
			LeaderName = EntReadText( File );
			if( LeaderName.mCount && LeaderName.mCount-1 )
				if( CGemAgentChannel* Leader = (CGemAgentChannel*)AgentGetChannelNamed( *LeaderName ) )
					Channel->mLeader = Leader->mIndex;
		}
	}
	CGemAgentInput DroppedInput;
	GlmUnsignedLong InputCount = AgentReadDword( File );
	for( GlmUnsignedLong i=0; i<InputCount; i++ )
	{
		CGemAgentInput* Input = (CGemAgentInput*)AgentGetInputNamed( EntReadText( File ) );
		CDatString Value;
		Value = EntReadText( File );
		GlmUnsignedLong Flags = AgentReadDword( File );
		if( !Input )
			continue;
		bool Bound = ( Input->mFlags >> 1 ) & 1;
		Input->mFlags = 0;
		Input->InputSetCurValue( *Value );
		Input->mFlags = Flags;
		if( Bound )
			Input->mFlags = Flags | 2;
	}
	GlmUnsignedLong TimerCount = AgentReadDword( File );
	mTimers.Empty();
	for( ; TimerCount; TimerCount-- )
	{
		CDatString ActionName;
		ActionName = EntReadText( File );
		GlmUnsignedLong Time = File->FileRead( &GAgentReadFloat(), 4 ) ? *(GlmUnsignedLong*)&GAgentReadFloat() : 0;
		if( !mScript )
			continue;
		CGemRefString Key( *ActionName );
		GlmUnsignedLong Action;
		for( Action=0; Action<mScript->mActions.mCount; Action++ )
			if( mScript->mActions.mData[Action].mName.mIndex==Key.mIndex )
				break;
		if( Action!=mScript->mActions.mCount )
		{
			GlmUnsignedLong Index = mTimers.AddUninitialized( 1 );
			mTimers.mData[Index].mAction = Action;
			*(GlmUnsignedLong*)&mTimers.mData[Index].mTime = Time;
		}
	}
	return true;
}
GLM_HOOK_SYM( 0x100ba900, "?AgentLoadState@CGemAgentScriptContext@GLM@@UAE_NPAVIFileRead@2@@Z" )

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
bool RGemAgentData::GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version )
{
	if( !File || Version!=GemObjDataGetVersion() )
		return false;
	IGemAttrTable* Attrs = GlmCast<RGemObject>( mParent )->mAttributes;
	GlmUnsignedLong Length = Attrs->AttrGetInt( Attrs->AttrFind( "TextLength", 0 ), 0 );
	if( !Length )
		return true;
	mText.SetCountExact( Length+1 );		// (stock 0x1006df00)
	File->FileRead( mText.mData, Length );
	mText.mData[Length] = 0;
	RGemObject* Object = GlmCast<RGemObject>( mParent );
	char* Text = mText.mData;
	const char* Name = Object->GemItemGetName();
	RGemAgent* Agent = GlmCast<RGemAgent>( mParent );
	if( !Agent->mScript.Compile( Text, Name ) )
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
	GlmUnsignedLong Length = Attrs->AttrGetInt( Attrs->AttrFind( "TextLength", 0 ), 0 );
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
	GEM_AgentScriptParser();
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
}
GLM_HOOK_SYM( 0x100bb7b0, "??0RGemAgent@GLM@@QAE@XZ" )

// (Stock 0x100bb800.)
RGemAgent::~RGemAgent()
{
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
	if( !mScript.mActions.mCount )
		return 0;
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(CGemAgentScriptContext) );
	CGemAgentScriptContext* Agent = Memory ? GlmConstruct<CGemAgentScriptContext>( Memory ) : 0;
	Agent->mChannelNames = Channels;		// (stock 0x10089dc0)
	if( !Agent->SetUp( &mScript, Entity ) )
	{
		Agent->AgentDestroy();
		return 0;
	}
	return Agent;
}
GLM_HOOK_SYM( 0x100bb480, "?GemAgentCreateEntAgent@RGemAgent@GLM@@UAEPAVIEntAgent@2@PAVREntEntity@2@AAV?$TDatArray@VCGemRefString@GLM@@@2@@Z" )

/*-----------------------------------------------------------------------------
	The GAL compiler: the parse tree (FEAST, GEM_AgentScriptParser's grammar
	and node tags) walked into the rule tree; actions compiled to byte code
	in a memory file. Errors are thrown (a 0x100-character text; stock throw
	info 0x1023de38) and caught by Compile, which logs them and leaves the
	tree empty, or by CompileAction for an immediate action.
-----------------------------------------------------------------------------*/

// What the compiler throws.
struct XAgentCompileError
{
	char	mText[0x100];
};

// The names of the grammar's node tags, for the error texts (stock 0x1026f028).
static const char* const GAgentNodeTagNames[0x32] =
{
	"(None)", "Identifier", "String", "Integer", "Float", "List", "Channels", "Channel", "Inputs", "InputExternal",
	"InputLocal", "InputValue", "Action", "Transition", "TransItem", "If", "Or", "And", "Equals", "NotEquals", "Set",
	"Force", "Random", "Chance", "Ifhas", "Ifhasno", "Return", "Call", "Script", "Blend", "Rate", "Duration",
	"Looping", "Restart", "WaitBlendIn", "WaitBlendOut", "BlendIn", "BlendNull", "Notify", "Timer", "SyncChannel",
	"ResetChannel", "StartFrame", "Keepchance", "Keepset", "ParamStr", "Test", "OnPress", "OnRelease", "Bind",
};

// Text: Fmt formatted with the arguments that follow it. The stock code has STR_Va do it (into its buffer), which
// finds the arguments on the stack behind Fmt, where 32-bit x86 passes them; natively a va_list finds them (into a
// buffer of the function's own: the text is used at once).
#if U2_STOCK_ABI
#define AGENT_VA_TEXT(Text,Fmt) char* Text = STR_Va( Fmt, 0 )
#else
#define AGENT_VA_TEXT(Text,Fmt) char Text[5120]; { va_list Args; va_start( Args, Fmt ); vsnprintf( Text, sizeof(Text), Fmt, Args ); va_end( Args ); }
#endif

// The error text formatted into a 0x100-character buffer (the exception's constructor; stock 0x100ad9c0, in part 2's
// range: what it is given is formatted again).
static char* __cdecl AgentErrorText( char* Buffer, char* Fmt, ... )
{
	AGENT_VA_TEXT( Text, Fmt );
	strncpy( Buffer, Text, 0x100 );
	return Buffer;
}
GLM_HOOK( 0x100ad9c0, AgentErrorText )

// (Stock 0x100ad9f0 and 0x100ada10, in part 2's range.)
static char* __cdecl AgentErrorf( char* Buffer, char* Fmt, ... )
{
	AGENT_VA_TEXT( Text, Fmt );
	AgentErrorText( Buffer, Text );
	return Buffer;
}
GLM_HOOK( 0x100ad9f0, AgentErrorf )
GLM_HOOK( 0x100ada10, AgentErrorf )

// Thrown with the text formatted (the stock code formats with 0x100ada10, then copies the buffer into the exception).
static void AgentThrowf( const char* Fmt, ... )
{
	XAgentCompileError Error;
	va_list Args;
	va_start( Args, Fmt );
	vsprintf( Error.mText, Fmt, Args );
	va_end( Args );
	Error.mText[sizeof(Error.mText)-1] = 0;
	throw Error;
}

// A node's token text ("%0.*s" of the lexeme), without its first and last characters (a string's quotes) when
// Quoted. (Inline in each stock walker; their buffers are 0x100 characters.)
static const char* AgentNodeText( FEAST::IPrsNode* Node, char* Buffer, bool Quoted )
{
	FEAST::SLexToken* Token = Node->NodeGetToken();
	int Length = Quoted ? (int)Token->mLexemeLen - 2 : (int)Token->mLexemeLen;
	if( Length>0xff )
		Length = 0xff;
	sprintf( Buffer, "%0.*s", Length, Quoted ? Token->mLexeme+1 : Token->mLexeme );
	return Buffer;
}
static inline bool AgentNodeIs( FEAST::IPrsNode* Node, GlmUnsignedLong Tag )
{
	return Node && Node->NodeGetTag()==Tag && Node->NodeGetToken();
}

// The code written: a dword, a float's bits.
static inline void AgentEmit( IFileReadWrite* Code, GlmUnsignedLong Value )	{ Code->FileWrite( &Value, 4 ); }
static inline void AgentEmitFloat( IFileReadWrite* Code, float Value )		{ Code->FileWrite( &Value, 4 ); }
static inline GlmUnsignedLong AgentCodeSize( IFileReadWrite* Code )			{ return Code->FileGetSize(); }

// A jump's operand (written at byte At) made the position Position (both in bytes; the code counts dwords).
// (Stock 0x100ae7e0, in part 2's range.)
static void __cdecl AgentPatch( IFileReadWrite* Code, GlmUnsignedLong At, GlmUnsignedLong Position )
{
	*(GlmUnsignedLong*)( (char*)Code->FileGetData() + (At & ~3u) ) = Position >> 2;
}
GLM_HOOK( 0x100ae7e0, AgentPatch )

// The global block with Tag below Node (the first; a second is an error). (Stock 0x100ae550 channels,
// 0x100ae5f0 inputs, 0x100ae810 tests, in part 2's range.)
static void AgentFindBlock( FEAST::IPrsNode* Node, FEAST::IPrsNode** Found, GlmUnsignedLong Tag, const char* Multiple )
{
	if( !Node )
		return;
	if( Node->NodeGetTag()==Tag )
	{
		if( *Found )
			AgentThrowf( Multiple );
		*Found = Node;
		return;
	}
	for( GlmUnsignedLong i=0; i<Node->NodeGetChildCount(); i++ )
		AgentFindBlock( Node->NodeGetChild( i ), Found, Tag, Multiple );
}
static void __cdecl AgentFindChannelsBlock( FEAST::IPrsNode* Node, FEAST::IPrsNode** Found )	{ AgentFindBlock( Node, Found, 6, "Multiple \"channels\" blocks found" ); }
static void __cdecl AgentFindInputsBlock( FEAST::IPrsNode* Node, FEAST::IPrsNode** Found )		{ AgentFindBlock( Node, Found, 8, "Multiple \"inputs\" blocks found" ); }
static void __cdecl AgentFindTestBlock( FEAST::IPrsNode* Node, FEAST::IPrsNode** Found )		{ AgentFindBlock( Node, Found, 0x2e, "Multiple \"test\" blocks found" ); }
GLM_HOOK( 0x100ae550, AgentFindChannelsBlock )
GLM_HOOK( 0x100ae5f0, AgentFindInputsBlock )
GLM_HOOK( 0x100ae810, AgentFindTestBlock )

// An INTEGER node's value, else 0. (Stock 0x100ae690, in part 2's range.)
static GlmLong __cdecl AgentNodeInt( CGemAgentAction* Action, FEAST::IPrsNode* Node )
{
	char Buffer[0x100];
	if( !AgentNodeIs( Node, 3 ) )
		return 0;
	return atoi( AgentNodeText( Node, Buffer, false ) );
}
GLM_HOOK( 0x100ae690, AgentNodeInt )

// A number node's value (INTEGER or FLOAT), else 0. (Stock 0x100ae740, in part 2's range.)
static double __cdecl AgentNodeFloat( CGemAgentAction* Action, FEAST::IPrsNode* Node )
{
	char Buffer[0x100];
	if( !Node || !Node->NodeGetToken() )
		return 0.f;
	return atof( AgentNodeText( Node, Buffer, false ) );
}
GLM_HOOK( 0x100ae740, AgentNodeFloat )

// Lookups by name: a channel, an input, an input's value, an action; the index in Index. (Stock 0x100b0220,
// 0x100b0260 = 0x100b0320, 0x100b02a0 = 0x100b0360, 0x100b02e0 = 0x100b03a0.)
static bool __cdecl AgentFindChannel( CGemAgentScript* Script, const CGemRefString* Name, GlmUnsignedLong* Index )
{
	for( GlmUnsignedLong i=0; i<Script->mChannels.mCount; i++ )
		if( Script->mChannels.mData[i].mIndex==Name->mIndex )
		{
			if( Index )
				*Index = i;
			return true;
		}
	return false;
}
GLM_HOOK( 0x100b0220, AgentFindChannel )
static bool __cdecl AgentFindInput( CGemAgentScript* Script, const CGemRefString* Name, GlmUnsignedLong* Index )
{
	for( GlmUnsignedLong i=0; i<Script->mInputs.mCount; i++ )
		if( Script->mInputs.mData[i].mName.mIndex==Name->mIndex )
		{
			if( Index )
				*Index = i;
			return true;
		}
	return false;
}
GLM_HOOK( 0x100b0260, AgentFindInput )
GLM_HOOK( 0x100b0320, AgentFindInput )
static bool __cdecl AgentFindValue( SAgentInputDef* Input, const CGemRefString* Name, GlmUnsignedLong* Index )
{
	for( GlmUnsignedLong i=0; i<Input->mValues.mCount; i++ )
		if( Input->mValues.mData[i].mName.mIndex==Name->mIndex )
		{
			if( Index )
				*Index = i;
			return true;
		}
	return false;
}
GLM_HOOK( 0x100b02a0, AgentFindValue )
GLM_HOOK( 0x100b0360, AgentFindValue )
static bool __cdecl AgentFindAction( CGemAgentScript* Script, const CGemRefString* Name, GlmUnsignedLong* Index )
{
	for( GlmUnsignedLong i=0; i<Script->mActions.mCount; i++ )
		if( Script->mActions.mData[i].mName.mIndex==Name->mIndex )
		{
			if( Index )
				*Index = i;
			return true;
		}
	return false;
}
GLM_HOOK( 0x100b02e0, AgentFindAction )
GLM_HOOK( 0x100b03a0, AgentFindAction )

// An IDENTIFIER node's text among the action's strings: its index (0 for another node). (Stock 0x100b21b0.)
static GlmUnsignedLong __cdecl AgentIdentifierString( CGemAgentAction* Action, FEAST::IPrsNode* Node )
{
	char Buffer[0x100];
	if( !AgentNodeIs( Node, 1 ) )
		return 0;
	CGemRefString Text( AgentNodeText( Node, Buffer, false ) );
	return AgentAddActionString( Action, Text );
}
GLM_HOOK( 0x100b21b0, AgentIdentifierString )

// The input an IDENTIFIER node names (0 for another node). (Stock 0x100b22a0.)
static GlmUnsignedLong __cdecl AgentIdentifierInput( CGemAgentAction* Action, FEAST::IPrsNode* Node )
{
	char Buffer[0x100];
	if( !AgentNodeIs( Node, 1 ) )
		return 0;
	CGemRefString Name( AgentNodeText( Node, Buffer, false ) );
	GlmUnsignedLong Index;
	if( !AgentFindInput( Action->mScript, &Name, &Index ) )
		AgentThrowf( "Unrecognized input name \"%s\"", *Name );
	return Index;
}
GLM_HOOK( 0x100b22a0, AgentIdentifierInput )

// A STRING node's text (without its quotes) among the action's strings (0 for a node without a token). (Stock
// 0x100b23e0.)
static GlmUnsignedLong __cdecl AgentStringString( CGemAgentAction* Action, FEAST::IPrsNode* Node )
{
	char Buffer[0x100];
	if( !Node || !Node->NodeGetToken() )
		return 0;
	CGemRefString Text( AgentNodeText( Node, Buffer, true ) );
	return AgentAddActionString( Action, Text );
}
GLM_HOOK( 0x100b23e0, AgentStringString )

//
// A text's code: an input's value text (IDENTIFIER: PUSHSI i 1), a string (PUSHS s), a list of them, or str(...)
// (STRB, the list, STRE). (Stock 0x100b24d0.)
//
static void __cdecl AgentCompileString( CGemAgentAction* Action, FEAST::IPrsNode* Node, IFileReadWrite* Code )
{
	if( !Node )
		return;
	switch( Node->NodeGetTag() )
	{
		case 5:
			AgentCompileString( Action, Node->NodeGetChild( 0 ), Code );
			AgentCompileString( Action, Node->NodeGetChild( 1 ), Code );
			return;
		case 1:
		{
			AgentEmit( Code, AGENTOP_PushInput );
			GlmUnsignedLong Input = AgentIdentifierInput( Action, Node );
			AgentEmit( Code, Input );
			AgentEmit( Code, 1 );
			return;
		}
		case 2:
		{
			AgentEmit( Code, AGENTOP_PushString );
			GlmUnsignedLong String = AgentStringString( Action, Node );
			AgentEmit( Code, String );
			return;
		}
		case 0x2d:
			AgentEmit( Code, AGENTOP_StringBegin );
			AgentCompileString( Action, Node->NodeGetChild( 0 ), Code );
			AgentEmit( Code, AGENTOP_StringEnd );
			return;
		default:
		{
			const char* TagName = GAgentNodeTagNames[Node->NodeGetTag()];
			AgentThrowf( "Unsupported string block node tag %d found (%s)", Node->NodeGetTag(), TagName );
		}
	}
}
GLM_HOOK( 0x100b24d0, AgentCompileString )

// The open random block of the compiler (on the tree's stack while its chances are compiled).
struct SAgentRandomBlock
{
	GlmUnsignedLong				mIndex;				// the random block's index
	GlmUnsignedLong				mTotal;				// its chances
	TDatArray<GlmUnsignedLong>	mRetailUnknown08;	// (not used)
};

// The open random blocks are on the script's mRandomBlocks (a stack of dwords) by their addresses. Where addresses
// are wider than 32 bits, an address takes two dwords (the high half on top).
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ > 4
#define AGENT_RANDOM_BLOCKS_WIDE 1
static inline void AgentPushRandomBlock( FAgentStack& Stack, SAgentRandomBlock* Block )
{
	GlmUnsignedLong Low = (GlmUnsignedLong)(uintptr_t)Block, High = (GlmUnsignedLong)((uintptr_t)Block >> 32);
	Stack.Push( Low );
	Stack.Push( High );
}
static inline SAgentRandomBlock* AgentTopRandomBlock( FAgentStack& Stack )
{
	return (SAgentRandomBlock*)( ((uintptr_t)Stack.mItems.mData[Stack.mTop-1] << 32) | Stack.mItems.mData[Stack.mTop-2] );
}
static inline void AgentPopRandomBlock( FAgentStack& Stack )
{
	Stack.Pop();
	Stack.Pop();
}
#endif

//
// A statement's code. Jumps are written as 0 and made right when their target is known (AgentPatch). (Stock
// 0x100b26b0; the case order and the order of the writes and lookups are the stock's.)
//
static void __cdecl AgentCompileStatement( CGemAgentAction* Action, FEAST::IPrsNode* Node, IFileReadWrite* Code )
{
	if( !Node )
		return;
	CGemAgentScript* Script = Action->mScript;
	GlmUnsignedLong Tag = Node->NodeGetTag();
	switch( Tag )
	{
		case 5:
			AgentCompileStatement( Action, Node->NodeGetChild( 0 ), Code );
			AgentCompileStatement( Action, Node->NodeGetChild( 1 ), Code );
			return;
		case 0xf:		// if (condition) statement [else statement]
		{
			AgentCompileStatement( Action, Node->NodeGetChild( 0 ), Code );
			AgentEmit( Code, AGENTOP_JumpFalse );
			GlmUnsignedLong Else = AgentCodeSize( Code );
			AgentEmit( Code, 0 );
			AgentCompileStatement( Action, Node->NodeGetChild( 1 ), Code );
			if( !Node->NodeGetChild( 2 ) )
			{
				AgentPatch( Code, Else, AgentCodeSize( Code ) );
				return;
			}
			AgentEmit( Code, AGENTOP_Jump );
			GlmUnsignedLong End = AgentCodeSize( Code );
			AgentEmit( Code, 0 );
			AgentPatch( Code, Else, AgentCodeSize( Code ) );
			AgentCompileStatement( Action, Node->NodeGetChild( 2 ), Code );
			AgentPatch( Code, End, AgentCodeSize( Code ) );
			return;
		}
		case 0x10:		// or
		case 0x11:		// and
		{
			AgentCompileStatement( Action, Node->NodeGetChild( 0 ), Code );
			AgentEmit( Code, AGENTOP_Copy );
			AgentEmit( Code, Node->NodeGetTag()==0x10 ? AGENTOP_JumpTrue : AGENTOP_JumpFalse );
			GlmUnsignedLong End = AgentCodeSize( Code );
			AgentEmit( Code, 0 );
			AgentEmit( Code, AGENTOP_Pop );
			AgentCompileStatement( Action, Node->NodeGetChild( 1 ), Code );
			AgentPatch( Code, End, AgentCodeSize( Code ) );
			return;
		}
		case 0x12:		// input = value
		case 0x13:		// input != value
		{
			GlmUnsignedLong Input = AgentIdentifierInput( Action, Node->NodeGetChild( 0 ) );
			GlmUnsignedLong Value = AgentIdentifierString( Action, Node->NodeGetChild( 1 ) );
			if( !AgentFindValue( &Script->mInputs.mData[Input], &Action->mStrings.mData[Value], 0 ) )
				AgentThrowf( "Unrecognized value name \"%s\" for input \"%s\"", *Action->mStrings.mData[Value], *Script->mInputs.mData[Input].mName );
			AgentEmit( Code, AGENTOP_PushInput );
			AgentEmit( Code, Input );
			AgentEmit( Code, 0 );
			AgentEmit( Code, AGENTOP_PushString );
			AgentEmit( Code, Value );
			AgentEmit( Code, Node->NodeGetTag()==0x12 ? AGENTOP_CompareEqual : AGENTOP_CompareNotEqual );
			return;
		}
		case 0x14:		// set [(level)] channel statement
		case 0x15:		// force [(level)] channel statement
		{
			GlmUnsignedLong Name = AgentIdentifierString( Action, Node->NodeGetChild( 0 ) );
			CGemRefString* ChannelName = &Action->mStrings.mData[Name];
			GlmUnsignedLong Channel;
			if( !AgentFindChannel( Script, ChannelName, &Channel ) )
				AgentThrowf( "Unrecognized channel name \"%s\"", **ChannelName );
			GlmUnsignedLong Level = Node->NodeGetChild( 2 ) ? AgentNodeInt( Action, Node->NodeGetChild( 2 ) ) : 0;
			GlmUnsignedLong Check = Level;
			if( Node->NodeGetTag()==0x15 )
				Check++;
			AgentEmit( Code, AGENTOP_SetBegin );
			AgentEmit( Code, Channel );
			GlmUnsignedLong End = AgentCodeSize( Code );
			AgentEmit( Code, 0 );
			AgentEmit( Code, Check+1 );
			AgentEmit( Code, Level+1 );
			AgentCompileStatement( Action, Node->NodeGetChild( 1 ), Code );
			AgentEmit( Code, AGENTOP_SetEnd );
			AgentPatch( Code, End, AgentCodeSize( Code ) );
			return;
		}
		case 0x16:		// random statement (its chance blocks)
		{
			AgentEmit( Code, AGENTOP_Random );
			AgentEmit( Code, Script->mRandomCount );
			GlmUnsignedLong Total = AgentCodeSize( Code );
			AgentEmit( Code, 0 );
			SAgentRandomBlock Block;
			Block.mTotal = 0;
			Block.mIndex = Script->mRandomCount;
#if AGENT_RANDOM_BLOCKS_WIDE
			AgentPushRandomBlock( Script->mRandomBlocks, &Block );
#else
			GlmUnsignedLong Pointer = (GlmUnsignedLong)&Block;
			Script->mRandomBlocks.Push( Pointer );
#endif
			Script->mRandomCount++;
			AgentCompileStatement( Action, Node->NodeGetChild( 0 ), Code );
			if( !Block.mTotal )
				AgentThrowf( "\"random\" blocks must have at least one \"chance\" block within them" );
			if( Block.mTotal>0xff )
				AgentThrowf( "\"random\" blocks cannot have a \"chance\" total exceeding 255." );
			((GlmUnsignedLong*)Code->FileGetData())[Total >> 2] = Block.mTotal;
			AgentEmit( Code, AGENTOP_Pop );
#if AGENT_RANDOM_BLOCKS_WIDE
			AgentPopRandomBlock( Script->mRandomBlocks );
#else
			Script->mRandomBlocks.Pop();
#endif
			return;
		}
		case 0x17:		// chance n statement
		{
			if( !Script->mRandomBlocks.mTop )
				AgentThrowf( "\"chance\" blocks can only exist inside a \"random\" block" );
			GlmUnsignedLong Chance = AgentNodeInt( Action, Node->NodeGetChild( 0 ) );
			if( !Chance )
				AgentThrowf( "\"chance\" blocks must have positive integer chance values" );
#if AGENT_RANDOM_BLOCKS_WIDE
			AgentTopRandomBlock( Script->mRandomBlocks )->mTotal += Chance;
#else
			((SAgentRandomBlock*)Script->mRandomBlocks.Peek())->mTotal += Chance;
#endif
			AgentEmit( Code, AGENTOP_RandomCompare );
			AgentEmit( Code, Chance );
			AgentEmit( Code, AGENTOP_JumpFalse );
			GlmUnsignedLong End = AgentCodeSize( Code );
			AgentEmit( Code, 0 );
			AgentCompileStatement( Action, Node->NodeGetChild( 1 ), Code );
			AgentEmit( Code, AGENTOP_RandomClose );
			AgentPatch( Code, End, AgentCodeSize( Code ) );
			return;
		}
		case 0x18:		// has( text )
			AgentCompileString( Action, Node->NodeGetChild( 0 ), Code );
			AgentEmit( Code, AGENTOP_IfHas );
			return;
		case 0x19:		// hasno( text )
			AgentCompileString( Action, Node->NodeGetChild( 0 ), Code );
			AgentEmit( Code, AGENTOP_IfHasNo );
			return;
		case 0x1a:		// return
			AgentEmit( Code, AGENTOP_Return );
			return;
		case 0x1b:		// call action
		{
			GlmUnsignedLong Name = AgentIdentifierString( Action, Node->NodeGetChild( 0 ) );
			CGemRefString* ActionName = &Action->mStrings.mData[Name];
			GlmUnsignedLong Called;
			if( !AgentFindAction( Script, ActionName, &Called ) )
				AgentThrowf( "Unrecognized action name \"%s\"", **ActionName );
			AgentEmit( Code, AGENTOP_Call );
			AgentEmit( Code, Called );
			return;
		}
		case 0x1c:		// script text
			AgentCompileString( Action, Node->NodeGetChild( 0 ), Code );
			AgentEmit( Code, AGENTOP_Script );
			return;
		case 0x1d:		// blend, rate, duration: a number
		case 0x1e:
		case 0x1f:
		{
			AgentEmit( Code, Tag-0x1d+AGENTOP_Blend );
			float Value = (float)AgentNodeFloat( Action, Node->NodeGetChild( 0 ) );
			AgentEmitFloat( Code, Value );
			return;
		}
		case 0x20:		// looping, restart, waitblend(in), waitblendout, blendin, blendnull: an integer
		case 0x21:
		case 0x22:
		case 0x23:
		case 0x24:
		case 0x25:
		{
			AgentEmit( Code, Tag-0x20+AGENTOP_Looping );
			GlmUnsignedLong Value = AgentNodeInt( Action, Node->NodeGetChild( 0 ) );
			AgentEmit( Code, Value );
			return;
		}
		case 0x26:		// notify time text
		{
			AgentCompileString( Action, Node->NodeGetChild( 1 ), Code );
			AgentEmit( Code, AGENTOP_Notify );
			float Time = (float)AgentNodeFloat( Action, Node->NodeGetChild( 0 ) );
			AgentEmitFloat( Code, Time );
			return;
		}
		case 0x27:		// timer time action
		{
			GlmUnsignedLong Name = AgentIdentifierString( Action, Node->NodeGetChild( 1 ) );
			CGemRefString* ActionName = &Action->mStrings.mData[Name];
			GlmUnsignedLong Called;
			if( !AgentFindAction( Script, ActionName, &Called ) )
				AgentThrowf( "Unrecognized action name \"%s\"", **ActionName );
			AgentEmit( Code, AGENTOP_Timer );
			float Time = (float)AgentNodeFloat( Action, Node->NodeGetChild( 0 ) );
			AgentEmitFloat( Code, Time );
			AgentEmit( Code, Called );
			return;
		}
		case 0x28:		// syncchannel channel
		case 0x29:		// resetchannel channel
		{
			GlmUnsignedLong Name = AgentIdentifierString( Action, Node->NodeGetChild( 0 ) );
			CGemRefString* ChannelName = &Action->mStrings.mData[Name];
			GlmUnsignedLong Channel;
			if( !AgentFindChannel( Script, ChannelName, &Channel ) )
				AgentThrowf( "Unrecognized channel name \"%s\"", **ChannelName );
			AgentEmit( Code, Tag==0x28 ? AGENTOP_Sync : AGENTOP_Reset );
			AgentEmit( Code, Channel );
			return;
		}
		case 0x2a:		// startframe min max
		case 0x2b:		// keepchance min max
		case 0x2c:		// keepset min max
		{
			if( Tag==0x2b )
			{
				if( !Script->mRandomBlocks.mTop )
					AgentThrowf( "\"keepchance\" can only exist inside a \"random\" block" );
				AgentEmit( Code, AGENTOP_RandomKeep );
#if AGENT_RANDOM_BLOCKS_WIDE
				AgentEmit( Code, AgentTopRandomBlock( Script->mRandomBlocks )->mIndex );
#else
				AgentEmit( Code, ((SAgentRandomBlock*)Script->mRandomBlocks.Peek())->mIndex );
#endif
			}
			else
				AgentEmit( Code, Tag==0x2a ? AGENTOP_StartFrame : AGENTOP_SetKeep );
			float Min = (float)AgentNodeFloat( Action, Node->NodeGetChild( 0 ) );
			AgentEmitFloat( Code, Min );
			float Max = (float)AgentNodeFloat( Action, Node->NodeGetChild( 1 ) );
			AgentEmitFloat( Code, Max );
			return;
		}
		case 0x31:		// localbind input = value
		{
			GlmUnsignedLong Input = AgentIdentifierInput( Action, Node->NodeGetChild( 0 ) );
			GlmUnsignedLong Name = AgentIdentifierString( Action, Node->NodeGetChild( 0 ) );
			GlmUnsignedLong Value = AgentIdentifierString( Action, Node->NodeGetChild( 1 ) );
			SAgentInputDef& Def = Script->mInputs.mData[Input];
			if( !AgentFindValue( &Def, &Action->mStrings.mData[Value], 0 ) )
				AgentThrowf( "Unrecognized value name \"%s\" for input \"%s\"", *Action->mStrings.mData[Value], *Script->mInputs.mData[Input].mName );
			if( !( Script->mInputs.mData[Input].mFlags & 2 ) )
				AgentThrowf( "Input \"%s\" is not local; only local inputs can be bound within actions", *Script->mInputs.mData[Input].mName );
			AgentEmit( Code, AGENTOP_PushString );
			AgentEmit( Code, Name );
			AgentEmit( Code, AGENTOP_PushString );
			AgentEmit( Code, Value );
			AgentEmit( Code, AGENTOP_Bind );
			return;
		}
		default:
		{
			const char* TagName = GAgentNodeTagNames[Node->NodeGetTag()];
			AgentThrowf( "Unsupported node tag %d found (%s)", Node->NodeGetTag(), TagName );
		}
	}
}
GLM_HOOK( 0x100b26b0, AgentCompileStatement )

//
// An action's body compiled into Code. At the top (the tree's actions) errors go on to Compile; otherwise (an
// immediate action) they are logged and the result is false. (Stock 0x100b4f10, `ret 0x10`.)
//
bool CGemAgentScript::CompileAction( CGemAgentAction* Action, FEAST::IPrsNode* Body, IFileReadWrite* Code, bool Top )
{
	if( Top )
	{
		AgentCompileStatement( Action, Body, Code );
		return true;
	}
	try
	{
		AgentCompileStatement( Action, Body, Code );
	}
	catch( XAgentCompileError& Error )
	{
		LOG_Logf( (char*)"CGemAgentScript::CompileAction: %s", Error.mText );
		return false;
	}
	return true;
}
GLM_HOOK( 0x100b4f10, CGemAgentScript::CompileAction )

// An array's memory made Bytes bytes of its elements (false when that is not a whole number of them). (Stock
// 0x100ad910, in part 2's range.)
struct FAgentByteArray : public TDatArray<unsigned char>
{
	bool SetBytes( GlmUnsignedLong Bytes )
	{
		if( Bytes % mElemSize )
			return false;
		if( mData )
		{
			MEM_GetAlloc()->MemFree( mData );
			mData = 0;
		}
		mAlloc = mCount = Bytes / mElemSize;
		ReallocateAs( mElemSize );
		return true;
	}
};
GLM_HOOK( 0x100ad910, FAgentByteArray::SetBytes )

// The code written into the action, then the memory file closed (after the final RETURN). (Inline in the stock
// 0x100b7450 and 0x100b7b00.)
static void AgentTakeCode( CGemAgentAction* Action, IFileReadWrite* Code )
{
	((FAgentByteArray&)Action->mCode).SetBytes( Code->FileGetSize() );
	memcpy( Action->mCode.mData, Code->FileGetData(), Code->FileGetSize() );
	Code->FileClose();
}

// The channels block: its names. (Stock 0x100b4b60.)
static void __cdecl AgentCompileChannelList( FEAST::IPrsNode* Node, TDatArray<CGemRefString>* Channels )
{
	for( ; Node; Node = Node->NodeGetChild( 1 ) )
	{
		if( Node->NodeGetTag()==7 )
		{
			FEAST::IPrsNode* Name = Node->NodeGetChild( 0 );
			if( !AgentNodeIs( Name, 1 ) )
				AgentThrowf( "Unexpected child of Channel node; expecting Identifier" );
			char Buffer[0x100];
			AgentNodeText( Name, Buffer, false );
			GlmUnsignedLong Index = ((FAgentArray<CGemRefString>*)Channels)->Add( 1 );
			Channels->mData[Index] = Buffer;
			return;
		}
		if( Node->NodeGetTag()!=5 )
		{
			const char* TagName = GAgentNodeTagNames[Node->NodeGetTag()];
			AgentThrowf( "Unsupported channel block node tag %d found (%s)", Node->NodeGetTag(), TagName );
		}
		AgentCompileChannelList( Node->NodeGetChild( 0 ), Channels );
	}
}
GLM_HOOK( 0x100b4b60, AgentCompileChannelList )

// The values of an input: names, with the text given as a string or the name. (Stock 0x100b4ce0.)
static void __cdecl AgentCompileInputValues( FEAST::IPrsNode* Node, TDatArray<SAgentInputValue>* Values )
{
	for( ; Node; Node = Node->NodeGetChild( 1 ) )
	{
		if( Node->NodeGetTag()==0xb )
		{
			FEAST::IPrsNode* Name = Node->NodeGetChild( 0 );
			if( !AgentNodeIs( Name, 1 ) )
				AgentThrowf( "Unexpected child of InputValue node; expecting Identifier" );
			char Buffer[0x100];
			AgentNodeText( Name, Buffer, false );
			GlmUnsignedLong Index = Values->Add( 1 );
			SAgentInputValue* Value = &Values->mData[Index];
			Value->mName = Buffer;
			if( !Node->NodeGetChild( 1 ) )
			{
				Value->mText = Value->mName;
				return;
			}
			FEAST::IPrsNode* Text = Node->NodeGetChild( 1 );
			if( !AgentNodeIs( Text, 2 ) )
				AgentThrowf( "Unexpected child of InputValue node; expecting String" );
			char TextBuffer[0x100];
			Value->mText = AgentNodeText( Text, TextBuffer, true );
			return;
		}
		if( Node->NodeGetTag()!=5 )
		{
			const char* TagName = GAgentNodeTagNames[Node->NodeGetTag()];
			AgentThrowf( "Unsupported input value block node tag %d found (%s)", Node->NodeGetTag(), TagName );
		}
		AgentCompileInputValues( Node->NodeGetChild( 0 ), Values );
	}
}
GLM_HOOK( 0x100b4ce0, AgentCompileInputValues )

// The inputs block: inputs (".Name" ones are local, flag 2) and their values. (Stock 0x100b8dd0.)
static void __cdecl AgentCompileInputList( FEAST::IPrsNode* Node, TDatArray<SAgentInputDef>* Inputs )
{
	for( ; Node; Node = Node->NodeGetChild( 1 ) )
	{
		if( Node->NodeGetTag()==9 || Node->NodeGetTag()==10 )
		{
			FEAST::IPrsNode* Name = Node->NodeGetChild( 0 );
			if( !AgentNodeIs( Name, 1 ) )
				AgentThrowf( "Unexpected child of Input node; expecting Identifier" );
			char Buffer[0x100];
			AgentNodeText( Name, Buffer, false );
			GlmUnsignedLong Index = Inputs->Add( 1 );
			SAgentInputDef* Def = &Inputs->mData[Index];
			Def->mName = Buffer;
			Def->mFlags = Node->NodeGetTag()==10 ? 2 : 0;
			AgentCompileInputValues( Node->NodeGetChild( 1 ), &Def->mValues );
			return;
		}
		if( Node->NodeGetTag()!=5 )
		{
			const char* TagName = GAgentNodeTagNames[Node->NodeGetTag()];
			AgentThrowf( "Unsupported input block node tag %d found (%s)", Node->NodeGetTag(), TagName );
		}
		AgentCompileInputList( Node->NodeGetChild( 0 ), Inputs );
	}
}
GLM_HOOK( 0x100b8dd0, AgentCompileInputList )

// The global actions: each named, its body compiled. (Stock 0x100b7450.)
static void __cdecl AgentCompileActionList( FEAST::IPrsNode* Node, CGemAgentScript* Script )
{
	for( ; Node; Node = Node->NodeGetChild( 1 ) )
	{
		if( Node->NodeGetTag()==0xc )
		{
			FEAST::IPrsNode* Name = Node->NodeGetChild( 0 );
			if( !AgentNodeIs( Name, 1 ) )
				AgentThrowf( "Unexpected child of Action node; expecting Identifier" );
			char Buffer[0x100];
			AgentNodeText( Name, Buffer, false );
			GlmUnsignedLong Index = Script->mActions.Add( 1 );
			CGemAgentAction* Action = &Script->mActions.mData[Index];
			Action->mName = Buffer;
			Action->mScript = Script;
			IFileReadWrite* Code = MEM_CreateMemoryFile( 0, 0 );
			Script->CompileAction( Action, Node->NodeGetChild( 1 ), Code, true );
			AgentEmit( Code, AGENTOP_Return );
			AgentTakeCode( Action, Code );
			return;
		}
		if( Node->NodeGetTag()!=5 )
			return;
		AgentCompileActionList( Node->NodeGetChild( 0 ), Script );
	}
}
GLM_HOOK( 0x100b7450, AgentCompileActionList )

//
// A transition block's item: the action (or None) for from -> to; a missing side means every value. (Stock
// 0x100b3e30.)
//
static void __cdecl AgentCompileTransItem( FEAST::IPrsNode* Node, CGemAgentScript* Script, SAgentInputDef* Def )
{
	if( !Node || !Def )
		return;
	if( Node->NodeGetTag()!=0xe )
	{
		if( Node->NodeGetTag()!=5 )
			return;
		AgentCompileTransItem( Node->NodeGetChild( 0 ), Script, Def );
		AgentCompileTransItem( Node->NodeGetChild( 1 ), Script, Def );
		return;
	}
	char Buffer[0x100];
	GlmUnsignedLong From = ~0u;
	if( Node->NodeGetChild( 0 ) )
	{
		FEAST::IPrsNode* Name = Node->NodeGetChild( 0 );
		if( !AgentNodeIs( Name, 1 ) )
			AgentThrowf( "Unexpected child of Transition item node; expecting Identifier" );
		CGemRefString Value( AgentNodeText( Name, Buffer, false ) );
		if( !AgentFindValue( Def, &Value, &From ) )
			AgentThrowf( "Unrecognized input value name \"%s\" for transition", *Value );
	}
	GlmUnsignedLong To = ~0u;
	if( Node->NodeGetChild( 1 ) )
	{
		FEAST::IPrsNode* Name = Node->NodeGetChild( 1 );
		if( !AgentNodeIs( Name, 1 ) )
			AgentThrowf( "Unexpected child of Transition item node; expecting Identifier" );
		CGemRefString Value( AgentNodeText( Name, Buffer, false ) );
		if( !AgentFindValue( Def, &Value, &To ) )
			AgentThrowf( "Unrecognized input value name \"%s\" for transition", *Value );
	}
	FEAST::IPrsNode* ActionNode = Node->NodeGetChild( 2 );
	if( !AgentNodeIs( ActionNode, 1 ) )
		AgentThrowf( "Unexpected child of Transition item node; expecting Identifier" );
	AgentNodeText( ActionNode, Buffer, false );
	CGemRefString ActionName;
	if( _stricmp( Buffer, "None" ) )
	{
		ActionName = Buffer;
		if( !AgentFindAction( Script, &ActionName, 0 ) )
			AgentThrowf( "Unrecognized action name \"%s\" for transition", *ActionName );
	}
	GlmUnsignedLong Count = Def->mValues.mCount;
	if( From==~0u )
	{
		for( GlmUnsignedLong i=0; i<Def->mValues.mCount; i++ )
			Def->mTransitions.mData[Def->mValues.mCount*i + To] = ActionName;
	}
	else if( To==~0u )
	{
		for( GlmUnsignedLong i=0; i<Def->mValues.mCount; i++ )
			Def->mTransitions.mData[Def->mValues.mCount*From + i] = ActionName;
	}
	else
		Def->mTransitions.mData[Count*From + To] = ActionName;
}
GLM_HOOK( 0x100b3e30, AgentCompileTransItem )

// A transition block of an input: its Values x Values actions. (Stock 0x100b42c0.)
static void __cdecl AgentCompileTransition( FEAST::IPrsNode* Node, CGemAgentScript* Script )
{
	if( !Node )
		return;
	if( Node->NodeGetTag()==0xd )
	{
		FEAST::IPrsNode* Name = Node->NodeGetChild( 0 );
		if( !AgentNodeIs( Name, 1 ) )
			AgentThrowf( "Unexpected child of Transition node; expecting Identifier" );
		char Buffer[0x100];
		CGemRefString Input( AgentNodeText( Name, Buffer, false ) );
		GlmUnsignedLong Index;
		if( !AgentFindInput( Script, &Input, &Index ) )
			AgentThrowf( "Unrecognized input name \"%s\" for transition", *Input );
		SAgentInputDef* Def = &Script->mInputs.mData[Index];
		if( Def->mTransitions.mCount )
			AgentThrowf( "Input \"%s\" already has a transition block", *Input );
		Def->mTransitions.Add( Def->mValues.mCount*Def->mValues.mCount );
		AgentCompileTransItem( Node->NodeGetChild( 1 ), Script, Def );
		return;
	}
	if( Node->NodeGetTag()==5 )
	{
		AgentCompileTransition( Node->NodeGetChild( 0 ), Script );
		AgentCompileTransition( Node->NodeGetChild( 1 ), Script );
	}
}
GLM_HOOK( 0x100b42c0, AgentCompileTransition )

// A test's binds and calls. (Stock 0x100b4fd0.)
static void __cdecl AgentCompileTestItems( FEAST::IPrsNode* Node, SAgentTest* Test )
{
	if( !Node )
		return;
	char Buffer[0x100];
	for( ;; )
	{
		if( Node->NodeGetTag()==0x31 )
			break;
		if( Node->NodeGetTag()==0x1b )
		{
			FEAST::IPrsNode* Name = Node->NodeGetChild( 0 );
			if( !AgentNodeIs( Name, 1 ) )
				AgentThrowf( "Unexpected onpress/onrelease call node; expecting Identifier" );
			GlmUnsignedLong Index = Test->mItems.Add( 1 );
			SAgentTestItem* Item = &Test->mItems.mData[Index];
			Item->mAction = AgentNodeText( Name, Buffer, false );
			return;
		}
		if( Node->NodeGetTag()!=5 )
		{
			const char* TagName = GAgentNodeTagNames[Node->NodeGetTag()];
			AgentThrowf( "Unsupported input value block node tag %d found (%s)", Node->NodeGetTag(), TagName );
		}
		AgentCompileTestItems( Node->NodeGetChild( 0 ), Test );
		Node = Node->NodeGetChild( 1 );
		if( !Node )
			return;
	}
	FEAST::IPrsNode* Input = Node->NodeGetChild( 0 );
	if( !AgentNodeIs( Input, 1 ) )
		AgentThrowf( "Unexpected onpress/onrelease input name node; expecting Identifier" );
	FEAST::IPrsNode* Value = Node->NodeGetChild( 1 );
	if( !AgentNodeIs( Value, 1 ) )
		AgentThrowf( "Unexpected onpress/onrelease input value node; expecting Identifier" );
	GlmUnsignedLong Index = Test->mItems.Add( 1 );
	SAgentTestItem* Item = &Test->mItems.mData[Index];
	Item->mInput = AgentNodeText( Input, Buffer, false );
	char ValueBuffer[0x100];
	Item->mValue = AgentNodeText( Value, ValueBuffer, false );
}
GLM_HOOK( 0x100b4fd0, AgentCompileTestItems )

// The test block: onpress/onrelease "name". (Stock 0x100b9020.)
static void __cdecl AgentCompileTestList( FEAST::IPrsNode* Node, TDatArray<SAgentTest>* Tests )
{
	for( ; Node; Node = Node->NodeGetChild( 1 ) )
	{
		if( Node->NodeGetTag()==0x2f || Node->NodeGetTag()==0x30 )
		{
			FEAST::IPrsNode* Name = Node->NodeGetChild( 0 );
			if( !AgentNodeIs( Name, 2 ) )
				AgentThrowf( "Unexpected child of onpress/onrelease node; expecting Identifier" );
			char Buffer[0x100];
			AgentNodeText( Name, Buffer, true );
			GlmUnsignedLong Index = Tests->Add( 1 );
			SAgentTest* Test = &Tests->mData[Index];
			Test->mName = Buffer;
			Test->mRelease = Node->NodeGetTag()==0x30;
			AgentCompileTestItems( Node->NodeGetChild( 1 ), Test );
			return;
		}
		if( Node->NodeGetTag()!=5 )
		{
			const char* TagName = GAgentNodeTagNames[Node->NodeGetTag()];
			AgentThrowf( "Unsupported test block node tag %d found (%s)", Node->NodeGetTag(), TagName );
		}
		AgentCompileTestList( Node->NodeGetChild( 0 ), Tests );
	}
}
GLM_HOOK( 0x100b9020, AgentCompileTestList )

// The channels block (there must be one, with channels). (Stock 0x100b55d0, `ret 4`.)
bool CGemAgentScript::CompileChannels( FEAST::IPrsNode* Root )
{
	mChannels.Empty();
	FEAST::IPrsNode* Block = 0;
	AgentFindChannelsBlock( Root, &Block );
	if( !Block )
		AgentThrowf( "\"channels\" block not found" );
	AgentCompileChannelList( Block->NodeGetChild( 0 ), &mChannels );
	if( !mChannels.mCount )
		AgentThrowf( "No channels found" );
	return true;
}
GLM_HOOK( 0x100b55d0, CGemAgentScript::CompileChannels )

// The inputs block, when there is one. (Stock 0x100b99f0, `ret 4`.)
bool CGemAgentScript::CompileInputs( FEAST::IPrsNode* Root )
{
	mInputs.Empty();
	FEAST::IPrsNode* Block = 0;
	AgentFindInputsBlock( Root, &Block );
	if( Block )
		AgentCompileInputList( Block->NodeGetChild( 0 ), &mInputs );
	return true;
}
GLM_HOOK( 0x100b99f0, CGemAgentScript::CompileInputs )

// The actions (there must be some); the random blocks counted anew. (Stock 0x100b8fa0, `ret 4`.)
bool CGemAgentScript::CompileActions( FEAST::IPrsNode* Root )
{
	mActions.Empty();
	mRandomCount = 0;
	AgentCompileActionList( Root, this );
	if( !mActions.mCount )
		AgentThrowf( "No actions found" );
	return true;
}
GLM_HOOK( 0x100b8fa0, CGemAgentScript::CompileActions )

// (Stock 0x100b4fb0, `ret 4`.)
bool CGemAgentScript::CompileTransitions( FEAST::IPrsNode* Root )
{
	AgentCompileTransition( Root, this );
	return true;
}
GLM_HOOK( 0x100b4fb0, CGemAgentScript::CompileTransitions )

// The test block, when there is one. (Stock 0x100b9a50, `ret 4`.)
bool CGemAgentScript::CompileTests( FEAST::IPrsNode* Root )
{
	mTests.Empty();
	FEAST::IPrsNode* Block = 0;
	AgentFindTestBlock( Root, &Block );
	if( Block )
		AgentCompileTestList( Block->NodeGetChild( 0 ), &mTests );
	return true;
}
GLM_HOOK( 0x100b9a50, CGemAgentScript::CompileTests )

// The out-of-line emptying of the tree's arrays and stack (stock: Compile's catch block: 0x100b5570, 0x100b94b0,
// 0x100b88c0, 0x100b94d0, 0x100b11f0).
template<class T> struct FAgentEmptier : public TDatArray<T>
{
	void Empty()	{ TDatArray<T>::Empty(); }
};
GLM_HOOK( 0x100b5570, FAgentEmptier<CGemRefString>::Empty )
GLM_HOOK( 0x100b94b0, FAgentEmptier<SAgentInputDef>::Empty )
GLM_HOOK( 0x100b88c0, FAgentEmptier<CGemAgentAction>::Empty )
GLM_HOOK( 0x100b94d0, FAgentEmptier<SAgentTest>::Empty )

void FAgentStack::Empty()
{
	mItems.Empty();
	mTop = 0;
}
GLM_HOOK( 0x100b11f0, FAgentStack::Empty )

//
// The GAL text compiled into the tree (the old tree let go of first; without a text the tree stays empty). Each
// agent made from the tree is set up again. (Stock 0x100bb2c0, `ret 8`.)
//
bool CGemAgentScript::Compile( const char* Text, const char* Name )
{
	mChannels.Empty();
	mInputs.Empty();
	mActions.Empty();
	mTests.Empty();
	if( !Text )
	{
		SetUpAgents();
		return false;
	}
	if( !Name )
		Name = "Unnamed";
	FEAST::IPrsParser* Parser = GEM_AgentScriptParser();
	FEAST::IPrsNode* Root = Parser->PrsExecute( Text, 4 );
	if( !Root )
	{
		unsigned long Line, Column;		// (FEAST's)
		char* Error = Parser->PrsGetLastError( &Line, &Column );
		LOG_Warnf( (char*)"%s(%d) : syntax error(%d) : %s", Name, (GlmLong)Line, (GlmLong)Column, Error );
		SetUpAgents();
		return false;
	}
	try
	{
		CompileChannels( Root );
		CompileInputs( Root );
		CompileActions( Root );
		CompileTransitions( Root );
		CompileTests( Root );
	}
	catch( XAgentCompileError& Error )
	{
		LOG_Warnf( (char*)"%s : %s", Name, Error.mText );
		mChannels.Empty();
		mInputs.Empty();
		mActions.Empty();
		mTests.Empty();
		mRandomBlocks.Empty();
		mRandomCount = 0;
		Root->NodeDestroy();
		SetUpAgents();
		return false;
	}
	Root->NodeDestroy();
	SetUpAgents();
	return true;
}
GLM_HOOK( 0x100bb2c0, CGemAgentScript::Compile )

//
// An action given as text ("action X { Text }") run for an agent. The agent keeps the last four compiled (by text);
// the least recently used one is compiled again. While it runs, the action is the tree's last, the agent's own
// channel names are the tree's last channels, and its random blocks follow the tree's. Channel gets the first
// channel bound. (Stock 0x100b7b00, `ret 0xc`.)
//
bool CGemAgentScript::ImmediateAction( const char* Text, CGemAgentScriptContext* Agent, GlmUnsignedLong* Channel )
{
	if( !Text || !Agent )
		return false;
	CDatString Source;
	Source.Printf( (char*)"action X { %s }", Text );
	CGemRefString Key( *Source );
	SAgentImmediate* Head = &Agent->mImmediateList;
	SAgentImmediate* Entry = 0;
	for( SAgentImmediate* Item = Head->mPrev; Item!=Head; Item = Item->mPrev )
		if( Item->mText.mIndex==Key.mIndex )
		{
			Entry = Item;
			break;
		}
	FEAST::IPrsNode* Root = 0;
	if( !Entry )
	{
		Entry = Head->mNext;
		if( Entry==Head )
			return false;
		FEAST::IPrsParser* Parser = GEM_AgentScriptParser();
		Root = Parser->PrsExecute( *Source, 4 );
		if( !Root )
		{
			unsigned long Line, Column;		// (FEAST's)
			char* Error = Parser->PrsGetLastError( &Line, &Column );
			LOG_Logf( (char*)"ImmediateAction(%d) : syntax error(%d) : %s", (GlmLong)Line, (GlmLong)Column, Error );
			return false;
		}
		if( Root->NodeGetTag()!=0xc )
		{
			Root->NodeDestroy();
			LOG_Logf( (char*)"ImmediateAction: Must be a single \"action\" node with no other global sections" );
			return false;
		}
	}
	GlmUnsignedLong FirstName = 0;
	GlmUnsignedLong NameCount = Agent->mChannelNames.mCount;
	if( NameCount )
	{
		FirstName = mChannels.AddUninitialized( NameCount );
		for( GlmUnsignedLong i=FirstName; i<FirstName+NameCount; i++ )
			::new( &mChannels.mData[i], GlmPlacement ) CGemRefString;
		for( GlmUnsignedLong i=0; i<Agent->mChannelNames.mCount; i++ )
			mChannels.mData[FirstName+i] = Agent->mChannelNames.mData[i];
	}
	GlmUnsignedLong RandomCount = mRandomCount;
	GlmUnsignedLong Index = mActions.Add( 1 );
	CGemAgentAction* Action = &mActions.mData[Index];
	Action->mName = "!Immediate";
	Action->mScript = this;
	if( Root )
	{
		IFileReadWrite* Code = MEM_CreateMemoryFile( 0, 0 );
		CompileAction( Action, Root->NodeGetChild( 1 ), Code, false );
		AgentEmit( Code, AGENTOP_Return );
		AgentTakeCode( Action, Code );
		Root->NodeDestroy();
		Entry->mText = Key;
		Entry->mCode = Action->mCode;			// (stock 0x10080000)
		Entry->mStrings = Action->mStrings;		// (stock 0x10089dc0)
		Entry->mRandomCount = mRandomCount;
	}
	else
	{
		Action->mCode = Entry->mCode;
		Action->mStrings = Entry->mStrings;
		mRandomCount = Entry->mRandomCount;
	}
	if( mRandomCount>RandomCount )
	{
		Agent->mRandoms.Add( mRandomCount-RandomCount );
		for( GlmUnsignedLong i=RandomCount; i<Agent->mRandoms.mCount; i++ )
		{
			Agent->mRandoms.mData[i].mValue = 0;
			Agent->mRandoms.mData[i].mKeepTime = 0.f;
			Agent->mRandoms.mData[i].mNext = 0;
		}
	}
	bool Result = InterpretAction( Action, Agent, Channel );
	if( !Result )
		LOG_Logf( (char*)"ImmediateAction: InterpretAction failed" );
	if( mRandomCount>RandomCount )
		Agent->mRandoms.Remove( RandomCount, mRandomCount-RandomCount );
	mRandomCount = RandomCount;
	for( GlmUnsignedLong i=0; i<Agent->mChannels.mCount; i++ )
		if( Agent->mChannels.mData[i].mBoundAction==Action )
			Agent->mChannels.mData[i].mBoundAction = 0;
	mActions.Remove( Index, 1 );
	if( Agent->mChannelNames.mCount )
		mChannels.Remove( FirstName, Agent->mChannelNames.mCount );
	Entry->ListLinkAfter( Head );
	return Result;
}
GLM_HOOK( 0x100b7b00, CGemAgentScript::ImmediateAction )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
