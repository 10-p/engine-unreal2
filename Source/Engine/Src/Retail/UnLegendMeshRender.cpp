/*=============================================================================
	UnLegendMeshRender.cpp: the rendering half of the Golem mesh of the
	retail Unreal II (U2_RETAIL; see UnLegendMesh.h and UnLegendMesh.cpp),
	from the stock Engine.dll.

	STATE (the running notes are in <work>/analysis/engine-work/gr/STATE.md).
	Written from the stock code: the exec variables of the Golem renderer and
	GolemShowSatellite; the vertex cache, Engine's property "VertexCacheItem"
	and RefreshVertexCache; the textures (GetTexture, ResolveTexture); the
	mesh's render bounds; the empty stream data functions of the Golem
	vertex streams; ULegendMeshInstance::Render (all of it; the particle
	attachments' notes are in <work>/analysis/engine-work/gp/STATE.md);
	ULegendMesh::StaticBuildPackages (the editor's).
=============================================================================*/

#include "EnginePrivate.h"
#include "FLineManager.h"

#if U2_RETAIL

/*-----------------------------------------------------------------------------
	What the rendering half shares with the rest of the Golem glue.
-----------------------------------------------------------------------------*/

// [Engine.LegendMesh] of the configuration (UnLegendMesh.cpp, ULegendMesh::StaticInit).
extern INT		GLegendVertexCacheCount;
extern UBOOL	GLegendShowVertexCacheThrashing;
// The exec variable of the Golem statistics (UnLegendMeshAnim.cpp).
extern INT		GolemStatMode;
// The material an entity's "MaterialInfo" has at an index (UnLegendMesh.cpp).
UMaterial* LegendMaterialInfoGet( GLM::REntEntity* InEntity, DWORD Index );

/*-----------------------------------------------------------------------------
	Exec variables of the Golem renderer (stock 0x105c92c4..0x105c92dc,
	0x10641318, 0x1064131c; each registered as EXECVAR does it).
-----------------------------------------------------------------------------*/

EXECVAR( UBOOL, bMeshPoseHack, 1 );			// an actor's AnimSequence is posed when its AnimRate is 0 (RefreshVertexCache)
EXECVAR( UBOOL, bGolemRender, 1 );			// Golem meshes are drawn at all
EXECVAR( INT, GolemMinPointSkip, 0 );		// frames the points of a mesh keep before they are evaluated again
EXECVAR( INT, GolemMaxPointSkip, 0 );
EXECVAR( INT, GolemMinNormalSkip, 1 );		// the same for the normals
EXECVAR( INT, GolemMaxNormalSkip, 1 );
EXECVAR( INT, GolemSkipLodRange, 4 );		// frames skipped at the lowest detail
EXECVAR( FLOAT, GolemLightAttenuation, 1.f );
EXECVAR( FLOAT, GolemLodAdjust, 4.f );

/*-----------------------------------------------------------------------------
	GolemShowSatellite: draws where the satellite of that name is for each
	Golem mesh drawn.
-----------------------------------------------------------------------------*/

// (Stock 0x10641eec.)
static FName GolemShowSatelliteName( NAME_None );

// (Stock 0x1039ad60.)
EXECFUNC(GolemShowSatellite)
{
	if( inArgCount < 2 )
	{
		GExecDisp->Printf( TEXT("Syntax: GolemShowSatellite (SatelliteName | OFF)") );
		return;
	}
	GolemShowSatelliteName = FName( inArgs[1], FNAME_Find );
	if( appStricmp( *GolemShowSatelliteName, TEXT("OFF") )==0 )
		GolemShowSatelliteName = NAME_None;
}

//
// A cylinder at the satellite and an arrow to it from the actor (its eyes for a pawn), in a colour of the actor's
// own. (Stock 0x1039e010, called by Render with the instance in ecx.)
//
static void LegendShowSatellite( ULegendMeshInstance* Instance, FName Name )
{
	guard(ULegendMeshInstance::ShowSatellite);
	if( !Instance )
		return;
	AActor* Actor = Instance->GetActor();
	if( !Actor )
		return;
	FVector Location = Instance->GetSatelliteLocation( Name );
	if( Location.IsNearlyZero() )
		return;
	FVector Start = Actor->Location;
	if( Actor->IsA(APawn::StaticClass()) )
		Start.Z += ((APawn*)Actor)->EyeHeight;
	static INT LineList = -1;	// (stock 0x105c9320)
	if( LineList==-1 )
		LineList = FLineManager::GetInstance()->AllocateLineList( 1, 0, 1 );

	// The hue from the actor's index, as a colour of full value and saturation.
	FLOAT Hue = (FLOAT)(BYTE)((Actor->GetIndex() & 0xf) << 4) * (1.f/255.f) * 6.f;
	INT Sector = (INT)Hue;
	FLOAT Fraction = Hue - Sector;
	if( !(Sector & 1) )
		Fraction = 1.f - Fraction;
	FLOAT Other = 1.f - Fraction;
	FPlane Color( 0.f, 0.f, 0.f, 0.f );
	switch( Sector )
	{
	case 0:
	case 6:	Color.X = 1.f;		Color.Y = Other;	Color.Z = 0.f;		break;
	case 1:	Color.X = Other;	Color.Y = 1.f;		Color.Z = 0.f;		break;
	case 2:	Color.X = 0.f;		Color.Y = 1.f;		Color.Z = Other;	break;
	case 3:	Color.X = 0.f;		Color.Y = Other;	Color.Z = 1.f;		break;
	case 4:	Color.X = Other;	Color.Y = 0.f;		Color.Z = 1.f;		break;
	case 5:	Color.X = 1.f;		Color.Y = 0.f;		Color.Z = Other;	break;
	}
	FLineManager::GetInstance()->AddCylinder( LineList, Location, 8.f, 8.f, Color, 8, 1 );
	FPlane ArrowColor( 1.f, 0.f, 0.f, 0.f );
	FLineManager::GetInstance()->AddArrow( LineList, Start, Location, Color, ArrowColor, 0.f, 2.f, 8.f );
	unguard;
}

/*-----------------------------------------------------------------------------
	Vertex streams.
-----------------------------------------------------------------------------*/

// The data of these streams is never asked for: they are only locked as dynamic streams (RefreshVertexCache).
// (Stock 0x10359c70, 0x10359ca0: empty, shared with other empty functions.)
void FLegendMeshVertexStreamBase::GetStreamData(void* Dest)
{}
void FLegendMeshVertexStreamBase::GetRawStreamData(void** Dest, INT FirstVertex)
{}

/*-----------------------------------------------------------------------------
	ULegendMesh: render bounds.
-----------------------------------------------------------------------------*/

//
// The actor's collision cylinder, a unit larger, times its RenderBoundFactor, about its PrePivot; a box moved by
// the PrePivot is made taller by twice its height. (Stock 0x1039c880.)
//
FBox ULegendMesh::GetRenderBoundingBox( const AActor* Owner )
{
	guard(ULegendMesh::GetRenderBoundingBox);
	if( !Owner )
		return BoundingBox;
	FLOAT Radius = (Owner->CollisionRadius + 1.f) * Owner->RenderBoundFactor;
	FLOAT Height = (Owner->CollisionHeight + 1.f) * Owner->RenderBoundFactor;
	if( Owner->PrePivot.Z==0.f )
		return FBox( FVector(-Radius,-Radius,-Height), FVector(Radius,Radius,Height) );
	FBox Box( FVector(-Radius,-Radius,-Height) + Owner->PrePivot, FVector(Radius,Radius,Height) + Owner->PrePivot );
	Box.Min.Z -= 2.f * Abs(Owner->PrePivot.Z);
	Box.Max.Z += 2.f * Abs(Owner->PrePivot.Z);
	return Box;
	unguard;
}

