/*=============================================================================
	GlmEntity.h: Golem's entities, written by hand from the stock GlmLib.dll
	(part 3 of the rewrite, <work folder>/analysis/glmlib/MAP.md): what the
	engine holds and drives, the entity (REntEntity, the library's
	RGemEntity), what is attached to one (REntAttachment, RGemEntityAttachment),
	what it carries by name (REntPropertyObject), and the vertex evaluation
	it is asked for (CEntVertexEval).

	Layouts are the stock DLL's, checked by the static_asserts at the end;
	where a member is read is said with the stock address of the code that
	shows it. The entity's interfaces have no exported names for their
	functions: the names are the engine's view of them (Engine/Inc/Retail/
	GlmLib.h) where it has one, else mine, marked "(name?)".
=============================================================================*/

#ifndef _INC_GLMENTITY
#define _INC_GLMENTITY

namespace GLM
{

class REntEntity;
class REntAttachment;
class REntPropertyObject;
class IEntModel;
class IEntAgent;
class IEntScript;
class IEntScriptGroup;
class IEntScriptProcess;
class IEntAttachmentModifier;
class IGemAttrTable;

/*-----------------------------------------------------------------------------
	Vertex evaluation.
-----------------------------------------------------------------------------*/

// The kinds of vertex data an evaluation fills (stock 0x100c3820 and the entity's 0x100c3220: 1 to 4, 16 to 23).
enum EEntVertexEvalBuffer : int
{
	ENTVEB_Points		= 1,
	ENTVEB_Normals		= 2,
	ENTVEB_Colors		= 3,	// (name?) RGemColorFrames::ColorFramesEval's
	ENTVEB_Buffer4		= 4,	// (name?)
	ENTVEB_TexUV0		= 16,	// .. ENTVEB_TexUV0+7: the texture coordinates of stages 0 to 7
};
// What an ability or a script process does with a kind of vertex data (AbilityVertexEvalGetUse).
enum EEntVertexEvalBufferUse : int
{
	ENTVEBU_None		= 0,
	ENTVEBU_Modify		= 1,	// (name?)
	ENTVEBU_Replace		= 2,	// (name?) it makes the data itself: the model does not (stock 0x100c3820)
};
enum
{
	ENTVEBF_Evaluate	= 1,	// the buffer is wanted
	ENTVEBF_Data2		= 2,	// (name?) it needs its second pointer too
	ENTVEBF_Replaced	= 4,	// (name?) a script process makes it (stock 0x100c3820)
};

// (CEntVertexEval and its buffers are part 4's, GlmModel.h: mFlags of a buffer are ENTVEBF_; the evaluation's
// mRetailUnknown120[0] is ENTVEF_ flags, [1] the entity's state at the last evaluation, RGemEntity::EntityVertexEval.)
class CEntVertexEval;
enum
{
	ENTVEF_SkipUnchanged	= 1,	// (name?) nothing is done when the entity is as at the last evaluation
};

/*-----------------------------------------------------------------------------
	The entity's interfaces.
-----------------------------------------------------------------------------*/

//
// Something an entity carries by name (EntitySetProperty): an object of the library's class system, 0x14 bytes.
// (Stock constructor 0x10096b70, destructor 0x10090ae0.)
//
class GLM_API REntPropertyObject : public RObject
{
public:
	REntPropertyObject();
	REntPropertyObject( const REntPropertyObject& );
	virtual ~REntPropertyObject();								// 2
	virtual RClass* GetClass();									// 3
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	REntPropertyObject& operator=( const REntPropertyObject& );
	static void StaticClassInit();
	static RClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static REntPropertyObject* StaticNew();
private:
	GLM_DATA static RClass* sClass;
};

// What an entity keeps of a property (EntityGetProperty): the library's one class of it is RGemEntity's CEntProperty.
class IEntProperty
{
public:
	virtual bool PropertyDestroy() = 0;							// 0: deletes it (and the object, unless kept)
	virtual const char* PropertyGetName() = 0;					// 1
	virtual REntPropertyObject* PropertyGetObject() = 0;		// 2
};

//
// Something attached to an entity at one of its nodes (0x14 bytes here). The library's own is RGemEntityAttachment.
//
class GLM_API REntAttachment : public RObject
{
public:
	virtual ~REntAttachment();																// 2
	virtual RClass* GetClass();																// 3
	virtual bool AttachmentSetEntity( REntEntity* Entity ) = 0;								// 4: the entity it is attached to
	virtual REntEntity* AttachmentGetOwner() = 0;											// 5 (name?)
	virtual bool AttachmentSetIndex( unsigned long Index ) = 0;								// 6
	virtual unsigned long AttachmentGetIndex() = 0;											// 7
	virtual bool AttachmentSetName( const char* Name ) = 0;									// 8
	virtual const char* AttachmentGetName() = 0;											// 9
	virtual bool AttachmentSetNode( REntNode* Node ) = 0;									// 10
	virtual REntNode* AttachmentGetNode() = 0;												// 11
	virtual bool AttachmentSetAttached( REntEntity* Entity ) = 0;							// 12 (name?) the attached entity
	virtual REntEntity* AttachmentGetEntity() = 0;											// 13: the attached entity
	virtual unsigned long AttachmentGetCoordsCount() = 0;									// 14
	virtual bool AttachmentSetCoords( unsigned long Index, const VCoords3& Coords ) = 0;	// 15
	virtual VCoords3 AttachmentGetCoords( unsigned long Index ) = 0;						// 16
	virtual bool AttachmentSetFlags( unsigned long Flags ) = 0;								// 17
	virtual unsigned long AttachmentGetFlags() = 0;											// 18
	virtual bool AttachmentInit( REntEntity* Entity, IGemAttrTable* Attributes, unsigned long Index ) = 0;	// 19 (name?) from a blueprint's Attach* attributes
	virtual void AttachmentVertexUpdate( CEntVertexEval* Eval );							// 20
	virtual bool AttachmentAddModifier( IEntAttachmentModifier* Modifier );					// 21
	virtual bool AttachmentRemoveModifier( IEntAttachmentModifier* Modifier );				// 22
	virtual VCoords3 AttachmentModifiersUpdateCoords( const VCoords3& Coords );				// 23

