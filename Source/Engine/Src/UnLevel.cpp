/*=============================================================================
	UnLevel.cpp: Level-related functions
	Copyright 1997-1999 Epic Games, Inc. All Rights Reserved.

	Revision history:
		* Created by Tim Sweeney
=============================================================================*/

#include "EnginePrivate.h"
#include "UnNet.h"
#include "UnLinker.h"
#include "FLineManager.h" //NEW (mdf) line rendering
#if U2_RETAIL
#include "FTimerManager.h"
#endif

extern FCoronaRender GCoronaRender; 

/*-----------------------------------------------------------------------------
	ULevelBase implementation.
-----------------------------------------------------------------------------*/

ULevelBase::ULevelBase( UEngine* InEngine, const FURL& InURL )
:	URL( InURL )
,	Engine( InEngine )
,	Actors( this )
,	DemoRecDriver( NULL )
{}
void ULevelBase::Serialize( FArchive& Ar )
{
	guard(ULevelBase::Serialize);
	Super::Serialize(Ar);
	if( Ar.IsTrans() )
	{
		Ar << Actors;
	}
	else
	{
		//oldver Old-format actor list.
		INT DbNum=Actors.Num(), DbMax=DbNum;
		Actors.CountBytes( Ar );
		Ar << DbNum << DbMax;
		if( Ar.IsLoading() )
		{
			Actors.Empty( DbNum );
			Actors.Add( DbNum );
		}
		for( INT i=0; i<Actors.Num(); i++ )
			Ar << Actors(i);
	}
	
	// Level variables.
	Ar << URL;
	if( !Ar.IsLoading() && !Ar.IsSaving() )
	{
		Ar << NetDriver;
		Ar << DemoRecDriver;
	}
	unguard;
}
void ULevelBase::Destroy()
{
	guard(ULevelBase::Destroy);
	if( NetDriver )
	{
		delete NetDriver;
		NetDriver = NULL;
	}
	if( DemoRecDriver)
	{
		delete DemoRecDriver;
		DemoRecDriver = NULL;
	}
	Super::Destroy();
	unguard;
}
void ULevelBase::NotifyProgress( const TCHAR* Str1, const TCHAR* Str2, FLOAT Seconds )
{
	guard(ULevelBase::NotifyProgress);
	Engine->SetProgress( Str1, Str2, Seconds );
	unguard;
}
IMPLEMENT_CLASS(ULevelBase);

/*-----------------------------------------------------------------------------
	Level creation & emptying.
-----------------------------------------------------------------------------*/

//
//	Create a new level and allocate all objects needed for it.
//	Call with Editor=1 to allocate editor structures for it, also.
//
ULevel::ULevel( UEngine* InEngine, UBOOL InRootOutside )
:	ULevelBase( InEngine )
{
	guard(ULevel::ULevel);

	// Allocate subobjects.
	SetFlags( RF_Transactional );
	Model = new( GetOuter() )UModel( NULL, InRootOutside );
	Model->SetFlags( RF_Transactional );

	// Spawn the level info.
	SpawnActor( ALevelInfo::StaticClass() );
	check(GetLevelInfo());

	// Spawn the default brush.
	ABrush* Temp = SpawnBrush();
	check(Temp==Actors(1));
	Temp->Brush = new( GetOuter(), TEXT("Brush") )UModel( Temp, 1 );
	Temp->SetFlags( RF_NotForClient | RF_NotForServer | RF_Transactional );
	Temp->Brush->SetFlags( RF_NotForClient | RF_NotForServer | RF_Transactional );

	// spawn default physics volume
	GetLevelInfo()->GetDefaultPhysicsVolume();

	GScriptEntryTag = GScriptCycles = 0;
    
#ifdef WITH_KARMA
    this->KWorld = NULL;
    this->KSpace = NULL;
    this->KBridge = NULL;
    this->KLevelModel = NULL;
#endif
	unguard;
}
void ULevel::ShrinkLevel()
{
	guard(ULevel::Shrink);

	Model->ShrinkModel();

	unguard;
}
// (Stock 0x103b7830: high detail or not.)
void ULevel::DetailChange( UBOOL NewDetail )
{
	guard(ULevel::DetailChange);
	GetLevelInfo()->bHighDetailMode = NewDetail;
	if( GetLevelInfo()->Game )
		GetLevelInfo()->Game->eventDetailChange();
	for(INT ActorIndex = 0;ActorIndex < Actors.Num();ActorIndex++)
		if(Actors(ActorIndex))
			Actors(ActorIndex)->StaticFilterState = FS_Maybe;
	unguard;
}

/*-----------------------------------------------------------------------------
	Level locking and unlocking.
-----------------------------------------------------------------------------*/