// (Stock 0x1039ca30.)
FSphere ULegendMesh::GetRenderBoundingSphere( const AActor* Owner )
{
	guard(ULegendMesh::GetRenderBoundingSphere);
	if( !Owner )
		return BoundingSphere;
	FLOAT Radius = Owner->CollisionRadius * Owner->RenderBoundFactor;
	FLOAT Height = Owner->CollisionHeight * Owner->RenderBoundFactor;
	return FSphere( FVector(0,0,0), appSqrt(Radius*Radius + Height*Height) );
	unguard;
}

/*-----------------------------------------------------------------------------
	The vertex cache.
-----------------------------------------------------------------------------*/

// (Stock 0x1039b5a0.)
void ULegendMeshInstance::CVertexCacheItem::Reset()
{
	Offset = 0;
	Count = 0;
	Tag = (DWORD)-1;
	Unlink();
}

// (Stock 0x1039e440.)
ULegendMeshInstance::CVertexCache::CVertexCache( DWORD InCapacity )
{
	Flush();
	Capacity = InCapacity;
}

//
// Lets go of every item. (Stock 0x1039c330.)
//
UBOOL ULegendMeshInstance::CVertexCache::Flush()
{
	for( CVertexCacheItem* Item=Next; Item!=this; )
	{
		CVertexCacheItem* NextItem = Item->Next;
		Item->Reset();
		Item = NextItem;
	}
	Cursor = 0;
	return 1;
}

//
// The items are in order of their place in the ring and none overlaps the one before it. (Stock 0x1039c380.)
//
UBOOL ULegendMeshInstance::CVertexCache::IntegrityCheck()
{
	DWORD End = 0;
	for( CVertexCacheItem* Item=Next; Item!=this; Item=Item->Next )
	{
		if( !Item->Count || Item->Offset<End )
			return 0;
		End = Item->Offset + Item->Count;
	}
	return 1;
}

//
// Gives an item that holds nothing InCount vertices at the cursor (from the ring's start when they do not fit
// before its end), letting go of the items it overlaps; *bOutThrashed is set when one of them was allocated with
// the same tag (in the same tick). An item that holds vertices keeps them. (Stock 0x1039e7a0.)
//
UBOOL ULegendMeshInstance::CVertexCache::Allocate( CVertexCacheItem* Item, DWORD InCount, DWORD InTag, UBOOL bReset, UBOOL* bOutThrashed )
{
	if( !Item || !InCount || Capacity<InCount )
		return 0;
	if( bReset )
		Item->Reset();
	if( bOutThrashed )
		*bOutThrashed = 0;
	if( !Item->Count )
	{
		if( Capacity < Cursor+InCount )
			Cursor = 0;
		DWORD Start = Cursor;
		CVertexCacheItem* Before = this;
		for( CVertexCacheItem* Other=Next; Other!=this; )
		{
			CVertexCacheItem* NextOther = Other->Next;
			if( Start <= Other->Count - 1 + Other->Offset )
			{
				if( Start - 1 + InCount < Other->Offset )
					break;
				if( Other->Tag==InTag && bOutThrashed )
					*bOutThrashed = 1;
				Other->Reset();
			}
			else
				Before = Other;
			Other = NextOther;
		}
		// Into the list after the last item before it.
		Item->Unlink();
		Item->Prev = Before;
		Item->Next = Before->Next;
		Before->Next->Prev = Item;
		Before->Next = Item;
		Item->Offset = Cursor;
		Item->Count = InCount;
		Item->Tag = InTag;
		Cursor += InCount;
		if( Capacity <= Cursor )
			Cursor = 0;
	}
	return 1;
}

//
// Engine's property of an entity, "VertexCacheItem": its part of the vertex cache and the evaluation state the
// library keeps from one evaluation of the entity to the next (stock class "RVertexCacheProp": constructor
// 0x1039b5d0, class 0x1039e6f0, maker 0x1039e660, table 0x10525314).
//
class RVertexCacheProp : public GLM::REntPropertyObject, public ULegendMeshInstance::CVertexCacheItem
{
public:
	DWORD	EvalState;	// 0x28: GLM::CEntVertexEval::mUnknown[1] after the last evaluation
	RVertexCacheProp()
	:	EvalState(0)
	{}
	// (Stock 0x1039e740: the item leaves the cache's list.)
	~RVertexCacheProp()
	{}
	static void* operator new( size_t Size )	// (stock 0x1039a3e0)
	{
		void* Result = GLM::MEM_GetAlloc()->MemAlloc( Size );
		appMemzero( Result, Size );
		return Result;
	}
	static void operator delete( void* Ptr )
	{
		GLM::MEM_GetAlloc()->MemFree( Ptr );
	}
	static GLM::RObject* StaticNew()
	{
		return new RVertexCacheProp;
	}
	static GLM::RClass* StaticGetClass()
	{
		static GLM::RClass* Class = NULL;	// (stock 0x1064143c)
		if( !Class )
		{
			Class = GLM::RClass::StaticNew();
			Class->ClassInit( "RVertexCacheProp", GLM::REntPropertyObject::StaticGetClass(), 0, StaticNew );
			Class->AddInterface( GLM::REntPropertyObject::StaticGetClass(), 0 );
		}
		return Class;
	}
	GLM::RClass* GetClass()	// (stock 0x103a0470)
	{
		return StaticGetClass();
	}
	// (Stock 0x103a03c0.)
	static RVertexCacheProp* Cast( GLM::RObject* Object )
	{
		return Object ? (RVertexCacheProp*)Object->Cast( StaticGetClass() ) : NULL;
	}
};

/*-----------------------------------------------------------------------------
	RefreshVertexCache.
-----------------------------------------------------------------------------*/

// The three dynamic streams of all Golem meshes: positions, normals and texture coordinates, as many vertices as
// the cache has (stock 0x105c92e4, 0x105c92f8, 0x105c930c).
static FLegendMeshVertexStreamPosition	GLegendPositionStream;
static FLegendMeshVertexStreamNormal	GLegendNormalStream;
static FLegendMeshVertexStreamTexUV		GLegendTexUVStream;

// A growing array of the library's kind (data, count, room, item size) in the library's memory, for what an
// entity evaluates. It is never made smaller. (Stock: Add 0x1039af00 for 12-byte items, 0x1039ae50 for 8-byte.)
template<class T> struct TLegendEvalArray
{
	T*		mData;
	DWORD	mCount;
	DWORD	mMax;
	DWORD	mItemSize;
	TLegendEvalArray()
	:	mData(NULL), mCount(0), mMax(0), mItemSize(sizeof(T))
	{}
	~TLegendEvalArray()
	{
		if( mData )
			GLM::MEM_GetAlloc()->MemFree( mData );
	}
	DWORD Add( DWORD Count )
	{
		DWORD Index = mCount;
		mCount += Count;
		if( mMax < mCount )
		{
			mMax = (mCount>>2) + 0x20 + mCount;
			mItemSize = sizeof(T);
			if( !mData )
				mData = (T*)GLM::MEM_GetAlloc()->MemAlloc( mItemSize*mMax );
			else
				mData = (T*)GLM::MEM_GetAlloc()->MemRealloc( mData, mItemSize*mMax );
		}
		return Index;
	}
};
struct FLegendEvalUV
{
	FLOAT U, V;
};

