/*=============================================================================
	UnLegendMesh.h: the Golem mesh of the retail Unreal II (U2_RETAIL).

	The retail game's characters, creatures and weapons are Golem meshes:
	ULegendMesh is a mesh whose data is an entity of the Golem library
	(GlmLib.dll), found by the mesh's name in the library's workspace, and
	ULegendMeshInstance drives that entity through UMeshInstance's retail
	interface (animation by name, nodes, satellites, the agent). XMP has
	neither class.

	Declared from the stock Engine.dll: the sizes (ULegendMesh 144 bytes,
	ULegendMeshInstance 248, analysis/layout/layout-retail.txt), the members
	the constructors and Serialize lay out, the virtual tables (tools/re/
	slots.py) and the exported functions. Members whose use is not read yet
	are RetailUnknown<offset>.
=============================================================================*/

#ifndef _INC_UNLEGENDMESH
#define _INC_UNLEGENDMESH

#include "Retail/GlmLib.h"

/*-----------------------------------------------------------------------------
	Vertex streams.
-----------------------------------------------------------------------------*/

// A vertex of a Golem mesh as it is drawn (36 bytes: stock FLegendMeshVertexStream::GetComponents).
struct FLegendMeshVertex
{
	FVector	Position;
	FVector	Normal;
	FColor	Color;
	FLOAT	U, V;
};

// The vertices of the mesh being drawn. Laid out as FAnimMeshVertexStream is (the stock DLL folds the two
// classes' GetPartialSize and GetRevision into one function each).
class ENGINE_API FLegendMeshVertexStream : public FVertexStream
{
public:
	void*						RetailUnknown04;	// (0 from the constructor)
	TArray<FLegendMeshVertex>	Vertices;			// 0x08
	QWORD						CacheId;			// 0x14
	INT							Revision;			// 0x1c
	UBOOL						bPartial;			// 0x20
	INT							PartialVerts;		// 0x24

	FLegendMeshVertexStream();	// stock 0x10354520
	~FLegendMeshVertexStream();

	virtual QWORD GetCacheId();
	virtual INT GetRevision();
	virtual INT GetStride();
	virtual INT GetSize();
	virtual INT GetComponents(FVertexComponent* OutComponents);
	virtual void GetStreamData(void* Dest);
	virtual void GetRawStreamData(void** Dest, INT FirstVertex);
	virtual INT GetPartialSize();
	virtual INT SetPartialSize(INT Size);

	ENGINE_API friend FArchive& operator<<(FArchive& Ar,FLegendMeshVertexStream& VertexStream);
};

// One kind of vertex data of a Golem mesh handed to the renderer from the library's own memory (20 bytes: an
// id, a revision and a count; the data pointer is the derived stream's business).
class ENGINE_API FLegendMeshVertexStreamBase : public FVertexStream
{
public:
	QWORD	CacheId;		// 0x04
	INT		Revision;		// 0x0c
	INT		Count;			// 0x10: vertices (GetSize is the stride times this)

	FLegendMeshVertexStreamBase();	// stock 0x1039e470

	virtual QWORD GetCacheId();
	virtual INT GetRevision();
	virtual INT GetSize();
	virtual void GetStreamData(void* Dest);
	virtual void GetRawStreamData(void** Dest, INT FirstVertex);
};

class ENGINE_API FLegendMeshVertexStreamPosition : public FLegendMeshVertexStreamBase
{
public:
	FLegendMeshVertexStreamPosition();
	virtual INT GetStride();
	virtual INT GetComponents(FVertexComponent* OutComponents);
};

class ENGINE_API FLegendMeshVertexStreamNormal : public FLegendMeshVertexStreamBase
{
public:
	FLegendMeshVertexStreamNormal();
	virtual INT GetStride();
	virtual INT GetComponents(FVertexComponent* OutComponents);
};

class ENGINE_API FLegendMeshVertexStreamTexUV : public FLegendMeshVertexStreamBase
{
public:
	FLegendMeshVertexStreamTexUV();
	virtual INT GetStride();
	virtual INT GetComponents(FVertexComponent* OutComponents);
};

/*-----------------------------------------------------------------------------
	ULegendMesh.
-----------------------------------------------------------------------------*/

class ENGINE_API ULegendMesh : public UMesh
{
	DECLARE_CLASS(ULegendMesh,UMesh,CLASS_SafeReplace,Engine)

