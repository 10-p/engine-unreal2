/*=============================================================================
	GlmEntity.cpp: Golem's entities (part 3 of the rewrite): the library's
	entity RGemEntity (what the engine holds for a mesh instance: nodes,
	materials, attachments, script processes, vertex evaluation, saved
	state), its properties, the interfaces' own functions (REntAttachment,
	REntPropertyObject, the node tree's), ENT_. Written from the stock
	GlmLib.dll; each function names the stock function it is.
=============================================================================*/

#include "GlmEntityPrivate.h"

namespace GLM
{

/*-----------------------------------------------------------------------------
	ENT_.
-----------------------------------------------------------------------------*/

// (Stock 0x10090200: nothing.)
void ENT_Init()
{
}
GLM_HOOK( 0x10090200, ENT_Init )

// (Stock 0x10090210: nothing.)
void ENT_Shutdown()
{
}
GLM_HOOK( 0x10090210, ENT_Shutdown )

/*-----------------------------------------------------------------------------
	The interfaces' own functions.
-----------------------------------------------------------------------------*/

// (Stock 0x10096b70.)
REntPropertyObject::REntPropertyObject()
{
}
GLM_HOOK_SYM( 0x10096b70, "??0REntPropertyObject@GLM@@QAE@XZ" )

// (Stock 0x10090ae0: RObject's.)
REntPropertyObject::~REntPropertyObject()
{
}
GLM_HOOK_SYM( 0x10090ae0, "??1REntPropertyObject@GLM@@UAE@XZ" )

REntAttachment::REntAttachment()
{
}

REntAttachment::~REntAttachment()
{
}

// (Stock 0x100a3010.)
RClass* REntAttachment::GetClass()
{
	return StaticGetClass();
}

// (Stock 0x100908d0: nothing.)
void REntAttachment::AttachmentVertexUpdate( CEntVertexEval* Eval )
{
}

// (Stock 0x100908e0: an attachment takes none.)
bool REntAttachment::AttachmentAddModifier( IEntAttachmentModifier* Modifier )
{
	return false;
}
GLM_HOOK_SYM( 0x100908e0, "?AttachmentAddModifier@REntAttachment@GLM@@UAE_NPAVIEntAttachmentModifier@2@@Z" )

// (Stock 0x100908f0.)
bool REntAttachment::AttachmentRemoveModifier( IEntAttachmentModifier* Modifier )
{
	return false;
}
GLM_HOOK_SYM( 0x100908f0, "?AttachmentRemoveModifier@REntAttachment@GLM@@UAE_NPAVIEntAttachmentModifier@2@@Z" )

// (Stock 0x10090900: the frame as it is.)
VCoords3 REntAttachment::AttachmentModifiersUpdateCoords( const VCoords3& Coords )
{
	return Coords;
}
GLM_HOOK_SYM( 0x10090900, "?AttachmentModifiersUpdateCoords@REntAttachment@GLM@@UAE?AVVCoords3@2@ABV32@@Z" )

REntEntity::REntEntity()
{
}

REntEntity::~REntEntity()
{
}

// (Stock 0x100a3030.)
RClass* REntEntity::GetClass()
{
	return StaticGetClass();
}

//
// The node tree's functions the engine imports (TDatTreeItem<REntNode>, GlmCore.h's template: these are its
// stock copies for nodes).
//
template void TDatTreeItem<REntNode>::TreeSetParent( REntNode*, bool );
template REntNode* TDatTreeItem<REntNode>::TreeGetParent();
template bool TDatTreeItem<REntNode>::TreeHasChildren();
template GlmUnsignedLong TDatTreeItem<REntNode>::TreeGetChildCount();
template REntNode* TDatTreeItem<REntNode>::TreeGetChild( GlmUnsignedLong );
GLM_HOOK_SYM( 0x10098180, "?TreeSetParent@?$TDatTreeItem@VREntNode@GLM@@@GLM@@QAEXPAVREntNode@2@_N@Z" )
GLM_HOOK_SYM( 0x10095710, "?TreeGetParent@?$TDatTreeItem@VREntNode@GLM@@@GLM@@QAEPAVREntNode@2@XZ" )
GLM_HOOK_SYM( 0x10095720, "?TreeHasChildren@?$TDatTreeItem@VREntNode@GLM@@@GLM@@QAE_NXZ" )
GLM_HOOK_SYM( 0x10095740, "?TreeGetChildCount@?$TDatTreeItem@VREntNode@GLM@@@GLM@@QAEKXZ" )
GLM_HOOK_SYM( 0x10095760, "?TreeGetChild@?$TDatTreeItem@VREntNode@GLM@@@GLM@@QAEPAVREntNode@2@K@Z" )

/*-----------------------------------------------------------------------------
	The library's casts to this part's classes (GlmCast, GlmGem.h): their
	stock copies.
-----------------------------------------------------------------------------*/

GLM_HOOK( 0x100a20b0, GlmCast<REntEntity> )
GLM_HOOK( 0x100c2330, GlmCast<REntNode> )
GLM_HOOK( 0x100c2e10, GlmCast<REntMaterial> )
GLM_HOOK( 0x100c0b10, GlmCast<REntAttachment> )
GLM_HOOK( 0x100c0ad0, GlmCast<RGemModel> )

/*-----------------------------------------------------------------------------
	CEntProperty.
-----------------------------------------------------------------------------*/

// (Stock 0x100be250.)
CEntProperty::CEntProperty( const char* Name, REntPropertyObject* Object, bool Kept )
{
	mLink.mPrev = &mLink;
	mLink.mNext = &mLink;
	mName = Name;
	mHash = STR_Hashi( Name );
	mKept = Kept;
	mObject = Object;
}

// (Stock 0x100be0e0.)
CEntProperty::~CEntProperty()
{
	mName.~CDatString();
	::new( &mName, GlmPlacement ) CDatString;	// (the member's own destructor runs after; it finds an empty string)
	mLink.Unlink();
}

// The property and its object (unless kept) deleted. (Stock 0x100bea60.)
bool CEntProperty::PropertyDestroy()
{
	if( mObject && !mKept )
		delete mObject;
	mLink.Unlink();
	this->~CEntProperty();
	MEM_GetAlloc()->MemFree( this );
	return true;
}

// (Stock 0x100be2f0.)
const char* CEntProperty::PropertyGetName()
{
	return *mName;
}

// (Stock 0x100be2e0.)
REntPropertyObject* CEntProperty::PropertyGetObject()
{
	return mObject;
}

// (Stock 0x100bfc50.)
void FEntPropertyLink::LinkAfterProperty( CEntProperty* Other )
{
	LinkAfter( Other ? &Other->mLink : 0 );
}
GLM_HOOK( 0x100bfc50, FEntPropertyLink::LinkAfterProperty )

} // namespace GLM

// (Names of the hooks of the class's members: our compiler's.)
GLM_HOOK_SYM( 0x100be250, "??0CEntProperty@GLM@@QAE@PBDPAVREntPropertyObject@1@_N@Z" )
GLM_HOOK_SYM( 0x100be0e0, "??1CEntProperty@GLM@@QAE@XZ" )
GLM_HOOK_SYM( 0x100bea60, "?PropertyDestroy@CEntProperty@GLM@@UAE_NXZ" )
GLM_HOOK_SYM( 0x100be2f0, "?PropertyGetName@CEntProperty@GLM@@UAEPBDXZ" )
GLM_HOOK_SYM( 0x100be2e0, "?PropertyGetObject@CEntProperty@GLM@@UAEPAVREntPropertyObject@2@XZ" )

namespace GLM
{

/*-----------------------------------------------------------------------------
	RGemEntity.
-----------------------------------------------------------------------------*/

GLM_VAR( RClass*, GGemEntityClass, 0x102ae860 )

// (Stock 0x100c1d20.)
RClass* RGemEntity::StaticGetClass()
{
	if( !GGemEntityClass() )
	{
		GGemEntityClass() = RClass::StaticNew();
		GGemEntityClass()->ClassInit( "RGemEntity", REntEntity::StaticGetClass(), 0, StaticNew );
		GGemEntityClass()->AddInterface( REntEntity::StaticGetClass(), 0 );
	}
	return GGemEntityClass();
}
GLM_HOOK( 0x100c1d20, RGemEntity::StaticGetClass )

// (Stock 0x100c0250: zeroed memory, the constructor.)
RObject* RGemEntity::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemEntity) );
	memset( Memory, 0, sizeof(RGemEntity) );
	if( !Memory )
		return 0;
#if GLM_HYBRID
	return (RGemEntity*)GLM_STOCK_FN( void* (__thiscall*)( void* ), 0x100bf7e0 )( Memory );
#else
	return GlmConstruct<RGemEntity>( Memory );
#endif
}
GLM_HOOK( 0x100c0250, RGemEntity::StaticNew )

// (Stock 0x100bf7e0.)
RGemEntity::RGemEntity()
:	mOwner( 0 )
,	mFlags( 0 )
,	mBlueprint( (RObject*)0 )
,	mModel( (RObject*)0 )
,	mAgent( 0 )
,	mProperties( 0, 0, false )
{
}
GLM_HOOK_SYM( 0x100bf7e0, "??0RGemEntity@GLM@@QAE@XZ" )
GLM_HOOK_SYM( 0x100c39a0, "??_GRGemEntity@GLM@@UAEPAXI@Z" )