//
// Evaluates the entity's vertices into its part of the vertex cache, in Unreal's axes, and leaves the cache's
// streams set for drawing. Points and normals that are still in the cache are evaluated again only every few
// frames (SkipFrames, from the level of detail, within GolemMin/MaxPointSkip and GolemMin/MaxNormalSkip); the
// texture coordinates only when the vertices are new in the cache. Returns the first vertex of the entity's part;
// bOutThrashed is set when the cache let go of an entity drawn in the same tick. (Stock 0x103a3f10.)
//
INT ULegendMeshInstance::RefreshVertexCache( AActor* Owner, FLevelSceneNode* SceneNode, FRenderInterface* RI, INT SkipFrames, INT& bOutThrashed )
{
	guard(ULegendMeshInstance::RefreshVertexCache);
	bOutThrashed = 0;
	GLM::REntEntity* Ent = GetEntity( 0 );
	if( !Ent || !Ent->EntityGetModel() )
		return 0;
	GLM::IEntModelLevel* Level = Ent->EntityGetModel()->ModelGetLevel( 0 );
	if( !Level )
		return 0;
	DWORD NumVerts = Level->LevelGetVertexCount();

	// An actor that is not animating shows its AnimSequence: the sequence is played and updated once if the
	// entity's channel 0 does not run it already, keeping the actor's frame.
	if( bMeshPoseHack && Owner->AnimSequence!=NAME_None && Owner->AnimRate==0.f )
	{
		GLM::IEntScriptProcess* Process = Ent->EntityGetChannelProcess( 0, false );
		if( !Process || appStricmp( *Owner->AnimSequence, appFromAnsi(Process->ProcessGetScript()->AnimGetName()) )!=0 )
		{
			if( GetAnimNamed( Owner->AnimSequence ) )
			{
				FLOAT SavedFrame = Owner->AnimFrame;
				PlayAnim( 0, Owner->AnimSequence, 0.f, 0.f, 0 );
				UpdateAnimation( 0.01f );
				Owner->AnimFrame = SavedFrame;
				RefreshTicks = -1;
			}
		}
	}
	RefreshScriptProcesses( 7 );

	UBOOL bPoints = 1, bNormals = 1, bUVs = 1;

	// The entity's part of the cache.
	RVertexCacheProp* VertexCacheItem = NULL;
	GLM::IEntProperty* Property = Ent->EntityGetProperty( "VertexCacheItem" );
	if( Property )
		VertexCacheItem = RVertexCacheProp::Cast( Property->PropertyGetObject() );
	if( !VertexCacheItem )
	{
		VertexCacheItem = new RVertexCacheProp;
		Ent->EntitySetProperty( "VertexCacheItem", VertexCacheItem, 0 );
	}
	UBOOL bCached = VertexCacheItem->ItemIsValid();
	UBOOL bThrashed = 0;
	if( !bCached )
	{
		StaticVertexCache.Allocate( VertexCacheItem, NumVerts, (DWORD)GTicks, 0, &bThrashed );
		check(VertexCacheItem->ItemIsValid());
		check(StaticVertexCache.IntegrityCheck());
	}
	DWORD& CacheOffset = VertexCacheItem->Offset;

	// The streams, locked at the entity's part.
	GLegendPositionStream.Count = GLegendVertexCacheCount;
	GLegendNormalStream.Count = GLegendVertexCacheCount;
	GLegendTexUVStream.Count = GLegendVertexCacheCount;
	TArray<FVertexStream*> Streams;
	TArray<BYTE*> StreamData;
	Streams.AddItem( &GLegendPositionStream );
	Streams.AddItem( &GLegendNormalStream );
	Streams.AddItem( &GLegendTexUVStream );
	RI->SetVertexShaderEx( VS_FixedFunction, &Streams );
	UBOOL bDiscarded = 0;
	INT BaseVertexIndex = RI->LockDynamicStreamEx( &Streams, CacheOffset, NumVerts, &StreamData, &bDiscarded, bThrashed==0 );
	if( bDiscarded )
	{
		// The device made its buffers again: everything is evaluated anew from the ring's start.
		bCached = 0;
		StaticVertexCache.Flush();
		StaticVertexCache.Allocate( VertexCacheItem, NumVerts, (DWORD)GTicks, 0, &bThrashed );
		check(VertexCacheItem->ItemIsValid());
		check(StaticVertexCache.IntegrityCheck());
		check(CacheOffset==0);
		check(BaseVertexIndex==0);
	}
	FVector*		OutPoints	= (FVector*)StreamData(0);
	FVector*		OutNormals	= (FVector*)StreamData(1);
	FLegendEvalUV*	OutUVs		= (FLegendEvalUV*)StreamData(2);

	// What needs evaluating.
	if( GIsEditor )
		bCached = 0;
	else if( bCached )
	{
		bUVs = 0;
		if( !AttachmentDrawn )
		{
			PointSkip = PointSkip ? PointSkip-1 : Clamp( SkipFrames, GolemMinPointSkip, GolemMaxPointSkip );
			NormalSkip = NormalSkip ? NormalSkip-1 : Clamp( SkipFrames, GolemMinNormalSkip, GolemMaxNormalSkip );
		}
		if( PointSkip )
			bPoints = 0;
		if( NormalSkip )
			bNormals = 0;
	}

	// The entity evaluates its points, normals and texture coordinates into buffers of their own.
	DWORD PointCount = Level->LevelGetPointCount();
	DWORD NormalCount = Level->LevelGetNormalCount();
	DWORD UVCount = Ent->EntityGetTexUVCount( 0 );
	static TLegendEvalArray<GLM::VVec3>	EvalPoints;		// (stock 0x10641fa4)
	static TLegendEvalArray<GLM::VVec3>	EvalNormals;	// (stock 0x10641f94)
	static TLegendEvalArray<FLegendEvalUV>	EvalUVs;		// (stock 0x10641f84)
	if( EvalPoints.mCount < PointCount )
		EvalPoints.Add( PointCount - EvalPoints.mCount );
	if( EvalNormals.mCount < NormalCount )
		EvalNormals.Add( NormalCount - EvalNormals.mCount );
	if( EvalUVs.mCount < UVCount )
		EvalUVs.Add( UVCount - EvalUVs.mCount );
	GLM::CEntVertexEval Eval;
	Eval.mUnknown[0] |= 1;
	Eval.mUnknown[1] = bCached ? VertexCacheItem->EvalState : 0;
	if( bPoints )
	{
		Eval.mPoints.Init( GLM::ENTVEBF_Evaluate, EvalPoints.mData, NULL, 0, PointCount );
		Eval.mPoints.mUnknown = Level->LevelGetPointEvalStyle();
	}
	if( bNormals )
	{
		Eval.mNormals.Init( GLM::ENTVEBF_Evaluate, EvalNormals.mData, NULL, 0, NormalCount );
		Eval.mNormals.mUnknown = Level->LevelGetNormalEvalStyle();
	}
	if( bUVs )
		Eval.mTexUVs[0].Init( GLM::ENTVEBF_Evaluate, EvalUVs.mData, NULL, 0, UVCount );
	bool bEvaluated = Ent->EntityVertexEval( Eval );
	VertexCacheItem->EvalState = Eval.mUnknown[1];

	// Into the streams, by the model's vertices, in Unreal's axes.
	if( bEvaluated )
	{
		GLM::SEntModelVertex* Vertices = Ent->EntityGetModel()->ModelGetVertices();
		_WORD* VertexUVs = Ent->EntityGetModel()->ModelGetVertexUVs( 0 );
		if( bPoints )
			for( DWORD i=0; i<NumVerts; i++ )
			{
				GLM::VVec3& P = EvalPoints.mData[Vertices[i].mPointIndex];
				OutPoints[i] = FVector( P.z, -P.x, P.y );
			}
		if( bNormals )
			for( DWORD i=0; i<NumVerts; i++ )
			{
				GLM::VVec3& N = EvalNormals.mData[Vertices[i].mNormalIndex];
				OutNormals[i] = FVector( -N.z, N.x, -N.y );
			}
		if( bUVs )
			for( DWORD i=0; i<NumVerts; i++ )
				OutUVs[i] = EvalUVs.mData[VertexUVs[i]];
	}
	RI->UnlockDynamicStreamEx( &Streams );
	if( bThrashed )
		bOutThrashed = 1;
	return BaseVertexIndex;
	unguard;
}