	// (0x58 on; none of it is in the file: Serialize gives the arrays only to archives that are not files, such as
	// the garbage collector's, for the objects they hold.)
	// What the mesh carries besides its entity's own geometry, for the entity itself (the first item of each
	// array) and for each blueprint attached to it ("AttachBlueprint" 0, 1...), collected when the first instance
	// makes its entity (ULegendMeshInstance::GetEntity; the collector is stock 0x103a05e0). Only Destroy empties them.
	struct FStaticMeshAttachment	// (0x38 bytes; filled by stock 0x103a0400 from the "AttachStaticMesh..." values)
	{
		UStaticMesh*	StaticMesh;			// 0x00
		INT				NodeIndex;			// 0x04: the node it is at ("AttachStaticMeshNode")
		INT				DefNodeIndex;		// 0x08: the index of the model's node of that name
		FVector			Offset;				// 0x0c: "AttachStaticMeshOffsetX/Y/Z"
		FRotator		Rotation;			// 0x18: "AttachStaticMeshOffsetPitch/Yaw/Roll", from degrees
		FLOAT			Scale;				// 0x24: "OriginScale" times "AttachStaticMeshScale"
		INT				bUseDelta;			// 0x28: "AttachStaticMeshUseDelta"
		TArray<UMaterial*>	Skins;			// 0x2c: what ULegendMeshInstance::Render swaps with the actor's Skins to draw it (unless the instance has its own)
		// (Stock 0x103aa600 inline: the objects only. UStaticMesh is not declared yet here.)
		friend FArchive& operator<<( FArchive& Ar, FStaticMeshAttachment& A )
		{
			return Ar << *(UObject**)&A.StaticMesh << A.Skins;
		}
	};
	struct FParticleAttachment		// (0x28 bytes; "AttachParticle...")
	{
		UObject*	Template;			// 0x00: the particle generator the instance's own one is made after
		FName		Name;				// 0x04: "AttachParticleName"
		INT			NodeIndex;			// 0x08: "AttachParticleNode"
		FVector		Offset;				// 0x0c
		FRotator	Rotation;			// 0x18
		INT			bTriggerUpdateOnly;	// 0x24: "AttachParticleTriggerUpdateOnly"
		// (Stock 0x1039e2e0 inline.)
		friend FArchive& operator<<( FArchive& Ar, FParticleAttachment& A )
		{
			return Ar << A.Template << A.Name;
		}
	};
	// The index buffers of an entity's levels of detail, by the entity's values (the entities of one blueprint share
	// them), made from the level's primitives when ULegendMeshInstance::Render first draws the level.
	struct FIndexCache	// (0x10 bytes; stock 0x103a03e0 constructs one)
	{
		GLM::IEntProps*			Props;			// 0x00: REntEntity::EntityGetProps of the entity
		TArray<FRawIndexBuffer>	IndexBuffers;	// 0x04: by the level's index
		FIndexCache()
		:	Props(NULL)
		{}
		// (Stock 0x103aa2d0 inline: the buffers only, 0x103a00c0.)
		friend FArchive& operator<<( FArchive& Ar, FIndexCache& C )
		{
			return Ar << C.IndexBuffers;
		}
	};
	GLM::IEntFactory*						Factory;				// 0x58: the maker of entities inside the mesh's blueprint
	TArray<FIndexCache>						IndexCaches;			// 0x5c: filled by ULegendMeshInstance::Render (serialized by stock 0x103aa2d0)
	TArray< TArray<FStaticMeshAttachment> >	StaticMeshAttachments;	// 0x68 (0x103abea0; read by Render and AActor::execMeshGet/SetStaticMeshAttachmentOffset)
	TArray< TArray<FParticleAttachment> >	ParticleAttachments;	// 0x74 (0x103a1c90; read by Render, AActor::execMeshGetAttachments and AActor::RequiresSorting)
	TArray< TArray<UMaterial*> >			Materials;				// 0x80: the materials the "Material" values name (0x103aa420; nothing in the stock Engine.dll reads them)
	DWORD			NodeWeapon;			// 0x8c: the index of the node the mesh holds its weapon at (AActor::execMeshGetNodeWeapon and U2.dll's weapon read it)

	// Constructor.
	ULegendMesh();