//
// Modify this level.
//
void ULevel::Modify( UBOOL DoTransArrays )
{
	guard(ULevel::Modify);
	UObject::Modify();
	Model->Modify();
	unguard;
}
//
// The stock PostLoad (0x103b9160) does it all: there is no separate BuildRenderData in the retail ULevel.
//
void ULevel::PostLoad()
{
	guard(ULevel::PostLoad);
	Super::PostLoad();
	for( TObjectIterator<AActor> It; It; ++It )
	{
		if( It->GetOuter()==GetOuter() )
		{
			APlayerController* pc = Cast<APlayerController>(*It);
			if( pc && pc->ShowFlags&SHOW_EdViewport )
				continue;

			It->XLevel = this;
		}
	}

#ifdef WITH_KARMA
	// Every level but the first one loaded (the Entry level) gets Karma. (The stock code counts the levels in a
	// global, 0x10642a68, and after KInitLevelKarma points KGData's line list at this level's KDebugLines.)
	static INT GLevelsPostLoaded = 0;
	if( GLevelsPostLoaded > 0 )
		KInitLevelKarma(this);
	GLevelsPostLoaded++;
#endif

	Model->BuildRenderData();

	UpdateTerrainArrays();

	for(INT ZoneIndex = 0;ZoneIndex < Model->NumZones;ZoneIndex++)
	{
		AZoneInfo*	ZoneInfo = GetZoneActor(ZoneIndex);
		
		ZoneInfo->AmbientVector = FGetHSV(ZoneInfo->AmbientHue,ZoneInfo->AmbientSaturation,ZoneInfo->AmbientBrightness);
	}

	if(!GIsEditor)
	{
		DOUBLE StartTime = appSeconds();

		// Build a list of static visible actors touching each leaf.

		for(INT LeafIndex = 0;LeafIndex < Model->Leaves.Num();LeafIndex++)
			new(LeafRenderInfo) FLeafRenderInfo;
    
	    for(INT ActorIndex = 0;ActorIndex < Actors.Num();ActorIndex++)
	    {
		    AActor*	Actor = Actors(ActorIndex);
    
		    if(Actor && Actor->bStatic)
		    {
			    Actor->GetActorRenderData();
    
			    for(INT LeafIndex = 0;LeafIndex < Actor->Leaves.Num();LeafIndex++)
				    LeafRenderInfo(Actor->Leaves(LeafIndex)).RenderActors.AddItem(Actor);
		    }
	    }
    
		// Prepare the list of zone render infos.

		for(INT ZoneIndex = 0;ZoneIndex < Model->NumZones;ZoneIndex++)
			new(ZoneRenderInfo) FZoneRenderInfo;

		// Build static mesh batches. (The stock code takes the setting from the first engine object it finds.)

		UBOOL UseStaticMeshBatching = 0;
		for( TObjectIterator<UEngine> It; It; ++It )
		{
			UseStaticMeshBatching = It->UseStaticMeshBatching;
			break;
		}

		for(INT ActorIndex = 0;ActorIndex < Actors.Num();ActorIndex++)
		{
			AActor*	Actor = Actors(ActorIndex);

			if(UseStaticMeshBatching && Actor && Actor->bStatic && Actor->DrawType == DT_StaticMesh && Actor->StaticMesh && !Actor->bNeverBatch && !Actor->Projectors.Num() && Actor->Style == STY_Normal)
			{
				for(INT SectionIndex = 0;SectionIndex < Actor->StaticMesh->Sections.Num();SectionIndex++)
				{
					UMaterial*		Material = Actor->StaticMesh->GetSkin(Actor,SectionIndex);
					FBatchReference	Ref = { INDEX_NONE, INDEX_NONE };

					// Find a batch for this section.

					for(INT BatchIndex = 0;BatchIndex < StaticMeshBatches.Num();BatchIndex++)
					{
						FStaticMeshBatch&	Batch = StaticMeshBatches(BatchIndex);

						if(Batch.Material == Material && Batch.Vertices.Size < 512*1024)
						{
							Ref.BatchIndex = BatchIndex;
							break;
						}
					}

					// Create a new batch if necessary.

					if(Ref.BatchIndex == INDEX_NONE)
					{
						Ref.BatchIndex = StaticMeshBatches.Num();
						new(StaticMeshBatches) FStaticMeshBatch(Material,0);
					}

					// Add the section to the batch.

					Ref.ElementIndex = StaticMeshBatches(Ref.BatchIndex).AddElement(Actor,SectionIndex);
					Actor->StaticSectionBatches.AddItem(Ref);
				}
			}
		}

		INT	VertexBytes = 0,
			IndexBytes = 0;

		for(INT BatchIndex = 0;BatchIndex < StaticMeshBatches.Num();BatchIndex++)
		{
			FStaticMeshBatch*	Batch = &StaticMeshBatches(BatchIndex);

			Batch->Vertices.Batch = Batch;
			Batch->Indices.Batch = Batch;

			VertexBytes += Batch->Vertices.Size;
			IndexBytes += Batch->Indices.Size;
		}

		debugf(TEXT("Static mesh batches: %u vertex bytes, %u index bytes, %.1f setup seconds"),VertexBytes,IndexBytes,appSeconds() - StartTime);
	}

	unguard;
}

// Setting bFastClear to 1 will cause the hash to simply be deleted.  It's
// quicker than trying to remove all the actors first.
void ULevel::SetActorCollision( UBOOL bCollision, UBOOL bFastClear )
{
	guard(ULevel::SetActorCollision);

	if ( GIsEditor )
	{
		// clean up DefaultPhysicsVolumes
		for ( INT i=0; i<Actors.Num(); i++ )
		{
			ADefaultPhysicsVolume *V = Cast<ADefaultPhysicsVolume>(Actors(i));
			if ( V && (V != GetLevelInfo()->GetDefaultPhysicsVolume()) )
				DestroyActor(V);
		}
	}

	// Init collision if first time through.
	if( bCollision && !Hash )
	{
		// Init hash.
		guard(StartCollision);
		Hash = GNewCollisionHash();
		for( INT i=0; i<Actors.Num(); i++ )
		{
			//if( GIsEditor )
			//	GWarn->StatusUpdatef( 0, i, TEXT("Adding Actor %d to collision hash"), i );
			if( Actors(i) && Actors(i)->bCollideActors )
				Hash->AddActor( Actors(i) );
		}

		unguard;
	}
	else if( Hash && !bCollision )
	{
		// Destroy hash.
		guard(EndCollision);
		if( !bFastClear )
		{
			for( INT i=0; i<Actors.Num(); i++ )
			{
				//if( GIsEditor )
				//	GWarn->StatusUpdatef( 0, i, TEXT("Removing Actor %d from collision hash"), i );
				if( Actors(i) && Actors(i)->bCollideActors )
					Hash->RemoveActor( Actors(i) );
			}
		}

		delete Hash;
		Hash = NULL;
		unguard;
	}

	unguard;
}

/*-----------------------------------------------------------------------------
	Level object implementation.
-----------------------------------------------------------------------------*/