/*-----------------------------------------------------------------------------
	Textures.
-----------------------------------------------------------------------------*/

// The names of textures that were not found, so that each is reported once (stock 0x10641430).
static TArray<TCHAR*> GLegendMissingTextures;

//
// The texture a Golem material names: one found before, any texture of that name, or one of that name in the
// texture package of a folder of the workspace ("Glm<folder>T.<name>"), of any texture class. (Stock 0x103a1900.)
//
UTexture* ULegendMeshInstance::ResolveTexture( const TCHAR* Name )
{
	if( !Name || !*Name )
		return NULL;
	FName TextureName( Name, FNAME_Find );
	for( INT i=0; i<ResolvedTextures.Num(); i++ )
		if( ResolvedTextures(i) && ResolvedTextures(i)->GetFName()==TextureName )
			return (UTexture*)ResolvedTextures(i);

	UObject* Texture = StaticFindObject( UTexture::StaticClass(), ANY_PACKAGE, Name, 0 );
	if( !Texture )
	{
		for( TObjectIterator<UClass> It; It && !Texture; ++It )
		{
			if( !It->IsChildOf( UTexture::StaticClass() ) )
				continue;
			for( GLM::RGemTreeItem::FTreeLink* Link=ULegendMesh::StaticWorkspace ? ULegendMesh::StaticWorkspace->mChildren.mNext : NULL; GLM_TREE_CHILD( Link, ULegendMesh::StaticWorkspace ); Link=Link->mNext )
			{
				if( Link->mOwner->Cast( GLM::RGemFolder::StaticGetClass() ) )
				{
					TCHAR Path[256];
					appSprintf( Path, TEXT("Glm%sT.%s"), appFromAnsi(Link->mOwner->GemItemGetName()), Name );
					Texture = StaticLoadObject( *It, NULL, Path, NULL, LOAD_NoWarn|LOAD_Quiet, NULL );
					if( Texture )
						break;
				}
			}
		}
		if( !Texture )
		{
			guard(MissingTexture);
			for( INT i=0; i<GLegendMissingTextures.Num(); i++ )
				if( appStrcmp( GLegendMissingTextures(i), Name )==0 )
					return NULL;
			GLog->Logf( NAME_Warning, TEXT("ULegendMeshInstance::ResolveTexture: Unable to locate texture %s"), Name );
			TCHAR* Copy = new TCHAR[appStrlen(Name)+1];
			appStrcpy( Copy, Name );
			GLegendMissingTextures.AddItem( Copy );
			unguard;
			return NULL;
		}
	}
	ResolvedTextures.AddItem( Texture );
	return (UTexture*)Texture;
}

//
// A material's texture: the low word of Count is the material, the high word its stage. The entity's own
// "MaterialInfo" first, else the stage's texture by name. (Stock 0x103ab770.)
//
static UMaterial* LegendMaterialTexture( ULegendMeshInstance* Instance, GLM::REntEntity* InEntity, INT Count )
{
	DWORD Index = Count & 0xffff;
	UMaterial* Material = LegendMaterialInfoGet( InEntity, Index );
	if( Material )
		return Material;
	GLM::REntMaterial* EntMaterial = InEntity->EntityGetMaterial( Index, false );
	GLM::IEntMaterialStage* Stage = EntMaterial ? EntMaterial->MaterialGetStage( Count >> 16 ) : NULL;
	if( Stage && !(Stage->StageGetFlags() & 1) )
	{
		const char* TextureName = Stage->StageGetTextureName();
		if( TextureName )
			return Instance->ResolveTexture( appFromAnsi(TextureName) );
	}
	return NULL;
}

//
// The actor's skin, unless an attached entity is being drawn; for material 0 the actor's first skin; else the
// entity's material. (Stock 0x103ab8a0.)
//
UMaterial* ULegendMeshInstance::GetTexture( INT Count, AActor* Owner )
{
	guard(ULegendMeshInstance::GetTexture);
	if( Owner && Owner->GetSkin(Count) && !AttachmentDrawn )
		return Owner->GetSkin( Count );
	CastChecked<ULegendMesh>( GetMesh() );
	if( !Count || !GetEntity(0) || !Entity->EntityGetMaterialCount() )
	{
		if( Owner && Owner->Skins.Num() && Owner->Skins(0) && !AttachmentDrawn )
			return Owner->Skins(0);
		if( !GetEntity(0) || !Entity->EntityGetMaterialCount() )
			return NULL;
	}
	return LegendMaterialTexture( this, Entity, Count );
	unguard;
}

/*-----------------------------------------------------------------------------
	Render.
-----------------------------------------------------------------------------*/

// The node a satellite of a character is given to the library as; Render makes one too (stock table 0x10526760:
// the library's node with Engine's destructor). The same definition as UnLegendMeshAnim.cpp's.
class FLegendSatelliteNode : public GLM::RGemBoneHierarchyNode
{
};

// Where a node is, as Unreal has it (UnLegendMeshAnim.cpp; stock 0x1039b710).
UBOOL LegendNodeTransform( AActor* Actor, GLM::REntEntity* Ent, GLM::REntNode* Node, INT RelType, FVector& OutTranslation, FRotator& OutRotation, FVector& OutScale );

// While Render draws an attached entity that has more than one frame: the entity is drawn at the origin, through a
// local-to-world transform made from the frame (stock 0x10641fb8).
static UBOOL GLegendMultipleFrames = 0;

