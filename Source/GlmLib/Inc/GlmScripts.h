/*=============================================================================
	GlmScripts.h: Golem's entity scripts, written by hand from the stock
	GlmLib.dll (part 5 of the rewrite, <work folder>/analysis/glmlib/MAP.md):
	the scripts objects of the .gem files (RGemScripts and its data) and what
	runs them on an entity: a script spawns a process, the process runs one
	thread per line of the script, a thread runs the ability (AAbility) of the
	item of its line that covers the current frame. Abilities are made by
	their class (AClass), which also has their parameters' definitions.

	Layouts are the stock DLL's, checked by the static_asserts at the end;
	where a member is read is said with the stock address of the code that
	shows it. Names the stock DLL does not give (members, the slots of the
	interfaces it has no exports for, the classes of processes, threads,
	parameters and values) are mine, marked "(name?)" where the meaning is
	not settled.
=============================================================================*/

#ifndef _INC_GLMSCRIPTS
#define _INC_GLMSCRIPTS

namespace FEAST { class IPrsParser; }

namespace GLM
{

class REntEntity;
class CEntVertexEval;
enum EEntVertexEvalBuffer : int;
enum EEntVertexEvalBufferUse : int;
class IEntScript;
class IEntScriptGroup;
class IEntScriptProcess;
class IEntScriptThread;
class AClass;
class AAbility;
class RGemScripts;
class RGemScriptsData;

/*-----------------------------------------------------------------------------
	Interfaces (the stock DLL exports the names of the classes; the slots are
	named from the exports of the implementing class where there are any).
-----------------------------------------------------------------------------*/

// A group of scripts: an RGemScripts object (its second base, at 0x90). (Stock tables 0x1021f138, 0x10225520.)
class IEntScriptGroup
{
public:
	virtual const char* EntScriptGroupGetName() = 0;						// 0
	virtual IGemAttrTable* EntScriptGroupGetAttributes() = 0;				// 1
	virtual GlmUnsignedLong EntScriptGroupGetScriptCount() = 0;				// 2
	virtual IEntScript* EntScriptGroupGetScript( GlmUnsignedLong Index ) = 0;	// 3
	virtual IEntScript* EntScriptGroupGetScriptNamed( const char* Name ) = 0;	// 4
};

// A script of a group (RGemScriptsData::CScript; Engine's IEntAnim). (Stock table 0x10225880.)
class IEntScript
{
public:
	virtual const char* EntScriptGetName() = 0;									// 0
	virtual float EntScriptGetFrameCount() = 0;									// 1
	virtual float EntScriptGetFrameRate() = 0;									// 2
	virtual IEntScriptProcess* EntScriptSpawnProcess( REntEntity* Entity ) = 0;	// 3
	virtual IGemAttrTable* EntScriptGetAttributes() = 0;						// 4
	virtual IEntScriptGroup* EntScriptGetGroup() = 0;							// 5
};

//
// A script running on an entity (what EntScriptSpawnProcess makes). One implementation (stock table 0x102258c0,
// RGemScriptsData::CScriptProcess below); the names are Engine's (Engine/Inc/Retail/GlmLib.h) where it calls the slot.
//
class IEntScriptProcess
{
public:
	virtual void ProcessDestroy() = 0;										// 0: the abilities are let go of, then the process deleted
	virtual IEntScript* ProcessGetScript() = 0;								// 1
	virtual REntEntity* ProcessGetEntity() = 0;								// 2
	virtual GlmUnsignedLong ProcessGetThreadCount() = 0;						// 3
	virtual IEntScriptThread* ProcessGetThread( GlmUnsignedLong Index ) = 0;	// 4
	virtual void ProcessSetFrame( float Frame ) = 0;						// 5: in frames of the script; the threads follow
	virtual float ProcessGetFrame() = 0;									// 6
	virtual void ProcessSetBlend( float Blend ) = 0;						// 7: kept within 0 and 1
	virtual float ProcessGetBlend() = 0;									// 8
	virtual void ProcessSetBlendTime( float Seconds ) = 0;					// 9
	virtual float ProcessGetBlendTime() = 0;								// 10
	virtual void ProcessSetFlags( GlmUnsignedLong Flags ) = 0;				// 11
	virtual GlmUnsignedLong ProcessGetFlags() = 0;							// 12
	virtual void ProcessClearNotifies() = 0;								// 13 (name?)
	virtual void ProcessAddNotify( float Time, const char* Text ) = 0;		// 14
	virtual GlmUnsignedLong ProcessGetNotifyCount() = 0;						// 15
	virtual float ProcessGetNotifyTime( GlmUnsignedLong Index ) = 0;			// 16
	virtual const char* ProcessGetNotifyText( GlmUnsignedLong Index ) = 0;	// 17
	virtual bool ProcessUpdate() = 0;										// 18: AbilityEval of every thread's ability
	virtual EEntVertexEvalBufferUse ProcessVertexEvalGetUse( EEntVertexEvalBuffer Buffer ) = 0;	// 19 (name?)
	virtual bool ProcessVertexEval( CEntVertexEval& Eval ) = 0;				// 20 (name?)
};

// A line of a running script (stock table 0x102254cc, RGemScriptsData::CScriptThread below). Names mine.
class IEntScriptThread
{
public:
	virtual IEntScriptProcess* ThreadGetProcess() = 0;		// 0
	virtual GlmUnsignedLong ThreadGetIndex() = 0;				// 1
	virtual const char* ThreadGetAbilityName() = 0;			// 2: of the ability running now ("" when none)
	virtual float ThreadGetTime() = 0;						// 3: frames since its item began
};

/*-----------------------------------------------------------------------------
	The class of an ability.
-----------------------------------------------------------------------------*/

//
// The class of an ability (0x90 bytes): the names scripts call it by, a description, and the definitions of its
// parameters (with their default values, which the items of a script copy). (Stock constructor 0x100f36b0.)
//
class GLM_API AClass : public RClass
{
public:
	//
	// A value of a parameter (8 bytes: the table and the value). One class per type of parameter; each converts
	// what it is given. (Tables: integer 0x102255a4, float 0x102255c4, string 0x10225700, object 0x102255e4.)
	// Names mine.
	//
	class IParamValue
	{
	public:
		virtual void ValueSetInt( GlmLong Value ) = 0;				// 0
		virtual GlmLong ValueGetInt() = 0;							// 1
		virtual void ValueSetFloat( float Value ) = 0;			// 2
		virtual float ValueGetFloat() = 0;						// 3
		virtual void ValueSetString( const char* Value ) = 0;	// 4
		virtual const char* ValueGetString() = 0;				// 5
		virtual void ValueSetObject( RObject* Value ) = 0;		// 6
		virtual RGemObject* ValueGetObject() = 0;				// 7
	};
	class CValueInteger : public IParamValue
	{
	public:
		GlmLong			mValue;		// 0x04
		CValueInteger() : mValue( 0 ) {}
		void ValueSetInt( GlmLong Value );
		GlmLong ValueGetInt();
		void ValueSetFloat( float Value );
		float ValueGetFloat();
		void ValueSetString( const char* Value );
		const char* ValueGetString();
		void ValueSetObject( RObject* Value );
		RGemObject* ValueGetObject();
	};
	class CValueFloat : public IParamValue
	{
	public:
		float			mValue;		// 0x04
		CValueFloat() : mValue( 0.f ) {}
		void ValueSetInt( GlmLong Value );
		GlmLong ValueGetInt();
		void ValueSetFloat( float Value );
		float ValueGetFloat();
		void ValueSetString( const char* Value );
		const char* ValueGetString();
		void ValueSetObject( RObject* Value );
		RGemObject* ValueGetObject();
	};
	class CValueString : public IParamValue
	{
	public:
		CGemRefString	mValue;		// 0x04
		void ValueSetInt( GlmLong Value );
		GlmLong ValueGetInt();
		void ValueSetFloat( float Value );
		float ValueGetFloat();
		void ValueSetString( const char* Value );
		const char* ValueGetString();
		void ValueSetObject( RObject* Value );
		RGemObject* ValueGetObject();
	};
	// (Two slots more than the others, as RObject's first two: an empty name and nothing. Constructor stock 0x100ef850.)
	class CValueObject : public IParamValue
	{
	public:
		CRefPtr			mValue;		// 0x04
		CValueObject();				// (stock 0x100ef850)
		void ValueSetInt( GlmLong Value );
		GlmLong ValueGetInt();
		void ValueSetFloat( float Value );
		float ValueGetFloat();
		void ValueSetString( const char* Value );
		const char* ValueGetString();
		void ValueSetObject( RObject* Value );
		RGemObject* ValueGetObject();
		virtual CDatString RefPtrOwnerGetName();	// 8 (stock 0x10071d50: an empty string)
		virtual void RefPtrOwnerPtrModified();		// 9 (stock 0x100701f0: nothing)
	};