void ULevel::Serialize( FArchive& Ar )
{
	guard(ULevel::Serialize);
#if U2_RETAIL
	// Stock 0x103baad0: Legend's destroy observers are in the file at licensee version 9 before the base
	// class's data, below 9 after the level's own (and the timer manager's from licensee version 4 on).
	if( Ar.LicenseeVer() < 10 && Ar.LicenseeVer() > 8 )
		UObject::SerializeDestroyObservers( Ar );
#endif
	Super::Serialize( Ar );

	FLOAT ApproxTime = (FLOAT)TimeSeconds;
	Ar << Model;
	if ( Ar.Ver() < 98 )
	{
		TArray<FReachSpec> OldSpecs;
		Ar << OldSpecs; 
	}
	Ar << ApproxTime;
	Ar << FirstDeleted;
	for( INT i=0; i<NUM_LEVEL_TEXT_BLOCKS; i++ )
		Ar << TextBlocks[i];
	if( Ar.Ver()>62 )//oldver
	{
		Ar << TravelInfo;
	}
	else if( Ar.Ver()>=61 )
	{
		TArray<FString> Names, Items;
		Ar << Names << Items;
		TravelInfo = TMap<FString,FString>();
		for( INT i=0; i<Names.Num(); i++ )
			TravelInfo.Set( *Names(i), *Items(i) );
	}
	if( Model && !Ar.IsTrans() )
		Ar.Preload( Model );
#if U2_RETAIL
	// Stock 0x103bad2a.
	if( Ar.LicenseeVer() < 9 )
		UObject::SerializeDestroyObservers( Ar );
	if( Ar.LicenseeVer() >= 4 )
		FTimerManager::Serialize( Ar );
#endif

	unguard;
}

void ULevel::Destroy()
{
	guard(ULevel::Destroy);

	// Free allocated stuff.
	if( Hash )
	{
		delete Hash;
		Hash = NULL; /* Required because actors may try to unhash themselves. */
	}

	for(INT ProjectorIndex = 0;ProjectorIndex < DynamicProjectors.Num();ProjectorIndex++)
		DynamicProjectors(ProjectorIndex)->RemoveReference();

#ifdef WITH_KARMA
    KTermLevelKarma(this);
#endif

    GCoronaRender.Reset();
	Super::Destroy();
	unguard;
}
IMPLEMENT_CLASS(ULevel);

#if U2_RETAIL
// Stock 0x103198f0: the level info's description object (the save game's summary), made when first asked for.
ULevelDesc* ULevel::GetLevelDesc()
{
	ALevelInfo* Info = GetLevelInfo();
	if( !Info->Description )
		Info->Description = new( GetOuter(), TEXT("Description"), RF_Public )ULevelDesc;
	return Info->Description;
}
IMPLEMENT_CLASS(ULevelDesc);
#endif

/*-----------------------------------------------------------------------------
	Reconcile actors and Viewports after loading or creating a new level.

	These functions provide the basic mechanism by which UnrealEd associates
	Viewports and actors together, even when new maps are loaded which contain
	an entirely different set of actors which must be mapped onto the existing 
	Viewports.
-----------------------------------------------------------------------------*/

//
// Remember actors.
//
void ULevel::RememberActors()
{
	guard(ULevel::RememberActors);
	if( Engine->Client )
	{
		for( INT i=0; i<Engine->Client->Viewports.Num(); i++ )
		{
			UViewport* Viewport			= Engine->Client->Viewports(i);
			// Exclude cameras not owned by this level (eg prefab or anim browser)
			if( Viewport->Actor->XLevel == this )
			{
				Viewport->SavedOrthoZoom	= Viewport->Actor->OrthoZoom;
				Viewport->SavedFovAngle		= Viewport->Actor->FovAngle;
				Viewport->SavedShowFlags	= Viewport->Actor->ShowFlags;
				Viewport->SavedRendMap		= Viewport->Actor->RendMap;
				Viewport->SavedMisc1		= Viewport->Actor->Misc1;
				Viewport->SavedMisc2		= Viewport->Actor->Misc2;
				Viewport->Actor				= NULL;
			}
		}
	}
	unguard;
}

//
// Reconcile actors.  This is called after loading a level.
// It attempts to match each existing Viewport to an actor in the newly-loaded
// level.  If no decent match can be found, creates a new actor for the Viewport.
//
void ULevel::ReconcileActors()
{
	guard(ULevel::ReconcileActors);
	check(GIsEditor);

    GCoronaRender.Reset(); 

	// Dissociate all actor Viewports and remember their view properties.
	for( INT i=0; i<Actors.Num(); i++ )
		if( Actors(i) && Actors(i)->IsAPlayerController() )
			if( ((APlayerController*)Actors(i))->Player )
				((APlayerController*)Actors(i))->Player = NULL;

	// Match Viewports and Viewport-actors with identical names.
	guard(MatchIdentical);
	for( INT i=0; i<Engine->Client->Viewports.Num(); i++ )
	{
		UViewport* Viewport = Engine->Client->Viewports(i);
		// Exclude cameras not owned by this level (eg prefab or anim browser)
		if(Viewport->Actor==NULL)
		{
			for( INT j=0; j<Actors.Num(); j++ )
			{
				AActor* Actor = Actors(j);
				if( Actor && Actor->IsA(ACamera::StaticClass()) 
					&& appStricmp(*Actor->Tag,Viewport->GetName())==0 )
				{
					debugf( NAME_Log, TEXT("Matched Viewport %s"), Viewport->GetName() );
					Viewport->Actor         = (APlayerController*)(Actor);
					Viewport->Actor->Player = Viewport;
					break;
				}
			}
		}
	}
	unguard;

	// Match up all remaining Viewports to actors.
	guard(MatchEditorOther);
	for( INT i=0; i<Engine->Client->Viewports.Num(); i++ )
	{
		// Hook Viewport up to an existing actor or create a new one.
		UViewport* Viewport = Engine->Client->Viewports(i);
		if( !Viewport->Actor )
			SpawnViewActor( Viewport );
	}
	unguard;

	// Handle remaining unassociated view actors.
	guard(KillViews);
	for( INT i=0; i<Actors.Num(); i++ )
	{
		ACamera* View = Cast<ACamera>(Actors(i));
		if( View )
		{
			UViewport* Viewport = Cast<UViewport>(View->Player);
			if( Viewport )
			{
				View->ClearFlags( RF_Transactional );
				Viewport->Actor->OrthoZoom		= Viewport->SavedOrthoZoom;	
				Viewport->Actor->FovAngle		= Viewport->SavedFovAngle;
				Viewport->Actor->ShowFlags		= Viewport->SavedShowFlags;
				Viewport->Actor->RendMap		= Viewport->SavedRendMap;
				Viewport->Actor->Misc1			= Viewport->SavedMisc1;
				Viewport->Actor->Misc2			= Viewport->SavedMisc2;
			}
			else DestroyActor( View );
		}
	}
	unguard;

	unguard;
}