//
// Draws the actor's entity with the vertices RefreshVertexCache leaves in the vertex cache, then each entity
// attached to it (with this instance and its entity swapped for the attached one), a pawn's weapon (its third
// person mesh at the mesh's weapon node), the mesh's static meshes and particle generators at their nodes.
// (Stock 0x103a46f0, 23079 bytes.)
//
void ULegendMeshInstance::Render(FDynamicActor* Owner,FLevelSceneNode* SceneNode,TList<FDynamicLight*>* Lights,FRenderInterface* RI)
{
	guard(ULegendMeshInstance::Render);
	if( !bGolemRender )
		return;

	// The vertex cache gets its size on the first draw.
	if( !StaticVertexCache.Capacity )
	{
		if( !GLegendVertexCacheCount )
			GError->Logf( TEXT("Vertex cache count is uninitialized") );
		DWORD CacheCount = GLegendVertexCacheCount;
		StaticVertexCache.Flush();
		StaticVertexCache.Capacity = CacheCount;
	}
	DWORD Cycles = 0;
	if( GolemStatMode==0 )
		clock(Cycles);

	AActor* Actor = Owner->Actor;
	if( !Actor )
		return;
	ULegendMesh* Mesh = (ULegendMesh*)Actor->Mesh;
	if( !Mesh )
		return;
	ULegendMeshInstance* Instance = (ULegendMeshInstance*)Mesh->MeshGetInstance( Actor );
	if( !Instance )
		return;
	GLM::REntEntity* Ent = Instance->GetEntity( 0 );
	if( !Ent )
		return;
	AActor* OwnerActor = OurActor ? OurActor : Actor;
	DWORD ModelVerts = Ent->EntityGetModel()->ModelGetVertexCount();

	// The mesh's index buffers for this kind of entity.
	ULegendMesh::FIndexCache* IndexCache = NULL;
	for( INT i=0; i<Mesh->IndexCaches.Num(); i++ )
		if( Mesh->IndexCaches(i).Props==Ent->EntityGetProps() )
		{
			IndexCache = &Mesh->IndexCaches(i);
			break;
		}
	if( !IndexCache )
	{
		IndexCache = new(Mesh->IndexCaches) ULegendMesh::FIndexCache;
		IndexCache->Props = Ent->EntityGetProps();
	}

	// The detail the actor is seen at. (The stock code works out a vertex count from it and draws level 0 all the
	// same; the scale is used for the frames the vertex cache skips.)
	FLOAT TanHalfFOV = appTan( SceneNode->Viewport->Actor->FovAngle * (PI/360.0) );
	FLOAT ModelVertsF = (FLOAT)ModelVerts;
	FLOAT LodSize = ModelVertsF * 0.003f + 0.25f;
	FLOAT LodView = SceneNode->Viewport->SizeX * 0.00109375f + 0.3f;
	LodSize = Max( SceneNode->Project(OwnerActor->Location).W, 1.f ) * LodSize * TanHalfFOV;
	FLOAT LodScale = Actor->DrawScale / LodSize * Actor->LODBias * Actor->DrawScale3D.GetMax() * LodView * 1484.375f;
	FLOAT LodVerts = ModelVertsF * GolemLodAdjust * LodScale;
	if( LodVerts <= 100.f )
		LodVerts = 100.f;
	appRound( LodVerts );
	GLM::IEntModelLevel* Level = Ent->EntityGetModel()->ModelGetLevel( 0 );
	if( !Level )
		return;
	INT LevelVerts = Level->LevelGetVertexCount();
	INT LevelIndex = Level->LevelGetIndex();
	GLM::IEntModelPrims* Prims = Level->LevelGetPrims();
	if( !Prims )
		return;

	// Local to world: the mesh's, or for an attached entity of several frames the frame Render was given.
	appCycles();
	RI->PushState();
	static GLM::VCoords3 AttachmentCoords;	// (stock 0x10641fbc)
	FMatrix LocalToWorld;
	if( AttachmentDrawn && GLegendMultipleFrames )
	{
		FLegendSatelliteNode* Node = new FLegendSatelliteNode;
		((GLM::TDatTreeItem<GLM::REntNode>*)&Node->Node()->mParentLink)->TreeSetParent( NULL, false );
		Node->NodeSetCoords( AttachmentCoords, true );
		FVector Translation, Scale;
		FRotator Rotation;
		LegendNodeTransform( OwnerActor, Ent, Node->Node(), 0, Translation, Rotation, Scale );
		delete Node;
		LocalToWorld = FScaleMatrix(Scale) * FRotationMatrix(Rotation) * FTranslationMatrix(Translation);
	}
	else
	{
		AActor* SavedActor = GetActor();
		SetActor( OwnerActor );
		LocalToWorld = MeshToWorld();
		SetActor( SavedActor );
	}
	RI->SetTransform( TT_LocalToWorld, LocalToWorld );

	// Lighting: the ambient colour and up to eight lights.
	if( GolemStatMode==4 )
		clock(Cycles);
	INT NumLights = 0;
	RI->EnableLighting( 1, 1, 0, NULL, SceneNode->Viewport->Actor->RendMap==REN_LightingOnly, Owner->BoundingSphere );
	FColor AmbientColor;
	if( Actor->bSelected && (SceneNode->Viewport->Actor->ShowFlags & SHOW_SelectionHighlight) )
		AmbientColor = FColor(102,255,102,255);
	else if( SceneNode->Viewport->IsWire() )
		AmbientColor = FColor( ((UClient*)SceneNode->Viewport->GetOuter())->Engine->C_AnimMesh.operator FPlane() );
	else if( !SceneNode->Viewport->IsLit() )
		AmbientColor = FColor(255,255,255,255);
	else if( OwnerActor->bUnlit )
		AmbientColor = FColor(255,255,255,255).Scale( OwnerActor->ScaleGlow );
	else
	{
		for( TList<FDynamicLight*>* Light=Lights; Light; Light=Light->Next )
		{
			RI->SetLight( NumLights, Light->Element, 1.f );
			if( ++NumLights==8 )
				break;
		}
		AmbientColor = Owner->AmbientColor;
	}
	FVector LightDirection = (Lights && Actor) ? Actor->Location - Lights->Element->Position : FVector(1,0,0);
	if( GolemStatMode==4 )
		unclock(Cycles);

	// The vertices.
	if( GolemStatMode==1 )
		clock(Cycles);
	INT bThrashed = 0;
	INT SkipFrames = (INT)((1.f - Clamp( GolemLodAdjust * LodScale, 0.f, 1.f )) * GolemSkipLodRange);
	INT BaseVertexIndex = RefreshVertexCache( Actor, SceneNode, RI, SkipFrames, bThrashed );
	if( bThrashed && !GIsEditor && GLegendShowVertexCacheThrashing )
		AmbientColor = FColor(255,128,0,255);
	if( GolemStatMode==1 )
		unclock(Cycles);
	RI->SetAmbientLight( AmbientColor );

	// The indices of the level, made once for each kind of entity.
	while( IndexCache->IndexBuffers.Num() <= LevelIndex )
		new(IndexCache->IndexBuffers) FRawIndexBuffer;
	FRawIndexBuffer& IndexBuffer = IndexCache->IndexBuffers(LevelIndex);
	if( IndexBuffer.Indices.Num()==0 )
	{
		IndexBuffer.Indices.Add( Prims->PrimsGetIndexCount() );
		DWORD NumIndices = Prims->PrimsGetIndexCount();
		appMemcpy( &IndexBuffer.Indices(0), Prims->PrimsGetIndices(), NumIndices*sizeof(_WORD) );
		IndexBuffer.Revision++;
	}
	if( GolemStatMode==3 )
		clock(Cycles);
	RI->SetIndexBuffer( &IndexBuffer, BaseVertexIndex );
	if( GolemStatMode==3 )
		unclock(Cycles);

	// The draw.
	appCycles();
	INT Triangles = 0;
	if( GolemStatMode==2 )
		clock(Cycles);
	DWORD DrawFlags = SceneNode->Viewport->IsWire() ? 0x200000 : 0;
	if( bThrashed && !GIsEditor )
		DrawFlags |= 0x20;
	if( !(Ent->EntityGetFlags() & 1) )
		RI->DrawGolemMesh( Instance, (FLOAT)LevelVerts / ModelVertsF, LightDirection, DrawFlags, &Triangles );
	if( GolemStatMode==2 )
		unclock(Cycles);
	for( INT i=0; i<NumLights; i++ )
		RI->SetLight( i, NULL, 1.f );
	RI->SetAmbientLight( FColor(FPlane(0,0,0,0)) );
	RI->EnableLighting( 0, 1, 0, NULL, 0, FSphere(FVector(0,0,0),0) );
	RI->PopState();

	if( GolemShowSatelliteName!=NAME_None && !AttachmentDrawn )
		LegendShowSatellite( this, GolemShowSatelliteName );

	// The attached entities: each drawn by this function with the instance's entity swapped for it, its origin
	// moved to its frame at its node (once for each frame it has).
	for( DWORD i=0; i<Ent->EntityGetAttachmentCount(); i++ )
	{
		GLM::REntAttachment* Attachment = Ent->EntityGetAttachmentIndexed( i );
		if( !Attachment )
			continue;
		GLM::REntEntity* Attached = Attachment->AttachmentGetEntity();
		if( !Attached )
			continue;
		if( Instance->AttachmentDrawn && (Attachment->AttachmentGetFlags() & 2) )
			continue;
		GLegendMultipleFrames = 0;
		DWORD NumFrames = Attachment->AttachmentGetCoordsCount();
		if( NumFrames > 1 )
			GLegendMultipleFrames = 1;
		for( DWORD j=0; j<NumFrames; j++ )
		{
			GLM::VCoords3 SavedOrigin = Attached->EntityGetOriginCoords();
			GLM::REntNode* Node = Attachment->AttachmentGetNode();
			GLM::VCoords3 Frame = Attachment->AttachmentGetCoords( j );
			if( Node )
				Frame = (Frame << Node->NodeGetCoords(true)) << Ent->EntityGetOriginCoords();
			else
			{
				// (Without a node only the entity's scale applies.)
				GLM::VCoords3 OriginScale;
				OriginScale.s = Ent->EntityGetOriginCoords().s;
				Frame = Frame << OriginScale;
			}
			Frame = SavedOrigin << Attachment->AttachmentModifiersUpdateCoords( Frame );
			Attached->EntitySetOriginCoords( Frame );
			if( GLegendMultipleFrames )
			{
				AttachmentCoords = Frame;
				Attached->EntitySetOriginCoords( GLM::VCoords3() );
			}
			Instance->SetEntity( Attached, 1 );
			INT SavedDrawn = Instance->AttachmentDrawn;
			Instance->AttachmentDrawn = i+1;
			if( GolemStatMode==0 )
				unclock(Cycles);
			Render( Owner, SceneNode, Lights, RI );
			if( GolemStatMode==0 )
				clock(Cycles);
			Instance->AttachmentDrawn = SavedDrawn;
			Instance->SetEntity( Ent, 1 );
			Attached->EntitySetOriginCoords( SavedOrigin );
		}
		GLegendMultipleFrames = 0;
	}

	// A pawn's weapon: its third person mesh, with the origin of its entity at the mesh's weapon node and moved by
	// the weapon's ThirdPersonRelativeLocation, drawn as an actor of its own at the pawn's place.
	if( Actor && Actor->IsA(APawn::StaticClass()) && ((APawn*)Actor)->Weapon )
	{
		AWeapon* Weapon = ((APawn*)Actor)->Weapon;
		UMesh* SavedMesh = Weapon->Mesh;
		if( SavedMesh && !Instance->AttachmentDrawn )
		{
			Weapon->Mesh = Weapon->ThirdPersonMesh;
			GLM::REntNode* Node = Ent->EntityGetNode( Mesh->NodeWeapon, false );
			UMeshInstance* WeaponInstance = Weapon->Mesh->MeshGetInstance( Weapon );
			GLM::REntEntity* WeaponEnt = NULL;
			if( WeaponInstance && WeaponInstance->IsA(ULegendMeshInstance::StaticClass()) && Node
			&&	(WeaponEnt = ((ULegendMeshInstance*)WeaponInstance)->GetEntity(0))!=NULL )
			{
				GLM::VCoords3 SavedOrigin = WeaponEnt->EntityGetOriginCoords();
				GLM::VCoords3 NodeFrame;
				NodeFrame = (NodeFrame << Node->NodeGetCoords(true)) << Ent->EntityGetOriginCoords();
				NodeFrame.s = GLM::VVec3( 1.f, 1.f, 1.f );
				GLM::VCoords3 Origin = SavedOrigin;
				Origin.t.x -= Weapon->ThirdPersonRelativeLocation.Y;
				Origin.t.y += Weapon->ThirdPersonRelativeLocation.Z;
				Origin.t.z += Weapon->ThirdPersonRelativeLocation.X;
				WeaponEnt->EntitySetOriginCoords( Origin << NodeFrame );

				FVector Location = Actor->Location + Actor->PrePivot;
				FRotator Rotation = Actor->Rotation;
				FLOAT FOV = Actor->ActorFOV;
				Exchange( Weapon->Location, Location );
				Exchange( Weapon->Rotation, Rotation );
				FLOAT SavedFOV = Weapon->ActorFOV;
				Weapon->ActorFOV = FOV;
				if( GolemStatMode==0 )
					unclock(Cycles);
				FDynamicActor( Weapon ).Render( SceneNode, Lights, NULL, RI );
				if( GolemStatMode==0 )
					clock(Cycles);
				Exchange( Weapon->Location, Location );
				Exchange( Weapon->Rotation, Rotation );
				Weapon->ActorFOV = SavedFOV;
				WeaponEnt->EntitySetOriginCoords( SavedOrigin );
			}
			Weapon->Mesh = SavedMesh;
		}
	}

	// The mesh's static meshes of the entity being drawn: the actor is drawn as each of them, placed at its node
	// with its offset (in the actor's frame), turned as the node is from its rest frame ("AttachStaticMeshUseDelta":
	// placed that way too, about the actor), scaled, with its own skins.
	if( Instance->AttachmentDrawn < Mesh->StaticMeshAttachments.Num() && Mesh->StaticMeshAttachments(Instance->AttachmentDrawn).Num() )
	{
		TArray<ULegendMesh::FStaticMeshAttachment>& Attachments = Mesh->StaticMeshAttachments(Instance->AttachmentDrawn);
		AActor* MeshActor = Owner->Actor;
		FMatrix ActorToWorld = MeshActor->LocalToWorld();
		FVector SavedLocation = MeshActor->Location;
		FRotator SavedRotation = MeshActor->Rotation;
		FLOAT SavedDrawScale = MeshActor->DrawScale;
		FVector SavedPrePivot = MeshActor->PrePivot;
		MeshActor->DrawType = DT_StaticMesh;
		for( INT k=0; k<Attachments.Num(); k++ )
		{
			ULegendMesh::FStaticMeshAttachment& Attachment = Attachments(k);
			MeshActor->StaticMesh = Attachment.StaticMesh;
			GLM::REntNode* Node = Ent->EntityGetNode( Attachment.NodeIndex, false );
			GLM::REntNode* DefNode = Ent->EntityGetNode( Attachment.DefNodeIndex, true );
			UBOOL bUseDelta = Attachment.bUseDelta;
			TArray<UMaterial*>* Skins = Instance->StaticMeshStates(Instance->AttachmentDrawn)(k).Num()
				? &Instance->StaticMeshStates(Instance->AttachmentDrawn)(k)
				: &Attachment.Skins;
			appMemswap( &MeshActor->Skins, Skins, sizeof(TArray<UMaterial*>) );

			// The place: the node's frame (or its change from the rest frame) in the entity.
			GLM::VCoords3 Frame;
			if( bUseDelta )
				Frame = (GLM::VCoords3() >> DefNode->NodeGetCoords(true)) << Node->NodeGetCoords(true);
			else
				Frame = Node->NodeGetCoords( true );
			Frame = Frame << Ent->EntityGetOriginCoords();
			FVector Local( Frame.t.z + Attachment.Offset.X, -Frame.t.x + Attachment.Offset.Y, Frame.t.y + Attachment.Offset.Z );
			FPlane World = ActorToWorld.TransformFPlane( FPlane( Local, 1.f ) );

			// The rotation: the node's change from its rest frame, in the world.
			GLM::VCoords3 Delta = ((GLM::VCoords3() >> DefNode->NodeGetCoords(true)) << Node->NodeGetCoords(true)) << Ent->EntityGetOriginCoords();
			FCoords Axes( FVector(0,0,0) );
			Axes.XAxis = (FVector)ActorToWorld.TransformFPlane( FPlane( Delta.r.R2.z, -Delta.r.R2.x, Delta.r.R2.y, 0.f ) );
			Axes.YAxis = -(FVector)ActorToWorld.TransformFPlane( FPlane( Delta.r.R0.z, -Delta.r.R0.x, Delta.r.R0.y, 0.f ) );
			Axes.ZAxis = (FVector)ActorToWorld.TransformFPlane( FPlane( Delta.r.R1.z, -Delta.r.R1.x, Delta.r.R1.y, 0.f ) );
			FRotator Rotation = Axes.OrthoRotation();
			FMatrix RotationMatrix = Axes.Matrix();
			FVector Location = World;
			if( bUseDelta )
				Location = SavedLocation + (FVector)RotationMatrix.TransformFPlane( FPlane( (FVector)World - SavedLocation, 1.f ) );

			MeshActor->Location = Location + SavedPrePivot*2.f;
			MeshActor->Rotation = Rotation + Attachment.Rotation;
			MeshActor->DrawScale = SavedDrawScale * Attachment.Scale;
			MeshActor->PrePivot = FVector(0,0,0);
			if( GolemStatMode==0 )
				unclock(Cycles);
			FDynamicActor DynamicActor( MeshActor );
			DynamicActor.Update();
			DynamicActor.AmbientColor = MeshActor->GetActorRenderData()->AmbientColor;
			DynamicActor.Render( SceneNode, Lights, NULL, RI );
			if( GolemStatMode==0 )
				clock(Cycles);
			appMemswap( &MeshActor->Skins, Skins, sizeof(TArray<UMaterial*>) );
		}
		MeshActor->Location = SavedLocation;
		MeshActor->Rotation = SavedRotation;
		MeshActor->DrawScale = SavedDrawScale;
		MeshActor->PrePivot = SavedPrePivot;
		MeshActor->DrawType = DT_Mesh;
	}

	// The mesh's particle generators of the entity being drawn (this instance's own ones, made by GetEntity after
	// the mesh's ParticleAttachments): each that is shown and passes the scene's attachment filter is placed at its
	// node with its offset and rotation in the node's frame, ticked by hand and drawn (as DT_Custom, for the draw
	// only). The generator's AmbientGlow says whether it is placed: 0 at every draw; 2 once more, then 1, never
	// again (the stock AActor::execMeshGetAttachments, 0x1042a290, sets 2 on the generators of an attachment with
	// "AttachParticleTriggerUpdateOnly"). (Stock 0x103a9349-0x103aa0bf.)
	if( Instance->AttachmentDrawn < Mesh->ParticleAttachments.Num() && Mesh->ParticleAttachments(Instance->AttachmentDrawn).Num() )
	{
		TArray<ULegendMesh::FParticleAttachment>& Attachments = Mesh->ParticleAttachments(Instance->AttachmentDrawn);
		POP_HIT(SceneNode->Viewport);
		AActor* MeshActor = Owner->Actor;
		FMatrix ActorToWorld = MeshActor->LocalToWorld();
		for( INT k=0; k<Attachments.Num(); k++ )
		{
			ULegendMesh::FParticleAttachment& Attachment = Attachments(k);
			AActor* Generator = Instance->ParticleActors(Instance->AttachmentDrawn)(k);
			if( !Generator || Generator->bHidden || !SceneNode->FilterAttachment( Generator ) )
				continue;
			if( Generator->AmbientGlow==0 || Generator->AmbientGlow==2 )
			{
				if( Generator->AmbientGlow==2 )
					Generator->AmbientGlow = 1;

				// The node's frame in the entity, in the world.
				GLM::REntNode* Node = Ent->EntityGetNode( Attachment.NodeIndex, false );
				GLM::VCoords3 Frame = Node->NodeGetCoords( true ) << Ent->EntityGetOriginCoords();
				FPlane World = ActorToWorld.TransformFPlane( FPlane( Frame.t.z, -Frame.t.x, Frame.t.y, 1.f ) );
				FCoords Axes( FVector(0,0,0) );
				Axes.XAxis = (FVector)ActorToWorld.TransformFPlane( FPlane( Frame.r.R2.z, -Frame.r.R2.x, Frame.r.R2.y, 0.f ) );
				Axes.YAxis = -(FVector)ActorToWorld.TransformFPlane( FPlane( Frame.r.R0.z, -Frame.r.R0.x, Frame.r.R0.y, 0.f ) );
				Axes.ZAxis = (FVector)ActorToWorld.TransformFPlane( FPlane( Frame.r.R1.z, -Frame.r.R1.x, Frame.r.R1.y, 0.f ) );
				FRotator Rotation = Axes.OrthoRotation();
				FMatrix RotationMatrix = Axes.Matrix();

				// The attachment's rotation after the node's; its offset turned as the node is.
				FRotator AttachmentRotation( 0, 0, 0 );
				AttachmentRotation += Attachment.Rotation;
				FVector Location = (FVector)World + (FVector)RotationMatrix.TransformFPlane( FPlane( Attachment.Offset, 1.f ) );
				FRotator NewRotation = Rotation + AttachmentRotation;
				Location = Location + 2.f * MeshActor->PrePivot;
				Generator->SetLocation( Location );
				Generator->SetRotation( NewRotation );
			}
			Generator->DrawType = DT_Custom;
			if( GolemStatMode==0 )
				unclock(Cycles);
			Generator->ManualTick( GGameDeltaTime );
			FDynamicActor( Generator ).Render( SceneNode, Lights, NULL, RI );
			if( GolemStatMode==0 )
				clock(Cycles);
			Generator->DrawType = DT_None;
		}
		PUSH_HIT(SceneNode->Viewport,HActor(MeshActor));
	}

	if( GolemStatMode==0 )
		unclock(Cycles);
	GRetailStats->Mesh_RenderCycles += Cycles;
	unguard;
}