	//
	// A parameter of an ability (0x40 bytes with its values): its name, how many values it takes (0: any), its
	// index in the class's list, two lists of names (for the editor: the choices of a value, e.g. "False", "True";
	// what the second list is for is not known), and the values. The base's table is stock 0x10225740; the values
	// and three slots are the four derived classes' (tables 0x10225780 integer, 0x102257c0 float, 0x10225800
	// string, 0x10225840 object). Slot names mine. (Constructor stock 0x100f21b0, destructor 0x100f2470.)
	//
	class IParam
	{
	public:
		enum EParamType
		{
			PARAM_Integer	= 1,	// (also the booleans)
			PARAM_Float		= 2,
			PARAM_String	= 3,
			PARAM_Object	= 4,
		};
		CGemRefString			mName;			// 0x04
		GlmUnsignedLong			mCount;			// 0x08: values it takes; 0 any number
		GlmUnsignedLong			mIndex;			// 0x0c: in the class's list
		TDatArray<CDatString>	mChoices;		// 0x10 (name?)
		TDatArray<CDatString>	mChoices2;		// 0x20 (name?)

		IParam();																// (stock 0x100f21b0)
		~IParam();																// (stock 0x100f2470)
		virtual const char* ParamGetName();										// 0
		virtual const CGemRefString& ParamGetNameRef();							// 1
		virtual GlmUnsignedLong ParamGetIndex();									// 2
		virtual EParamType ParamGetType() = 0;									// 3
		virtual GlmUnsignedLong ParamGetValueCount() = 0;							// 4
		virtual IParamValue* ParamGetValue( GlmUnsignedLong Index, bool Grow ) = 0;	// 5: Grow: values are added up to Index
		virtual GlmUnsignedLong ParamGetCount();									// 6
		virtual void ParamRemoveValues( GlmUnsignedLong Index, GlmUnsignedLong Num ) = 0;	// 7
		virtual GlmUnsignedLong ParamGetChoiceCount();							// 8
		virtual const char* ParamGetChoice( GlmUnsignedLong Index );				// 9
		virtual void __cdecl ParamSetChoices( GlmUnsignedLong Num, ... );			// 10 (cdecl: stock 0x100f22d0)
		virtual GlmUnsignedLong ParamGetChoice2Count();							// 11
		virtual const char* ParamGetChoice2( GlmUnsignedLong Index );				// 12
		virtual void __cdecl ParamSetChoices2( GlmUnsignedLong Num, ... );		// 13 (stock 0x100f23a0)
		virtual void ParamDestroy() = 0;										// 14: deletes the parameter
		virtual bool ParamCopyValues( IParam* Other ) = 0;						// 15: of a parameter of the same type
	};
	// The parameters with values of type V (the four derived classes).
	template<class V, IParam::EParamType Type> class TParam : public IParam
	{
	public:
		TDatArray<V>	mValues;	// 0x30

		~TParam();
		EParamType ParamGetType();
		GlmUnsignedLong ParamGetValueCount();
		IParamValue* ParamGetValue( GlmUnsignedLong Index, bool Grow );
		void ParamRemoveValues( GlmUnsignedLong Index, GlmUnsignedLong Num );
		void ParamDestroy();
		bool ParamCopyValues( IParam* Other );
		static void operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
	};
	typedef TParam<CValueInteger,IParam::PARAM_Integer>	CParamInteger;
	typedef TParam<CValueFloat,IParam::PARAM_Float>		CParamFloat;
	typedef TParam<CValueString,IParam::PARAM_String>	CParamString;
	typedef TParam<CValueObject,IParam::PARAM_Object>	CParamObject;