	// UObject interface.
	void Serialize( FArchive& Ar );
	void Destroy();

	// UPrimitive interface.
	FBox GetRenderBoundingBox( const AActor* Owner );
	FSphere GetRenderBoundingSphere( const AActor* Owner );

	// UMesh interface.
	UClass* MeshGetInstanceClass();

	// The Golem library and its workspace, for all meshes.
	static INT StaticInit();
	static INT StaticShutdown( INT bWorkspaceOnly );
	static INT StaticLoadPackages( const TCHAR* Prefix, INT bQuiet );
	static INT StaticBuildPackages( const TCHAR* RetailUnknownName, INT RetailUnknown );
	static INT StaticNoAutoLoadPackages;
	static GLM::RGemWorkspaceFolder* StaticWorkspace;
};

/*-----------------------------------------------------------------------------
	ULegendMeshInstance.
-----------------------------------------------------------------------------*/

class ENGINE_API ULegendMeshInstance : public UMeshInstance
{
	DECLARE_CLASS(ULegendMeshInstance,UMeshInstance,CLASS_Transient,Engine)

	// The animation state of one channel (0x38 bytes: stock constructor 0x1039a240, serializer 0x1039a280).
	// Channels that stand for the actor's own animation variables (bActorChannel) are read from the actor before
	// every use and written back after every change (stock 0x1039a450, 0x1039a490).
	class CLegendMeshTicker
	{
	public:
		FName	AnimSequence;				// 0x00
		FLOAT	AnimRate;					// 0x04
		FLOAT	AnimFrame;					// 0x08
		FLOAT	AnimBlend;					// 0x0c
		UBOOL	bAnimLoop;					// 0x10
		UBOOL	bAnimNotify;				// 0x14: the sequence has notifications
		FName	DeprecatedAnimSequence;		// 0x18
		FLOAT	DeprecatedAnimRate;			// 0x1c
		FLOAT	DeprecatedAnimFrame;		// 0x20
		FLOAT	DeprecatedAnimBlend;		// 0x24
		UBOOL	DeprecatedbAnimLoop;		// 0x28: the loop flag of the sequence being blended out (Play sets it, Tick reads it)
		FLOAT	AnimTweenTime;				// 0x2c: the blend time the current sequence was started with (Play: Max(TweenTime,0))
		UBOOL	bActorChannel;				// 0x30
		UBOOL	bEnabled;					// 0x34: AgentEnableChannel
		CLegendMeshTicker()
		{
			appMemzero( this, sizeof(*this) );
		}
		void FromActor( AActor* Actor );
		void ToActor( AActor* Actor );
		// (UnLegendMeshAnim.cpp; stock 0x103aa7f0, 0x1039e8d0, 0x1039c640.)
		UBOOL Play( ULegendMeshInstance* Instance, FName Sequence, INT Channel, FLOAT Rate, FLOAT RetailUnused, FLOAT TweenTime, UBOOL bLoop, UBOOL bForce );
		bool Tick( FLOAT DeltaSeconds, INT Channel, GLM::REntEntity* InEntity, GLM::IEntScriptProcess* Process );
		void Notify( INT NotifyIndex, AActor* Actor, GLM::REntEntity* InEntity, HMeshAnim Anim, ULegendMeshInstance* Instance, GLM::IEntScriptProcess* Process, INT Channel );
		friend FArchive& operator<<( FArchive& Ar, CLegendMeshTicker& T );
	};
	// An actor or a point the character keeps track of, by name (0x20 bytes). The actor is checked against the
	// index, name and class it had when it was given, since it may be gone (stock 0x1039a650, 0x1039a6c0).
	struct FSatellite
	{
		FName	Name;			// 0x00
		AActor*	Actor;			// 0x04
		FVector	Location;		// 0x08
		INT		ActorIndex;		// 0x14
		FName	ActorName;		// 0x18
		UClass*	ActorClass;		// 0x1c
		void SetActor( AActor* InActor );
		UBOOL ActorIsValid();
		// (Stock 0x1039b530.)
		friend FArchive& operator<<( FArchive& Ar, FSatellite& S )
		{
			return Ar << S.Name << S.Actor << S.Location << S.ActorIndex << S.ActorName << S.ActorClass;
		}
	};
	// The cache of evaluated vertices all instances share: a ring of vertices ([Engine.LegendMesh] GameVertexCacheCount)
	// of the dynamic streams RefreshVertexCache fills. Each entity's part of it is an item (in the entity's property
	// "VertexCacheItem"); the items are kept in a list by their place in the ring, and an item that a new one
	// overlaps is let go. (UnLegendMeshRender.cpp.)
	class CVertexCacheItem	// (0x14 bytes)
	{
	public:
		CVertexCacheItem*	Prev;		// 0x00
		CVertexCacheItem*	Next;		// 0x04
		DWORD				Offset;		// 0x08: the first vertex in the ring
		DWORD				Count;		// 0x0c: vertices (0: none held)
		DWORD				Tag;		// 0x10: GTicks when it was last allocated (-1: none)
		CVertexCacheItem()
		:	Offset(0), Count(0), Tag((DWORD)-1)
		{
			Prev = Next = this;
		}
		~CVertexCacheItem()
		{
			Unlink();
		}
		void Unlink()
		{
			Prev->Next = Next;
			Next->Prev = Prev;
			Prev = Next = this;
		}
		void Reset();				// stock 0x1039b5a0
		UBOOL ItemIsValid() { return Count!=0; }
	};
	class CVertexCache : public CVertexCacheItem	// (0x1c bytes: the list's head, the ring's size and the next free vertex)
	{
	public:
		DWORD	Capacity;	// 0x14 (0 until the first Render)
		DWORD	Cursor;		// 0x18
		CVertexCache( DWORD InCapacity=0 );	// stock 0x1039e440
		UBOOL Flush();						// stock 0x1039c330
		UBOOL IntegrityCheck();				// stock 0x1039c380
		UBOOL Allocate( CVertexCacheItem* Item, DWORD InCount, DWORD InTag, UBOOL bReset, UBOOL* bOutThrashed );	// stock 0x1039e7a0
	};