	REntAttachment();
	REntAttachment( const REntAttachment& );
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	REntAttachment& operator=( const REntAttachment& );
	static void StaticClassInit();
	static RClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static REntAttachment* StaticNew();
private:
	GLM_DATA static RClass* sClass;
};

//
// An entity: an instance of a model with its nodes, materials, attachments, script processes and agent (0x14
// bytes here). The library's own is RGemEntity (blueprints make them: RGemBlueprint::EntityFactoryNew).
//
class GLM_API REntEntity : public RObject
{
public:
	virtual ~REntEntity();																	// 2
	virtual RClass* GetClass();																// 3
	virtual void EntitySetOwner( void* Owner ) = 0;											// 4 (name?) the engine's mesh instance
	virtual void* EntityGetOwner() = 0;														// 5 (name?)
	virtual IEntModel* EntityGetModel() = 0;												// 6
	virtual IEntAgent* EntityGetAgent() = 0;												// 7 (name?)
	virtual VCoords3 EntityGetOriginCoords() = 0;											// 8
	virtual bool EntitySetOriginCoords( const VCoords3& Coords ) = 0;						// 9 (name?)
	virtual unsigned long EntityGetAnimCount() = 0;											// 10 (name?) the scripts of all groups
	virtual IEntScript* EntityGetAnimIndexed( unsigned long Index ) = 0;					// 11 (name?)
	virtual IEntScript* EntityGetAnimNamed( const char* Name ) = 0;							// 12 (name?) "Group:Script" or "Script"
	virtual unsigned long EntityGetChannelCount() = 0;										// 13 (name?)
	virtual bool EntitySetChannelProcess( unsigned long Channel, IEntScriptProcess* Process, bool Old ) = 0;	// 14 (name?)
	virtual IEntScriptProcess* EntityGetChannelProcess( unsigned long Channel, bool Old ) = 0;	// 15 (name?)
	virtual unsigned long EntityGetScriptGroupCount() = 0;									// 16 (name?)
	virtual IEntScriptGroup* EntityGetScriptGroup( unsigned long Index ) = 0;				// 17 (name?)
	virtual REntEntity* EntityGetScriptGroupEntity( IEntScriptGroup* Group ) = 0;			// 18 (name?) the entity the group came with
	virtual unsigned long EntityGetNodeCount() = 0;											// 19
	virtual bool EntitySetNode( unsigned long Index, REntNode* Node ) = 0;					// 20 (name?)
	virtual REntNode* EntityGetNode( unsigned long Index, bool Model ) = 0;					// 21: Model: the model's node
	virtual REntNode* EntityGetNodeNamed( const char* Name, bool Model ) = 0;				// 22 (name?)
	virtual unsigned long EntityGetMaterialCount() = 0;										// 23 (name?)
	virtual REntMaterial* EntityGetMaterial( unsigned long Index, bool Model ) = 0;			// 24 (name?)
	virtual unsigned long EntityGetAttachmentCount() = 0;									// 25 (name?)
	virtual bool EntitySetAttachment( unsigned long Index, REntAttachment* Attachment ) = 0;	// 26 (name?)
	virtual REntAttachment* EntityGetAttachmentIndexed( unsigned long Index ) = 0;			// 27 (name?)
	virtual REntAttachment* EntityGetAttachment( const char* Name ) = 0;					// 28 (name?)
	virtual unsigned long EntityGetPointCount() = 0;										// 29
	virtual unsigned long EntityGetNormalCount() = 0;										// 30 (name?)
	virtual unsigned long EntityGetColorCount() = 0;										// 31 (name?)
	virtual unsigned long EntityGetTextureStageCount() = 0;									// 32 (name?)
	virtual unsigned long EntityGetTexUVCount( unsigned long Stage ) = 0;					// 33 (name?)
	virtual bool EntityVertexEval( CEntVertexEval& Eval ) = 0;								// 34
	virtual IGemAttrTable* EntityGetProps() = 0;											// 35 (name?) the blueprint's attributes
	virtual IEntProperty* EntitySetProperty( const char* Name, REntPropertyObject* Object, bool Kept ) = 0;	// 36 (name?)
	virtual IEntProperty* EntityGetProperty( const char* Name ) = 0;						// 37 (name?)
	virtual bool EntitySetFlags( unsigned long Flags ) = 0;									// 38 (name?)
	virtual unsigned long EntityGetFlags() = 0;												// 39 (name?) bit 0: not drawn
	virtual bool EntityLoadState( IFileRead* File ) = 0;									// 40 (name?)
	virtual bool EntitySaveState( IFileWrite* File ) = 0;									// 41 (name?)