//
// (Stock 0x100c39d0.) The channels' processes, the nodes (taken out of their tree first, then deleted), the
// materials, the attachments, the agent and the properties are deleted; the members go after.
//
RGemEntity::~RGemEntity()
{
	for( GlmUnsignedLong i=0; i<mChannels.mCount; i++ )
	{
		if( mChannels[i].mProcess[0] )
			mChannels[i].mProcess[0]->ProcessDestroy();
		if( mChannels[i].mProcess[1] )
			mChannels[i].mProcess[1]->ProcessDestroy();
	}
	for( GlmUnsignedLong i=0; i<mNodes.mCount; i++ )
	{
		if( REntNode* Node = GlmCast<REntNode>( mNodes[i].mLink->mObject ) )
		{
			TDatTreeItem<REntNode>* Item = Node;
			Item->Unlink();
			Item->mParent = 0;
		}
	}
	for( GlmUnsignedLong i=0; i<mNodes.mCount; i++ )
		if( GlmCast<REntNode>( mNodes[i].mLink->mObject ) )
			if( REntNode* Node = GlmCast<REntNode>( mNodes[i].mLink->mObject ) )
				delete Node;
	for( GlmUnsignedLong i=0; i<mMaterials.mCount; i++ )
		if( GlmCast<REntMaterial>( mMaterials[i].mLink->mObject ) )
			if( REntMaterial* Material = GlmCast<REntMaterial>( mMaterials[i].mLink->mObject ) )
				delete Material;
	for( GlmUnsignedLong i=0; i<mAttachments.mCount; i++ )
		if( GlmCast<REntAttachment>( mAttachments[i].mLink->mObject ) )
			if( REntAttachment* Attachment = GlmCast<REntAttachment>( mAttachments[i].mLink->mObject ) )
				delete Attachment;
	if( mAgent )
		mAgent->AgentDestroy();
	for( ;; )
	{
		CEntProperty* Property = CEntProperty::FromLink( mProperties.mLink.mPrev );
		if( Property==&mProperties )
			break;
		Property->PropertyDestroy();
	}
}
GLM_HOOK_SYM( 0x100c39d0, "??1RGemEntity@GLM@@UAE@XZ" )

// (Stock 0x100c2460.)
RClass* RGemEntity::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100c2460, "?GetClass@RGemEntity@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100bf9b0.)
void RGemEntity::EntitySetOwner( void* Owner )
{
	mOwner = Owner;
}
GLM_HOOK_SYM( 0x100bf9b0, "?EntitySetOwner@RGemEntity@GLM@@UAEXPAX@Z" )

// (Stock 0x100bf9c0.)
void* RGemEntity::EntityGetOwner()
{
	return mOwner;
}
GLM_HOOK_SYM( 0x100bf9c0, "?EntityGetOwner@RGemEntity@GLM@@UAEPAXXZ" )

// The model's interface (RGemModel's IEntModel). (Stock 0x100c2470.)
IEntModel* RGemEntity::EntityGetModel()
{
	RGemModel* Model = GlmCast<RGemModel>( mModel.mLink->mObject );
	return Model ? static_cast<IEntModel*>( Model ) : 0;
}
GLM_HOOK_SYM( 0x100c2470, "?EntityGetModel@RGemEntity@GLM@@UAEPAVIEntModel@2@XZ" )

// (Stock 0x100bf9d0.)
IEntAgent* RGemEntity::EntityGetAgent()
{
	return mAgent;
}
GLM_HOOK_SYM( 0x100bf9d0, "?EntityGetAgent@RGemEntity@GLM@@UAEPAVIEntAgent@2@XZ" )

// (Stock 0x100bfa00.)
VCoords3 RGemEntity::EntityGetOriginCoords()
{
	return mOrigin;
}
GLM_HOOK_SYM( 0x100bfa00, "?EntityGetOriginCoords@RGemEntity@GLM@@UAE?AVVCoords3@2@XZ" )

// (Stock 0x100bfa60.)
bool RGemEntity::EntitySetOriginCoords( const VCoords3& Coords )
{
	mOrigin = Coords;
	return true;
}
GLM_HOOK_SYM( 0x100bfa60, "?EntitySetOriginCoords@RGemEntity@GLM@@UAE_NABVVCoords3@2@@Z" )

// The scripts of all groups. (Stock 0x100bfad0.)
GlmUnsignedLong RGemEntity::EntityGetAnimCount()
{
	GlmUnsignedLong Count = 0;
	for( GlmUnsignedLong i=0; i<mScriptGroups.mCount; i++ )
		if( mScriptGroups[i] )
			Count += mScriptGroups[i]->EntScriptGroupGetScriptCount();
	return Count;
}
GLM_HOOK_SYM( 0x100bfad0, "?EntityGetAnimCount@RGemEntity@GLM@@UAEKXZ" )

// (Stock 0x100bfb00.)
IEntScript* RGemEntity::EntityGetAnimIndexed( GlmUnsignedLong Index )
{
	for( GlmUnsignedLong i=0; i<mScriptGroups.mCount; i++ )
	{
		if( IEntScriptGroup* Group = mScriptGroups[i] )
		{
			GlmUnsignedLong Count = Group->EntScriptGroupGetScriptCount();
			if( Index<Count )
				return mScriptGroups[i]->EntScriptGroupGetScript( Index );
			Index -= Count;
		}
	}
	return 0;
}
GLM_HOOK_SYM( 0x100bfb00, "?EntityGetAnimIndexed@RGemEntity@GLM@@UAEPAVIEntScript@2@K@Z" )

//
// A script by name: "Attachment:Script" looks only in the groups that came with the entity attached by that name
// (when there is one, else the whole text is the name). (Stock 0x100c2490.)
//
IEntScript* RGemEntity::EntityGetAnimNamed( const char* Name )
{
	if( !Name )
		return 0;
	const char* Search = Name;
	REntEntity* From = 0;
	if( strchr( Name, ':' ) )
	{
		char Buffer[256];
		strcpy( Buffer, Name );
		char* Colon = strchr( Buffer, ':' );
		*Colon = 0;
		CDatString Group( Buffer );
		CDatString Script( Colon+1 );
		if( Group.mCount && Group.mCount-1 && Script.mCount && Script.mCount-1 )
		{
			REntAttachment* Attachment = EntityGetAttachment( *Group );
			if( Attachment && Attachment->AttachmentGetEntity() )
			{
				From = Attachment->AttachmentGetEntity();
				Search = Colon+1;
			}
		}
		// (Search may point into Buffer: it is used below, while Buffer is still there in the stock code; here too.)
		for( GlmUnsignedLong i=0; i<mScriptGroups.mCount; i++ )
		{
			if( !mScriptGroups[i] )
				continue;
			if( From && GlmCast<REntEntity>( mScriptGroupEntities[i].mLink->mObject )!=From )
				continue;
			if( IEntScript* Found = mScriptGroups[i]->EntScriptGroupGetScriptNamed( Search ) )
				return Found;
		}
		return 0;
	}
	for( GlmUnsignedLong i=0; i<mScriptGroups.mCount; i++ )
	{
		if( !mScriptGroups[i] )
			continue;
		if( IEntScript* Found = mScriptGroups[i]->EntScriptGroupGetScriptNamed( Search ) )
			return Found;
	}
	return 0;
}
GLM_HOOK_SYM( 0x100c2490, "?EntityGetAnimNamed@RGemEntity@GLM@@UAEPAVIEntScript@2@PBD@Z" )

// (Stock 0x100bfb50.)
GlmUnsignedLong RGemEntity::EntityGetChannelCount()
{
	return mChannels.mCount;
}
GLM_HOOK_SYM( 0x100bfb50, "?EntityGetChannelCount@RGemEntity@GLM@@UAEKXZ" )

//
// A channel's process (Old: the one being blended out). A process of another entity (an attachment's script
// proxy) is handed to that entity, and the channel only remembers whose it is. (Stock 0x100c2640.)
//
bool RGemEntity::EntitySetChannelProcess( GlmUnsignedLong Channel, IEntScriptProcess* Process, bool Old )
{
	if( Channel>=mChannels.mCount )
	{
		GlmUnsignedLong Num = Channel - mChannels.mCount + 1;
		GlmUnsignedLong First = mChannels.AddUninitialized( Num );		// (stock 0x100c27b0)
		memset( &mChannels[First], 0, Num*sizeof(SChannel) );
		GlmUnsignedLong FirstOwner = mChannelOwners.AddUninitialized( Num );	// (stock 0x100c2870)
		for( GlmUnsignedLong i=FirstOwner; i<FirstOwner+Num; i++ )
			::new( &mChannelOwners[i], GlmPlacement ) SChannelOwner{ CRefPtr( (RObject*)0 ), CRefPtr( (RObject*)0 ) };
	}
	int Which = Old ? 0 : 1;
	if( REntEntity* Owner = GlmCast<REntEntity>( mChannelOwners[Channel].mEntity[Which].mLink->mObject ) )
	{
		Owner->EntitySetChannelProcess( Channel, 0, Old );
		mChannelOwners[Channel].mEntity[Which].Set( (RObject*)0 );		// (stock 0x100c2840)
	}
	mChannels[Channel].mProcess[Which] = 0;
	if( Process && Process->ProcessGetEntity()!=this )
	{
		mChannelOwners[Channel].mEntity[Which].Set( (RObject*)Process->ProcessGetEntity() );
		REntEntity* Owner = GlmCast<REntEntity>( mChannelOwners[Channel].mEntity[Which].mLink->mObject );
		Owner->EntitySetChannelProcess( Channel, Process, Old );
		return true;
	}
	mChannels[Channel].mProcess[Which] = Process;
	return true;
}
GLM_HOOK_SYM( 0x100c2640, "?EntitySetChannelProcess@RGemEntity@GLM@@UAE_NKPAVIEntScriptProcess@2@_N@Z" )

