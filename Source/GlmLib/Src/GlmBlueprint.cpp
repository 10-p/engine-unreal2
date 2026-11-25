/*=============================================================================
	GlmBlueprint.cpp: Golem's blueprints (part 3 of the rewrite): the gem
	object that makes entities (RGemBlueprint::EntityFactoryNew), its
	attributes (the unified ones its common blueprints lend it), and what
	making an entity takes: parameters, the origin, nodes and materials
	cloned from the model, attachments, script groups, the agent. Written
	from the stock GlmLib.dll; each function names the stock function it is.
=============================================================================*/

#include "GlmEntityPrivate.h"

namespace GLM
{

/*-----------------------------------------------------------------------------
	Casts (GlmCast, GlmGem.h): their stock copies.
-----------------------------------------------------------------------------*/

GLM_HOOK( 0x100b7a90, GlmCast<RGemBlueprintBase> )
GLM_HOOK( 0x100b7a70, GlmCast<RGemScriptsBase> )
GLM_HOOK( 0x100c3980, GlmCast<RGemBlueprint> )
GLM_HOOK( 0x100c0af0, GlmCast<RGemAgentBase> )

/*-----------------------------------------------------------------------------
	FEntParams.
-----------------------------------------------------------------------------*/

// A parameter set: its value replaced, or both added. (Stock 0x100bf460.)
void FEntParams::Set( const char* Name, const char* Value )
{
	if( !Name )
		return;
	CGemRefString Key( Name );
	for( GlmUnsignedLong i=0; i<mNames.mCount; i++ )
	{
		if( mNames[i].mIndex==Key.mIndex )
		{
			mValues[i] = Value;
			return;
		}
	}
	{
		CGemRefString NameRef( Name );
		GlmUnsignedLong i = mNames.AddUninitialized( 1 );		// (stock 0x100858e0)
		::new( &mNames[i], GlmPlacement ) CGemRefString;
		mNames[i] = NameRef;
	}
	{
		CGemRefString ValueRef( Value );
		GlmUnsignedLong i = mValues.AddUninitialized( 1 );
		::new( &mValues[i], GlmPlacement ) CGemRefString;
		mValues[i] = ValueRef;
	}
}
GLM_HOOK( 0x100bf460, FEntParams::Set )

// Whether the parameter has that value (an attachment's AttachParamCondition). (Stock 0x100beab0.)
bool FEntParams::Matches( const char* Name, const char* Value )
{
	if( !Name || !Value )
		return false;
	CGemRefString NameRef( Name );
	CGemRefString ValueRef( Value );
	for( GlmUnsignedLong i=0; i<mNames.mCount; i++ )
		if( mNames[i].mIndex==NameRef.mIndex )
			return mValues[i].mIndex==ValueRef.mIndex;
	return false;
}
GLM_HOOK( 0x100beab0, FEntParams::Matches )

// (Stock 0x100c0a80: the two arrays' destructors, 0x1008ab90.)
void FEntParams::Destroy()
{
	mValues.~TDatArray();
	mNames.~TDatArray();
}
GLM_HOOK( 0x100c0a80, FEntParams::Destroy )

/*-----------------------------------------------------------------------------
	What making an entity takes.
-----------------------------------------------------------------------------*/

//
// A common blueprint's attributes appended to the unified ones (their indices moved by Offset), and its own
// common blueprints' after them, each with the base index it gives. (Stock 0x100c1d70.)
//
static void AppendCommonBlueprint( IGemAttrTable* Unified, RGemBlueprintBase* Base, GlmUnsignedLong Offset )
{
	Unified->AttrAppend( Base->mAttributes, (unsigned short)Offset );
	IGemAttrTable* Attrs = Base->mAttributes;
	for( GlmUnsignedLong i=0;; i++ )
	{
		RGemBlueprintBase* Common = GlmCast<RGemBlueprintBase>( Attrs->AttrGetObject( Attrs->AttrFind( "CommonBlueprint", i ), 0 ) );
		if( !Common )
			break;
		GlmUnsignedLong Index = Attrs->AttrGetInt( Attrs->AttrFind( "CommonBlueprintBaseIndex", i ), 0 );
		AppendCommonBlueprint( Unified, Common, Index );
		Attrs = Base->mAttributes;
	}
}
GLM_HOOK( 0x100c1d70, AppendCommonBlueprint )

//
// The attachments the attributes describe (Attach*, by index): made by class (AttachClass, the library's own by
// default) when their AttachParamCondition ("Name=Value") holds for the parameters, and kept when they take
// their attributes. (Stock 0x100c1e10.)
//
static void CreateAttachments( REntEntity* Entity, IGemAttrTable* Attrs, FEntParams* Params )
{
	GlmUnsignedLong Count = Attrs->AttrGetNextIndex( "Attach*" );
	for( GlmUnsignedLong i=0; i<Count; i++ )
	{
		CDatString Condition;
		Condition = Attrs->AttrGetString( Attrs->AttrFind( "AttachParamCondition", i ), 0 );
		if( Condition.mCount && Condition.mCount-1 )
		{
			char Buffer[256];
			strcpy( Buffer, *Condition );
			char* Equals = strchr( Buffer, '=' );
			if( !Equals )
				continue;
			*Equals = 0;
			CDatString Name;
			Name = STR_TrimWhitespace( Buffer );
			CDatString Value;
			Value = STR_TrimWhitespace( Equals+1 );
			if( !Name.mCount || !(Name.mCount-1) || !Value.mCount || !(Value.mCount-1) )
				continue;
			if( !Params->Matches( *Name, *Value ) )
				continue;
		}
		RClass* Class = RClass::StaticGetClassNamed( Attrs->AttrGetString( Attrs->AttrFind( "AttachClass", i ), "RGemEntityAttachment" ) );
		if( !Class || !Class->IsDerivedFrom( REntAttachment::StaticGetClass(), 0 ) )
			continue;
		REntAttachment* Attachment = GlmCast<REntAttachment>( Class->mStaticNew() );
		if( !Attachment )
			continue;
		if( !Attachment->AttachmentInit( Entity, Attrs, i ) )
			delete Attachment;
		else
			Entity->EntitySetAttachment( Entity->EntityGetAttachmentCount(), Attachment );
	}
}
GLM_HOOK( 0x100c1e10, CreateAttachments )

// The attachments of a script group and of its child groups. (Stock 0x100c2130.)
static void CreateScriptsAttachments( REntEntity* Entity, RGemScriptsBase* Scripts, FEntParams* Params )
{
	CreateAttachments( Entity, Scripts->mAttributes, Params );
	for( GlmUnsignedLong i=0;; i++ )
	{
		IGemAttrTable* Attrs = Scripts->mAttributes;
		RGemScriptsBase* Child = GlmCast<RGemScriptsBase>( Attrs->AttrGetObject( Attrs->AttrFind( "ChildScripts", i ), 0 ) );
		if( !Child )
			break;
		CreateScriptsAttachments( Entity, Child, Params );
	}
}
GLM_HOOK( 0x100c2130, CreateScriptsAttachments )

// A script group and its child groups given to the entity (as groups of the entity itself). (Stock 0x100c21c0.)
static void AddScriptGroups( RGemEntity* Entity, RGemScriptsBase* Scripts )
{
	IEntScriptGroup* Group = Scripts ? static_cast<IEntScriptGroup*>( Scripts ) : 0;
	Entity->mScriptGroups[Entity->mScriptGroups.AddUninitialized( 1 )] = Group;		// (stock 0x100bc8e0)
	{
		CRefPtr Self( (RObject*)Entity );
		GlmUnsignedLong Index = Entity->mScriptGroupEntities.AddUninitialized( 1 );	// (stock 0x100bd6f0)
		::new( &Entity->mScriptGroupEntities[Index], GlmPlacement ) CRefPtr( (RObject*)0 );
		Entity->mScriptGroupEntities[Index].Set( Self.mLink->mObject );
	}
	for( GlmUnsignedLong i=0;; i++ )
	{
		IGemAttrTable* Attrs = Scripts->mAttributes;
		RGemScriptsBase* Child = GlmCast<RGemScriptsBase>( Attrs->AttrGetObject( Attrs->AttrFind( "ChildScripts", i ), 0 ) );
		if( !Child )
			break;
		AddScriptGroups( Entity, Child );
	}
}
GLM_HOOK( 0x100c21c0, AddScriptGroups )

// A string emptied, its memory given back (inline in the stock code).
static void EmptyString( CDatString& String )
{
	if( String.mCount || String.mAlloc )
	{
		String.mAlloc = 0;
		String.mCount = 0;
		String.mElemSize = 1;
		if( String.mData )
			MEM_GetAlloc()->MemFree( String.mData );
		String.mData = 0;
	}
}

// Whether a string has text (the stock code's test: a count of more than the terminator).
static inline bool HasText( const CDatString& String )
{
	return String.mCount && String.mCount-1;
}

/*-----------------------------------------------------------------------------
	RGemBlueprint.
-----------------------------------------------------------------------------*/

// The standard attribute Name of Type (inline in the stock code: an element added, its name and type set).
static void AddStdAttr( RGemObjectClass* Class, const char* Name, IGemAttrTable::EAttrType Type )
{
	RGemObjectClass::SStdAttr& Attr = Class->mStdAttrs[Class->mStdAttrs.Add( 1 )];	// (stock 0x10088f80)
	Attr.mName = Name;
	Attr.mType = Type;
}

// (Stock 0x100bec10.)
void RGemBlueprint::StaticClassInit()
{
	StaticGetClass()->mTypeName = "GemBlueprint";
	void* Library = LIB_GetLibraryHandle();
	RGemObjectClass* Class = StaticGetClass();
	Class->mImage = 0x8c;
	Class->mImageData = Library;
	StaticGetClass()->mLabelText = "Entity Blueprint";
	StaticGetClass()->mDescription = "These objects are blueprints used to create entities at runtime.  They\ncontain a reference to a Model object describing the entity's structure,\nand a set of attachments used to connect other entities to this one.\n";
	static const struct { const char* Name; IGemAttrTable::EAttrType Type; } Attrs[] =
	{
		{ "Agent",								IGemAttrTable::ATTR_Object },
		{ "AttachAxes",							IGemAttrTable::ATTR_String },
		{ "AttachBlueprint",					IGemAttrTable::ATTR_Object },
		{ "AttachChildNode",					IGemAttrTable::ATTR_String },
		{ "AttachName",							IGemAttrTable::ATTR_String },
		{ "AttachNode",							IGemAttrTable::ATTR_String },
		{ "AttachRotatePitch",					IGemAttrTable::ATTR_Float },
		{ "AttachRotateRoll",					IGemAttrTable::ATTR_Float },
		{ "AttachRotateYaw",					IGemAttrTable::ATTR_Float },
		{ "AttachParamCondition",				IGemAttrTable::ATTR_String },
		{ "AttachParticle",						IGemAttrTable::ATTR_String },
		{ "AttachParticleName",					IGemAttrTable::ATTR_String },
		{ "AttachParticleNode",					IGemAttrTable::ATTR_String },
		{ "AttachParticleTriggerUpdateOnly",	IGemAttrTable::ATTR_Int },
		{ "AttachScale",						IGemAttrTable::ATTR_Float },
		{ "AttachScript",						IGemAttrTable::ATTR_String },
		{ "AttachScriptMimic",					IGemAttrTable::ATTR_Int },
		{ "AttachScriptProxy",					IGemAttrTable::ATTR_Int },
		{ "AttachStaticMesh",					IGemAttrTable::ATTR_String },
		{ "AttachStaticMeshNode",				IGemAttrTable::ATTR_String },
		{ "AttachTranslateX",					IGemAttrTable::ATTR_Float },
		{ "AttachTranslateY",					IGemAttrTable::ATTR_Float },
		{ "AttachTranslateZ",					IGemAttrTable::ATTR_Float },
		{ "CommonBlueprint",					IGemAttrTable::ATTR_Object },
		{ "CommonBlueprintBaseIndex",			IGemAttrTable::ATTR_Int },
		{ "DefaultParams",						IGemAttrTable::ATTR_String },
		{ "Model",								IGemAttrTable::ATTR_Object },
		{ "Scripts",							IGemAttrTable::ATTR_Object },
		{ "OriginRotatePitch",					IGemAttrTable::ATTR_Float },
		{ "OriginRotateRoll",					IGemAttrTable::ATTR_Float },
		{ "OriginRotateYaw",					IGemAttrTable::ATTR_Float },
		{ "OriginScale",						IGemAttrTable::ATTR_Float },
		{ "OriginTranslateX",					IGemAttrTable::ATTR_Float },
		{ "OriginTranslateY",					IGemAttrTable::ATTR_Float },
		{ "OriginTranslateZ",					IGemAttrTable::ATTR_Float },
	};
	for( GlmUnsignedLong i=0; i<sizeof(Attrs)/sizeof(Attrs[0]); i++ )
		AddStdAttr( StaticGetClass(), Attrs[i].Name, Attrs[i].Type );
}
GLM_HOOK( 0x100bec10, RGemBlueprint::StaticClassInit )

// (Stock 0x1009fc20.)
RGemBlueprint::RGemBlueprint()
:	mUnified( 0 )
{
}

// (Stock 0x1009fc90.)
RGemBlueprint::~RGemBlueprint()
{
	if( mUnified )
		mUnified->AttrRelease();
}
GLM_HOOK_SYM( 0x1009fc90, "??1RGemBlueprint@GLM@@UAE@XZ" )

// (Stock 0x10093f50.)
IGemAttrTable* RGemBlueprint::GetUnifiedAttributes()
{
	return mUnified;
}

// (Stock 0x100bc5f0: RGemObject's.)
bool RGemBlueprint::GemObjSetModified()
{
	return RGemObject::GemObjSetModified();
}
GLM_HOOK_SYM( 0x100bc5f0, "?GemObjSetModified@RGemBlueprint@GLM@@UAE_NXZ" )

// The blueprint's name. (Stock 0x100bc600.)
const char* RGemBlueprint::EntityFactoryGetName()
{
	return GemItemGetName();
}
GLM_HOOK_SYM( 0x100bc600, "?EntityFactoryGetName@RGemBlueprint@GLM@@UAEPBDXZ" )

// The unified attributes made anew: a private table over the blueprint's, with its common blueprints'.
// (Stock 0x100c3fe0.)
void RGemBlueprint::BuildUnifiedAttributes()
{
	if( mUnified )
		mUnified->AttrRelease();
	mUnified = GemObjCreatePrivateAttributes( mAttributes );
	mUnified->AttrSetNotifyModify( false );
	for( GlmUnsignedLong i=0;; i++ )
	{
		IGemAttrTable* Attrs = mAttributes;
		RGemBlueprintBase* Common = GlmCast<RGemBlueprintBase>( Attrs->AttrGetObject( Attrs->AttrFind( "CommonBlueprint", i ), 0 ) );
		if( !Common )
			break;
		Attrs = mAttributes;
		GlmUnsignedLong Index = Attrs->AttrGetInt( Attrs->AttrFind( "CommonBlueprintBaseIndex", i ), 0 );
		AppendCommonBlueprint( mUnified, Common, Index );
	}
}
GLM_HOOK_SYM( 0x100c3fe0, "?BuildUnifiedAttributes@RGemBlueprint@GLM@@IAEXXZ" )

// (Stock 0x100c40b0.)
void RGemBlueprint::GemObjInitAttributes()
{
	mAttributes->AttrSetNotifyAccess( true, false );
	BuildUnifiedAttributes();
}
GLM_HOOK_SYM( 0x100c40b0, "?GemObjInitAttributes@RGemBlueprint@GLM@@UAEXXZ" )

// (Stock 0x100c40d0.)
bool RGemBlueprint::GemObjAttributeSet( GlmUnsignedLong Attr )
{
	BuildUnifiedAttributes();
	return true;
}
GLM_HOOK_SYM( 0x100c40d0, "?GemObjAttributeSet@RGemBlueprint@GLM@@UAE_NK@Z" )

//
// A new entity (or 0 when the blueprint has no model). (Stock 0x100c40e0.) In order:
// - the parameters: the blueprint's DefaultParams in front of the text given, "Name=Value" separated by commas,
//   a value "(a|b|c)" being one of them at random; later ones replace earlier ones;
// - the origin from the Origin* attributes (degrees; roll about z, then pitch about x, then yaw about y);
// - the model's nodes cloned (and parented as in the model) and materials cloned;
// - the attachments of the blueprint, of its script groups and of the shared script groups that ask for files
//   like the blueprint's (AutoShare, a wildcard), then those script groups themselves;
// - the agent (the blueprint's, else the first group's DefaultAgent) with the channels the groups name
//   (AutoAgentChannel); the script groups of attached entities marked with flag 4 (not AutoShare ones);
// - the actions the groups name for the agent to run at once (AutoAgentExecute).
//
REntEntity* RGemBlueprint::EntityFactoryNew( const char* ParamsText )
{
	RGemEntity* Entity = (RGemEntity*)RGemEntity::StaticNew();
	Entity->mBlueprint.Set( (RObject*)this );
	IGemAttrTable* Attrs = Entity->EntityGetProps();
	RGemModel* Model = GlmCast<RGemModel>( Attrs->AttrGetObject( Attrs->AttrFind( "Model", 0 ), 0 ) );
	if( !Model )
	{
		delete Entity;
		return 0;
	}
	Entity->mModel.Set( (RObject*)Model );

	// The parameters.
	CDatString Text;
	if( ParamsText )
		Text = ParamsText;
	GlmUnsignedLong DefaultCount = Attrs->AttrGetNextIndex( "DefaultParams" );
	for( GlmUnsignedLong i=0; i<DefaultCount; i++ )
	{
		CDatString Default;
		Default = Attrs->AttrGetString( Attrs->AttrFind( "DefaultParams", i ), 0 );
		if( HasText( Default ) )
		{
			if( HasText( Text ) )
				Text = *((Default + ",") + Text);
			else
				Text = *Default;
		}
	}
	FEntParams Params;
	if( HasText( Text ) )
	{
		char Buffer[512];
		strcpy( Buffer, *Text );
		char* At = Buffer;
		while( *At )
		{
			CDatString Name;
			CDatString Value;
			char* Equals = strchr( At, '=' );
			if( !Equals )
				break;
			*Equals = 0;
			Name = STR_TrimWhitespace( At );
			char* Comma = strchr( Equals+1, ',' );
			if( Comma )
				*Comma = 0;
			Value = STR_TrimWhitespace( Equals+1 );
			if( Value.mData && Value.mData[0]=='(' )
			{
				TDatArray<CDatString> Choices;
				char Inner[256];
				strcpy( Inner, Value.mData );
				if( char* Close = strchr( Inner+1, ')' ) )
					*Close = 0;
				char* Choice = Inner+1;
				while( *Choice )
				{
					char* Bar = strchr( Choice, '|' );
					if( Bar )
						*Bar = 0;
					CDatString One;
					One = STR_TrimWhitespace( Choice );
					if( HasText( One ) )
						Choices[Choices.Add( 1 )] = *One;
					if( !Bar )
						break;
					Choice = Bar+1;
				}
				if( Choices.mCount )
					Value = *Choices[GlmRandom() % Choices.mCount];
				else
					EmptyString( Value );
			}
			if( HasText( Name ) && HasText( Value ) )
				Params.Set( *Name, *Value );
			if( !Comma )
				break;
			At = Comma+1;
		}
	}

	// The origin.
	VCoords3 Origin;
	Origin.t.x = Attrs->AttrGetFloat( Attrs->AttrFind( "OriginTranslateX", 0 ), 0.f );
	Origin.t.y = Attrs->AttrGetFloat( Attrs->AttrFind( "OriginTranslateY", 0 ), 0.f );
	Origin.t.z = Attrs->AttrGetFloat( Attrs->AttrFind( "OriginTranslateZ", 0 ), 0.f );
	float Roll = GlmRadians( Attrs->AttrGetFloat( Attrs->AttrFind( "OriginRotateRoll", 0 ), 0.f ) );
	float Pitch = GlmRadians( Attrs->AttrGetFloat( Attrs->AttrFind( "OriginRotatePitch", 0 ), 0.f ) );
	float Yaw = GlmRadians( Attrs->AttrGetFloat( Attrs->AttrFind( "OriginRotateYaw", 0 ), 0.f ) );
	VAxes3 Axes;
	Axes = GlmAxesMul( Axes, GlmAxisRotation( 0.f, 0.f, 1.f, Roll ) );
	Axes = GlmAxesMul( Axes, GlmAxisRotation( 1.f, 0.f, 0.f, Pitch ) );
	Axes = GlmAxesMul( Axes, GlmAxisRotation( 0.f, 1.f, 0.f, Yaw ) );
	Origin.r = Axes;
	float Scale = Attrs->AttrGetFloat( Attrs->AttrFind( "OriginScale", 0 ), 1.f );
	Origin.s.x = Scale;
	Origin.s.y = Scale;
	Origin.s.z = Scale;
	Entity->EntitySetOriginCoords( Origin );

	// The model's nodes and materials.
	for( GlmUnsignedLong i=0; i<GlmCast<RGemModel>( Entity->mModel.mLink->mObject )->GemModelGetNodeCount(); i++ )
	{
		REntNode* Node = GlmCast<RGemModel>( Entity->mModel.mLink->mObject )->GemModelGetNode( i );
		Entity->EntitySetNode( i, Node ? Node->NodeClone() : 0 );
	}
	for( GlmUnsignedLong i=0; i<GlmCast<RGemModel>( Entity->mModel.mLink->mObject )->GemModelGetNodeCount(); i++ )
	{
		REntNode* Node = Entity->EntityGetNode( i, false );
		if( REntNode* ModelParent = Node->TreeGetParent() )
		{
			REntNode* Parent = Entity->EntityGetNode( ModelParent->NodeGetIndex(), false );
			Node->TDatTreeItem<REntNode>::TreeSetParent( Parent, false );
		}
	}
	for( GlmUnsignedLong i=0; i<GlmCast<RGemModel>( Entity->mModel.mLink->mObject )->GemModelGetMaterialCount(); i++ )
	{
		REntMaterial* Material = GlmCast<RGemModel>( Entity->mModel.mLink->mObject )->GemModelGetMaterial( i );
		REntMaterial* Clone = Material ? Material->MaterialClone() : 0;
		{
			CRefPtr Ref( (RObject*)0 );
			Ref.Set( (RObject*)Clone );
			GlmUnsignedLong Index = Entity->mMaterials.AddUninitialized( 1 );		// (stock 0x100bd800)
			::new( &Entity->mMaterials[Index], GlmPlacement ) CRefPtr( (RObject*)0 );
			Entity->mMaterials[Index].Set( Ref.mLink->mObject );
		}
		if( Clone )
		{
			Clone->MaterialSetEntity( Entity );
			Clone->MaterialSetIndex( i );
		}
	}

	// Attachments and script groups.
	TDatArray<RGemScriptsBase*> Shared;
	RGemScriptsBase::StaticGemScriptsGetSharedScripts( Shared );
	CreateAttachments( Entity, Attrs, &Params );
	for( GlmUnsignedLong i=0;; i++ )
	{
		RGemScriptsBase* Scripts = GlmCast<RGemScriptsBase>( Attrs->AttrGetObject( Attrs->AttrFind( "Scripts", i ), 0 ) );
		if( !Scripts )
			break;
		CreateScriptsAttachments( Entity, Scripts, &Params );
	}
	for( GlmUnsignedLong i=0; i<Shared.mCount; i++ )
	{
		RGemScriptsBase* Scripts = Shared[i];
		if( !Scripts )
			continue;
		IGemAttrTable* SharedAttrs = Scripts->mAttributes;
		CDatString AutoShare( SharedAttrs->AttrGetString( SharedAttrs->AttrFind( "AutoShare", 0 ), 0 ) );
		if( HasText( AutoShare ) )
		{
			bool Match;
			{
				CDatString File = GlmCast<RGemFile>( mParent )->GemItemGetFullName( false );
				Match = STR_FileWild( *AutoShare, *File );
			}
			if( Match )
				CreateScriptsAttachments( Entity, Scripts, &Params );
		}
	}
	for( GlmUnsignedLong i=0;; i++ )
	{
		RGemScriptsBase* Scripts = GlmCast<RGemScriptsBase>( Attrs->AttrGetObject( Attrs->AttrFind( "Scripts", i ), 0 ) );
		if( !Scripts )
			break;
		AddScriptGroups( Entity, Scripts );
	}
	for( GlmUnsignedLong i=0; i<Shared.mCount; i++ )
	{
		RGemScriptsBase* Scripts = Shared[i];
		if( !Scripts )
			continue;
		IGemAttrTable* SharedAttrs = Scripts->mAttributes;
		CDatString AutoShare( SharedAttrs->AttrGetString( SharedAttrs->AttrFind( "AutoShare", 0 ), 0 ) );
		if( HasText( AutoShare ) )
		{
			bool Match;
			{
				CDatString File = GlmCast<RGemFile>( mParent )->GemItemGetFullName( false );
				Match = STR_FileWild( *AutoShare, *File );
			}
			if( Match )
				AddScriptGroups( Entity, Scripts );
		}
	}

	// The agent.
	TDatArray<CGemRefString> AgentChannels;
	for( GlmUnsignedLong i=0; i<Entity->mScriptGroups.mCount; i++ )
	{
		IEntScriptGroup* Group = Entity->mScriptGroups[i];
		if( !Group )
			continue;
		for( GlmUnsignedLong n=0;; n++ )
		{
			IGemAttrTable* GroupAttrs = Group->EntScriptGroupGetAttributes();
			CDatString Channel( GroupAttrs->AttrGetString( GroupAttrs->AttrFind( "AutoAgentChannel", n ), 0 ) );
			if( !HasText( Channel ) )
				break;
			CGemRefString ChannelRef( *Channel );
			AgentChannels.AddItem( ChannelRef );		// (stock 0x100a6c00)
		}
	}
	RGemAgentBase* Agent = GlmCast<RGemAgentBase>( Attrs->AttrGetObject( Attrs->AttrFind( "Agent", 0 ), 0 ) );
	if( Agent )
		if( IEntAgent* EntAgent = Agent->GemAgentCreateEntAgent( Entity, AgentChannels ) )
			Entity->mAgent = EntAgent;
	for( GlmUnsignedLong i=0; i<Entity->mScriptGroups.mCount && !Entity->mAgent; i++ )
	{
		IEntScriptGroup* Group = Entity->mScriptGroups[i];
		if( !Group )
			continue;
		IGemAttrTable* GroupAttrs = Group->EntScriptGroupGetAttributes();
		RGemAgentBase* Default = GlmCast<RGemAgentBase>( GroupAttrs->AttrGetObject( GroupAttrs->AttrFind( "DefaultAgent", 0 ), 0 ) );
		if( Default )
			if( IEntAgent* EntAgent = Default->GemAgentCreateEntAgent( Entity, AgentChannels ) )
				Entity->mAgent = EntAgent;
	}
	for( GlmUnsignedLong i=0; i<Entity->EntityGetAttachmentCount(); i++ )
	{
		REntAttachment* Attachment = Entity->EntityGetAttachmentIndexed( i );
		if( !Attachment || !(Attachment->AttachmentGetFlags() & 4) )
			continue;
		REntEntity* Attached = Attachment->AttachmentGetEntity();
		if( !Attached )
			continue;
		GlmUnsignedLong Count = Attached->EntityGetScriptGroupCount();
		for( GlmUnsignedLong n=0; n<Count; n++ )
		{
			IGemAttrTable* GroupAttrs = Attached->EntityGetScriptGroup( n )->EntScriptGroupGetAttributes();
			CDatString AutoShare( GroupAttrs->AttrGetString( GroupAttrs->AttrFind( "AutoShare", 0 ), 0 ) );
			if( !HasText( AutoShare ) )
			{
				IEntScriptGroup* Group = Attached->EntityGetScriptGroup( n );
				Entity->mScriptGroups[Entity->mScriptGroups.AddUninitialized( 1 )] = Group;
				CRefPtr Ref( (RObject*)0 );
				Ref.Set( (RObject*)Attached );
				GlmUnsignedLong Index = Entity->mScriptGroupEntities.AddUninitialized( 1 );
				::new( &Entity->mScriptGroupEntities[Index], GlmPlacement ) CRefPtr( (RObject*)0 );
				Entity->mScriptGroupEntities[Index].Set( Ref.mLink->mObject );
			}
		}
	}
	if( Entity->mAgent )
	{
		for( GlmUnsignedLong i=0; i<Entity->mScriptGroups.mCount; i++ )
		{
			IEntScriptGroup* Group = Entity->mScriptGroups[i];
			if( !Group )
				continue;
			for( GlmUnsignedLong n=0;; n++ )
			{
				IGemAttrTable* GroupAttrs = Group->EntScriptGroupGetAttributes();
				CDatString Action( GroupAttrs->AttrGetString( GroupAttrs->AttrFind( "AutoAgentExecute", n ), 0 ) );
				if( !HasText( Action ) )
					break;
				Entity->mAgent->AgentExecuteImmediateAction( *Action );
			}
		}
	}
	return Entity;
}
GLM_HOOK_SYM( 0x100c40e0, "?EntityFactoryNew@RGemBlueprint@GLM@@UAEPAVREntEntity@2@PBD@Z" )

// (Stock 0x1009fc20; hooked now that every virtual function of the class is written.)
GLM_HOOK_SYM( 0x1009fc20, "??0RGemBlueprint@GLM@@QAE@XZ" )

} // namespace GLM

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