	REntEntity();
	REntEntity( const REntEntity& );
	static void* operator new( unsigned int Size );
	static void operator delete( void* Memory );
	REntEntity& operator=( const REntEntity& );
	static void StaticClassInit();
	static RClass* StaticGetClass();
	static unsigned long StaticGetClassFlags();
	static REntEntity* StaticNew();
private:
	GLM_DATA static RClass* sClass;
};

/*-----------------------------------------------------------------------------
	The library's entity.
-----------------------------------------------------------------------------*/

//
// A property of an entity (0x28 bytes, table 0x10222840; constructor 0x100be250). The entity's list of them has
// a head of this class (no name, no object). The link is not the object's first member: the list's pointers are
// the links' addresses (stock 0x100bfc50), so the list is walked by hand (FEntPropertyLink).
//
struct FEntPropertyLink
{
	FEntPropertyLink*	mNext;		// (offset 0 of the link: the stock walk goes by mPrev)
	FEntPropertyLink*	mPrev;
	void Unlink()
	{
		mNext->mPrev = mPrev;
		mPrev->mNext = mNext;
		mPrev = this;
		mNext = this;
	}
	// In front of Other along mPrev: the first one a walk from Other by mPrev meets (stock 0x100bfc50).
	void LinkAfter( FEntPropertyLink* Other )
	{
		Unlink();
		mNext = Other;
		mPrev = Other->mPrev;
		mPrev->mNext = this;
		mNext->mPrev = this;
	}
	void LinkAfterProperty( class CEntProperty* Other );	// (stock 0x100bfc50: the same, given the property)
};
class CEntProperty : public IEntProperty
{
public:
	FEntPropertyLink		mLink;		// 0x04
	CDatString				mName;		// 0x0c
	unsigned long			mHash;		// 0x1c: STR_Hashi of the name
	REntPropertyObject*		mObject;	// 0x20
	bool					mKept;		// 0x24: the entity does not delete the object

	CEntProperty( const char* Name, REntPropertyObject* Object, bool Kept );	// (stock 0x100be250)
	~CEntProperty();															// (stock 0x100be0e0)
	bool PropertyDestroy();														// (stock 0x100bea60)
	const char* PropertyGetName();												// (stock 0x100be2f0)
	REntPropertyObject* PropertyGetObject();									// (stock 0x100be2e0)
	static CEntProperty* FromLink( FEntPropertyLink* Link ) { return Link ? (CEntProperty*)((char*)Link-4) : 0; }
};

//
// The library's entity (0xfc bytes; table 0x10222bf8, constructor 0x100bf7e0, destructor 0x100c39d0). Not
// exported: registered as "RGemEntity" (stock 0x100c1d20, StaticNew 0x100c0250).
//
class RGemEntity : public REntEntity
{
public:
	// A channel's two script processes: the one being blended out (Old) and the current one.
	struct SChannel
	{
		IEntScriptProcess*	mProcess[2];		// [0]: Old; [1]: current
	};
	// The entities a channel's processes belong to when they are another entity's (an attachment's script proxy).
	struct SChannelOwner
	{
		CRefPtr				mEntity[2];			// [0]: Old; [1]: current (stock 0x100bd5d0 makes one)
	};