// (Stock 0x100c2980.)
IEntScriptProcess* RGemEntity::EntityGetChannelProcess( GlmUnsignedLong Channel, bool Old )
{
	if( Channel>=mChannels.mCount )
		return 0;
	int Which = Old ? 0 : 1;
	if( REntEntity* Owner = GlmCast<REntEntity>( mChannelOwners[Channel].mEntity[Which].mLink->mObject ) )
		return Owner->EntityGetChannelProcess( Channel, Old );
	return mChannels[Channel].mProcess[Which];
}
GLM_HOOK_SYM( 0x100c2980, "?EntityGetChannelProcess@RGemEntity@GLM@@UAEPAVIEntScriptProcess@2@K_N@Z" )

// (Stock 0x100bfb60.)
GlmUnsignedLong RGemEntity::EntityGetScriptGroupCount()
{
	return mScriptGroups.mCount;
}
GLM_HOOK_SYM( 0x100bfb60, "?EntityGetScriptGroupCount@RGemEntity@GLM@@UAEKXZ" )

// (Stock 0x100bfb70.)
IEntScriptGroup* RGemEntity::EntityGetScriptGroup( GlmUnsignedLong Index )
{
	if( Index>=mScriptGroups.mCount )
		return 0;
	return mScriptGroups[Index];
}
GLM_HOOK_SYM( 0x100bfb70, "?EntityGetScriptGroup@RGemEntity@GLM@@UAEPAVIEntScriptGroup@2@K@Z" )

// (Stock 0x100c2a30. When the group is not the entity's, the stock code returns what is left in a register: 0
// here.)
REntEntity* RGemEntity::EntityGetScriptGroupEntity( IEntScriptGroup* Group )
{
	for( GlmUnsignedLong i=0; i<mScriptGroups.mCount; i++ )
		if( mScriptGroups[i]==Group )
			return GlmCast<REntEntity>( mScriptGroupEntities[i].mLink->mObject );
	return 0;
}
GLM_HOOK_SYM( 0x100c2a30, "?EntityGetScriptGroupEntity@RGemEntity@GLM@@UAEPAVREntEntity@2@PAVIEntScriptGroup@2@@Z" )

// (Stock 0x100bfb90.)
GlmUnsignedLong RGemEntity::EntityGetNodeCount()
{
	return mNodes.mCount;
}
GLM_HOOK_SYM( 0x100bfb90, "?EntityGetNodeCount@RGemEntity@GLM@@UAEKXZ" )

// The node at an index (the array grows); the one there is deleted. (Stock 0x100c2a70.)
bool RGemEntity::EntitySetNode( GlmUnsignedLong Index, REntNode* Node )
{
	if( Index>=mNodes.mCount )
	{
		GlmUnsignedLong Num = Index - mNodes.mCount + 1;		// (stock 0x100c2b10)
		GlmUnsignedLong First = mNodes.AddUninitialized( Num );
		for( GlmUnsignedLong i=First; i<First+Num; i++ )
			::new( &mNodes[i], GlmPlacement ) CRefPtr( (RObject*)0 );
	}
	if( GlmCast<REntNode>( mNodes[Index].mLink->mObject ) )
		if( REntNode* Old = GlmCast<REntNode>( mNodes[Index].mLink->mObject ) )
			delete Old;
	mNodes[Index].Set( (RObject*)Node );
	if( Node )
	{
		Node->NodeSetEntity( this );
		Node->NodeSetIndex( Index );
	}
	return true;
}
GLM_HOOK_SYM( 0x100c2a70, "?EntitySetNode@RGemEntity@GLM@@UAE_NKPAVREntNode@2@@Z" )

// The entity's node, or with Model the model's. (Stock 0x100c2c70.)
REntNode* RGemEntity::EntityGetNode( GlmUnsignedLong Index, bool Model )
{
	if( !Model )
	{
		if( Index<mNodes.mCount )
			return GlmCast<REntNode>( mNodes[Index].mLink->mObject );
	}
	else if( GlmCast<RGemModel>( mModel.mLink->mObject ) )
		return GlmCast<RGemModel>( mModel.mLink->mObject )->GemModelGetNode( Index );
	return 0;
}
GLM_HOOK_SYM( 0x100c2c70, "?EntityGetNode@RGemEntity@GLM@@UAEPAVREntNode@2@K_N@Z" )

// (Stock 0x100c2ce0.)
REntNode* RGemEntity::EntityGetNodeNamed( const char* Name, bool Model )
{
	if( !Name )
		return 0;
	if( !Model )
	{
		for( GlmUnsignedLong i=0; i<mNodes.mCount; i++ )
		{
			REntNode* Node = GlmCast<REntNode>( mNodes[i].mLink->mObject );
			if( Node && Node->NodeGetName() && !_stricmp( Name, Node->NodeGetName() ) )
				return Node;
		}
		return 0;
	}
	if( GlmCast<RGemModel>( mModel.mLink->mObject ) )
		return GlmCast<RGemModel>( mModel.mLink->mObject )->GemModelGetNodeNamed( Name );
	return 0;
}
GLM_HOOK_SYM( 0x100c2ce0, "?EntityGetNodeNamed@RGemEntity@GLM@@UAEPAVREntNode@2@PBD_N@Z" )

// (Stock 0x100bfba0.)
GlmUnsignedLong RGemEntity::EntityGetMaterialCount()
{
	return mMaterials.mCount;
}
GLM_HOOK_SYM( 0x100bfba0, "?EntityGetMaterialCount@RGemEntity@GLM@@UAEKXZ" )

// (Stock 0x100c2da0.)
REntMaterial* RGemEntity::EntityGetMaterial( GlmUnsignedLong Index, bool Model )
{
	if( !Model )
	{
		if( Index<mMaterials.mCount )
			return GlmCast<REntMaterial>( mMaterials[Index].mLink->mObject );
	}
	else if( GlmCast<RGemModel>( mModel.mLink->mObject ) )
		return GlmCast<RGemModel>( mModel.mLink->mObject )->GemModelGetMaterial( Index );
	return 0;
}
GLM_HOOK_SYM( 0x100c2da0, "?EntityGetMaterial@RGemEntity@GLM@@UAEPAVREntMaterial@2@K_N@Z" )

// (Stock 0x100bfbb0.)
GlmUnsignedLong RGemEntity::EntityGetAttachmentCount()
{
	return mAttachments.mCount;
}
GLM_HOOK_SYM( 0x100bfbb0, "?EntityGetAttachmentCount@RGemEntity@GLM@@UAEKXZ" )

// The attachment at an index (the array grows); the one there is deleted. (Stock 0x100c2e30.)
bool RGemEntity::EntitySetAttachment( GlmUnsignedLong Index, REntAttachment* Attachment )
{
	if( Index>=mAttachments.mCount )
	{
		GlmUnsignedLong Num = Index - mAttachments.mCount + 1;		// (stock 0x100c2ed0)
		GlmUnsignedLong First = mAttachments.AddUninitialized( Num );
		for( GlmUnsignedLong i=First; i<First+Num; i++ )
			::new( &mAttachments[i], GlmPlacement ) CRefPtr( (RObject*)0 );
	}
	if( GlmCast<REntAttachment>( mAttachments[Index].mLink->mObject ) )
		if( REntAttachment* Old = GlmCast<REntAttachment>( mAttachments[Index].mLink->mObject ) )
			delete Old;
	mAttachments[Index].Set( (RObject*)Attachment );
	if( Attachment )
	{
		Attachment->AttachmentSetEntity( this );
		Attachment->AttachmentSetIndex( Index );
	}
	return true;
}
GLM_HOOK_SYM( 0x100c2e30, "?EntitySetAttachment@RGemEntity@GLM@@UAE_NKPAVREntAttachment@2@@Z" )

// (Stock 0x100c3030.)
REntAttachment* RGemEntity::EntityGetAttachmentIndexed( GlmUnsignedLong Index )
{
	if( Index>=mAttachments.mCount )
		return 0;
	return GlmCast<REntAttachment>( mAttachments[Index].mLink->mObject );
}
GLM_HOOK_SYM( 0x100c3030, "?EntityGetAttachmentIndexed@RGemEntity@GLM@@UAEPAVREntAttachment@2@K@Z" )

// (Stock 0x100c3060.)
REntAttachment* RGemEntity::EntityGetAttachment( const char* Name )
{
	if( !Name )
		return 0;
	for( GlmUnsignedLong i=0; i<mAttachments.mCount; i++ )
	{
		REntAttachment* Attachment = GlmCast<REntAttachment>( mAttachments[i].mLink->mObject );
		if( Attachment && Attachment->AttachmentGetName() && !_stricmp( Name, Attachment->AttachmentGetName() ) )
			return Attachment;
	}
	return 0;
}
GLM_HOOK_SYM( 0x100c3060, "?EntityGetAttachment@RGemEntity@GLM@@UAEPAVREntAttachment@2@PBD@Z" )

// The points of the model's first level. (Stock 0x100c30e0.)
GlmUnsignedLong RGemEntity::EntityGetPointCount()
{
	if( GlmCast<RGemModel>( mModel.mLink->mObject ) )
	{
		IEntModel* Model = GlmCast<RGemModel>( mModel.mLink->mObject );
		if( IEntModelLevel* Level = Model->ModelGetLevel( 0 ) )
			return Level->LevelGetPointCount();
	}
	return 0;
}
GLM_HOOK_SYM( 0x100c30e0, "?EntityGetPointCount@RGemEntity@GLM@@UAEKXZ" )

// (Stock 0x100c3130.)
GlmUnsignedLong RGemEntity::EntityGetNormalCount()
{
	if( GlmCast<RGemModel>( mModel.mLink->mObject ) )
	{
		IEntModel* Model = GlmCast<RGemModel>( mModel.mLink->mObject );
		if( IEntModelLevel* Level = Model->ModelGetLevel( 0 ) )
			return Level->LevelGetNormalCount();
	}
	return 0;
}
GLM_HOOK_SYM( 0x100c3130, "?EntityGetNormalCount@RGemEntity@GLM@@UAEKXZ" )