	//
	// Parameters, in order: the class's definitions, or an item's copy of them (with its values).
	//
	class CParamList : public TDatArray<IParam*>
	{
	public:
		IParam* NewParam( IParam::EParamType Type );					// (stock 0x100f3520; does not use the list)
		IParam* AddParam( const char* Name, IParam::EParamType Type, GlmUnsignedLong Count );	// (stock 0x100f3650)
		IParam* FindParam( const CGemRefString& Name );					// (stock 0x100ee180)
		IParam* FindParam( const char* Name );							// (stock 0x100f1130)
		void DestroyParams();											// (stock 0x100eeef0) every parameter deleted
		void CopyParams( CParamList& Other );							// (stock 0x100f3fe0)
	};

	// A category of ability classes, for the editor (0x20 bytes; AClass::sCategories).
	struct SCategory
	{
		CDatString				mName;		// 0x00
		TDatArray<AClass*>		mClasses;	// 0x10
	};

	CGemRefString			mNames[2];		// 0x54: the name scripts give (the class name without the A), and (name?) a short one
	CDatString				mDescription;	// 0x5c
	CParamList				mParams;		// 0x6c
	TDatArray<CDatString>	mParamDescs;	// 0x7c: by parameter
	GlmLong					mCategory;		// 0x8c: in sCategories; -1 none