/*-----------------------------------------------------------------------------
	ULevel command-line.
-----------------------------------------------------------------------------*/

#if 1 //NEW (mdf)

#define ADDLINEW(  A, P1, P2, Clr ) { ADDLINE( A->LocalToWorld().TransformFVector( P1 ), A->LocalToWorld().TransformFVector( P2 ), Clr ); }
#define ADDARROWW( A, P1, P2, Clr ) { ADDARROW( A->LocalToWorld().TransformFVector( P1 ), A->LocalToWorld().TransformFVector( P2 ), Clr, Clr ); }
	
static void DrawFPoly( AActor* A, FPoly& P, FPlane Clr )
{
	//debugf( L"  drawing FPoly with %d vertices, Flags: %08x", P.NumVertices, P.PolyFlags );
	
	for( INT ii=0; ii<P.NumVertices-1; ii++ )
		ADDLINEW( A, P.Vertex[ ii ], P.Vertex[ ii+1 ], Clr );

	ADDLINEW( A, P.Vertex[ P.NumVertices-1 ], P.Vertex[ 0 ], Clr );
	
	// get normal from bsp
	FVector SurfNormal	= P.Normal;
	#if 1
	// use average vertex position for base
	FVector SurfBase(0.f,0.f,0.f);
	for( INT ii=0; ii<P.NumVertices; ii++ )
		SurfBase += P.Vertex[ ii ];
	SurfBase = SurfBase / P.NumVertices;
	#else
	FVector SurfBase = P.Base;
	#endif
	/*
	//hack:
	*/
	
	ADDARROWW( A, SurfBase, SurfBase + 32.0*SurfNormal, COLOR_PINK );
}

static void DrawBrush( AActor *A, FPlane Clr )
{
	if( !A || !A->Brush )
		return;
	
	UModel* B = A->Brush;
	//debugf( L"drawing actor %s (brush %s)", A->GetFullName(), B->GetFullName() );
	//debugf( L"BoundingBox:    %0.1f x %0.1f x %0.1f @ %0.1f,%01.f,%0.1f", B->BoundingBox.Max.X - B->BoundingBox.Min.X, B->BoundingBox.Max.Y - B->BoundingBox.Min.Y, B->BoundingBox.Max.Z - B->BoundingBox.Min.Z, B->BoundingBox.GetCenter().X, B->BoundingBox.GetCenter().Y, B->BoundingBox.GetCenter().Z );
	//debugf( L"BoundingSphere: %0.1f @ %0.1f,%0.1f,%0.1f", B->BoundingSphere.W, B->BoundingSphere.X, B->BoundingSphere.Y, B->BoundingSphere.Z );
	
	for( INT ii=0; ii<B->Polys->Element.Num(); ii++ )
		DrawFPoly( A, B->Polys->Element(ii), Clr );
}
#endif

#if U2_RETAIL
// Stock 0x10642028, 0x1064202c, 0x10642030: exported, and nothing in the stock Engine.dll uses them.
ENGINE_API UTexture* NotNormalizedTexture = NULL;
ENGINE_API UTexture* FlippedTexture = NULL;
ENGINE_API UTexture* CheckedTexture = NULL;

// Stock 0x105c9338: the line list of the GEO commands.
static INT GRetailGeoLineList = -1;

// Stock 0x103b7c60 ("GEO NORMALS [BSP]"): arrows along the normals of the BSP of the level and of the brushes,
// from the middle of each node's polygon (not the ones that are not CSG or shoot through), or with BSP from each
// surface's base point (taken from the level's model, for the brushes too, as the stock code does).
ENGINE_API void GeoNormals( const TCHAR* Cmd, ULevel* Level, FOutputDevice& Ar )
{
	UBOOL bSurfaces = ParseCommand( &Cmd, TEXT("BSP") );
	INT Count = 0;
	for( INT i=0; i<Level->Actors.Num(); i++ )
	{
		AActor* Actor = Level->Actors(i);
		if( !Actor )
			continue;
		UModel* Model = Actor->IsA(ALevelInfo::StaticClass()) ? Actor->XLevel->Model : Actor->Brush;
		if( !Model )
			continue;
		if( !bSurfaces )
		{
			for( INT n=0; n<Model->Nodes.Num(); n++ )
			{
				FBspNode& Node = Model->Nodes(n);
				if( Node.NumVertices && !(Node.NodeFlags & 3) )
				{
					FVector Normal = Model->Vectors( Model->Surfs(Node.iSurf).vNormal );
					Count++;
					FVector Center(0.f,0.f,0.f);
					for( INT v=0; v<Node.NumVertices; v++ )
						Center += Model->Points( Model->Verts(Node.iVertPool + v).pVertex );
					Center /= Node.NumVertices;
					FLineManager::GetInstance()->AddArrow( GRetailGeoLineList, Center, Center + Normal * 64.f, FPlane(0.f,1.f,1.f,0.f), FPlane(0.f,1.f,1.f,0.f), 0.f, 2.f, 8.f );
				}
			}
		}
		else
		{
			for( INT s=0; s<Model->Surfs.Num(); s++ )
			{
				FBspSurf& Surf = Model->Surfs(s);
				FVector Normal = Model->Vectors( Surf.vNormal );
				FVector Base = Level->Model->Points( Surf.pBase );
				Count++;
				FLineManager::GetInstance()->AddArrow( GRetailGeoLineList, Base, Base + Normal * 64.f, FPlane(0.f,1.f,1.f,0.f), FPlane(0.f,1.f,1.f,0.f), 0.f, 2.f, 8.f );
			}
		}
	}
	Ar.Logf( TEXT("GeoNormals -- # items:        %9d"), Count );
}
#endif