// (Stock 0x100c3180. With no model the stock code returns what is left in a register: 0 here.)
GlmUnsignedLong RGemEntity::EntityGetColorCount()
{
	if( !GlmCast<RGemModel>( mModel.mLink->mObject ) )
		return 0;
	return GlmCast<RGemModel>( mModel.mLink->mObject )->GemModelGetColorCount();
}
GLM_HOOK_SYM( 0x100c3180, "?EntityGetColorCount@RGemEntity@GLM@@UAEKXZ" )

// (Stock 0x100c31b0, as above.)
GlmUnsignedLong RGemEntity::EntityGetTextureStageCount()
{
	if( !GlmCast<RGemModel>( mModel.mLink->mObject ) )
		return 0;
	return GlmCast<RGemModel>( mModel.mLink->mObject )->GemModelGetTextureStageCount();
}
GLM_HOOK_SYM( 0x100c31b0, "?EntityGetTextureStageCount@RGemEntity@GLM@@UAEKXZ" )

// (Stock 0x100c31e0, as above.)
GlmUnsignedLong RGemEntity::EntityGetTexUVCount( GlmUnsignedLong Stage )
{
	if( !GlmCast<RGemModel>( mModel.mLink->mObject ) )
		return 0;
	return GlmCast<RGemModel>( mModel.mLink->mObject )->GemModelGetTexUVCount( Stage );
}
GLM_HOOK_SYM( 0x100c31e0, "?EntityGetTexUVCount@RGemEntity@GLM@@UAEKK@Z" )

//
// A buffer an evaluation wants is let go of when it has nowhere to go; else it is marked made by a script
// process when one of the channels' processes says it makes that kind itself (the latest channel first).
// (Stock 0x100c3820.)
//
void RGemEntity::PrepareBuffer( CEntVertexEval& Eval, GlmUnsignedLong Kind )
{
	CEntVertexEvalBuffer* Buffer = EntVertexEvalGetBuffer( Eval, Kind );
	if( !Buffer || !(Buffer->mFlags & ENTVEBF_Evaluate) )
		return;
	if( !Buffer->mData || !Buffer->mCount || ((Buffer->mFlags & ENTVEBF_Data2) && !Buffer->mData2) )
	{
		Buffer->mFlags &= ~ENTVEBF_Evaluate;
		return;
	}
	if( Buffer->mFlags & ENTVEBF_Replaced )
		return;
	for( GlmLong i=(GlmLong)mChannels.mCount-1; i>=0; i-- )
	{
		IEntScriptProcess* Process = mChannels[i].mProcess[0];
		if( Process && Process->ProcessVertexEvalGetUse( (EEntVertexEvalBuffer)Kind )==ENTVEBU_Replace )
		{
			Buffer->mFlags |= ENTVEBF_Replaced;
			return;
		}
		Process = mChannels[i].mProcess[1];
		if( Process && Process->ProcessVertexEvalGetUse( (EEntVertexEvalBuffer)Kind )==ENTVEBU_Replace )
		{
			Buffer->mFlags |= ENTVEBF_Replaced;
			return;
		}
	}
}
GLM_HOOK( 0x100c3820, RGemEntity::PrepareBuffer )

//
// The entity's vertices: with ENTVEF_SkipUnchanged, nothing is done (false) when the entity's state (its
// channels' processes, scripts and frames, its origin) hashes as at the last evaluation. The buffers are made
// ready, the model evaluates (the buffers made by a script process are left out of it), the buffers' flags are
// put back, then the channels' processes and the attachments have their go. (Stock 0x100c3220; the hash is the
// stock code's, step by step: the origin's rotation enters it as a quaternion of its normalised rows.)
//
bool RGemEntity::EntityVertexEval( CEntVertexEval& Eval )
{
	if( Eval.mRetailUnknown120[0] & ENTVEF_SkipUnchanged )
	{
		GlmUnsignedLong Hash = 0;
		for( GlmUnsignedLong i=0; i<mChannels.mCount; i++ )
		{
			SChannel& C = mChannels[i];
			GlmUnsignedLong A = GlmRotl( i ^ Hash, 3 );
			GlmUnsignedLong S = GlmRotl( GlmAddressBits( C.mProcess[0] ) ^ A, 5 );
			A = C.mProcess[0] ? GlmAddressBits( C.mProcess[0]->ProcessGetScript() ) : 0x87654321;
			S = GlmRotl( A ^ S, 7 );
			float F = C.mProcess[0] ? C.mProcess[0]->ProcessGetFrame() : 3.1415925f;	// (stock 0x10222824: 0x40490fda)
			A = GlmRotl( GlmFloatBits( F ) ^ S, 11 );
			S = GlmRotl( GlmAddressBits( C.mProcess[1] ) ^ A, 13 );
			A = C.mProcess[1] ? GlmAddressBits( C.mProcess[1]->ProcessGetScript() ) : 0xfedcba9;
			S = GlmRotl( A ^ S, 17 );
			F = C.mProcess[1] ? C.mProcess[1]->ProcessGetFrame() : 2.71828f;		// (stock 0x10222828: 0x402df84d)
			Hash = GlmRotl( GlmFloatBits( F ) ^ S, 19 );
		}
		Hash ^= GlmFloatBits( mOrigin.t.x ) ^ GlmFloatBits( mOrigin.t.y ) ^ GlmFloatBits( mOrigin.t.z );

		// The rows normalised.
		float M[3][3];
		const VVec3* Rows[3] = { &mOrigin.r.vX, &mOrigin.r.vY, &mOrigin.r.vZ };
		for( int r=0; r<3; r++ )
		{
			float Inv = 1.f / GlmSqrt( Rows[r]->z*Rows[r]->z + Rows[r]->y*Rows[r]->y + Rows[r]->x*Rows[r]->x );
			M[r][0] = Rows[r]->x * Inv;
			M[r][1] = Rows[r]->y * Inv;
			M[r][2] = Rows[r]->z * Inv;
		}
		// Their quaternion.
		float Q[3], W;
		float Trace = M[2][2] + M[1][1] + M[0][0];
		if( Trace>0.f )
		{
			float S = GlmSqrt( Trace + 1.f );
			W = S * 0.5f;
			float K = 0.5f / S;
			Q[0] = (M[1][2] - M[2][1]) * K;
			Q[1] = (M[2][0] - M[0][2]) * K;
			Q[2] = (M[0][1] - M[1][0]) * K;
		}
		else
		{
			static const int Next[3] = { 1, 2, 0 };		// (stock 0x1026f164)
			int a = M[1][1]>M[0][0] ? 1 : 0;
			if( M[2][2]>M[a][a] )
				a = 2;
			int b = Next[a], c = Next[b];
			float S = GlmSqrt( M[a][a] - (M[c][c] + M[b][b]) + 1.f );
			Q[a] = S * 0.5f;
			float K = S;
			if( S!=0.f )
				K = 0.5f / S;
			W = (M[b][c] - M[c][b]) * K;
			Q[b] = (M[b][a] + M[a][b]) * K;
			Q[c] = (M[a][c] + M[c][a]) * K;
		}
		Hash ^= GlmFloatBits( Q[0] ) ^ GlmFloatBits( Q[1] ) ^ GlmFloatBits( Q[2] ) ^ GlmFloatBits( W );
		float Scale = mOrigin.s.x*mOrigin.s.x + mOrigin.s.y*mOrigin.s.y + mOrigin.s.z*mOrigin.s.z;
		Hash = (GlmFloatBits( Scale ) ^ Hash) | 1;
		if( Hash==Eval.mRetailUnknown120[1] )
			return false;
		Eval.mRetailUnknown120[1] = Hash;
	}

	GlmUnsignedLong Saved[24];
	for( GlmUnsignedLong Kind=ENTVEB_Points; Kind<=ENTVEB_Buffer4; Kind++ )
	{
		PrepareBuffer( Eval, Kind );
		CEntVertexEvalBuffer* Buffer = EntVertexEvalGetBuffer( Eval, Kind );
		Saved[Kind] = Buffer ? Buffer->mFlags : 0;
		if( Buffer && (Buffer->mFlags & ENTVEBF_Replaced) )
			Buffer->mFlags &= ~ENTVEBF_Evaluate;
	}
	for( GlmUnsignedLong Kind=ENTVEB_TexUV0; Kind<=ENTVEB_TexUV0+7; Kind++ )
	{
		PrepareBuffer( Eval, Kind );
		CEntVertexEvalBuffer* Buffer = EntVertexEvalGetBuffer( Eval, Kind );
		Saved[Kind] = Buffer ? Buffer->mFlags : 0;
		if( Buffer && (Buffer->mFlags & ENTVEBF_Replaced) )
			Buffer->mFlags &= ~ENTVEBF_Evaluate;
	}
	if( GlmCast<RGemModel>( mModel.mLink->mObject ) )
		GlmCast<RGemModel>( mModel.mLink->mObject )->GemModelVertexEval( this, Eval );
	for( GlmUnsignedLong Kind=ENTVEB_Points; Kind<=ENTVEB_Buffer4; Kind++ )
		if( CEntVertexEvalBuffer* Buffer = EntVertexEvalGetBuffer( Eval, Kind ) )
			Buffer->mFlags = Saved[Kind];
	for( GlmUnsignedLong Kind=ENTVEB_TexUV0; Kind<=ENTVEB_TexUV0+7; Kind++ )
		if( CEntVertexEvalBuffer* Buffer = EntVertexEvalGetBuffer( Eval, Kind ) )
			Buffer->mFlags = Saved[Kind];
	for( GlmUnsignedLong i=0; i<mChannels.mCount; i++ )
	{
		if( mChannels[i].mProcess[0] )
			mChannels[i].mProcess[0]->ProcessVertexEval( Eval );
		if( mChannels[i].mProcess[1] )
			mChannels[i].mProcess[1]->ProcessVertexEval( Eval );
	}
	for( GlmUnsignedLong i=0; i<mAttachments.mCount; i++ )
		if( GlmCast<REntAttachment>( mAttachments[i].mLink->mObject ) )
			GlmCast<REntAttachment>( mAttachments[i].mLink->mObject )->AttachmentVertexUpdate( &Eval );
	return true;
}
GLM_HOOK_SYM( 0x100c3220, "?EntityVertexEval@RGemEntity@GLM@@UAE_NAAVCEntVertexEval@2@@Z" )