	AClass( const AClass& );
	AClass();
	virtual ~AClass();							// 2
	virtual RClass* GetClass();					// 3
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	AClass& operator=( const AClass& );
	IParam* AbilityClassAddParamBoolean( const char* Name, GlmUnsignedLong Count, const char* Desc );
	IParam* AbilityClassAddParamFloat( const char* Name, GlmUnsignedLong Count, const char* Desc );
	IParam* AbilityClassAddParamInteger( const char* Name, GlmUnsignedLong Count, const char* Desc );
	IParam* AbilityClassAddParamObject( const char* Name, GlmUnsignedLong Count, const char* Desc );
	IParam* AbilityClassAddParamString( const char* Name, GlmUnsignedLong Count, const char* Desc );
	int AbilityClassGetCategoryIndex();
	const char* AbilityClassGetCategoryName();
	const char* AbilityClassGetDescription();
	const char* AbilityClassGetName( bool Short );
	const CGemRefString& AbilityClassGetNameRef( bool Short );
	const char* AbilityClassGetParamDesc( GlmUnsignedLong Index );
	CParamList& AbilityClassGetParams();
	void AbilityClassSetCategoryName( const char* Name );
	void AbilityClassSetDescription( const char* Text );
	void AbilityClassSetNames( const char* Name, const char* ShortName );
	static TDatArray<AClass*>& StaticAbilityClassGetCategoryClasses( GlmUnsignedLong Index );
	static GlmUnsignedLong StaticAbilityClassGetCategoryCount();
	static const char* StaticAbilityClassGetCategoryName( GlmUnsignedLong Index );
	static void StaticClassInit();
	static RClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static AClass* StaticNew();
protected:
	GLM_DATA static TDatArray<SCategory> sCategories;
private:
	GLM_DATA static RClass* sClass;
};

/*-----------------------------------------------------------------------------
	Abilities.
-----------------------------------------------------------------------------*/

//
// What a thread of a script runs (0x1c bytes): made by its class when the thread's frame enters an item of the
// script, with the item's parameters; AbilityInit, then AbilityEval each update, AbilityExit at the end. The
// abilities themselves are part 6. (Stock constructor 0x100eefc0.)
//
class GLM_API AAbility : public RObject
{
public:
	IEntScriptThread*		mThread;		// 0x14
	AClass::CParamList*		mParams;		// 0x18: the item's