	ULegendMesh*			OurMesh;			// 0x54
	AActor*					OurActor;			// 0x58
	GLM::REntEntity*		Entity;				// 0x5c: made by GetEntity when first asked for
	TArray<FSatellite>		Satellites;			// 0x60: SetSatellite adds them (serialized by stock 0x1039fe00)
	INT						PointSkip;			// 0x6c: frames to go before RefreshVertexCache evaluates the points again
	INT						NormalSkip;			// 0x70: the same for the normals
	SQWORD					RefreshTicks;		// 0x74: GTicks when RefreshScriptProcesses(7) last ran (it runs once a tick); -1: refresh at the next call
	INT						AttachmentDrawn;	// 0x7c: while Render draws an attached entity with this instance, its index + 1
	INT						NotifyChannel;		// 0x80: the channel whose notification is being called (written by stock 0x1039c640; nothing in the stock Engine.dll reads it)
	INT						AnimEndChannel;		// 0x84: the channel whose animation just ended (written by stock 0x1039e8d0; nothing reads it)
	INT						StatusFlags;		// 0x88: SetStatus/GetStatus (1 while UpdateAnimation runs; 2: delete the instance after it)
	INT						RagdollCount;		// 0x8c: how many ragdolls the entity runs (counted by the Karma callback, stock 0x1039eea0; UpdateAnimation refreshes every tick while any)
	GLM::IFileReadWrite*	SavedState;			// 0x90: the entity's state SerializeState loaded, a memory file GetEntity gives the entity and closes; Destroy closes it if still there
	TArray<CLegendMeshTicker> Tickers;			// 0x94: one for each channel, made by GetTicker (serialized by stock 0x1039ff60)
	TArray<UObject*>		ResolvedTextures;	// 0xa0: the textures ResolveTexture found, by name
	TArray< TArray<AActor*> >	ParticleActors;	// 0xac: this instance's particle generators, as the mesh's ParticleAttachments (spawned by GetEntity; 0x103aa180)
	TArray< TArray< TArray<UMaterial*> > > StaticMeshStates;	// 0xb8: for each of the mesh's StaticMeshAttachments the skins this instance draws it with; empty: the attachment's (GetEntity sizes it; Render; stock 0x103ab9f0)
	INT						RetailUnknownc4;	// (0xc4 and 0xc8: nothing in the stock Engine.dll uses them but the constructor and operator=)
	FCoords					RetailUnknownc8;	// 0xc8