// The blueprint's attributes: its unified ones (its common blueprints' with its own) when it is an RGemBlueprint.
// (Stock 0x100c3910.)
IGemAttrTable* RGemEntity::EntityGetProps()
{
	if( !GlmCast<RGemBlueprintBase>( mBlueprint.mLink->mObject ) )
		return 0;
	if( GlmCast<RGemBlueprint>( GlmCast<RGemBlueprintBase>( mBlueprint.mLink->mObject ) ) )
		return GlmCast<RGemBlueprint>( GlmCast<RGemBlueprintBase>( mBlueprint.mLink->mObject ) )->mUnified;
	return GlmCast<RGemBlueprintBase>( mBlueprint.mLink->mObject )->mAttributes;
}
GLM_HOOK_SYM( 0x100c3910, "?EntityGetProps@RGemEntity@GLM@@UAEPAVIGemAttrTable@2@XZ" )

// A new property, first in the list (as the stock code links it). (Stock 0x100c0190: what it leaves in its result
// register is the new property.)
IEntProperty* RGemEntity::EntitySetProperty( const char* Name, REntPropertyObject* Object, bool Kept )
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(CEntProperty) );
	CEntProperty* Property = Memory ? ::new( Memory, GlmPlacement ) CEntProperty( Name, Object, Kept ) : 0;
	Property->mLink.LinkAfter( &mProperties.mLink );
	return Property;
}
GLM_HOOK_SYM( 0x100c0190, "?EntitySetProperty@RGemEntity@GLM@@UAEPAVIEntProperty@2@PBDPAVREntPropertyObject@2@_N@Z" )

// A property by name (case not minded); the one found is moved to the front. (Stock 0x100bfbc0.)
IEntProperty* RGemEntity::EntityGetProperty( const char* Name )
{
	if( !Name )
		return 0;
	GlmUnsignedLong Hash = STR_Hashi( Name );
	for( CEntProperty* Property = CEntProperty::FromLink( mProperties.mLink.mPrev ); Property!=&mProperties;
		Property = CEntProperty::FromLink( Property->mLink.mPrev ) )
	{
		if( Property->mHash==Hash && !_stricmp( *Property->mName, Name ) )
		{
			Property->mLink.LinkAfterProperty( &mProperties );
			return Property;
		}
	}
	return 0;
}
GLM_HOOK_SYM( 0x100bfbc0, "?EntityGetProperty@RGemEntity@GLM@@UAEPAVIEntProperty@2@PBD@Z" )

// (Stock 0x100bf9e0.)
bool RGemEntity::EntitySetFlags( GlmUnsignedLong Flags )
{
	mFlags = Flags;
	return true;
}
GLM_HOOK_SYM( 0x100bf9e0, "?EntitySetFlags@RGemEntity@GLM@@UAE_NK@Z" )

// (Stock 0x100bf9f0.)
GlmUnsignedLong RGemEntity::EntityGetFlags()
{
	return mFlags;
}
GLM_HOOK_SYM( 0x100bf9f0, "?EntityGetFlags@RGemEntity@GLM@@UAEKXZ" )

/*-----------------------------------------------------------------------------
	The entity's saved state (the engine keeps it in a memory file across
	level changes and saved games): the flags, the nodes' frames (when flag
	2 is set), the channels' processes, the agent's state.
-----------------------------------------------------------------------------*/

// The stock code reads into these statics, then takes the value (or 0 when the read failed).
GLM_VAR( GlmUnsignedLong, GEntStateLong, 0x102ae430 )
GLM_VAR( GlmUnsignedLong, GEntStateFloat, 0x102ae42c )
GLM_VAR( unsigned char, GEntStateChar, 0x102ae434 )
GLM_VAR( char[1024], GEntStateText, 0x102ae438 )

static GlmUnsignedLong ReadLong( IFileRead* File )
{
	return File->FileRead( &GEntStateLong(), 4 ) ? GEntStateLong() : 0;
}
static float ReadFloat( IFileRead* File )
{
	union { GlmUnsignedLong Bits; float Value; } V;
	V.Bits = File->FileRead( &GEntStateFloat(), 4 ) ? GEntStateFloat() : 0;
	return V.Value;
}

// A text up to its terminator (or the end of the file), in a static buffer; 0 when it is empty. (Stock 0x100bb050.)
const char* __fastcall EntReadText( IFileRead* File )
{
	char* Out = GEntStateText();
	for( ;; )
	{
		char C = File->FileRead( &GEntStateChar(), 1 ) ? (char)GEntStateChar() : 0;
		*Out = C;
		if( !C )
			break;
		Out++;
	}
	return GEntStateText()[0] ? GEntStateText() : 0;
}
GLM_HOOK( 0x100bb050, EntReadText )

// A text with its terminator.
static void WriteText( IFileWrite* File, const char* Text )
{
	if( !Text )
	{
		char Zero = 0;
		File->FileWrite( &Zero, 1 );
	}
	else
		File->FileWrite( Text, (GlmUnsignedLong)strlen( Text ) + 1 );
}

//
// A frame's rotation as a quaternion (x, y, z, w) of its normalised rows: the stock code's, inline in the
// entity's save (0x100bfca0) and vertex evaluation (0x100c3220).
//
static void CoordsQuat( const VCoords3& C, float Q[4] )
{
	float M[3][3];
	const VVec3* Rows[3] = { &C.r.vX, &C.r.vY, &C.r.vZ };
	for( int r=0; r<3; r++ )
	{
		float Inv = 1.f / GlmSqrt( Rows[r]->z*Rows[r]->z + Rows[r]->y*Rows[r]->y + Rows[r]->x*Rows[r]->x );
		M[r][0] = Rows[r]->x * Inv;
		M[r][1] = Rows[r]->y * Inv;
		M[r][2] = Rows[r]->z * Inv;
	}
	float Trace = M[2][2] + M[1][1] + M[0][0];
	if( Trace>0.f )
	{
		float S = GlmSqrt( Trace + 1.f );
		Q[3] = S * 0.5f;
		float K = 0.5f / S;
		Q[0] = (M[1][2] - M[2][1]) * K;
		Q[1] = (M[2][0] - M[0][2]) * K;
		Q[2] = (M[0][1] - M[1][0]) * K;
	}
	else
	{
		static const int Next[3] = { 1, 2, 0 };		// (stock 0x1026f164)
		int a = M[1][1]>M[0][0] ? 1 : 0;
		if( M[2][2]>M[a][a] )
			a = 2;
		int b = Next[a], c = Next[b];
		float S = GlmSqrt( M[a][a] - (M[c][c] + M[b][b]) + 1.f );
		Q[a] = S * 0.5f;
		float K = S;
		if( S!=0.f )
			K = 0.5f / S;
		Q[3] = (M[b][c] - M[c][b]) * K;
		Q[b] = (M[b][a] + M[a][b]) * K;
		Q[c] = (M[a][c] + M[c][a]) * K;
	}
}

//
// One channel process: the script's name ("" none), where it is (a fraction of the script), its blend, blend
// time and flags, its notifies. (Stock 0x100bc470.)
//
static void SaveProcess( IEntScriptProcess* Process, IFileWrite* File )
{
	if( !Process )
	{
		char Zero = 0;
		File->FileWrite( &Zero, 1 );
		return;
	}
	WriteText( File, Process->ProcessGetScript()->EntScriptGetName() );
	IEntScript* Script = Process->ProcessGetScript();
	float Value = Process->ProcessGetFrame();
	Value = Value / Script->EntScriptGetFrameCount();
	File->FileWrite( &Value, 4 );
	Value = Process->ProcessGetBlend();
	File->FileWrite( &Value, 4 );
	Value = Process->ProcessGetBlendTime();
	File->FileWrite( &Value, 4 );
	GlmUnsignedLong Flags = Process->ProcessGetFlags();
	File->FileWrite( &Flags, 4 );
	GlmUnsignedLong Count = Process->ProcessGetNotifyCount();
	File->FileWrite( &Count, 4 );
	for( GlmUnsignedLong i=0; i<Count; i++ )
	{
		Value = Process->ProcessGetNotifyTime( i );
		File->FileWrite( &Value, 4 );
		WriteText( File, Process->ProcessGetNotifyText( i ) );
	}
}
GLM_HOOK( 0x100bc470, SaveProcess )