	AAbility( const AAbility& );
	AAbility();
	virtual ~AAbility();														// 2
	virtual RClass* GetClass();													// 3
	virtual bool AbilityInit();													// 4
	virtual bool AbilityEval();													// 5
	virtual EEntVertexEvalBufferUse AbilityVertexEvalGetUse( EEntVertexEvalBuffer Buffer );	// 6
	virtual bool AbilityVertexEval( CEntVertexEval& Eval );						// 7
	virtual bool AbilityExit();													// 8
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	AAbility& operator=( const AAbility& );
	void AbilityCreate( IEntScriptThread* Thread, AClass::CParamList* Params );
	AClass::IParam* AbilityFindParam( const char* Name );
	REntEntity* AbilityGetEntity();
	IEntScriptThread* AbilityGetThread();
	static void StaticClassInit();
	static AClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static AAbility* StaticNew();
private:
	GLM_DATA static AClass* sClass;
};

/*-----------------------------------------------------------------------------
	Scripts objects.
-----------------------------------------------------------------------------*/

//
// A group of scripts of the .gem files ("GemScripts"; 0xa0 bytes). Groups can be shared: a shared group is in a
// list of all of them (CShareLink; RGemScripts' attribute "AutoShare"). The base's functions are in parts 2 and
// 4's ranges. (Stock constructor of RGemScripts in StaticNew 0x100ef970; destructor 0x100ef130.)
//
class GLM_API RGemScriptsBase : public RGemObject, public IEntScriptGroup
{
public:
	class CShareLink : public TDatListItem<CShareLink>
	{
	public:
		RGemScriptsBase*	mScripts;	// 0x08
		CShareLink( RGemScriptsBase* Scripts );		// (stock 0x10093c50)
		~CShareLink();
		CShareLink& operator=( const CShareLink& );
	};

	CShareLink		mShareLink;		// 0x94

	RGemScriptsBase( const RGemScriptsBase& );
	RGemScriptsBase();
	virtual ~RGemScriptsBase();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemScriptsBase& operator=( const RGemScriptsBase& );
	virtual IGemAttrTable* EntScriptGroupGetAttributes();
	virtual const char* EntScriptGroupGetName();
	bool GemScriptsGetShared();
	void GemScriptsSetShared( bool Shared );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static GlmUnsignedLong StaticGemScriptsGetSharedScripts( TDatArray<RGemScriptsBase*>& Scripts );
	static RGemObjectClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemScriptsBase* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
	GLM_DATA static CShareLink sShareDummy;
};

class GLM_API RGemScripts : public RGemScriptsBase
{
public:
	RGemScripts( const RGemScripts& );
	RGemScripts();
	virtual ~RGemScripts();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemScripts& operator=( const RGemScripts& );
	virtual IEntScript* EntScriptGroupGetScript( GlmUnsignedLong Index );
	virtual GlmUnsignedLong EntScriptGroupGetScriptCount();
	virtual IEntScript* EntScriptGroupGetScriptNamed( const char* Name );
	virtual bool GemObjAttributeGet( GlmUnsignedLong Attr );
	virtual bool GemObjAttributeSet( GlmUnsignedLong Attr );
	virtual WDialogClass* GemObjGetEditDialogClass( GlmUnsignedLong Index );
	virtual GlmUnsignedLong GemObjGetEditDialogClassCount();
	virtual const char* GemObjGetEditDialogName( GlmUnsignedLong Index );
	virtual void GemObjInitAttributes();
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemScripts* StaticNew();
private:
	GLM_DATA static RGemObjectClass* sClass;
};

//
// The data of a scripts object (0x48 bytes): the scripts. (Stock constructor 0x100f64e0.)
//
class GLM_API RGemScriptsData : public RGemObjectData
{
public:
	class CScript;
	class CScriptProcess;

	// An item of a script (0x24 bytes): from frame mStart on, the thread mThread runs an ability of the class with
	// these parameters, until the next item of the thread begins.
	struct SItem
	{
		CGemRefString			mClassName;		// 0x00: as scripts name the class (AClass::mNames[0])
		AClass*					mClass;			// 0x04: 0 when there is no such class
		float					mStart;			// 0x08: frame
		GlmUnsignedLong			mThread;		// 0x0c
		AClass::CParamList		mParams;		// 0x10: the class's, with the values of the file
		GlmUnsignedLong			mFlags;			// 0x20: 1 off (name?)
		SItem() {}								// (stock 0x100f1b30 inline)
		~SItem();								// (stock 0x100f0cc0)
	};
	// Where an item runs on its thread: the item and how many frames (sorted by start; stock 0x100f1f00).
	struct SThreadInfoBlock
	{
		SItem*					mItem;			// 0x00
		float					mFrames;		// 0x04
	};