/*-----------------------------------------------------------------------------
	ULegendMesh: the packages of the workspace (the editor's; written here as
	the rest of the glue's files are another worker's).
-----------------------------------------------------------------------------*/

// A string of the library set to a text, in the library's memory (Engine's inline copy of the library's own:
// stock 0x1039b400, with the resize 0x1039add0). An empty text lets go of the memory.
static void LegendDatStringSet( GLM::CDatString& Str, const char* Text )
{
	if( Text && *Text )
	{
		DWORD Size = 1;
		while( Text[Size-1] )
			Size++;
		if( Str.mLength!=Size || Str.mMax!=Size )
		{
			Str.mMax = Size;
			Str.mLength = Size;
			Str.mGrow = 1;
			Str.mData = Str.mData
				? (char*)GLM::MEM_GetAlloc()->MemRealloc( Str.mData, Str.mGrow*Str.mMax )
				: (char*)GLM::MEM_GetAlloc()->MemAlloc( Str.mGrow*Str.mMax );
		}
		for( DWORD i=0; i<Size; i++ )
			Str.mData[i] = Text[i];
	}
	else if( Str.mLength || Str.mMax )
	{
		Str.mMax = 0;
		Str.mLength = 0;
		Str.mGrow = 1;
		if( Str.mData )
			GLM::MEM_GetAlloc()->MemFree( Str.mData );
		Str.mData = NULL;
	}
}