// (Stock 0x100c02b0: the process is made anew from the entity's script of that name.)
static void LoadProcess( REntEntity* Entity, GlmUnsignedLong Channel, bool Old, IFileRead* File )
{
	CDatString ScriptName;
	ScriptName = EntReadText( File );
	if( !ScriptName.mCount || !(ScriptName.mCount-1) )
		return;
	float Fraction = ReadFloat( File );
	float Blend = ReadFloat( File );
	float BlendTime = ReadFloat( File );
	GlmUnsignedLong Flags = ReadLong( File );
	GlmUnsignedLong Count = ReadLong( File );
	TDatArray<float> Times;
	{
		TDatArray<CDatString> Texts;			// (stock 0x100735e0, with 0)
		for( GlmUnsignedLong n=Count; n; n-- )
		{
			float Time = ReadFloat( File );
			Times[Times.AddUninitialized( 1 )] = Time;	// (stock 0x100bcda0)
			CDatString Text;
			Text = EntReadText( File );
			Texts[Texts.Add( 1 )] = *Text;
		}
		IEntScript* Script = Entity->EntityGetAnimNamed( *ScriptName );
		IEntScriptProcess* Process = Script ? Script->EntScriptSpawnProcess( Entity ) : 0;
		if( Process )
		{
			Entity->EntitySetChannelProcess( Channel, Process, Old );
			Process->ProcessSetFrame( Process->ProcessGetScript()->EntScriptGetFrameCount() * Fraction );
			Process->ProcessSetBlend( Blend );
			Process->ProcessSetBlendTime( BlendTime );
			Process->ProcessSetFlags( Flags | 0x40 );
			Process->ProcessClearNotifies();
			for( GlmUnsignedLong i=0; i<Count; i++ )
				Process->ProcessAddNotify( Times[i], *Texts[i] );
		}
	}
}
GLM_HOOK( 0x100c02b0, LoadProcess )

//
// (Stock 0x100bfca0.) Version 2: the flags; the nodes' names and frames (translation, quaternion, scale) when
// flag 2 is set; each channel's current and old process; the agent's state as a sized block.
//
bool RGemEntity::EntitySaveState( IFileWrite* File )
{
	if( !File )
		return false;
	GlmUnsignedLong Value = 2;
	File->FileWrite( &Value, 4 );
	GlmUnsignedLong Channels = EntityGetChannelCount();
	Value = EntityGetFlags();
	File->FileWrite( &Value, 4 );
	GlmUnsignedLong Nodes = ((EntityGetFlags() >> 1) & 1) ? EntityGetNodeCount() : 0;
	Value = Nodes;
	File->FileWrite( &Value, 4 );
	for( GlmUnsignedLong i=0; i<Nodes; i++ )
	{
		CDatString Name;
		REntNode* Node = EntityGetNode( i, false );
		if( Node )
			Name = Node->NodeGetName();
		File->FileWrite( *Name, (GlmUnsignedLong)strlen( *Name ) + 1 );
		if( Name.mCount && Name.mCount-1 )
		{
			VCoords3 Coords = Node->NodeGetCoords( false );
			File->FileWrite( &Coords.t, 12 );
			float Q[4];
			CoordsQuat( Coords, Q );
			File->FileWrite( Q, 16 );
			File->FileWrite( &Coords.s, 12 );
		}
	}
	Value = Channels;
	File->FileWrite( &Value, 4 );
	for( GlmUnsignedLong i=0; i<Channels; i++ )
	{
		SaveProcess( EntityGetChannelProcess( i, false ), File );
		SaveProcess( EntityGetChannelProcess( i, true ), File );
	}
	if( EntityGetAgent() )
	{
		IFileReadWrite* Memory = MEM_CreateMemoryFile( 0, 0 );
		IFileWrite* Block = Memory ? static_cast<IFileWrite*>( Memory ) : 0;
		EntityGetAgent()->AgentSaveState( Block );
		GlmUnsignedLong Size = Block->FileGetSize();
		Value = Size;
		File->FileWrite( &Value, 4 );
		if( Size )
			File->FileWrite( Block->FileGetData(), Size );
		Block->FileClose();
	}
	else
	{
		Value = 0;
		File->FileWrite( &Value, 4 );
	}
	return true;
}
GLM_HOOK_SYM( 0x100bfca0, "?EntitySaveState@RGemEntity@GLM@@UAE_NPAVIFileWrite@2@@Z" )

//
// (Stock 0x100c05f0.) Versions 1 and 2 (1 has no flags and nodes). A node is found by its name; the channels'
// processes there are now are deleted first; the agent's block is skipped when there is no agent.
//
bool RGemEntity::EntityLoadState( IFileRead* File )
{
	if( !File || !File->FileRead( &GEntStateLong(), 4 ) || !GEntStateLong() || GEntStateLong()>2 )
		return false;
	if( GEntStateLong()>=2 )
	{
		EntitySetFlags( ReadLong( File ) );
		for( GlmUnsignedLong n=ReadLong( File ); n; n-- )
		{
			CDatString Name( EntReadText( File ) );
			if( Name.mCount && Name.mCount-1 )
			{
				VCoords3 Coords;
				File->FileRead( &Coords.t, 12 );
				float Q[4];
				File->FileRead( Q, 16 );
				float X2 = Q[0]+Q[0], Y2 = Q[1]+Q[1], Z2 = Q[2]+Q[2], W2 = Q[3]+Q[3];
				float XX = Q[0]*X2, YY = Q[1]*Y2, ZZ = Q[2]*Z2;
				float XY = Q[0]*Y2, XZ = Q[0]*Z2, XW = Q[0]*W2;
				float YZ = Q[1]*Z2, YW = Q[1]*W2, ZW = Q[2]*W2;
				Coords.r.vX.x = 1.f - (ZZ + YY);
				Coords.r.vX.y = XY + ZW;
				Coords.r.vX.z = XZ - YW;
				Coords.r.vY.x = XY - ZW;
				Coords.r.vY.y = 1.f - (ZZ + XX);
				Coords.r.vY.z = YZ + XW;
				Coords.r.vZ.x = YW + XZ;
				Coords.r.vZ.y = YZ - XW;
				Coords.r.vZ.z = 1.f - (YY + XX);
				File->FileRead( &Coords.s, 12 );
				if( REntNode* Node = EntityGetNodeNamed( *Name, false ) )
					Node->NodeSetCoords( Coords, false );
			}
		}
	}
	for( GlmUnsignedLong i=0; i<EntityGetChannelCount(); i++ )
	{
		if( IEntScriptProcess* Process = EntityGetChannelProcess( i, false ) )
		{
			Process->ProcessDestroy();
			EntitySetChannelProcess( i, 0, false );
		}
		if( IEntScriptProcess* Process = EntityGetChannelProcess( i, true ) )
		{
			Process->ProcessDestroy();
			EntitySetChannelProcess( i, 0, true );
		}
	}
	GlmUnsignedLong Channels = ReadLong( File );
	for( GlmUnsignedLong i=0; i<Channels; i++ )
	{
		LoadProcess( this, i, false, File );
		LoadProcess( this, i, true, File );
	}
	GlmUnsignedLong Size = ReadLong( File );
	GlmUnsignedLong At = File->FileTell();
	if( Size )
	{
		if( EntityGetAgent() )
			EntityGetAgent()->AgentLoadState( File );
		File->FileSeek( At + Size );
	}
	return true;
}
GLM_HOOK_SYM( 0x100c05f0, "?EntityLoadState@RGemEntity@GLM@@UAE_NPAVIFileRead@2@@Z" )

/*-----------------------------------------------------------------------------
	RGemEntityAttachment.
-----------------------------------------------------------------------------*/

GLM_VAR( RClass*, GGemEntityAttachmentClass, 0x102ae85c )

// (Stock 0x100c0b30.)
RClass* RGemEntityAttachment::StaticGetClass()
{
	if( !GGemEntityAttachmentClass() )
	{
		GGemEntityAttachmentClass() = RClass::StaticNew();
		GGemEntityAttachmentClass()->ClassInit( "RGemEntityAttachment", REntAttachment::StaticGetClass(), 0, StaticNew );
		GGemEntityAttachmentClass()->AddInterface( REntAttachment::StaticGetClass(), 0 );
	}
	return GGemEntityAttachmentClass();
}
GLM_HOOK( 0x100c0b30, RGemEntityAttachment::StaticGetClass )

// (Stock 0x100bf400: zeroed memory, the constructor.)
RObject* RGemEntityAttachment::StaticNew()
{
	void* Memory = MEM_GetAlloc()->MemMalloc( sizeof(RGemEntityAttachment) );
	memset( Memory, 0, sizeof(RGemEntityAttachment) );
	if( !Memory )
		return 0;
	return GlmConstruct<RGemEntityAttachment>( Memory );
}
GLM_HOOK( 0x100bf400, RGemEntityAttachment::StaticNew )

// (Stock 0x100be3c0.)
RGemEntityAttachment::RGemEntityAttachment()
:	mOwner( (RObject*)0 )
,	mIndex( 0 )
,	mNode( (RObject*)0 )
,	mEntity( (RObject*)0 )
,	mFlags( 0 )
{
}
GLM_HOOK_SYM( 0x100be3c0, "??0RGemEntityAttachment@GLM@@QAE@XZ" )

// The attached entity is deleted with it. (Stock 0x100c2390.)
RGemEntityAttachment::~RGemEntityAttachment()
{
	if( GlmCast<REntEntity>( mEntity.mLink->mObject ) )
		if( REntEntity* Entity = GlmCast<REntEntity>( mEntity.mLink->mObject ) )
			delete Entity;
}
GLM_HOOK_SYM( 0x100c2390, "??1RGemEntityAttachment@GLM@@UAE@XZ" )

// (Stock 0x100c2300.)
RClass* RGemEntityAttachment::GetClass()
{
	return StaticGetClass();
}
GLM_HOOK_SYM( 0x100c2300, "?GetClass@RGemEntityAttachment@GLM@@UAEPAVRClass@2@XZ" )

// (Stock 0x100be8e0.)
bool RGemEntityAttachment::AttachmentSetEntity( REntEntity* Entity )
{
	mOwner.Set( (RObject*)Entity );
	return true;
}
GLM_HOOK_SYM( 0x100be8e0, "?AttachmentSetEntity@RGemEntityAttachment@GLM@@UAE_NPAVREntEntity@2@@Z" )