UBOOL ULevel::Exec( const TCHAR* Cmd, FOutputDevice& Ar )
{
	guard(ULevel::Exec);
	if( NetDriver && NetDriver->Exec( Cmd, Ar ) )
	{
		return 1;
	}
	else if( DemoRecDriver && DemoRecDriver->Exec( Cmd, Ar ) )
	{
		return 1;
	}
	else if( ParseCommand( &Cmd, TEXT("DEMOREC") ) )
	{
		FURL URL;
		if( !ParseToken( Cmd, URL.Map, 0 ) )
		{
			// Find unique demo filename.
			INT i;
			for( i=1;i<1000;i++ )
				if( GFileManager->FileSize(*FString::Printf(TEXT("demo%04d.dem"), i)) < 0 )
					break;
			if( i >= 1000 )
				i = 1;
			URL.Map = FString::Printf(TEXT("demo%04d.dem"), i);
		}

		if( URL.Map.Right(4).Locs()!=TEXT(".dem") )
			URL.Map += TEXT(".dem");
		debugf( TEXT("Attempting to record demo %s"), *URL.Map );
		UClass* DemoDriverClass = StaticLoadClass( UDemoRecDriver::StaticClass(), NULL, TEXT("ini:Engine.Engine.DemoRecordingDevice"), NULL, LOAD_NoFail, NULL );
		DemoRecDriver           = ConstructObject<UDemoRecDriver>( DemoDriverClass );
		FString Error;
		if( !DemoRecDriver->InitListen( this, URL, Error ) )
		{
			Ar.Logf( TEXT("Demo recording failed: %s"), *Error );//!!localize!!
			delete DemoRecDriver;
			DemoRecDriver = NULL;
		}
		else
			Ar.Logf( TEXT("Demo recording started to %s"), *URL.Map );
		return 1;
	}
	else if( ParseCommand( &Cmd, TEXT("DEMOPLAY") ) )
	{
		FString Temp;
		if( ParseToken( Cmd, Temp, 0 ) )
		{
			INT i = Temp.Caps().InStr(TEXT(".DEM"));
			if( i != -1)
				Temp = Temp.Left(i) + Temp.Mid(i+4);
			FURL URL(NULL, *Temp, TRAVEL_Absolute);
			URL.Map += TEXT(".dem");
			debugf( TEXT("Attempting to play demo %s"), *URL.Map );
			UGameEngine* GameEngine = CastChecked<UGameEngine>( Engine );
			if( GameEngine->GPendingLevel )
				GameEngine->CancelPending();
			GameEngine->GPendingLevel = new UDemoPlayPendingLevel( GameEngine, URL );
			if( !GameEngine->GPendingLevel->DemoRecDriver )
			{
				Ar.Logf( TEXT("Demo playback failed: %s"), *GameEngine->GPendingLevel->Error );//!!localize!!
				delete GameEngine->GPendingLevel;
				GameEngine->GPendingLevel = NULL;
			}
		}
		else Ar.Log( TEXT("You must specify a filename") );//!!localize!!
		return 1;
	}
#if U2_RETAIL
	// (Stock 0x103b97a0: the GEO commands, the line list of the level's geometry.)
	else if( ParseCommand(&Cmd,TEXT("GEO")) )
	{
		UBOOL bRetVal = 0;
		if( GRetailGeoLineList == -1 )
			GRetailGeoLineList = FLineManager::GetInstance()->AllocateLineList( 1, 0, 0 );
		if( ParseCommand(&Cmd,TEXT("CLEAR")) )
		{
			FLineManager::GetInstance()->ClearLines( GRetailGeoLineList );
			bRetVal = 1;
		}
		else if( ParseCommand(&Cmd,TEXT("CLIP")) )
		{
			FLineManager::GetInstance()->ToggleClipLines( GRetailGeoLineList );
			Ar.Logf( TEXT("Geo Clipping: %d"), FLineManager::GetInstance()->GetClipLines( GRetailGeoLineList ) );
			bRetVal = 1;
		}
		else if( ParseCommand(&Cmd,TEXT("NORMALS")) )
		{
			GeoNormals( Cmd, this, Ar );
			bRetVal = 1;
		}
		if( GIsEditor )
			Engine->Exec( TEXT("LEVEL REDRAW") );
		return bRetVal;
	}
#endif
#if 1 //NEW (mdf) line drawing support
	else if( ParseCommand(&Cmd,TEXT("LINES")) )
	{
		static UBOOL bNextClip  = false;

		UBOOL bRetVal = false;

		if( ParseCommand(&Cmd,TEXT("CLEAR")) )
		{
			FLineManager::GetInstance()->ClearAllLines();
			bRetVal = true;
		}
		else if( ParseCommand(&Cmd,TEXT("CLIP")) )
		{
			FLineManager::GetInstance()->SetClipAllLines( bNextClip );
			Ar.Logf( TEXT("Lines Clipping: %d"), bNextClip );
			bNextClip = !bNextClip;
			bRetVal = true;
		}
		else if( ParseCommand(&Cmd,TEXT("INFO")) )
		{
			Ar.Logf( TEXT("%d line(s) in %d list(s)"), FLineManager::GetInstance()->GetNumLines(), FLineManager::GetInstance()->GetNumLists() );
			bRetVal = true;
		}

		if( GIsEditor )
		{
			Engine->Exec( TEXT("LEVEL REDRAW") );
		}				
		return bRetVal;
	}
	else if( ParseCommand(&Cmd,TEXT("SHOWVOLS")) )
	{
		// quickie to draw all volumes in level
		
		for( INT i=0; i<Actors.Num(); i++ )
		{
			AActor* A = Actors(i);
			if( A && !A->bDeleteMe && A->IsA( AVolume::StaticClass() ) )
				DrawBrush( A, COLOR_MAGENTA );
		}
		return 1;
	}
#endif
#ifdef WITH_KARMA
    //else if( (GetLevelInfo()->NetMode == NM_Standalone) && KExecCommand( Cmd , &Ar ) )
    else if( KExecCommand( Cmd , &Ar ) )
        return 1;
#endif
	else return 0;
	unguard;
}