// Lets go of a string's memory (stock 0x103a1140).
static void LegendDatStringFree( GLM::CDatString& Str )
{
	if( Str.mData )
		GLM::MEM_GetAlloc()->MemFree( Str.mData );
	Str.mData = NULL;
	Str.mLength = 0;
	Str.mMax = 0;
	Str.mGrow = 1;
}

// A string of the library formatted by the library: STR_Va reads the format from where Format lies and the
// arguments from the places after it. (Stock 0x1039b490.)
static void LegendDatStringPrintf( GLM::CDatString& Str, char* Format, ... )
{
	va_list Args;
	va_start( Args, Format );
#if defined(__i386__) || defined(_M_IX86)
	char*& FormatPlace = *(char**)((char*)Args - sizeof(char*));
	LegendDatStringSet( Str, GLM::STR_Va( FormatPlace, NULL ) );
#else
	// (Only 32-bit x86 passes the arguments on the stack behind Format, where STR_Va reads them: formatted here.)
	char Text[5120];
	vsnprintf( Text, sizeof(Text), Format, Args );
	LegendDatStringSet( Str, Text );
#endif
	va_end( Args );
}

//
// A mesh object in Package for every blueprint in the files of Folder and of the folders in it, by the blueprint's
// name. (Stock 0x103a1290.)
//
static void LegendBuildMeshes( UObject* Package, GLM::RGemFolder* Folder )
{
	for( GLM::RGemTreeItem::FTreeLink* Link=Folder ? Folder->mChildren.mNext : NULL; GLM_TREE_CHILD( Link, Folder ); Link=Link->mNext )
	{
		GLM::RGemTreeItem* Item = Link->mOwner;
		if( Item->Cast( GLM::RGemFile::StaticGetClass() ) )
		{
			for( GLM::RGemTreeItem::FTreeLink* FileLink=Item->mChildren.mNext; GLM_TREE_CHILD( FileLink, Item ); FileLink=FileLink->mNext )
				if( FileLink->mOwner->Cast( GLM::RGemBlueprintBase::StaticGetClass() ) )
					UObject::StaticConstructObject( ULegendMesh::StaticClass(), Package, FName( appFromAnsi(FileLink->mOwner->GemItemGetName()), FNAME_Add ), RF_Public|RF_Standalone, NULL, GError, 0 );
		}
		else if( Item->Cast( GLM::RGemFolder::StaticGetClass() ) )
			LegendBuildMeshes( Package, (GLM::RGemFolder*)Item->Cast( GLM::RGemFolder::StaticGetClass() ) );
	}
}