// (Stock 0x100c2310.)
REntEntity* RGemEntityAttachment::AttachmentGetOwner()
{
	return GlmCast<REntEntity>( mOwner.mLink->mObject );
}
GLM_HOOK_SYM( 0x100c2310, "?AttachmentGetOwner@RGemEntityAttachment@GLM@@UAEPAVREntEntity@2@XZ" )

// (Stock 0x100be560.)
bool RGemEntityAttachment::AttachmentSetIndex( GlmUnsignedLong Index )
{
	mIndex = Index;
	return true;
}
GLM_HOOK_SYM( 0x100be560, "?AttachmentSetIndex@RGemEntityAttachment@GLM@@UAE_NK@Z" )

// (Stock 0x100be570.)
GlmUnsignedLong RGemEntityAttachment::AttachmentGetIndex()
{
	return mIndex;
}
GLM_HOOK_SYM( 0x100be570, "?AttachmentGetIndex@RGemEntityAttachment@GLM@@UAEKXZ" )

// (Stock 0x100bea10.)
bool RGemEntityAttachment::AttachmentSetName( const char* Name )
{
	mName = Name;
	return true;
}
GLM_HOOK_SYM( 0x100bea10, "?AttachmentSetName@RGemEntityAttachment@GLM@@UAE_NPBD@Z" )

// (Stock 0x100bea30.)
const char* RGemEntityAttachment::AttachmentGetName()
{
	return *mName;
}
GLM_HOOK_SYM( 0x100bea30, "?AttachmentGetName@RGemEntityAttachment@GLM@@UAEPBDXZ" )

// (Stock 0x100be900.)
bool RGemEntityAttachment::AttachmentSetNode( REntNode* Node )
{
	mNode.Set( (RObject*)Node );
	return true;
}
GLM_HOOK_SYM( 0x100be900, "?AttachmentSetNode@RGemEntityAttachment@GLM@@UAE_NPAVREntNode@2@@Z" )

// (Stock 0x100c2320.)
REntNode* RGemEntityAttachment::AttachmentGetNode()
{
	return GlmCast<REntNode>( mNode.mLink->mObject );
}
GLM_HOOK_SYM( 0x100c2320, "?AttachmentGetNode@RGemEntityAttachment@GLM@@UAEPAVREntNode@2@XZ" )

// (Stock 0x100be920.)
bool RGemEntityAttachment::AttachmentSetAttached( REntEntity* Entity )
{
	mEntity.Set( (RObject*)Entity );
	return true;
}
GLM_HOOK_SYM( 0x100be920, "?AttachmentSetAttached@RGemEntityAttachment@GLM@@UAE_NPAVREntEntity@2@@Z" )

// (Stock 0x100c2350.)
REntEntity* RGemEntityAttachment::AttachmentGetEntity()
{
	return GlmCast<REntEntity>( mEntity.mLink->mObject );
}
GLM_HOOK_SYM( 0x100c2350, "?AttachmentGetEntity@RGemEntityAttachment@GLM@@UAEPAVREntEntity@2@XZ" )

// (Stock 0x100be580: one frame.)
GlmUnsignedLong RGemEntityAttachment::AttachmentGetCoordsCount()
{
	return 1;
}
GLM_HOOK_SYM( 0x100be580, "?AttachmentGetCoordsCount@RGemEntityAttachment@GLM@@UAEKXZ" )

// (Stock 0x100be5b0: only index 0.)
bool RGemEntityAttachment::AttachmentSetCoords( GlmUnsignedLong Index, const VCoords3& Coords )
{
	if( Index )
		return false;
	mCoords = Coords;
	return true;
}
GLM_HOOK_SYM( 0x100be5b0, "?AttachmentSetCoords@RGemEntityAttachment@GLM@@UAE_NKABVVCoords3@2@@Z" )

// (Stock 0x100be620: the identity for any other index.)
VCoords3 RGemEntityAttachment::AttachmentGetCoords( GlmUnsignedLong Index )
{
	if( Index )
		return VCoords3();
	return mCoords;
}
GLM_HOOK_SYM( 0x100be620, "?AttachmentGetCoords@RGemEntityAttachment@GLM@@UAE?AVVCoords3@2@K@Z" )

// (Stock 0x100be590.)
bool RGemEntityAttachment::AttachmentSetFlags( GlmUnsignedLong Flags )
{
	mFlags = Flags;
	return true;
}
GLM_HOOK_SYM( 0x100be590, "?AttachmentSetFlags@RGemEntityAttachment@GLM@@UAE_NK@Z" )

// (Stock 0x100be5a0.)
GlmUnsignedLong RGemEntityAttachment::AttachmentGetFlags()
{
	return mFlags;
}
GLM_HOOK_SYM( 0x100be5a0, "?AttachmentGetFlags@RGemEntityAttachment@GLM@@UAEKXZ" )

// (Stock 0x100be940.)
bool RGemEntityAttachment::AttachmentAddModifier( IEntAttachmentModifier* Modifier )
{
	mModifiers.AddItem( Modifier );		// (stock 0x100be960, 0x100be980)
	return true;
}
GLM_HOOK_SYM( 0x100be940, "?AttachmentAddModifier@RGemEntityAttachment@GLM@@UAE_NPAVIEntAttachmentModifier@2@@Z" )

// Every entry of it taken out. (Stock 0x100be850, 0x100be870.)
bool RGemEntityAttachment::AttachmentRemoveModifier( IEntAttachmentModifier* Modifier )
{
	for( GlmUnsignedLong i=0; i<mModifiers.mCount; i++ )
	{
		if( mModifiers[i]==Modifier )
		{
			memmove( &mModifiers[i], &mModifiers[i+1], (mModifiers.mCount-i)*4 - 4 );
			mModifiers.mCount--;
			i--;
		}
	}
	return true;
}
GLM_HOOK_SYM( 0x100be850, "?AttachmentRemoveModifier@RGemEntityAttachment@GLM@@UAE_NPAVIEntAttachmentModifier@2@@Z" )

// The frame through each modifier in turn. (Stock 0x100be6c0.)
VCoords3 RGemEntityAttachment::AttachmentModifiersUpdateCoords( const VCoords3& Coords )
{
	VCoords3 Result = Coords;
	for( GlmUnsignedLong i=0; i<mModifiers.mCount; i++ )
		if( mModifiers[i] )
			Result = mModifiers[i]->ModifierUpdateCoords( Result );
	return Result;
}
GLM_HOOK_SYM( 0x100be6c0, "?AttachmentModifiersUpdateCoords@RGemEntityAttachment@GLM@@UAE?AVVCoords3@2@ABV32@@Z" )