	// Constructor.
	ULegendMeshInstance();

	// UObject interface.
	void Destroy();
	void Serialize( FArchive& Ar );

	// UPrimitive interface.
	UBOOL PointCheck(FCheckResult& Result, AActor* Owner, FVector Location, FVector Extent, DWORD ExtraNodeFlags);
	UBOOL LineCheck(FCheckResult& Result, AActor* Owner, FVector End, FVector Start, FVector Extent, DWORD ExtraNodeFlags, DWORD TraceFlags);
	FBox GetRenderBoundingBox( const AActor* Owner );
	FSphere GetRenderBoundingSphere( const AActor* Owner );

	// UMeshInstance interface (slots 36 to 115 of the stock table).
	AActor* GetActor();
	void SetActor(AActor* InActor);
	UMesh* GetMesh();
	void SetMesh(UMesh* InMesh);
	void SetStatus(INT Flags);
	INT GetStatus();
	DWORD SerializeState( FArchive& Ar );
	UBOOL UpdateAnimation(FLOAT DeltaSeconds);
	UBOOL PlayAnim(INT Channel,FName SequenceName, FLOAT InRate, FLOAT InTweenTime, UBOOL InLooping);
	INT GetAnimCount();
	HMeshAnim GetAnimIndexed(INT InIndex);
	HMeshAnim GetAnimNamed(FName InName);
	FName AnimGetName(HMeshAnim InAnim);
	FName AnimGetGroup(HMeshAnim InAnim);
	UBOOL AnimIsInGroup(HMeshAnim InAnim, FName Group);
	FLOAT AnimGetFrameCount(HMeshAnim InAnim);
	FLOAT AnimGetRate(HMeshAnim InAnim);
	INT AnimGetNotifyCount(HMeshAnim InAnim);
	FLOAT AnimGetNotifyTime(HMeshAnim InAnim, INT InNotifyIndex);
	const TCHAR* AnimGetNotifyText(HMeshAnim InAnim, INT InNotifyIndex);
	FName AnimGetNotifyFunction(HMeshAnim InAnim, INT InNotifyIndex);
	UBOOL IsAnimating(INT Channel=0);
	UBOOL StopAnimating();
	FName AnimGetBaseName(HMeshAnim InAnim);
	FName AnimGetSlotName(HMeshAnim InAnim);
	FName AnimGetVersionName(HMeshAnim InAnim);
	FName AnimGetExtInfoName(HMeshAnim InAnim, DWORD InIndex);
	UBOOL IsAnimTweening(INT Channel=0);
	UBOOL IsAnimLooping(INT Channel=0);
	UBOOL IsAnimPastLastFrame(INT Channel=0);
	UBOOL AnimStopLooping(INT Channel=0);
	FName GetActiveAnimSequence(INT Channel=0);
	FLOAT GetActiveAnimRate(INT Channel=0);
	FLOAT GetActiveAnimFrame(INT Channel=0);
	FLOAT GetActiveAnimBlend(INT Channel=0);
	FName GetDeprecatedAnimSequence(INT Channel=0);
	FLOAT GetDeprecatedAnimRate(INT Channel=0);
	FLOAT GetDeprecatedAnimFrame(INT Channel=0);
	FLOAT GetDeprecatedAnimBlend(INT Channel=0);
	UBOOL AnimForcePose( FName SeqName, FLOAT AnimFrame, INT Channel=0 );
	INT GetNodeCount(INT Unknown);
	HMeshNode GetNodeIndexed(INT InIndex, INT Unknown);
	HMeshNode GetNodeNamed(const TCHAR* InName, INT Unknown);
	INT NodeGetIndex(HMeshNode InNode);
	FVector NodeGetTranslation(HMeshNode InNode, EMeshNodeRelType InRelType);
	void NodeSetTranslation(HMeshNode InNode, const FVector& InTranslation, EMeshNodeRelType InRelType);
	FRotator NodeGetRotation(HMeshNode InNode, EMeshNodeRelType InRelType);
	void NodeSetRotation(HMeshNode InNode, const FRotator& InRotation, EMeshNodeRelType InRelType);
	FVector NodeGetScale(HMeshNode InNode, EMeshNodeRelType InRelType);
	void NodeSetScale(HMeshNode InNode, const FVector& InScale, EMeshNodeRelType InRelType);
	AActor* GetSatelliteActor(FName InName);
	FVector GetSatelliteLocation(FName InName);
	UBOOL SetSatellite(FName InName, AActor* InActor, const FVector& InLocation);
	UBOOL AgentEnableChannel(DWORD InChannel, UBOOL bEnable);
	UBOOL AgentSetInputCurValue(FName InInput, FName InValue);
	FName AgentGetInputCurValue(FName InInput);
	UBOOL AgentSetInputLock(FName InInput, UBOOL bLock);
	FLOAT AgentCallAction(FName InAction);
	FLOAT AgentImmediateAction(const TCHAR* InAction);
	UBOOL AgentResetChannel(DWORD InChannel);
	DWORD AgentGetChannelBoundLevel(DWORD InChannel);
	FLOAT AgentGetChannelBoundTime(DWORD InChannel);
	FName AgentGetChannelBoundAction(DWORD InChannel);
	FName AgentGetChannelScriptName(DWORD InChannel);
	DWORD AgentGetChannelCount();
	FName AgentGetChannelName(DWORD InChannel);
	DWORD AgentGetInputCount();
	FName AgentGetInputName(DWORD InInput);
	DWORD AgentGetInputValueCount(DWORD InInput);
	FName AgentGetInputValueName(DWORD InInput, DWORD InValue);
	DWORD AgentGetActionCount();
	FName AgentGetActionName(DWORD InAction);
	FBox GetCollisionBoundingBox(const AActor* Owner);
	UMaterial* GetTexture( INT Count, AActor* Owner );
	void GetFrame(AActor* Owner, FLevelSceneNode* SceneNode, FVector* ResultVerts, INT Size, INT& LODRequest, DWORD TaskFlag);
	FMatrix MeshToWorld();
	void Render(FDynamicActor* Owner,FLevelSceneNode* SceneNode,TList<FDynamicLight*>* Lights,FRenderInterface* RI);
	void SetScale( FVector NewScale );
	void MeshBuildBounds();