	//
	// A script (0x3c bytes). (Stock constructor 0x100f3240, destructor 0x100f32b0.)
	//
	class GLM_API CScript : public IEntScript
	{
	public:
		CGemRefString						mName;			// 0x04
		float								mFrameRate;		// 0x08
		float								mFrameCount;	// 0x0c
		TDatArray<SItem>					mItems;			// 0x10
		IGemAttrTable*						mAttributes;	// 0x20: the script's own ("NotifyCount", "NotifyTime", ...)
		TDatArray< TDatArray<SThreadInfoBlock> >	mThreads;	// 0x24: by thread
		GlmUnsignedLong						mSerial;		// 0x34 (name?) 0 when read; a process whose copy differs starts over
		RGemScripts*						mScripts;		// 0x38

		CScript( const CScript& );
		CScript();
		~CScript();
		CScript& operator=( const CScript& );
		virtual const char* EntScriptGetName();
		virtual float EntScriptGetFrameCount();
		virtual float EntScriptGetFrameRate();
		virtual IEntScriptProcess* EntScriptSpawnProcess( REntEntity* Entity );
		virtual IGemAttrTable* EntScriptGetAttributes();
		virtual IEntScriptGroup* EntScriptGetGroup();
		void BuildThreadInfo();
		SThreadInfoBlock* ThreadInfoBlockForFrame( GlmUnsignedLong Thread, float Frame );
	};

	// A thread of a process (0x14 bytes; table stock 0x102254cc). Names mine.
	class CScriptThread : public IEntScriptThread
	{
	public:
		CScriptProcess*			mProcess;		// 0x04
		GlmUnsignedLong			mIndex;			// 0x08
		SThreadInfoBlock*		mBlock;			// 0x0c: the item running now
		AAbility*				mAbility;		// 0x10

		IEntScriptProcess* ThreadGetProcess();
		GlmUnsignedLong ThreadGetIndex();
		const char* ThreadGetAbilityName();
		float ThreadGetTime();
		void ThreadSetFrame( float Frame );								// (stock 0x100f45d0)
		bool ThreadEval();												// (stock 0x100ecfc0)
		EEntVertexEvalBufferUse ThreadVertexEvalGetUse( EEntVertexEvalBuffer Buffer );	// (stock 0x100ecfe0)
		bool ThreadVertexEval( CEntVertexEval& Eval );					// (stock 0x100ed000)
	};

	// A notify of a process (8 bytes).
	struct SNotify
	{
		float					mTime;			// 0x00
		CGemRefString			mText;			// 0x04
	};

	// A script running on an entity (0x40 bytes; table stock 0x102258c0). Names mine. (Constructor stock 0x100f3cf0.)
	class CScriptProcess : public IEntScriptProcess
	{
	public:
		REntEntity*				mEntity;		// 0x04
		CScript*				mScript;		// 0x08
		TDatArray<CScriptThread> mThreads;		// 0x0c
		float					mFrame;			// 0x1c
		float					mBlend;			// 0x20
		float					mBlendTime;		// 0x24
		GlmUnsignedLong			mFlags;			// 0x28
		GlmUnsignedLong			mSerial;		// 0x2c: the script's mSerial when the threads were made
		TDatArray<SNotify>		mNotifies;		// 0x30

		CScriptProcess();
		~CScriptProcess();												// (stock 0x100f3d40)
		void ProcessDestroy();
		IEntScript* ProcessGetScript();
		REntEntity* ProcessGetEntity();
		GlmUnsignedLong ProcessGetThreadCount();
		IEntScriptThread* ProcessGetThread( GlmUnsignedLong Index );
		void ProcessSetFrame( float Frame );
		float ProcessGetFrame();
		void ProcessSetBlend( float Blend );
		float ProcessGetBlend();
		void ProcessSetBlendTime( float Seconds );
		float ProcessGetBlendTime();
		void ProcessSetFlags( GlmUnsignedLong Flags );
		GlmUnsignedLong ProcessGetFlags();
		void ProcessClearNotifies();
		void ProcessAddNotify( float Time, const char* Text );
		GlmUnsignedLong ProcessGetNotifyCount();
		float ProcessGetNotifyTime( GlmUnsignedLong Index );
		const char* ProcessGetNotifyText( GlmUnsignedLong Index );
		bool ProcessUpdate();
		EEntVertexEvalBufferUse ProcessVertexEvalGetUse( EEntVertexEvalBuffer Buffer );
		bool ProcessVertexEval( CEntVertexEval& Eval );
		void ProcessExitAbilities();									// (stock 0x100eeba0)
		void ProcessStart( REntEntity* Entity, CScript* Script, bool Rewind );	// (stock 0x100f46b0)
		void ProcessCheckSerial()										// (inline in every slot that uses the threads)
		{
			if( mScript && mScript->mSerial!=mSerial )
				ProcessStart( mEntity, mScript, false );
		}
	};