// The texture files a folder of the workspace is searched for (stock 0x105c9324).
static const char* GLegendTextureExtensions[] = { "dds", "tga", "bmp", "pcx", NULL };

//
// Makes and saves the packages StaticLoadPackages loads, for every folder of the workspace: "<Prefix><folder>T.utx"
// with a texture imported from every texture file of the folder (not yet in the package), as skin textures, in
// [Core.System] GolemTexturesPath (..\Textures), and "<Prefix><folder>G.ugx" with a mesh for every blueprint
// in its files, in GolemMeshesPath (..\Meshes). (Stock 0x103abff0.)
//
INT ULegendMesh::StaticBuildPackages( const TCHAR* Prefix, INT bQuiet )
{
	if( !StaticWorkspace )
		return 0;
	if( !Prefix || !*Prefix )
		Prefix = TEXT("Glm");
	for( GLM::RGemTreeItem::FTreeLink* Link=StaticWorkspace->mChildren.mNext; GLM_TREE_CHILD( Link, StaticWorkspace ); Link=Link->mNext )
	{
		if( !Link->mOwner->Cast( GLM::RGemFolder::StaticGetClass() ) )
			continue;
		TCHAR TexturePackageName[256], MeshPackageName[256];
		appSprintf( TexturePackageName, TEXT("%s%sT"), Prefix, appFromAnsi(Link->mOwner->GemItemGetName()) );
		appSprintf( MeshPackageName, TEXT("%s%sG"), Prefix, appFromAnsi(Link->mOwner->GemItemGetName()) );
		UPackage* TexturePackage = CreatePackage( NULL, TexturePackageName );
		if( !TexturePackage )
			GError->Logf( TEXT("ULegendMesh::StaticBuildPackages: Unable to create %s.utx"), TexturePackageName );
		UPackage* MeshPackage = CreatePackage( NULL, MeshPackageName );
		if( !MeshPackage )
			GError->Logf( TEXT("ULegendMesh::StaticBuildPackages: Unable to create %s.ugx"), MeshPackageName );

		// The textures.
		if( !bQuiet )
			GWarn->Log( NAME_Heading, TexturePackageName );
		GLM::TDatArray<GLM::CDatString> Files;
		for( const char** Extension=GLegendTextureExtensions; *Extension; Extension++ )
		{
			GLM::CDatString Pattern;
			LegendDatStringPrintf( Pattern, (char*)"%s\\%s\\*.%s", StaticWorkspace->GemWorkspaceGetRoot(), Link->mOwner->GemItemGetName(), *Extension );
			if( GLM::DISK_FindFiles( Pattern.mData ? Pattern.mData : "", Files, false, true ) )
			{
				for( DWORD i=0; i<Files.mCount; i++ )
				{
					const char* FileName = Files.mData[i].mData ? Files.mData[i].mData : "";
					TCHAR TextureName[256];
					appStrcpy( TextureName, appFromAnsi(GLM::STR_FileRoot( FileName, true )) );
					UObject* Found = StaticFindObject( UTexture::StaticClass(), TexturePackage, TextureName, 0 );
					if( Found && Found->IsA(UTexture::StaticClass()) )
						continue;
					UTexture* Texture = (UTexture*)UFactory::StaticImportObject( NULL, UTexture::StaticClass(), TexturePackage, FName(TextureName,FNAME_Add), RF_Public|RF_Standalone, appFromAnsi(FileName), NULL, NULL, NULL, GWarn );
					if( !Texture )
						GLM::LOG_Logf( (char*)"GolemCreateTextures: Unable to import texture %s", Files.mData[i].mData ? Files.mData[i].mData : "" );
					else
					{
						GLM::LOG_Logf( (char*)"GolemCreateTextures: Imported texture \"%s\" from %s", appToAnsi(Texture->GetFullName()), Files.mData[i].mData ? Files.mData[i].mData : "" );
						Texture->LODSet = LODSET_PlayerSkin;	// (2: the retail game's LODSET_Skin)
						Texture->AnimNext = NULL;
						Texture->CreateMips( 1, 1 );
						Texture->CreateColorRange();
					}
				}
			}
			LegendDatStringFree( Pattern );
		}

		// The meshes.
		if( !bQuiet )
			GWarn->Log( NAME_Heading, MeshPackageName );
		LegendBuildMeshes( MeshPackage, (GLM::RGemFolder*)Link->mOwner->Cast( GLM::RGemFolder::StaticGetClass() ) );
		GCache.Flush( 0, ~0, 1 );

		// Saved.
		TCHAR Filename[256];
		FString TexturesPath;
		GConfig->GetString( TEXT("Core.System"), TEXT("GolemTexturesPath"), TexturesPath );
		if( TexturesPath==TEXT("") )
			TexturesPath = TEXT("..\\Textures");
		appSprintf( Filename, TEXT("%s%s%s.utx"), *TexturesPath, PATH_SEPARATOR, TexturePackageName );
		SavePackage( TexturePackage, NULL, RF_Standalone, Filename, GError, NULL );
		FString MeshesPath;
		GConfig->GetString( TEXT("Core.System"), TEXT("GolemMeshesPath"), MeshesPath );
		if( MeshesPath==TEXT("") )
			MeshesPath = TEXT("..\\Meshes");
		appSprintf( Filename, TEXT("%s%s%s.ugx"), *MeshesPath, PATH_SEPARATOR, MeshPackageName );
		SavePackage( MeshPackage, NULL, RF_Standalone, Filename, GError, NULL );

		// (Stock 0x103abe30: the found files' strings, then the array.)
		for( DWORD i=0; i<Files.mCount; i++ )
			LegendDatStringFree( Files.mData[i] );
		if( Files.mData )
			GLM::MEM_GetAlloc()->MemFree( Files.mData );
	}
	return 1;
}

#endif

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