	// ULegendMeshInstance interface (the functions the stock Engine.dll exports).
	GLM::REntEntity* GetEntity( INT bNoCreate=0 );	// (nearly every caller passes 0)
	void SetEntity( GLM::REntEntity* InEntity, INT bKeepOld );
	void RefreshScriptProcesses( DWORD RetailUnknown );
	INT RefreshVertexCache( AActor* Owner, FLevelSceneNode* SceneNode, FRenderInterface* RI, INT SkipFrames, INT& bOutThrashed );
	UTexture* ResolveTexture( const TCHAR* Name );
	void SetAnimFromNet( FAnimRep& Rep, INT Channel );
	static CVertexCache StaticVertexCache;
protected:
	CLegendMeshTicker* GetTicker( DWORD RetailUnknown, INT RetailUnknown2 );
};

/*-----------------------------------------------------------------------------
	Engine's own helpers of the Golem glue shared by its source files
	(not exported by the stock DLL).
-----------------------------------------------------------------------------*/

// Where a node is, as Unreal has it (relative to the world, the actor or the node's own frame). (Stock 0x1039b710;
// UnLegendMeshAnim.cpp.)
UBOOL LegendNodeTransform( AActor* Actor, GLM::REntEntity* Ent, GLM::REntNode* Node, INT RelType, FVector& OutTranslation, FRotator& OutRotation, FVector& OutScale );
// The parts of ULegendMeshInstance::GetEntity in UnLegendMeshAnim.cpp: the attachment collector (stock 0x103a05e0), the
// ragdoll's properties and the reload of a saved state.
void LegendCollectAttachments( GLM::RGemBlueprintBase* Blueprint, GLM::REntEntity* Ent, TArray<ULegendMesh::FStaticMeshAttachment>* StaticMeshes, TArray<ULegendMesh::FParticleAttachment>* Particles, TArray<UMaterial*>* Skins );
void LegendGiveKarmaProps( ULegendMeshInstance* Instance );
void LegendLoadSavedState( ULegendMeshInstance* Instance );
// Exec variables (stock 0x10641310, 0x10641314, 0x10641330).
extern UBOOL	bMeshTickAll;
extern INT		GolemStatMode;
extern FLOAT	GolemKarmaFootAdjust;

#endif

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