	TDatArray<CScript>		mScripts;		// 0x38

	RGemScriptsData( const RGemScriptsData& );
	RGemScriptsData();
	virtual ~RGemScriptsData();
	static void* operator new( size_t Size );
	static void operator delete( void* Memory );
	RGemScriptsData& operator=( const RGemScriptsData& );
	virtual bool GemObjDataLoad( IFileRead* File, GlmUnsignedLong Version );
	virtual bool GemObjDataSave( IFileWrite* File, IGemFixupTable* Fixups );
	virtual RClass* GetClass();
	static void StaticClassInit();
	static RGemObjectDataClass* StaticGetClass();
	static GlmUnsignedLong StaticGetClassFlags();
	static RGemScriptsData* StaticNew();
private:
	GLM_DATA static RGemObjectDataClass* sClass;
};

// The FEAST parser of the agents' scripts (RGemAgent; made at the first call, GlmScripts.cpp). (Stock 0x100adb70.)
FEAST::IPrsParser* GEM_AgentScriptParser();

/*-----------------------------------------------------------------------------
	The layouts, as the stock code has them.
-----------------------------------------------------------------------------*/

GLM_LAYOUT( sizeof(AClass::CValueInteger)==8 && sizeof(AClass::CValueString)==8 && sizeof(AClass::CValueObject)==8 );
GLM_LAYOUT( sizeof(AClass::CParamInteger)==0x40 && sizeof(AClass::CParamObject)==0x40 );
GLM_LAYOUT( __builtin_offsetof(AClass::CParamInteger,mChoices)==0x10 && __builtin_offsetof(AClass::CParamInteger,mValues)==0x30 );
GLM_LAYOUT( sizeof(AClass::SCategory)==0x20 && sizeof(AClass::CParamList)==0x10 );
GLM_LAYOUT( sizeof(AClass)==0x90 && __builtin_offsetof(AClass,mNames)==0x54 && __builtin_offsetof(AClass,mDescription)==0x5c );
GLM_LAYOUT( __builtin_offsetof(AClass,mParams)==0x6c && __builtin_offsetof(AClass,mParamDescs)==0x7c && __builtin_offsetof(AClass,mCategory)==0x8c );
GLM_LAYOUT( sizeof(AAbility)==0x1c && __builtin_offsetof(AAbility,mThread)==0x14 && __builtin_offsetof(AAbility,mParams)==0x18 );
GLM_LAYOUT( sizeof(RGemScriptsBase::CShareLink)==0xc && sizeof(RGemScriptsBase)==0xa0 && sizeof(RGemScripts)==0xa0 );
GLM_LAYOUT( __builtin_offsetof(RGemScriptsBase,mShareLink)==0x94 );
GLM_LAYOUT( sizeof(RGemScriptsData::SItem)==0x24 && __builtin_offsetof(RGemScriptsData::SItem,mParams)==0x10 );
GLM_LAYOUT( sizeof(RGemScriptsData::SThreadInfoBlock)==8 && sizeof(RGemScriptsData::SNotify)==8 );
GLM_LAYOUT( sizeof(RGemScriptsData::CScript)==0x3c && __builtin_offsetof(RGemScriptsData::CScript,mItems)==0x10 );
GLM_LAYOUT( __builtin_offsetof(RGemScriptsData::CScript,mAttributes)==0x20 && __builtin_offsetof(RGemScriptsData::CScript,mSerial)==0x34 );
GLM_LAYOUT( sizeof(RGemScriptsData::CScriptThread)==0x14 && sizeof(RGemScriptsData::CScriptProcess)==0x40 );
GLM_LAYOUT( __builtin_offsetof(RGemScriptsData::CScriptProcess,mFrame)==0x1c && __builtin_offsetof(RGemScriptsData::CScriptProcess,mNotifies)==0x30 );
GLM_LAYOUT( sizeof(RGemScriptsData)==0x48 && __builtin_offsetof(RGemScriptsData,mScripts)==0x38 );

} // namespace GLM

#endif