/*-----------------------------------------------------------------------------
	ULevel terrain related functions.
-----------------------------------------------------------------------------*/

void ULevel::UpdateTerrainArrays()
{
	guard(ULevel::UpdateTerrainArrays);
	if( Model )
	{
		//!!
		for( INT i=0; i<64; i++ )
			if( Model->Zones[i].ZoneActor )
				Model->Zones[i].ZoneActor->Terrains.Empty();

		for( INT i=0; i<Actors.Num(); i++ )
			if( Actors(i) && !Actors(i)->bDeleteMe && Actors(i)->IsA( ATerrainInfo::StaticClass() ) )
			{
				Actors(i)->SetZone(1,0);
				Actors(i)->Region.Zone->Terrains.AddUniqueItem( Cast<ATerrainInfo>(Actors(i)) );
			}
		
		ALevelInfo* L = GetLevelInfo();
		if( L )
			L->Terrains.Empty();
	}
	unguard;
}

/*-----------------------------------------------------------------------------
	Utility functions.
-----------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------------
	ULevel networking related functions.
-----------------------------------------------------------------------------*/

//
// Start listening for connections.
//
UBOOL ULevel::Listen( FString& Error )
{
	guard(ULevel::Listen);
	if( NetDriver )
	{
		Error = LocalizeError(TEXT("NetAlready"),TEXT("Engine"));
		return 0;
	}
	if( !GetLinker() )
	{
		Error = LocalizeError(TEXT("NetListen"),TEXT("Engine"));
		return 0;
	}

	// Create net driver.
	UClass* NetDriverClass = StaticLoadClass( UNetDriver::StaticClass(), NULL, TEXT("ini:Engine.Engine.NetworkDevice"), NULL, LOAD_NoFail, NULL );
	NetDriver = (UNetDriver*)StaticConstructObject( NetDriverClass );
	if( !NetDriver->InitListen( this, URL, Error ) )
	{
		debugf( TEXT("Failed to listen: %s"), *Error );
		delete NetDriver;
		NetDriver=NULL;
		return 0;
	}
#if !U2_RETAIL	// (the stock ULevel::Listen, 0x103b80b0, has no client rate clamp)
	static UBOOL LanPlay = ParseParam(appCmdLine(),TEXT("lanplay"));
	if ( !LanPlay && (NetDriver->MaxInternetClientRate < NetDriver->MaxClientRate) && (NetDriver->MaxInternetClientRate > 2500) )
		NetDriver->MaxClientRate = NetDriver->MaxInternetClientRate;
#endif

	// Load everything required for network server support.
	UGameEngine* GameEngine = CastChecked<UGameEngine>( Engine );
	GameEngine->BuildServerMasterMap( NetDriver, this );

	// Spawn network server support.
	for( INT i=0; i<GameEngine->ServerActors.Num(); i++ )
	{
		TCHAR Str[240];
		const TCHAR* Ptr = *GameEngine->ServerActors(i);
		if( ParseToken( Ptr, Str, ARRAY_COUNT(Str), 1 ) )
		{
			debugf( TEXT("Spawning: %s"), Str );
			UClass* HelperClass = StaticLoadClass( AActor::StaticClass(), NULL, Str, NULL, LOAD_NoFail, NULL );
			AActor* Actor = SpawnActor( HelperClass );
			while( Actor && ParseToken(Ptr,Str,ARRAY_COUNT(Str),1) )
			{
				TCHAR* Value = appStrchr(Str,'=');
				if( Value )
				{
					*Value++ = 0;
					for( TFieldIterator<UProperty,CLASS_IsAUProperty> It(Actor->GetClass()); It; ++It )
						if
						(	appStricmp(It->GetName(),Str)==0
						&&	(It->PropertyFlags & CPF_Config) )
							It->ImportText( Value, (BYTE*)Actor + It->Offset, 0 );
				}
			}
		}
	}

	// Set LevelInfo properties.
	GetLevelInfo()->NetMode = Engine->Client ? NM_ListenServer : NM_DedicatedServer;
	GetLevelInfo()->NextSwitchCountdown = NetDriver->ServerTravelPause;

	return 1;
	unguard;
}

//
// Return whether this level is a server.
//
UBOOL ULevel::IsServer()
{
	guardSlow(ULevel::IsServer);
	return (!NetDriver || !NetDriver->ServerConnection) && (!DemoRecDriver || !DemoRecDriver->ServerConnection);
	unguardSlow;
}

/*-----------------------------------------------------------------------------
	ULevel network notifys.
-----------------------------------------------------------------------------*/

//
// The network driver is about to accept a new connection attempt by a
// connectee, and we can accept it or refuse it.
//
EAcceptConnection ULevel::NotifyAcceptingConnection()
{
	guard(ULevel::NotifyAcceptingConnection);
	check(NetDriver);
	if( NetDriver->ServerConnection )
	{
		// We are a client and we don't welcome incoming connections.
		debugf( NAME_DevNet, TEXT("NotifyAcceptingConnection: Client refused") );
		return ACCEPTC_Reject;
	}
	else if( GetLevelInfo()->NextURL!=TEXT("") )
	{
		// Server is switching levels.
		debugf( NAME_DevNet, TEXT("NotifyAcceptingConnection: Server %s refused"), GetName() );
		return ACCEPTC_Ignore;
	}
	else
	{
		// Server is up and running.
		debugf( NAME_DevNet, TEXT("NotifyAcceptingConnection: Server %s accept"), GetName() );
		return ACCEPTC_Accept;
	}
	unguard;
}