	void*					mOwner;				// 0x14: the engine's mesh instance
	VCoords3				mOrigin;			// 0x18
	unsigned long			mFlags;				// 0x54
	CRefPtr					mBlueprint;			// 0x58
	CRefPtr					mModel;				// 0x5c
	IEntAgent*				mAgent;				// 0x60
	TDatArray<IEntScriptGroup*>	mScriptGroups;	// 0x64
	TDatArray<CRefPtr>		mScriptGroupEntities;	// 0x74: for each group, the entity it came with
	TDatArray<SChannel>		mChannels;			// 0x84
	TDatArray<SChannelOwner> mChannelOwners;	// 0x94
	TDatArray<CRefPtr>		mNodes;				// 0xa4
	TDatArray<CRefPtr>		mMaterials;			// 0xb4
	TDatArray<CRefPtr>		mAttachments;		// 0xc4
	CEntProperty			mProperties;		// 0xd4: the head of the list of properties

	RGemEntity();
	virtual ~RGemEntity();
	virtual RClass* GetClass();
	virtual void EntitySetOwner( void* Owner );
	virtual void* EntityGetOwner();
	virtual IEntModel* EntityGetModel();
	virtual IEntAgent* EntityGetAgent();
	virtual VCoords3 EntityGetOriginCoords();
	virtual bool EntitySetOriginCoords( const VCoords3& Coords );
	virtual unsigned long EntityGetAnimCount();
	virtual IEntScript* EntityGetAnimIndexed( unsigned long Index );
	virtual IEntScript* EntityGetAnimNamed( const char* Name );
	virtual unsigned long EntityGetChannelCount();
	virtual bool EntitySetChannelProcess( unsigned long Channel, IEntScriptProcess* Process, bool Old );
	virtual IEntScriptProcess* EntityGetChannelProcess( unsigned long Channel, bool Old );
	virtual unsigned long EntityGetScriptGroupCount();
	virtual IEntScriptGroup* EntityGetScriptGroup( unsigned long Index );
	virtual REntEntity* EntityGetScriptGroupEntity( IEntScriptGroup* Group );
	virtual unsigned long EntityGetNodeCount();
	virtual bool EntitySetNode( unsigned long Index, REntNode* Node );
	virtual REntNode* EntityGetNode( unsigned long Index, bool Model );
	virtual REntNode* EntityGetNodeNamed( const char* Name, bool Model );
	virtual unsigned long EntityGetMaterialCount();
	virtual REntMaterial* EntityGetMaterial( unsigned long Index, bool Model );
	virtual unsigned long EntityGetAttachmentCount();
	virtual bool EntitySetAttachment( unsigned long Index, REntAttachment* Attachment );
	virtual REntAttachment* EntityGetAttachmentIndexed( unsigned long Index );
	virtual REntAttachment* EntityGetAttachment( const char* Name );
	virtual unsigned long EntityGetPointCount();
	virtual unsigned long EntityGetNormalCount();
	virtual unsigned long EntityGetColorCount();
	virtual unsigned long EntityGetTextureStageCount();
	virtual unsigned long EntityGetTexUVCount( unsigned long Stage );
	virtual bool EntityVertexEval( CEntVertexEval& Eval );
	virtual IGemAttrTable* EntityGetProps();
	virtual IEntProperty* EntitySetProperty( const char* Name, REntPropertyObject* Object, bool Kept );
	virtual IEntProperty* EntityGetProperty( const char* Name );
	virtual bool EntitySetFlags( unsigned long Flags );
	virtual unsigned long EntityGetFlags();
	virtual bool EntityLoadState( IFileRead* File );
	virtual bool EntitySaveState( IFileWrite* File );

	void PrepareBuffer( CEntVertexEval& Eval, unsigned long Kind );	// (stock 0x100c3820)
	static RClass* StaticGetClass();								// (stock 0x100c1d20)
	static RObject* StaticNew();									// (stock 0x100c0250)
	static void operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
};

//
// The library's attachment (0x78 bytes; table 0x10222850, constructor 0x100be3c0, destructor 0x100c2390): an
// entity made from another blueprint, at a node of the entity it is attached to. Not exported: registered as
// "RGemEntityAttachment" (stock 0x100c0b30, StaticNew 0x100bf400) and made by that name from a blueprint's
// AttachClass attribute (stock 0x100c1e10).
//
class RGemEntityAttachment : public REntAttachment
{
public:
	CRefPtr					mOwner;			// 0x14: the entity it is attached to
	unsigned long			mIndex;			// 0x18
	CGemRefString			mName;			// 0x1c
	CRefPtr					mNode;			// 0x20
	CRefPtr					mEntity;		// 0x24: the attached entity (deleted with the attachment)
	VCoords3				mCoords;		// 0x28
	unsigned long			mFlags;			// 0x64
	TDatArray<IEntAttachmentModifier*>	mModifiers;	// 0x68