//
// The attachment from a blueprint's Attach* attributes of index Index (the attached entity, its frame, its flags).
// Attached: an entity made by AttachBlueprint, given AttachScript on channel 0. Its frame: AttachAxes ("XYZ", "-ZX-Y"
// ...: which axis each row is; anything else the identity) transposed; moved so that the attached entity's node
// AttachChildNode lies at the origin; then scaled by AttachScale, rotated by AttachRotateRoll (about Z), Pitch (X),
// Yaw (Y), in degrees, and moved by AttachTranslateX/Y/Z. (Stock 0x100c0b80. The float code is the stock's
// operation by operation, read from its disassembly: the sums are grouped as it groups them, and K is its 0.f
// (0x1021a4e4), by which its inline vector code multiplies where an operand is the identity.)
//
bool RGemEntityAttachment::AttachmentInit( REntEntity* Entity, IGemAttrTable* Attrs, GlmUnsignedLong Index )
{
	const float K = 0.f;
	RGemBlueprintBase* Blueprint = GlmCast<RGemBlueprintBase>( Attrs->AttrGetObject( Attrs->AttrFind( "AttachBlueprint", Index ), 0 ) );
	if( !Blueprint )
		return false;
	const char* Name = Attrs->AttrGetString( Attrs->AttrFind( "AttachName", Index ), "" );
	REntNode* Node = Entity->EntityGetNodeNamed( Attrs->AttrGetString( Attrs->AttrFind( "AttachNode", Index ), "" ), false );
	REntEntity* Attached = static_cast<IEntEntityFactory*>( Blueprint )->EntityFactoryNew( 0 );
	if( !Attached )
		return false;
	if( const char* Script = Attrs->AttrGetString( Attrs->AttrFind( "AttachScript", Index ), 0 ) )
		if( IEntScript* Anim = Attached->EntityGetAnimNamed( Script ) )
			Attached->EntitySetChannelProcess( 0, Anim->EntScriptSpawnProcess( Attached ), false );

	// The axes.
	VCoords3 C;
	GlmCoordsIdentity( C );
	if( const char* Axes = Attrs->AttrGetString( Attrs->AttrFind( "AttachAxes", Index ), 0 ) )
	{
		for( GlmUnsignedLong i=0; i<3; i++ )
		{
			VVec3& Row = (&C.r.vX)[i];
			bool Negative = false;
			if( *Axes=='-' )
			{
				Negative = true;
				Axes++;
			}
			if( *Axes=='X' || *Axes=='x' )
			{
				Row.x = 1.f; Row.y = 0.f; Row.z = 0.f;
			}
			else if( *Axes=='Y' || *Axes=='y' )
			{
				Row.x = 0.f; Row.y = 1.f; Row.z = 0.f;
			}
			else if( *Axes=='Z' || *Axes=='z' )
			{
				Row.x = 0.f; Row.y = 0.f; Row.z = 1.f;
			}
			else
			{
				GlmCoordsIdentity( C );
				break;
			}
			if( Negative )
			{
				float Z = -Row.z;
				Row.x = -Row.x;
				Row.z = Z;
				Row.y = -Row.y;
			}
			Axes++;
		}
	}
	{
		// Transposed (stock 0x100c0ea6-0x100c1017).
		VAxes3& R = C.r;
		float XyK = R.vX.y*K, XxK = R.vX.x*K;
		float ZX = (R.vX.z + XxK) + XyK;
		float YyK = R.vY.y*K, YxK = R.vY.x*K;
		float ZY = (YxK + YyK) + R.vY.z;
		float ZyK = R.vZ.y*K, ZxK = R.vZ.x*K;
		float ZZ = (ZxK + ZyK) + R.vZ.z;
		float XzK = R.vX.z*K;
		float YX = (XzK + XxK) + R.vX.y;
		float YzK = R.vY.z*K;
		float YY = (YzK + YxK) + R.vY.y;
		float ZzK = R.vZ.z*K;
		float YZ = (ZxK + ZzK) + R.vZ.y;
		float XX = (XzK + XyK) + R.vX.x;
		float XY = (YzK + YyK) + R.vY.x;
		float XZ = (ZzK + ZyK) + R.vZ.x;
		R.vX.x = XX; R.vX.z = XZ; R.vX.y = XY;
		R.vY.x = YX; R.vY.y = YY;
		R.vZ.x = ZX; R.vY.z = YZ; R.vZ.y = ZY; R.vZ.z = ZZ;
	}

	// The attached entity's node at the origin.
	if( REntNode* Child = Attached->EntityGetNodeNamed( Attrs->AttrGetString( Attrs->AttrFind( "AttachChildNode", Index ), "" ), true ) )
	{
		VCoords3 N = Child->NodeGetCoords( true );
		float NZ = -N.t.z;
		float X = -N.t.x * C.s.x;
		float Y = C.s.y * -N.t.y;
		float Z = C.s.z * NZ;
		float TX = (X*C.r.vX.x + C.r.vZ.x*Z) + C.r.vY.x*Y;
		float TY = (C.r.vZ.y*Z + C.r.vY.y*Y) + C.r.vX.y*X;
		float TZ = C.t.z + ((C.r.vX.z*X + C.r.vZ.z*Z) + C.r.vY.z*Y);
		C.t.x = TX + C.t.x;
		C.t.z = TZ;
		C.t.y = C.t.y + TY;
	}

	// Translation and rotations.
	float TranslateX = Attrs->AttrGetFloat( Attrs->AttrFind( "AttachTranslateX", Index ), 0.f );
	float TranslateY = Attrs->AttrGetFloat( Attrs->AttrFind( "AttachTranslateY", Index ), 0.f );
	float TranslateZ = Attrs->AttrGetFloat( Attrs->AttrFind( "AttachTranslateZ", Index ), 0.f );
	float Roll = GlmRadians( Attrs->AttrGetFloat( Attrs->AttrFind( "AttachRotateRoll", Index ), 0.f ) );
	float Pitch = GlmRadians( Attrs->AttrGetFloat( Attrs->AttrFind( "AttachRotatePitch", Index ), 0.f ) );
	float Yaw = GlmRadians( Attrs->AttrGetFloat( Attrs->AttrFind( "AttachRotateYaw", Index ), 0.f ) );
	// (The axes' length, 1/sqrt(1.0): what is left of the inline normalisation of a constant axis.)
	float Inv = 1.f / (float)__builtin_sqrt( 1.0 );
	float KInv = K*Inv;
	// Roll, about Z; the identity times it (stock 0x100c121b-0x100c1441).
	float S = GlmFsin( Roll*0.5f );
	VAxes3 R1 = GlmQuatAxes( S*KInv, KInv*S, S*Inv, GlmFcos( Roll*0.5f ) );
	VAxes3 P;
	{
		float R10K = R1.vY.x*K, R00K = R1.vX.x*K, R11K = R1.vY.y*K, R01K = R1.vX.y*K, R12K = R1.vY.z*K, R02K = R1.vX.z*K;
		float R20K = R1.vZ.x*K, R21K = R1.vZ.y*K, R22K = R1.vZ.z*K;
		P.vZ.x = (R00K + R1.vZ.x) + R10K;
		P.vZ.y = (R1.vZ.y + R01K) + R11K;
		P.vZ.z = (R1.vZ.z + R02K) + R12K;
		P.vY.x = (R1.vY.x + R20K) + R00K;
		P.vY.y = (R21K + R1.vY.y) + R01K;
		P.vY.z = (R22K + R1.vY.z) + R02K;
		P.vX.x = (R1.vX.x + R20K) + R10K;
		P.vX.y = (R21K + R1.vX.y) + R11K;
		P.vX.z = (R22K + R1.vX.z) + R12K;
	}
	// Pitch, about X (stock 0x100c1445-0x100c16e7).
	S = GlmFsin( Pitch*0.5f );
	VAxes3 R2 = GlmQuatAxes( S*Inv, S*KInv, S*KInv, GlmFcos( Pitch*0.5f ) );
	VAxes3 Q;
	{
		const VVec3* PRows[3] = { &P.vZ, &P.vY, &P.vX };
		VVec3* QRows[3] = { &Q.vZ, &Q.vY, &Q.vX };
		for( int i=0; i<3; i++ )
		{
			const VVec3& A = *PRows[i];
			VVec3& B = *QRows[i];
			B.x = (R2.vY.x*A.y + R2.vX.x*A.x) + R2.vZ.x*A.z;
			B.y = (A.x*R2.vX.y + R2.vZ.y*A.z) + R2.vY.y*A.y;
			B.z = (A.x*R2.vX.z + R2.vZ.z*A.z) + R2.vY.z*A.y;
		}
	}
	// Yaw, about Y (stock 0x100c16ef-0x100c1990).
	float YawHalf = Yaw*0.5f;
	S = GlmFsin( YawHalf );
	VAxes3 R3 = GlmQuatAxes( KInv*S, Inv*S, KInv*S, GlmFcos( YawHalf ) );
	VAxes3 U;
	{
		const VVec3* QRows[3] = { &Q.vZ, &Q.vY, &Q.vX };
		VVec3* URows[3] = { &U.vZ, &U.vY, &U.vX };
		for( int i=0; i<3; i++ )
		{
			const VVec3& A = *QRows[i];
			VVec3& B = *URows[i];
			B.x = (A.z*R3.vZ.x + R3.vY.x*A.y) + R3.vX.x*A.x;
			B.y = (R3.vZ.y*A.z + R3.vY.y*A.y) + A.x*R3.vX.y;
			B.z = (R3.vZ.z*A.z + R3.vY.z*A.y) + A.x*R3.vX.z;
		}
	}

	// Scaled, then put through the rotations and moved (stock 0x100c1994-0x100c1c86).
	float Scale = Attrs->AttrGetFloat( Attrs->AttrFind( "AttachScale", Index ), 1.f );
	{
		float SZ = C.s.z*Scale;
		float X = C.t.x*Scale, Y = C.t.y*Scale, Z = C.t.z*Scale;
		float TX = (X*U.vX.x + U.vY.x*Y) + U.vZ.x*Z;
		float TY = (Y*U.vY.y + Z*U.vZ.y) + X*U.vX.y;
		float TZ = ((Y*U.vY.z + Z*U.vZ.z) + X*U.vX.z) + TranslateZ;
		VAxes3& R = C.r;
		float ZZ = (U.vX.z*R.vZ.x + U.vY.z*R.vZ.y) + U.vZ.z*R.vZ.z;
		float YX = (U.vX.x*R.vY.x + U.vY.x*R.vY.y) + U.vZ.x*R.vY.z;
		float YY = (U.vX.y*R.vY.x + U.vY.y*R.vY.y) + U.vZ.y*R.vY.z;
		float YZ = (U.vX.z*R.vY.x + U.vY.z*R.vY.y) + U.vZ.z*R.vY.z;
		float XX = (U.vY.x*R.vX.y + R.vX.z*U.vZ.x) + U.vX.x*R.vX.x;
		float XY = (R.vX.y*U.vY.y + U.vX.y*R.vX.x) + R.vX.z*U.vZ.y;
		float XZ = (R.vX.y*U.vY.z + U.vX.z*R.vX.x) + R.vX.z*U.vZ.z;
		float ZX = (U.vX.x*R.vZ.x + U.vY.x*R.vZ.y) + U.vZ.x*R.vZ.z;
		float ZY = (U.vX.y*R.vZ.x + U.vY.y*R.vZ.y) + U.vZ.y*R.vZ.z;
		R.vX.x = XX; R.vX.y = XY; R.vX.z = XZ;
		R.vY.x = YX; R.vY.y = YY; R.vY.z = YZ;
		R.vZ.x = ZX; R.vZ.y = ZY; R.vZ.z = ZZ;
		C.t.x = TX + TranslateX;
		C.t.y = TY + TranslateY;
		C.t.z = TZ;
		C.s.z = SZ;
		C.s.x = C.s.x*Scale;
		C.s.y = C.s.y*Scale;
	}

	AttachmentSetName( Name );
	AttachmentSetNode( Node );
	AttachmentSetAttached( Attached );
	AttachmentSetCoords( 0, C );
	if( Attrs->AttrGetInt( Attrs->AttrFind( "AttachScriptMimic", Index ), 0 ) )
		AttachmentSetFlags( 1 );
	if( Attrs->AttrGetInt( Attrs->AttrFind( "AttachScriptProxy", Index ), 0 ) )
		AttachmentSetFlags( 4 );
	return true;
}
GLM_HOOK_SYM( 0x100c0b80, "?AttachmentInit@RGemEntityAttachment@GLM@@UAE_NPAVREntEntity@2@PAVIGemAttrTable@2@K@Z" )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