//
// This server has accepted a connection.
//
void ULevel::NotifyAcceptedConnection( UNetConnection* Connection )
{
	guard(ULevel::NotifyAcceptedConnection);
	check(NetDriver!=NULL);
	check(NetDriver->ServerConnection==NULL);
	debugf( NAME_NetComeGo, TEXT("Open %s %s %s"), GetName(), appTimestamp(), *Connection->LowLevelGetRemoteAddress() );
	unguard;
}

//
// The network interface is notifying this level of a new channel-open
// attempt by a connectee, and we can accept or refuse it.
//
UBOOL ULevel::NotifyAcceptingChannel( UChannel* Channel )
{
	guard(ULevel::NotifyAcceptingChannel);
	
	check(Channel);
	check(Channel->Connection);
	check(Channel->Connection->Driver);
	UNetDriver* Driver = Channel->Connection->Driver;

	if( Driver->ServerConnection )
	{
		// We are a client and the server has just opened up a new channel.
		//debugf( "NotifyAcceptingChannel %i/%i client %s", Channel->ChIndex, Channel->ChType, GetName() );
		if( Channel->ChType==CHTYPE_Actor )
		{
			// Actor channel.
			//debugf( "Client accepting actor channel" );
			return 1;
		}
		else
		{
			// Unwanted channel type.
			debugf( NAME_DevNet, TEXT("Client refusing unwanted channel of type %i"), Channel->ChType );
			return 0;
		}
	}
	else
	{
		// We are the server.
		if( Channel->ChIndex==0 && Channel->ChType==CHTYPE_Control )
		{
			// The client has opened initial channel.
			debugf( NAME_DevNet, TEXT("NotifyAcceptingChannel Control %i server %s: Accepted"), Channel->ChIndex, GetFullName() );
			return 1;
		}
		else if( Channel->ChType==CHTYPE_File )
		{
			// The client is going to request a file.
			debugf( NAME_DevNet, TEXT("NotifyAcceptingChannel File %i server %s: Accepted"), Channel->ChIndex, GetFullName() );
			return 1;
		}
		else
		{
			// Client can't open any other kinds of channels.
			debugf( NAME_DevNet, TEXT("NotifyAcceptingChannel %i %i server %s: Refused"), Channel->ChType, Channel->ChIndex, GetFullName() );
			return 0;
		}
	}
	unguard;
}

//
// Welcome a new player joining this server.
//
#if UNICODE
void ULevel::WelcomePlayer( UNetConnection* Connection, TCHAR* Optional )
#else
void ULevel::WelcomePlayer( UNetConnection* Connection, char* Optional )
#endif
{
	guard(ULevel::WelcomePlayer);

	Connection->PackageMap->Copy( Connection->Driver->MasterMap );
	Connection->SendPackageMap();
	if( Optional[0] )
		Connection->Logf( TEXT("WELCOME LEVEL=%s LONE=%i %s"), GetOuter()->GetName(), GetLevelInfo()->bLonePlayer, Optional );
	else
		Connection->Logf( TEXT("WELCOME LEVEL=%s LONE=%i"), GetOuter()->GetName(), GetLevelInfo()->bLonePlayer );
	Connection->FlushNet();

	unguard;
}