	RGemEntityAttachment();
	virtual ~RGemEntityAttachment();
	virtual RClass* GetClass();
	virtual bool AttachmentSetEntity( REntEntity* Entity );
	virtual REntEntity* AttachmentGetOwner();
	virtual bool AttachmentSetIndex( unsigned long Index );
	virtual unsigned long AttachmentGetIndex();
	virtual bool AttachmentSetName( const char* Name );
	virtual const char* AttachmentGetName();
	virtual bool AttachmentSetNode( REntNode* Node );
	virtual REntNode* AttachmentGetNode();
	virtual bool AttachmentSetAttached( REntEntity* Entity );
	virtual REntEntity* AttachmentGetEntity();
	virtual unsigned long AttachmentGetCoordsCount();
	virtual bool AttachmentSetCoords( unsigned long Index, const VCoords3& Coords );
	virtual VCoords3 AttachmentGetCoords( unsigned long Index );
	virtual bool AttachmentSetFlags( unsigned long Flags );
	virtual unsigned long AttachmentGetFlags();
	virtual bool AttachmentInit( REntEntity* Entity, IGemAttrTable* Attributes, unsigned long Index );
	virtual bool AttachmentAddModifier( IEntAttachmentModifier* Modifier );
	virtual bool AttachmentRemoveModifier( IEntAttachmentModifier* Modifier );
	virtual VCoords3 AttachmentModifiersUpdateCoords( const VCoords3& Coords );

	static RClass* StaticGetClass();		// (stock 0x100c0b30)
	static RObject* StaticNew();			// (stock 0x100bf400)
	static void operator delete( void* Memory ) { MEM_GetAlloc()->MemFree( Memory ); }
};

GLM_API void ENT_Init();
GLM_API void ENT_Shutdown();

/*-----------------------------------------------------------------------------
	The layouts, as the stock code has them.
-----------------------------------------------------------------------------*/

GLM_LAYOUT( sizeof(REntPropertyObject)==0x14 && sizeof(REntAttachment)==0x14 && sizeof(REntEntity)==0x14 );
GLM_LAYOUT( sizeof(CEntProperty)==0x28 && __builtin_offsetof(CEntProperty,mName)==0xc );
GLM_LAYOUT( __builtin_offsetof(CEntProperty,mHash)==0x1c && __builtin_offsetof(CEntProperty,mKept)==0x24 );
GLM_LAYOUT( sizeof(RGemEntity::SChannel)==8 && sizeof(RGemEntity::SChannelOwner)==8 );
GLM_LAYOUT( sizeof(RGemEntity)==0xfc && __builtin_offsetof(RGemEntity,mOrigin)==0x18 );
GLM_LAYOUT( __builtin_offsetof(RGemEntity,mFlags)==0x54 && __builtin_offsetof(RGemEntity,mModel)==0x5c );
GLM_LAYOUT( __builtin_offsetof(RGemEntity,mAgent)==0x60 && __builtin_offsetof(RGemEntity,mScriptGroups)==0x64 );
GLM_LAYOUT( __builtin_offsetof(RGemEntity,mChannels)==0x84 && __builtin_offsetof(RGemEntity,mChannelOwners)==0x94 );
GLM_LAYOUT( __builtin_offsetof(RGemEntity,mNodes)==0xa4 && __builtin_offsetof(RGemEntity,mAttachments)==0xc4 );
GLM_LAYOUT( __builtin_offsetof(RGemEntity,mProperties)==0xd4 );
GLM_LAYOUT( sizeof(RGemEntityAttachment)==0x78 && __builtin_offsetof(RGemEntityAttachment,mName)==0x1c );
GLM_LAYOUT( __builtin_offsetof(RGemEntityAttachment,mEntity)==0x24 && __builtin_offsetof(RGemEntityAttachment,mCoords)==0x28 );
GLM_LAYOUT( __builtin_offsetof(RGemEntityAttachment,mFlags)==0x64 && __builtin_offsetof(RGemEntityAttachment,mModifiers)==0x68 );

} // namespace GLM

#endif