//
// Received text on the control channel.
//
void ULevel::NotifyReceivedText( UNetConnection* Connection, const TCHAR* Text )
{
	guard(ULevel::NotifyReceivedText);
	if( ParseCommand(&Text,TEXT("USERFLAG")) )
	{
		Connection->UserFlags = appAtoi(Text);
	}
	else if( NetDriver->ServerConnection )
	{
		// We are the client.
		debugf( NAME_DevNet, TEXT("Level client received: %s"), Text );
		if( ParseCommand(&Text,TEXT("FAILURE")) )
		{
			// Return to entry.
			check(Engine->Client->Viewports.Num());
			Engine->SetClientTravel( Engine->Client->Viewports(0), TEXT("?failed"), 0, TRAVEL_Absolute );
		}
	}
	else
	{
		// We are the server.
		debugf( NAME_DevNet, TEXT("Level server received: %s"), Text );
		if( ParseCommand(&Text,TEXT("HELLO")) )
		{
			// Versions.
			INT RemoteMinVer=219, RemoteVer=219;
			Parse( Text, TEXT("MINVER="), RemoteMinVer );
			Parse( Text, TEXT("VER="),    RemoteVer    );

			if( RemoteVer<ENGINE_MIN_NET_VERSION || RemoteMinVer>ENGINE_VERSION )
			{
				Connection->Logf( TEXT("UPGRADE MINVER=%i VER=%i"), ENGINE_MIN_NET_VERSION, ENGINE_VERSION );
				Connection->FlushNet();
				Connection->State = USOCK_Closed;
				return;
			}
			Connection->NegotiatedVer = Min(RemoteVer,ENGINE_VERSION);

			INT Stats = GetLevelInfo()->Game->bWorldLog;
			Connection->Challenge = appCycles();
			Connection->Logf( TEXT("CHALLENGE VER=%i CHALLENGE=%i STATS=%i"), Connection->NegotiatedVer, Connection->Challenge, Stats );
			Connection->FlushNet();
		}
		else if( ParseCommand(&Text,TEXT("NETSPEED")) )
		{
			INT Rate = appAtoi(Text);
			Connection->CurrentNetSpeed = Clamp( Rate, 1800, NetDriver->MaxClientRate );
			debugf( TEXT("Client netspeed is %i"), Connection->CurrentNetSpeed );
		}
		else if( ParseCommand(&Text,TEXT("HAVE")) )
		{
			// Client specifying his generation.
			FGuid Guid(0,0,0,0);
			Parse( Text, TEXT("GUID=" ), Guid );
			for( TArray<FPackageInfo>::TIterator It(Connection->PackageMap->List); It; ++It )
				if( It->Guid==Guid )
					Parse( Text, TEXT("GEN=" ), It->RemoteGeneration );
		}
		else if( ParseCommand( &Text, TEXT("SKIP") ) )
		{
			FGuid Guid(0,0,0,0);
			Parse( Text, TEXT("GUID=" ), Guid );
			if( Connection->PackageMap )
			{
				for( INT i=0;i<Connection->PackageMap->List.Num();i++ )
					if( Connection->PackageMap->List(i).Guid == Guid )
					{
						debugf( TEXT("User skipped download of '%s'"), *Connection->PackageMap->List(i).URL );
						Connection->PackageMap->List.Remove( i );
						break;
					}
			}
		}
		else if( ParseCommand(&Text,TEXT("LOGIN")) )
		{
			// Admit or deny the player here.
			INT Response=0;
			if
			(	!Parse(Text,TEXT("RESPONSE="),Response)
			||	Engine->ChallengeResponse(Connection->Challenge)!=Response )
			{
				Connection->Logf( TEXT("FAILURE CHALLENGE") );
				Connection->FlushNet();
				Connection->State = USOCK_Closed;
				return;
			}
			TCHAR Str[1024]=TEXT("");
			FString Error, FailCode;
			Parse( Text, TEXT("URL="), Str, ARRAY_COUNT(Str) );
			Connection->RequestURL = Str;
			debugf( NAME_DevNet, TEXT("Login request: %s"), *Connection->RequestURL );
			const TCHAR* Tmp;
			for( Tmp=Str; *Tmp && *Tmp!='?'; Tmp++ );
			GetLevelInfo()->Game->eventPreLogin( Tmp, Connection->LowLevelGetRemoteAddress(), Error, FailCode );
			if( Error!=TEXT("") )
			{
				debugf( NAME_DevNet, TEXT("PreLogin failure: %s (%s)"), *Error, *FailCode );
				Connection->Logf( TEXT("FAILURE %s"), *Error );
				if( (*FailCode)[0] )
					Connection->Logf( TEXT("FAILCODE %s"), *FailCode );
				Connection->FlushNet();
				Connection->State = USOCK_Closed;
				return;
			}
			WelcomePlayer( Connection );
		}
		else if( ParseCommand(&Text,TEXT("JOIN")) && !Connection->Actor )
		{
			// Finish computing the package map.
			Connection->PackageMap->Compute();

			// Spawn the player-actor for this network player.
			FString Error;
			debugf( NAME_DevNet, TEXT("Join request: %s"), *Connection->RequestURL );
			Connection->Actor = SpawnPlayActor( Connection, ROLE_AutonomousProxy, FURL(NULL,*Connection->RequestURL,TRAVEL_Absolute), Error );
			if( !Connection->Actor )
			{
				// Failed to connect.
				debugf( NAME_DevNet, TEXT("Join failure: %s"), *Error );
				Connection->Logf( TEXT("FAILURE %s"), *Error );
				Connection->FlushNet();
				Connection->State = USOCK_Closed;
			}
			else
			{
				// Successfully in game.
				debugf( NAME_DevNet, TEXT("Join succeeded: %s"), *Connection->Actor->PlayerReplicationInfo->PlayerName );
			}
		}
	}
	unguard;
}

//
// Called when a file receive is about to begin.
//
void ULevel::NotifyReceivedFile( UNetConnection* Connection, INT PackageIndex, const TCHAR* Error, UBOOL Skipped )
{
	guard(ULevel::NotifyReceivingFile);
	appErrorf( TEXT("Level received unexpected file") );
	unguard;
}

//
// Called when other side requests a file.
//
UBOOL ULevel::NotifySendingFile( UNetConnection* Connection, FGuid Guid )
{
	guard(ULevel::NotifySendingFile);
	if( NetDriver->ServerConnection )
	{
		// We are the client.
		debugf( NAME_DevNet, TEXT("Server requested file: Refused") );
		return 0;
	}
	else
	{
		// We are the server.
		debugf( NAME_DevNet, TEXT("Client requested file: Allowed") );
		return 1;
	}
	unguard;
}

/*-----------------------------------------------------------------------------
	Clock.
-----------------------------------------------------------------------------*/

void ULevel::UpdateTime(ALevelInfo* Info)
{
	appSystemTime( Info->Year, Info->Month, Info->DayOfWeek, Info->Day, Info->Hour, Info->Minute, Info->Second, Info->Millisecond );
}


/*-----------------------------------------------------------------------------
	Sound Occlusion
-----------------------------------------------------------------------------*/

UBOOL ULevel::IsAudibleAt( FVector SoundLocation, FVector ListenerLocation, AActor* SoundActor, ESoundOcclusion SoundOcclusion )
{
	guard(ULevel::IsAudibleAt);

	if( SoundActor == NULL )
		SoundOcclusion = OCCLUSION_BSP;
	else if( SoundActor->IsA(AMover::StaticClass()) )
		SoundOcclusion = OCCLUSION_None;

	FCheckResult Hit;
	switch ( SoundOcclusion )
	{
	case OCCLUSION_StaticMeshes:
		return SingleLineCheck( Hit, SoundActor, SoundLocation, ListenerLocation, TRACE_World | TRACE_StopAtFirstHit );
		break;
	case OCCLUSION_Default:
	case OCCLUSION_BSP:
		return Model->FastLineCheck( SoundLocation, ListenerLocation );
		break;
	case OCCLUSION_None:
	default:
		return 1;
	}

	return 0;
	unguard;
}

#define ZONE_FACTOR 0.85
FLOAT ULevel::CalculateRadiusMultiplier( INT Zone1, INT Zone2 )
{
	guard(AActor::CalculateRadiusMultiplier);

	INT Distance = ZoneDist[Zone1][Zone2];
	return appPow( ZONE_FACTOR, Distance * Distance );

	unguard;
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/

