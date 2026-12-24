/*=============================================================================
	UnTerrain.cpp: Unreal objects
	Copyright 1997-2000 Epic Games, Inc. All Rights Reserved.

	Revision history:
		* Created by Jack Porter
=============================================================================*/

#include "EnginePrivate.h"
#include <math.h>

#include "UnRenderPrivate.h"

// The retail terrain is cut into sectors of 16 by 16 quads (ATerrainInfo::SetupSectors, stock 0x104620e0).
#define TERRAINSECTORSIZE 16

#ifndef CONSOLE
extern ENGINE_API FTerrainTools		GTerrainTools;
extern ENGINE_API FRebuildTools		GRebuildTools;
#endif

// Only the modes we need to know about are duplicated here.
enum EEditorMode
{
	EM_TerrainEdit		= 28,	// Terrain editing.
};

// Terrain sector sorting.
static INT IntSortOrder = 1;
static INT Compare(INT& A,INT& B)
{
	return (A - B) * IntSortOrder;
}

/*------------------------------------------------------------------------------
    UTerrainSector Implementation.
------------------------------------------------------------------------------*/

UTerrainSector::UTerrainSector( ATerrainInfo* InInfo, INT InOffsetX, INT InOffsetY, INT InQuadsX, INT InQuadsY )
:	Info		( InInfo )
,	QuadsX		( InQuadsX )
,	QuadsY		( InQuadsY )
,	OffsetX		( InOffsetX )
,	OffsetY		( InOffsetY )
{
	// (Stock 0x10461c70.)
	guard(UTerrainSector::UTerrainSector);
	unguard;
}

//
// (Stock 0x10461d80. The file holds the sector's place, its eight corners, its lights with their visibility
// bitmaps and its vertex colours; the vertex buffer and the passes are made after loading.)
//
void UTerrainSector::Serialize(FArchive& Ar)
{
	guard(UTerrainSector::Serialize);
	Super::Serialize(Ar);

	if( Ar.Ver() < 94 )
	{
		// UTerrainSector used to be a UPrimitive
		FBox TempBox;
		FSphere TempSphere;
		Ar << TempBox << TempSphere;
	}

	Ar	<< Info;

	Ar 	<< QuadsX << QuadsY
		<< OffsetX << OffsetY;

	if( !Ar.IsLoading() && !Ar.IsSaving() )
		Ar << RenderPasses;

	for( INT i=0;i<8;i++ )
		Ar << Bounds[i];

	Ar << LightInfos;

	if(Ar.Ver() < 89)
	{
		if( Ar.IsLoading() )
		{
			// The colours used to be an object of their own.
			UVertexStreamCOLOR*	TempStream = NULL;
			Ar << TempStream;
			LightColorStream.Colors.Empty( TempStream->ColorData.Num() );
			LightColorStream.Colors.Add( TempStream->ColorData.Num() );
			appMemcpy( &LightColorStream.Colors(0), &TempStream->ColorData(0), TempStream->ColorData.Num() * sizeof(FColor) );
			LightColorStream.Revision = TempStream->Revision;
		}
	}
	else
		Ar << LightColorStream;

	if( GIsEditor && !Ar.IsLoading() && !Ar.IsSaving() )
		Ar	<< CompleteIndexBuffer 
			<< CompleteNumTriangles 
			<< CompleteNumIndices 
			<< CompleteMinIndex 
			<< CompleteMaxIndex;

	unguard;
}

// (Stock 0x1045f740.)
void UTerrainSector::PostLoad()
{
	guard(UTerrainSector::PostLoad);
	Super::PostLoad();
	UpdateVertexBuffer();
	unguard;	
}

// (Stock 0x10462020.)
void UTerrainSector::Destroy()
{
	guard(UTerrainSector::Destroy);
	Super::Destroy();

	for(INT ProjectorIndex = 0;ProjectorIndex < Projectors.Num();ProjectorIndex++)
	{
		Projectors(ProjectorIndex)->RenderInfo->RemoveReference();
		delete Projectors(ProjectorIndex);
	}

	unguard;
}

// (Stock 0x10455bf0.)
INT UTerrainSector::GetGlobalVertex( INT x, INT y )
{
	return (x+OffsetX)+(y+OffsetY)*Info->HeightmapX;
}

// (Stock 0x10314080.)
INT UTerrainSector::GetLocalVertex( INT x, INT y )
{
	return x + y*(QuadsX+1);
}

//
// Makes the sector's vertex buffer, its bounds and, for every layer of the terrain, the triangles the layer
// draws in this sector. (Stock 0x1045d380.)
//
void UTerrainSector::UpdateVertexBuffer()
{
	guard(UTerrainSector::UpdateVertexBuffer);

	if( !Info->TerrainMap )
		return;

	Info->TerrainMap->Mips(0).DataArray.Load();

	// A pass for every layer: is the layer anywhere in the sector, and does it cover the sector whole?
	INT Layer;
	for( Layer=0;Layer<ARRAY_COUNT(Info->Layers);Layer++ )
	{
		if( !Info->Layers[Layer].AlphaMap || !Info->Layers[Layer].Texture )
			break;

		if( RenderPasses.Num() <= Layer )
			new(RenderPasses) FTerrainSectorRenderPass;

		Info->Layers[Layer].AlphaMap->Mips(0).DataArray.Load();

		UBOOL	AllZero = 1,
				AllOpaque = !Info->Layers[Layer].Texture->RequiresSorting();

		for( INT y=0;y<=QuadsY;y++ )
		{
			for( INT x=0;x<=QuadsX;x++ )
			{
				BYTE	Alpha = Info->GetLayerAlpha( OffsetX+x, OffsetY+y, Layer );
				if( Alpha != 255 )
					AllOpaque = 0;
				if( Alpha != 0 )
					AllZero = 0;
				if( !AllZero && !AllOpaque )
					goto LayerDone;
			}
		}

		// Nothing shows of the layers under a layer that covers the sector.
		if( AllOpaque )
			for( INT i=0;i<Layer;i++ )
				RenderPasses(i).Visible = 0;

	LayerDone:
		RenderPasses(Layer).Visible		= !AllZero;
		RenderPasses(Layer).AlphaMap	= Info->Layers[Layer].AlphaMap;
		RenderPasses(Layer).Texture		= Info->Layers[Layer].Texture;
	}

	while( RenderPasses.Num() > Layer )
		RenderPasses.Remove( RenderPasses.Num()-1 );
#if !U2_STOCK_ABI
	HasMergedPasses = 0;
#endif

	// The triangles of each pass, from the top layer down: a quad is left out where a layer above covers it.
	for( INT Pass=RenderPasses.Num()-1;Pass>=0;Pass-- )
	{
		FTerrainSectorRenderPass&	RenderPass = RenderPasses(Pass);

		RenderPass.Indices.Indices.Empty();
		if( !RenderPass.Visible )
			continue;

		RenderPass.Indices.Revision++;
		RenderPass.NumTriangles = 0;

		UTexture*	AlphaMap = RenderPass.AlphaMap;

		for( INT y=0;y<QuadsY;y++ )
		{
			for( INT x=0;x<QuadsX;x++ )
			{
				UBOOL	Visible = Info->GetQuadVisibilityBitmap( OffsetX+x, OffsetY+y );

				_WORD	V1 = GetLocalVertex(x,y),
						V2 = V1+1,
						V3 = GetLocalVertex(x,y+1),
						V4 = V3+1;

				BYTE	A1 = Info->GetLayerAlpha( OffsetX+x,   OffsetY+y,   -2, AlphaMap ),
						A2 = Info->GetLayerAlpha( OffsetX+x+1, OffsetY+y,   -2, AlphaMap ),
						A4 = Info->GetLayerAlpha( OffsetX+x+1, OffsetY+y+1, -2, AlphaMap ),
						A3 = Info->GetLayerAlpha( OffsetX+x,   OffsetY+y+1, -2, AlphaMap );

				// Is the quad under an opaque quad of a layer above?
				UBOOL	Covered = 0;
				if( Visible )
				{
					for( INT Other=Pass+1;Other<RenderPasses.Num();Other++ )
					{
						FTerrainSectorRenderPass&	OtherPass = RenderPasses(Other);
						if(	OtherPass.Visible
						&&	Info->GetLayerAlpha( OffsetX+x,   OffsetY+y,   -2, OtherPass.AlphaMap ) == 255
						&&	Info->GetLayerAlpha( OffsetX+x+1, OffsetY+y,   -2, OtherPass.AlphaMap ) == 255
						&&	Info->GetLayerAlpha( OffsetX+x+1, OffsetY+y+1, -2, OtherPass.AlphaMap ) == 255
						&&	Info->GetLayerAlpha( OffsetX+x,   OffsetY+y+1, -2, OtherPass.AlphaMap ) == 255
						&&	!OtherPass.Texture->RequiresSorting() )
						{
							Covered = 1;
							break;
						}
					}
				}

				if( !Visible || Covered )
					continue;

				if( !Info->GetEdgeTurnBitmap( OffsetX+x, OffsetY+y ) )
				{
					// 134, 142
					if( A1 || A4 || A3 )
					{
						RenderPass.Indices.Indices.AddItem( V1 );
						RenderPass.Indices.Indices.AddItem( V3 );
						RenderPass.Indices.Indices.AddItem( V4 );
						RenderPass.NumTriangles++;
					}
					if( A1 || A2 || A4 )
					{
						RenderPass.Indices.Indices.AddItem( V1 );
						RenderPass.Indices.Indices.AddItem( V4 );
						RenderPass.Indices.Indices.AddItem( V2 );
						RenderPass.NumTriangles++;
					}
				}
				else
				{
					// 132, 342
					if( A1 || A2 || A3 )
					{
						RenderPass.Indices.Indices.AddItem( V1 );
						RenderPass.Indices.Indices.AddItem( V3 );
						RenderPass.Indices.Indices.AddItem( V2 );
						RenderPass.NumTriangles++;
					}
					if( A3 || A2 || A4 )
					{
						RenderPass.Indices.Indices.AddItem( V3 );
						RenderPass.Indices.Indices.AddItem( V4 );
						RenderPass.Indices.Indices.AddItem( V2 );
						RenderPass.NumTriangles++;
					}
				}
			}
		}

		RenderPass.NumIndices = RenderPass.Indices.Indices.Num();
		RenderPass.MinIndex = MAXINT;
		RenderPass.MaxIndex = 0;
		for( INT i=0;i<RenderPass.NumIndices;i++ )
		{
			if( RenderPass.Indices.Indices(i) < RenderPass.MinIndex )
				RenderPass.MinIndex = RenderPass.Indices.Indices(i);
			if( RenderPass.Indices.Indices(i) > RenderPass.MaxIndex )
				RenderPass.MaxIndex = RenderPass.Indices.Indices(i);
		}

		if( !RenderPass.NumIndices )
		{
			RenderPass.Indices.Indices.Empty();
			RenderPass.Visible = 0;
		}
	}

	// The vertices: position and normal, the heightmap coordinates for the layers' textures and the place in
	// the terrain (0 to 1) for the alpha maps.
	VertexStream.Vertices.Empty();
	VertexStream.Vertices.AddZeroed( (QuadsY+1)*(QuadsX+1) );

	UBOOL	NewColors = 0;
	if( LightColorStream.Colors.Num() != (QuadsY+1)*(QuadsX+1) )
	{
		LightColorStream.Colors.Empty();
		LightColorStream.Colors.AddZeroed( (QuadsY+1)*(QuadsX+1) );
		NewColors = 1;
	}

	INT	MaxHeight = 0,
		MinHeight = MAXINT,
		VertexIndex = 0;
	for( INT y=0;y<=QuadsY;y++ )
	{
		for( INT x=0;x<=QuadsX;x++ )
		{
			INT	Height = Info->GetHeightmap( OffsetX+x, OffsetY+y );
			if( Height < MinHeight )
				MinHeight = Height;
			if( Height > MaxHeight )
				MaxHeight = Height;

			FTerrainVertex&	Vertex = VertexStream.Vertices(VertexIndex);
			Vertex.Position	= Info->Vertices( GetGlobalVertex(x,y) );
			Vertex.Normal	= Info->GetVertexNormal( OffsetX+x, OffsetY+y );
			Vertex.U		= OffsetX+x;
			Vertex.V		= OffsetY+y;
			Vertex.U2		= (OffsetX+x + 0.5f) / Info->HeightmapX;
			Vertex.V2		= (OffsetY+y + 0.5f) / Info->HeightmapY;

			if( NewColors )
				LightColorStream.Colors(VertexIndex) = FColor(255,255,255,255);

			VertexIndex++;
		}
	}
	VertexStream.Revision++;
	if( NewColors )
		LightColorStream.Revision++;

	// The corners of the sector's box, at its lowest and at its highest height.
	Bounds[0] = FVector( OffsetX,        OffsetY,        MinHeight ).TransformPointBy( Info->ToWorld );
	Bounds[1] = FVector( OffsetX+QuadsX, OffsetY,        MinHeight ).TransformPointBy( Info->ToWorld );
	Bounds[2] = FVector( OffsetX,        OffsetY+QuadsY, MinHeight ).TransformPointBy( Info->ToWorld );
	Bounds[3] = FVector( OffsetX+QuadsX, OffsetY+QuadsY, MinHeight ).TransformPointBy( Info->ToWorld );
	Bounds[4] = FVector( OffsetX,        OffsetY,        MaxHeight ).TransformPointBy( Info->ToWorld );
	Bounds[5] = FVector( OffsetX+QuadsX, OffsetY,        MaxHeight ).TransformPointBy( Info->ToWorld );
	Bounds[6] = FVector( OffsetX,        OffsetY+QuadsY, MaxHeight ).TransformPointBy( Info->ToWorld );
	Bounds[7] = FVector( OffsetX+QuadsX, OffsetY+QuadsY, MaxHeight ).TransformPointBy( Info->ToWorld );

	// The editor's index buffer of the whole sector (wireframe).
	if( GIsEditor )
	{
		CompleteIndexBuffer.Indices.Empty();
		CompleteIndexBuffer.Revision++;
		CompleteNumTriangles = 0;
		for( INT y=0;y<QuadsY;y++ )
		{
			for( INT x=0;x<QuadsX;x++ )
			{
				_WORD	V1 = GetLocalVertex(x,y),
						V2 = V1+1,
						V3 = GetLocalVertex(x,y+1),
						V4 = V3+1;

				if( !Info->GetEdgeTurnBitmap( OffsetX+x, OffsetY+y ) )
				{
					CompleteIndexBuffer.Indices.AddItem( V1 );
					CompleteIndexBuffer.Indices.AddItem( V3 );
					CompleteIndexBuffer.Indices.AddItem( V4 );
					CompleteIndexBuffer.Indices.AddItem( V1 );
					CompleteIndexBuffer.Indices.AddItem( V4 );
					CompleteIndexBuffer.Indices.AddItem( V2 );
				}
				else
				{
					CompleteIndexBuffer.Indices.AddItem( V1 );
					CompleteIndexBuffer.Indices.AddItem( V3 );
					CompleteIndexBuffer.Indices.AddItem( V2 );
					CompleteIndexBuffer.Indices.AddItem( V3 );
					CompleteIndexBuffer.Indices.AddItem( V4 );
					CompleteIndexBuffer.Indices.AddItem( V2 );
				}
				CompleteNumTriangles += 2;
			}
		}

		CompleteNumIndices = CompleteIndexBuffer.Indices.Num();
		CompleteMinIndex = MAXINT;
		CompleteMaxIndex = 0;
		for( INT i=0;i<CompleteNumIndices;i++ )
		{
			if( CompleteIndexBuffer.Indices(i) < CompleteMinIndex )
				CompleteMinIndex = CompleteIndexBuffer.Indices(i);
			if( CompleteIndexBuffer.Indices(i) > CompleteMaxIndex )
				CompleteMaxIndex = CompleteIndexBuffer.Indices(i);
		}
	}

	// The centre and radius: the middle of the sector's base.
	FVector	P00 = Info->Vertices( GetGlobalVertex(0,0) ),
			PX  = Info->Vertices( GetGlobalVertex(QuadsX,0) ),
			PY  = Info->Vertices( GetGlobalVertex(0,QuadsY) );
	Location = P00 + (PY - P00) / 2 + (PX - P00) / 2;
	Radius = FDist( P00, Location );

	// The decorations of the sector.
	for( INT SectorIndex=0;SectorIndex<Info->Sectors.Num();SectorIndex++ )
	{
		if( Info->Sectors(SectorIndex) == this )
		{
			Info->UpdateDecorations( SectorIndex );
			break;
		}
	}

	unguard;
}

#if !U2_STOCK_ABI
//
// The triangles of a terrain whose merged passes are made.
//
struct FTerrainMergeTriangle
{
	UTerrainSector*	Sector;
	_WORD			Indices[3];
	DWORD			Shown;		// the layers it shows, a bit each
};
static TArray<FTerrainMergeTriangle> GTerrainMergeTriangles;

struct FTerrainLayerSet
{
	DWORD	Layers;
	INT		Triangles;
};

//
// UTerrainSector::CollectMergeTriangles - adds the sector's triangles, with the layers whose passes draw them.
//
void UTerrainSector::CollectMergeTriangles()
{
	guard(UTerrainSector::CollectMergeTriangles);

	// UpdateVertexBuffer goes over the quads in this order for every pass: the next triangle of each pass is here or later.
	INT Next[ARRAY_COUNT(Info->Layers)];
	appMemzero( Next, sizeof(Next) );
	check( RenderPasses.Num() <= ARRAY_COUNT(Next) );

	for( INT y=0; y<QuadsY; y++ )
	{
		for( INT x=0; x<QuadsX; x++ )
		{
			const UBOOL	Turned	= Info->GetEdgeTurnBitmap( OffsetX+x, OffsetY+y ) ? 1 : 0;
			const _WORD	V1		= GetLocalVertex( x, y ),
						V2		= V1+1,
						V3		= GetLocalVertex( x, y+1 ),
						V4		= V3+1;
			const _WORD	Triangles[2][2][3] = { { { V1, V3, V4 }, { V1, V4, V2 } }, { { V1, V3, V2 }, { V3, V4, V2 } } };

			for( INT Tri=0; Tri<2; Tri++ )
			{
				DWORD Shown = 0;
				for( INT Pass=0; Pass<RenderPasses.Num(); Pass++ )
				{
					TArray<_WORD>& Indices = RenderPasses(Pass).Indices.Indices;
					if( RenderPasses(Pass).Visible && Next[Pass] < Indices.Num() && appMemcmp( &Indices(Next[Pass]), Triangles[Turned][Tri], sizeof(Triangles[0][0]) ) == 0 )
					{
						Shown |= (DWORD)1 << Pass;
						Next[Pass] += 3;
					}
				}
				if( Shown )
				{
					FTerrainMergeTriangle& Triangle = GTerrainMergeTriangles( GTerrainMergeTriangles.Add() );
					Triangle.Sector	= this;
					Triangle.Shown	= Shown;
					appMemcpy( Triangle.Indices, Triangles[Turned][Tri], sizeof(Triangle.Indices) );
				}
			}
		}
	}

	for( INT Pass=0; Pass<RenderPasses.Num(); Pass++ )
		check( !RenderPasses(Pass).Visible || Next[Pass] == RenderPasses(Pass).Indices.Indices.Num() );

	unguard;
}

//
// ATerrainInfo::GenerateMergedPasses - makes the sectors' merged passes. A set of layers that many triangles show is
// blended in one pass; every set is a draw call, so the triangles of the others have a pass for each layer, which the
// sets have in common.
//
void ATerrainInfo::GenerateMergedPasses( INT MaxLayers )
{
	guard(ATerrainInfo::GenerateMergedPasses);

	for( INT s=0; s<Sectors.Num(); s++ )
	{
		Sectors(s)->MergedPasses.Empty();
		Sectors(s)->HasMergedPasses = 1;
		Sectors(s)->CollectMergeTriangles();
	}

	// The sets, those of the most triangles first.
	TArray<FTerrainLayerSet> Sets;
	for( INT i=0; i<GTerrainMergeTriangles.Num(); i++ )
	{
		INT s = 0;
		while( s<Sets.Num() && Sets(s).Layers != GTerrainMergeTriangles(i).Shown )
			s++;
		if( s == Sets.Num() )
		{
			Sets.Add();
			Sets(s).Layers		= GTerrainMergeTriangles(i).Shown;
			Sets(s).Triangles	= 0;
		}
		Sets(s).Triangles++;
		for( ; s>0 && Sets(s-1).Triangles < Sets(s).Triangles; s-- )
			Exchange( Sets(s-1), Sets(s) );
	}

	for( INT i=0; i<GTerrainMergeTriangles.Num(); i++ )
	{
		const FTerrainMergeTriangle& Triangle = GTerrainMergeTriangles(i);
		INT s = 0;
		while( Sets(s).Layers != Triangle.Shown )
			s++;

		INT NumShown = 0;
		for( INT l=0; l<ARRAY_COUNT(Layers); l++ )
			if( Triangle.Shown & ((DWORD)1 << l) )
				NumShown++;
		const UBOOL Merge = NumShown <= MaxLayers && Sets(s).Triangles >= GTerrainMergeTriangles.Num() / 20;

		TArray<FTerrainMergedPass>& Passes = Triangle.Sector->MergedPasses;
		for( INT l=0; l<ARRAY_COUNT(Layers); l++ )
		{
			const DWORD PassLayers = Merge ? Triangle.Shown : Triangle.Shown & ((DWORD)1 << l);
			if( !PassLayers )
				continue;

			// The order of the bits keeps a triangle's layers in theirs.
			INT p = 0;
			while( p<Passes.Num() && Passes(p).Layers != PassLayers )
				p++;
			if( p == Passes.Num() )
			{
				FTerrainMergedPass* Pass = new(Passes) FTerrainMergedPass;
				Pass->Layers			= PassLayers;
				Pass->MinIndex			= MAXINT;
				Pass->MaxIndex			= 0;
				Pass->Indices.Revision	= 1;	// a render device takes 0 as uploaded
				for( ; p>0 && Passes(p-1).Layers > PassLayers; p-- )
					Exchange( Passes(p-1), Passes(p) );
			}
			for( INT v=0; v<3; v++ )
			{
				Passes(p).Indices.Indices.AddItem( Triangle.Indices[v] );
				Passes(p).MinIndex = Min<INT>( Passes(p).MinIndex, Triangle.Indices[v] );
				Passes(p).MaxIndex = Max<INT>( Passes(p).MaxIndex, Triangle.Indices[v] );
			}
			if( Merge )
				break;
		}
	}
	GTerrainMergeTriangles.Empty();

	unguard;
}
#endif

void UTerrainSector::StaticLight( UBOOL Force )
{
	// (Stock 0x10457fa0.)
	if( !Force )
	{
		UBOOL TerrainLightingChanged = 0;
		for( INT light=0; light<LightInfos.Num();light++ )
		{
			if( LightInfos(light).LightActor && (LightInfos(light).LightActor->bDynamicLight || LightInfos(light).LightActor->bLightChanged) )
			{
				TerrainLightingChanged = 1;
				break;
			}
		}
		if( !TerrainLightingChanged )
			return;
	}

	// Set ambient color
	AZoneInfo* ZoneActor = Info->Region.Zone;
#if U2_RETAIL
	// (Stock 0x10458006: the zone's ambient times the level's Brightness, not halved; lights below not halved either.)
	FPlane	AbmientColor = FGetHSV( ZoneActor->AmbientHue, ZoneActor->AmbientSaturation, ZoneActor->AmbientBrightness ) * ZoneActor->Level->Brightness;
#else
	FPlane	AbmientColor = FGetHSV( ZoneActor->AmbientHue, ZoneActor->AmbientSaturation, ZoneActor->AmbientBrightness ) * ZoneActor->Level->Brightness * 0.5f;
#endif

	for(INT VertexIndex = 0;VertexIndex < LightColorStream.Colors.Num();VertexIndex++)
		LightColorStream.Colors(VertexIndex) =
			FColor((BYTE) Min<INT>(255*AbmientColor.X,255),(BYTE) Min<INT>(255*AbmientColor.Y,255),(BYTE) Min<INT>(255*AbmientColor.Z,255), 255);

	for( INT InfoIndex=0; InfoIndex<LightInfos.Num();InfoIndex++ )
	{
		TArray<BYTE>&	VisibilityBitmap = LightInfos(InfoIndex).VisibilityBitmap;
		INT				BitmapIndex = 0;
		BYTE			BitMask = 1;

		FDynamicLight Light( LightInfos(InfoIndex).LightActor );
		for(INT VertexIndex = 0;VertexIndex < LightColorStream.Colors.Num();VertexIndex++)
		{
			if(VisibilityBitmap(BitmapIndex) & BitMask)
#if U2_RETAIL
				LightColorStream.Colors(VertexIndex) += FColor(Light.Color * Light.SampleIntensity(VertexStream.Vertices(VertexIndex).Position, VertexStream.Vertices(VertexIndex).Normal));	// (stock 0x10458196)
#else
				LightColorStream.Colors(VertexIndex) += FColor(Light.Color * Light.SampleIntensity(VertexStream.Vertices(VertexIndex).Position, VertexStream.Vertices(VertexIndex).Normal) * 0.5f);
#endif

			BitMask <<= 1;

			if(!BitMask)
			{
				BitmapIndex++;
				BitMask = 1;
			}
		}
	}

	LightColorStream.Revision++;
}

static inline INT CheckVertexForProjector( FVector& V, FPlane* FrustumPlanes )
{
	INT Result=0;
	if( FrustumPlanes[0].PlaneDot(V) <= 0 )
		Result |= 1;
	if( FrustumPlanes[1].PlaneDot(V) <= 0 )
		Result |= 2;
	if( FrustumPlanes[2].PlaneDot(V) <= 0 )
		Result |= 4;
	if( FrustumPlanes[3].PlaneDot(V) <= 0 )
		Result |= 8;
	if( FrustumPlanes[4].PlaneDot(V) <= 0 )
		Result |= 16;
	if( FrustumPlanes[5].PlaneDot(V) <= 0 )
		Result |= 32;
	return Result;
}

// Projectors.
void UTerrainSector::AttachProjector(AProjector* Projector,FProjectorRenderInfo* RenderInfo,INT MinQuadX,INT MinQuadY,INT MaxQuadX,INT MaxQuadY)
{
	guard(UTerrainSector::AttachProjector);


	// Remove any old projectors.

	for(INT ProjectorIndex = 0;ProjectorIndex < Projectors.Num();ProjectorIndex++)
	{
		if(!Projectors(ProjectorIndex)->RenderInfo->Render(Projector->Level->TimeSeconds))
		{
			delete Projectors(ProjectorIndex);
			Projectors.Remove(ProjectorIndex--);
		}
	}

	// Create the projector with the vertices for MinQuadX,MinQuadY -> MaxQuadX,MaxQuadY.

	FStaticProjectorInfo*	ProjectorInfo = new(TEXT("Terrain FStaticProjectorInfo")) FStaticProjectorInfo;
	FVector					WorldDirection = RenderInfo->Projector->Rotation.Vector();
	FLOAT					InvMaxTraceDistance = 1.0f / RenderInfo->Projector->MaxTraceDistance;

	for(INT Y = MinQuadY;Y <= MaxQuadY + 1;Y++)
	{
		for(INT X = MinQuadX;X <= MaxQuadX + 1;X++)
		{
			FStaticProjectorVertex*	DestVertex = new(ProjectorInfo->Vertices) FStaticProjectorVertex;

#if TERRAIN_MEM
			DestVertex->WorldPosition = Info->GetVertexFromStreamData(X + OffsetX, Y + OffsetY)->Position; // Changed by Demiurge (TerrainMem)
#else
			DestVertex->WorldPosition = Info->Vertices(GetGlobalVertex(X,Y));
#endif

			FLOAT	DirectionalAttenuation = 1.0f;

			if(!(RenderInfo->ProjectorFlags & PRF_ProjectOnBackfaces))
				DirectionalAttenuation = Max(Info->GetVertexNormal(X+OffsetX,Y+OffsetY) | -WorldDirection,0.0f);

			FLOAT	DistanceAttenuation = 1.0f;

			if(RenderInfo->ProjectorFlags & PRF_Gradient)
				DistanceAttenuation = Clamp(1.0f - ((DestVertex->WorldPosition - RenderInfo->Projector->Location) | WorldDirection) * InvMaxTraceDistance,0.0f,1.0f);

			DestVertex->Attenuation = DirectionalAttenuation * DistanceAttenuation;
		}
	}

	// Work out which quads this projector intersects.

	for(INT Y = MinQuadY;Y <= MaxQuadY;Y++)
	{
		for(INT X = MinQuadX;X <= MaxQuadX;X++)
		{
#if TERRAIN_MEM
			if( !Info->GetQuadVisibilityBitmap( X+OffsetX, Y+OffsetY ) )
				continue;
#endif
			
			// global vertex offsets
#if TERRAIN_MEM
			FVector V1 = Info->GetVertexFromStreamData(X + OffsetX, Y + OffsetY)->Position;
			FVector V2 = Info->GetVertexFromStreamData(X+1 + OffsetX, Y + OffsetY)->Position;
			FVector V3 = Info->GetVertexFromStreamData(X+1 + OffsetX, Y+1 + OffsetY)->Position;
			FVector V4 = Info->GetVertexFromStreamData(X+OffsetX, Y+1+OffsetY)->Position;
#else
			INT gv1 = GetGlobalVertex(X,Y);
			INT gv2 = gv1+1;
			INT gv3 = GetGlobalVertex(X+1,Y+1);
			INT gv4 = gv3-1;

			FVector V1 = Info->Vertices(gv1);
			FVector V2 = Info->Vertices(gv2);
			FVector V3 = Info->Vertices(gv3);
			FVector V4 = Info->Vertices(gv4);
#endif

			INT O1 = CheckVertexForProjector( V1, Projector->FrustumPlanes );
			INT O2 = CheckVertexForProjector( V2, Projector->FrustumPlanes );
			INT O3 = CheckVertexForProjector( V3, Projector->FrustumPlanes );
			INT O4 = CheckVertexForProjector( V4, Projector->FrustumPlanes );
		
			UBOOL Turned = Info->GetEdgeTurnBitmap( X+OffsetX, Y+OffsetY );

			if( Turned )
			{
				// 142
				for( INT i=0;i<6;i++ )
					if( O1&(1<<i) && O4&(1<<i) && O2&(1<<i) )
						goto SkipTri1;
				ProjectorInfo->Indices.AddItem((X - MinQuadX + 0) + (Y - MinQuadY + 0) * (MaxQuadX - MinQuadX + 2));
				if( Info->Inverted )
				{
					ProjectorInfo->Indices.AddItem((X - MinQuadX + 1) + (Y - MinQuadY + 0) * (MaxQuadX - MinQuadX + 2));
					ProjectorInfo->Indices.AddItem((X - MinQuadX + 0) + (Y - MinQuadY + 1) * (MaxQuadX - MinQuadX + 2));
				}
				else
				{
					ProjectorInfo->Indices.AddItem((X - MinQuadX + 0) + (Y - MinQuadY + 1) * (MaxQuadX - MinQuadX + 2));
					ProjectorInfo->Indices.AddItem((X - MinQuadX + 1) + (Y - MinQuadY + 0) * (MaxQuadX - MinQuadX + 2));
				}
			}
			else
			{
				// 143
				for( INT i=0;i<6;i++ )
					if( O1&(1<<i) && O4&(1<<i) && O3&(1<<i) )
						goto SkipTri1;
				ProjectorInfo->Indices.AddItem((X - MinQuadX + 0) + (Y - MinQuadY + 0) * (MaxQuadX - MinQuadX + 2));
				if( Info->Inverted )
				{
					ProjectorInfo->Indices.AddItem((X - MinQuadX + 1) + (Y - MinQuadY + 1) * (MaxQuadX - MinQuadX + 2));
					ProjectorInfo->Indices.AddItem((X - MinQuadX + 0) + (Y - MinQuadY + 1) * (MaxQuadX - MinQuadX + 2));
				}
				else
				{
					ProjectorInfo->Indices.AddItem((X - MinQuadX + 0) + (Y - MinQuadY + 1) * (MaxQuadX - MinQuadX + 2));
					ProjectorInfo->Indices.AddItem((X - MinQuadX + 1) + (Y - MinQuadY + 1) * (MaxQuadX - MinQuadX + 2));
				}
			}
			
SkipTri1:;
			if( Turned )
			{
				// 432
				for( INT i=0;i<6;i++ )
					if( O4&(1<<i) && O3&(1<<i) && O2&(1<<i) )
						goto SkipTri2;
				ProjectorInfo->Indices.AddItem((X - MinQuadX + 0) + (Y - MinQuadY + 1) * (MaxQuadX - MinQuadX + 2));
				if( Info->Inverted )
				{
					ProjectorInfo->Indices.AddItem((X - MinQuadX + 1) + (Y - MinQuadY + 0) * (MaxQuadX - MinQuadX + 2));
					ProjectorInfo->Indices.AddItem((X - MinQuadX + 1) + (Y - MinQuadY + 1) * (MaxQuadX - MinQuadX + 2));
				}
				else
				{
				ProjectorInfo->Indices.AddItem((X - MinQuadX + 1) + (Y - MinQuadY + 1) * (MaxQuadX - MinQuadX + 2));
				ProjectorInfo->Indices.AddItem((X - MinQuadX + 1) + (Y - MinQuadY + 0) * (MaxQuadX - MinQuadX + 2));
			}
		}
			else
			{
				// 132
				for( INT i=0;i<6;i++ )
					if( O1&(1<<i) && O3&(1<<i) && O2&(1<<i) )
						goto SkipTri2;
				ProjectorInfo->Indices.AddItem((X - MinQuadX + 0) + (Y - MinQuadY + 0) * (MaxQuadX - MinQuadX + 2));
				if( Info->Inverted )
				{
					ProjectorInfo->Indices.AddItem((X - MinQuadX + 1) + (Y - MinQuadY + 0) * (MaxQuadX - MinQuadX + 2));
					ProjectorInfo->Indices.AddItem((X - MinQuadX + 1) + (Y - MinQuadY + 1) * (MaxQuadX - MinQuadX + 2));
				}
				else
				{
				ProjectorInfo->Indices.AddItem((X - MinQuadX + 1) + (Y - MinQuadY + 1) * (MaxQuadX - MinQuadX + 2));
				ProjectorInfo->Indices.AddItem((X - MinQuadX + 1) + (Y - MinQuadY + 0) * (MaxQuadX - MinQuadX + 2));
			}
		}
SkipTri2:;
		}
	}

	if(ProjectorInfo->Indices.Num())
	{
		ProjectorInfo->BaseMaterial = NULL;
		ProjectorInfo->TwoSided = 0;
		ProjectorInfo->RenderInfo = RenderInfo->AddReference();
		Projectors.AddItem(ProjectorInfo);
	}
	else
		delete ProjectorInfo;

	unguard;
}

IMPLEMENT_CLASS(UTerrainSector);

/*------------------------------------------------------------------------------
    UTerrainPrimitive Implementation.
------------------------------------------------------------------------------*/

// (Stock 0x1045e500 and 0x1045e5e0, compared: the terrain's own answers are passed on as they are - 1 = hit, the
// opposite of UPrimitive's convention. FCollisionHash would read them the other way, as the stock does; m01a's
// terrains are not in the hash. The level's checks call ATerrainInfo directly.)
UBOOL UTerrainPrimitive::LineCheck(FCheckResult &Result,AActor* Owner,FVector End,FVector Start,FVector Extent,DWORD ExtraNodeFlags,DWORD TraceFlags)
{
	guard(UTerrainPrimitive::LineCheck);
	check(Info==Owner);
	return Info->LineCheck( Result, End, Start, Extent, TraceFlags );
	unguard;
}

UBOOL UTerrainPrimitive::PointCheck(FCheckResult &Result,AActor* Owner,FVector Point,FVector Extent,DWORD ExtraNodeFlags)
{
	guard(UTerrainPrimitive::LineCheck);
	check(Info==Owner);
	return Info->PointCheck( Result, Point, Extent, 0 );
	unguard;
}

FBox UTerrainPrimitive::GetRenderBoundingBox( const AActor* Owner, UBOOL Exact )
{
	guard(UTerrainPrimitive::GetRenderBoundingBox);
	return FBox(Owner->Location,Owner->Location);
	unguard;
}

void UTerrainPrimitive::Illuminate(AActor* Owner,UBOOL ChangedOnly)
{
	guard(UTerrainPrimitive::Illuminate);

#ifndef CONSOLE // editor only here

	// If we're only rebuilding visible actors and this terrains owner is hidden, leave.
	FRebuildOptions* RO = GRebuildTools.GetCurrent();
	if( (RO->Options&REBUILD_OnlyVisible) && Owner->IsHiddenEd() )
		return;

	GWarn->BeginSlowTask(TEXT("Raytracing Terrain"),1);

	TArray<AActor*>	Lights;

	for(INT ActorIndex = 0;ActorIndex < Owner->XLevel->Actors.Num();ActorIndex++)
	{
		AActor*	LightActor = Owner->XLevel->Actors(ActorIndex);
        if( LightActor && LightActor->LightType==LT_Steady && LightActor->bStatic && LightActor->bNoDelete && (LightActor->Region.ZoneNumber==Info->Region.ZoneNumber || Cast<ASkyZoneInfo>(LightActor->Region.Zone)) && LightActor->bSpecialLit==Info->bSpecialLit )
		{
			if(!ChangedOnly || LightActor->bLightChanged)
				Lights.AddItem(LightActor);
		}
	}

	// Get the zone number each terrrain vertex is in.
	TArray<UBOOL> VertexZones( Info->Vertices.Num() );
	for( INT i=0;i<Info->Vertices.Num();i++ )
		VertexZones(i) = Info->Level->XLevel->Model->PointRegion(Info->Level,Info->Vertices(i)).ZoneNumber == Info->Region.ZoneNumber;

	for( INT i=0;i<Info->Sectors.Num();i++ )
	{
		GWarn->StatusUpdatef(i,Info->Sectors.Num(),TEXT("Raytracing Terrain"));
		UTerrainSector* S = Info->Sectors(i);
		FSphere			BoundingSphere = FSphere(S->Bounds, 8);

		if(!ChangedOnly)
			S->LightInfos.Empty();

		// Setup LightInfos
		TArray<INT>	SectorLights;
		for( INT LightIndex=0; LightIndex<Lights.Num(); LightIndex++ )
		{
			AActor*	LightActor = Lights(LightIndex);

			if(LightActor->LightEffect == LE_Sunlight || ((LightActor->Location - BoundingSphere).SizeSquared() < Square(LightActor->WorldLightRadius() + BoundingSphere.W)))
			{
				FTerrainSectorLightInfo*	LightInfo = NULL;

				// Try to find the LightInfos the light already hits, if we're updating only changed lights.
				if(ChangedOnly)
				{
					for(INT ExistingLightIndex = 0;ExistingLightIndex < S->LightInfos.Num();ExistingLightIndex++)
						if(S->LightInfos(ExistingLightIndex).LightActor == LightActor)
							LightInfo = &S->LightInfos(ExistingLightIndex);
				}

				// If this light didn't 
				if(!LightInfo)
					LightInfo = new(S->LightInfos) FTerrainSectorLightInfo(LightActor);

				LightInfo->VisibilityBitmap.Empty();
				LightInfo->VisibilityBitmap.AddZeroed(((S->QuadsX+1)*(S->QuadsY+1) + 7) / 8);
				SectorLights.AddItem((INT)(LightInfo - &S->LightInfos(0)));
			}
		}

		if(SectorLights.Num())
		{
			INT		BitmapIndex = 0;
			BYTE	BitMask = 1;
			for( INT y=0; y<=S->QuadsY; y++ )
			{
				for( INT x=0; x<=S->QuadsX; x++ )
				{
					// Check if any neighboring vertices are in the correct zone.  If none are,
					// we don't need to raytrace this vertex.
					UBOOL VertexZoneValid = 0;
					for( INT yy=Max(0,y+S->OffsetY-1);yy<=Min(Info->HeightmapY-1,y+S->OffsetY+1);yy++ )
					{
						for( INT xx=Max(0,x+S->OffsetX-1);xx<=Min(Info->HeightmapX-1,x+S->OffsetX+1);xx++ )
						{
							if( VertexZones( Info->GetGlobalVertex( xx, yy ) ) )
							{
								VertexZoneValid = 1;
								goto CheckedZones;
							}
						}
					}
					CheckedZones:;

					// Check if any quads used by this are visible.  If none are, we can avoid 
					if( VertexZoneValid &&
						(
							x+S->OffsetX == 0 ||
							y+S->OffsetY == 0 ||
							x+S->OffsetX == Info->HeightmapX-1 ||
							y+S->OffsetY == Info->HeightmapY-1 ||
							Info->GetQuadVisibilityBitmap(x+S->OffsetX, y+S->OffsetY) ||
							Info->GetQuadVisibilityBitmap(x+S->OffsetX-1, y+S->OffsetY) ||
							Info->GetQuadVisibilityBitmap(x+S->OffsetX, y+S->OffsetY-1) ||
							Info->GetQuadVisibilityBitmap(x+S->OffsetX-1, y+S->OffsetY-1)
						)
					  )
					{	
						INT Index = S->GetLocalVertex(x,y);
						FVector	SamplePoint = S->VertexStream.Vertices(Index).Position,
								SampleNormal = S->VertexStream.Vertices(Index).Normal;

						SamplePoint += SampleNormal;
						for(INT LightIndex = 0;LightIndex < SectorLights.Num();LightIndex++)
						{
							AActor* LightActor = S->LightInfos(SectorLights(LightIndex)).LightActor;
							FLOAT WorldLightRadiusSquared = LightActor->WorldLightRadius();
							WorldLightRadiusSquared *= WorldLightRadiusSquared;
							FVector LightPoint = LightActor->LightEffect==LE_Sunlight ?
												SamplePoint-WORLD_MAX*LightActor->Rotation.Vector() :
												LightActor->Location;

							FCheckResult Result;
							if(
								   (
									LightActor->LightEffect==LE_Sunlight || 
									(
									  (LightActor->Location-SamplePoint).SizeSquared() < WorldLightRadiusSquared && 
									  (SampleNormal|(LightActor->Location-SamplePoint)) > 0.0 
									)
								   ) 
								 && (!Info->bStaticLighting || Info->Level->XLevel->SingleLineCheck(Result, NULL, LightPoint, SamplePoint, TRACE_ShadowCast|TRACE_Level|TRACE_Actors ) )
							  )
								S->LightInfos(SectorLights(LightIndex)).VisibilityBitmap(BitmapIndex) |= BitMask;
						}
					}
					BitMask <<= 1;
					if(!BitMask)
					{
						BitmapIndex++;
						BitMask = 1;
					}
				}
			}

			for( INT LightIndex=0;LightIndex<S->LightInfos.Num();LightIndex++ )
			{
				for( INT j=0;j<S->LightInfos(LightIndex).VisibilityBitmap.Num(); j++ )
					if( S->LightInfos(LightIndex).VisibilityBitmap(j) )
						goto LightVisible;

				// Light is not visible to this sector, remove.
				S->LightInfos(LightIndex).VisibilityBitmap.Empty();
				S->LightInfos.Remove(LightIndex);
				LightIndex--;
		LightVisible:
				;
			}
		}
		S->StaticLight(1);
	}

	GWarn->EndSlowTask();
#endif //!CONSOLE
	unguard;
}

void UTerrainPrimitive::Serialize(FArchive& Ar)
{
	guard(UTerrainPrimitive::Serialize);
	Super::Serialize(Ar);
	Ar << Info;
	unguard;
}

IMPLEMENT_CLASS(UTerrainPrimitive);

/*------------------------------------------------------------------------------
    ATerrainInfo Implementation.
------------------------------------------------------------------------------*/

// (Stock 0x10455df0, compared.)
INT ATerrainInfo::GetGlobalVertex( INT x, INT y )
{
	return x + y * HeightmapX;
}
ATerrainInfo::ATerrainInfo()
{
	guard(ATerrainInfo::ATerrainInfo);
	CalcCoords();
	unguard;
}
void ATerrainInfo::PostEditChange()
{
	// (Stock 0x10462760.)
	guard(ATerrainInfo::PostEditChange);
	Super::PostEditChange();
	Level->XLevel->UpdateTerrainArrays();
	DecoLayerData.Empty();
	SetupSectors();
	CalcCoords();
	Update(0.f);
	UpdateLayers();
	unguard;
}
void ATerrainInfo::Destroy()
{
	guard(ATerrainInfo::Destroy);
	if( Level && Level->XLevel )
		Level->XLevel->UpdateTerrainArrays();
	Super::Destroy();
	unguard;
}
void ATerrainInfo::Serialize(FArchive& Ar)
{
	// (Stock 0x10462ac0.)
	guard(ATerrainInfo::Serialize);
	Super::Serialize(Ar);

	Ar	<< Sectors
		<< Vertices
		<< SectorsX << SectorsY
		<< FaceNormals;

	if( Ar.Ver() < 83 )
	{
		TArray<FPlane> TempLighting;
		Ar << TempLighting;
	}

	Ar	<< ToWorld
		<< ToHeightmap;

	if( Ar.Ver() < 76 )
		Ar << OldHeightmap;

	Ar	<< HeightmapX 
		<< HeightmapY;

	// Stuff not saved to disk
	if( !Ar.IsSaving() && !Ar.IsLoading() )
		Ar	<< SelectedVertices
			<< DecoLayerData
			<< ShowGrid
			<< OldTerrainMap
			<< Projectors
			<< Primitive;

	// Decoration Layers - (these are serialized by UnrealScript now)
	if( Ar.Ver() > 74 && Ar.Ver() < 82 )
	{
		for( INT x = 0 ; x < 16 ; x++ )
		{
			INT Dummy;
			FStringNoInit DummyString;
			Ar << Dummy	<< Dummy << Dummy << Dummy << Dummy << Dummy << Dummy << DummyString;
		}
	}

	// Set OldTerrainMap on load
	if( Ar.IsLoading() )
		OldTerrainMap = TerrainMap;

	//!!OLDVER - this is now serialized by script (for T3D export)
	if( Ar.Ver() == 86 || Ar.Ver() == 87 )
		Ar << QuadVisibilityBitmap;

	unguard;
}

void ATerrainInfo::CalcCoords()
{
	ToWorld = FCoords(	FVector( -Location.X/TerrainScale.X, -Location.Y/TerrainScale.Y, -256.f*Location.Z/TerrainScale.Z),
						FVector( TerrainScale.X,0,0), FVector(0,TerrainScale.Y,0), FVector(0,0,TerrainScale.Z/256.f) );
	if( TerrainMap )
		ToWorld /= FVector( HeightmapX/2, HeightmapY/2, 32767 );

	ToHeightmap = ToWorld.Inverse();
}

// (Stock 0x10456700. The alpha map is the one given, or the layer's, or the heightmap for layer -1; the place is
// always scaled from the heightmap's size to the texture's.)
BYTE ATerrainInfo::GetLayerAlpha( INT x, INT y, INT Layer, UTexture* InAlphaMap )
{
	guard(ATerrainInfo::GetLayerAlpha);

	UTexture* Texture;
	if( InAlphaMap ) 
		Texture = InAlphaMap;
	else
		Texture = (Layer == -1) ? TerrainMap : Layers[Layer].AlphaMap;

	x = x * Texture->USize / HeightmapX;
	y = y * Texture->VSize / HeightmapY;

	FStaticTexture StaticTexture( Texture );
	BYTE* Data = (BYTE*) StaticTexture.GetRawTextureData(0);

	BYTE ret = 0;
	if ( Data )
	{
		switch( Texture->Format )
		{
			case TEXF_P8:
				ret = Texture->Palette->Colors(Data[ x + y*Texture->USize ]).R;
				break;
			case TEXF_RGBA8:
				ret = ((FColor*)&Data[4*(x + y*Texture->USize)])->A;
				break;
		}
	}
	return ret;
	unguard;
}

// (Stock 0x104567b0.)
FColor ATerrainInfo::GetTextureColor( INT x, INT y, UTexture* Texture )
{
	x = x * Texture->USize / HeightmapX;
	y = y * Texture->VSize / HeightmapY;

	FColor Color(0);

	FStaticTexture StaticTexture( Texture );
	BYTE* Data = (BYTE*) StaticTexture.GetRawTextureData(0);

	if ( Data )
	{
		switch( Texture->Format )
		{
			case TEXF_RGBA8:
				Color = *((FColor*)&Data[4*(x + y*Texture->USize)]);
				break;
		}
	}

	return Color;
}

// (Stock 0x10456830.)
void ATerrainInfo::SetTextureColor( INT x, INT y, UTexture* Texture, FColor& Color )
{
	x = x * Texture->USize / HeightmapX;
	y = y * Texture->VSize / HeightmapY;

	// Retain the existing alpha value
	FColor SaveAlpha = GetTextureColor( x, y, Texture );
	Color.A = SaveAlpha.A;

	FStaticTexture StaticTexture( Texture );
	BYTE* Data = (BYTE*) StaticTexture.GetRawTextureData(0);

	if ( Data )
	{
		switch( Texture->Format )
		{
			case TEXF_RGBA8:
				*((FColor*)&Data[ 4*(x + y*Texture->USize)]) = Color;
				break;
		}
	}
}

// (Stock 0x10455ff0.)
void ATerrainInfo::SetLayerAlpha( INT x, INT y, INT Layer, BYTE Alpha, UTexture* InAlphaMap )
{
	UTexture* Texture;
	if( InAlphaMap ) 
		Texture = InAlphaMap;
	else
		Texture = (Layer == -1) ? TerrainMap : Layers[Layer].AlphaMap;

	INT X = x * Texture->USize / HeightmapX;
	INT Y = y * Texture->VSize / HeightmapY;

	FStaticTexture StaticTexture( Texture );
	BYTE* Data = (BYTE*) StaticTexture.GetRawTextureData(0);

	if ( Data )
	{
		switch( Texture->Format )
		{
			case TEXF_P8:
				Data[ X + Y*Texture->USize ] = Alpha;
				break;
			case TEXF_RGBA8:
				((FColor*)&Data[ 4*(X + Y*Texture->USize)])->A = Alpha;
				break;
		}
	}
}

// (Stock 0x1031a310 to 0x1031a3e0 and 0x10314320, 0x10314340: in the stock DLL these are functions, not inline.
// The two getters the line check uses, 0x1031a310 and 0x1031a3a0, compared.)
UBOOL ATerrainInfo::GetQuadVisibilityBitmap( INT x, INT y )
{
	INT BitIndex = x + y * HeightmapX;
	return (QuadVisibilityBitmap(BitIndex>>5) & (1<<(BitIndex&0x1f))) ? 1 : 0;
}
void ATerrainInfo::SetQuadVisibilityBitmap( INT x, INT y, UBOOL Visible )
{
	INT BitIndex = x + y * HeightmapX;
	INT Index = BitIndex>>5;
	DWORD Bitmask = 1 << (BitIndex&0x1f);
	if( Visible )
		QuadVisibilityBitmap(Index) |= Bitmask;
	else
		QuadVisibilityBitmap(Index) &= ~Bitmask;
}
UBOOL ATerrainInfo::GetEdgeTurnBitmap( INT x, INT y )
{
	INT BitIndex = x + y * HeightmapX;
	return (EdgeTurnBitmap(BitIndex>>5) & (1<<(BitIndex&0x1f))) ? 1 : 0;
}
void ATerrainInfo::SetEdgeTurnBitmap( INT x, INT y, UBOOL Turned )
{
	INT BitIndex = x + y * HeightmapX;
	INT Index = BitIndex>>5;
	DWORD Bitmask = 1 << (BitIndex&0x1f);
	if( Turned )
		EdgeTurnBitmap(Index) |= Bitmask;
	else
		EdgeTurnBitmap(Index) &= ~Bitmask;
}
FVector ATerrainInfo::HeightmapToWorld( FVector H )
{
	return H.TransformPointBy( ToWorld );
}
FVector ATerrainInfo::WorldToHeightmap( FVector W )
{
	return W.TransformPointBy( ToHeightmap );
}

// (Stock 0x103142a0.)
UPrimitive* ATerrainInfo::GetPrimitive()
{
	return Sectors.Num() ? (Primitive ? Primitive : (Primitive = new(this) UTerrainPrimitive(this))): AActor::GetPrimitive();
}

// (Stock 0x104562f0: the material the trace hit, as the terrain's line check left it in the result.)
UMaterial* ATerrainInfo::GetHitTexture( const FCheckResult& Hit )
{
	return Hit.Material;
}

_WORD ATerrainInfo::GetHeightmap( INT x, INT y )
{
#if TERRAIN_MEM
	check(TerrainMap);
#endif
	switch( TerrainMap->Format )
	{
	case TEXF_G16:
		return *(_WORD *)(&TerrainMap->Mips(0).DataArray((x+y*TerrainMap->USize)*2)); 
	case TEXF_P8:
		return (_WORD)256 * (_WORD)TerrainMap->Mips(0).DataArray(x+y*TerrainMap->USize); 
	}
	return 0;
}

void ATerrainInfo::SetHeightmap( INT x, INT y, _WORD w )
{
#if TERRAIN_MEM
	check(TerrainMap);
#endif
	switch( TerrainMap->Format )
	{
	case TEXF_G16:
		*(_WORD *)(&TerrainMap->Mips(0).DataArray((x+y*TerrainMap->USize)*2)) = w;
		break;
	}
}

void ATerrainInfo::PostLoad()
{
	guard(ATerrainInfo::PostLoad);
	Super::PostLoad();

	// OLDVER Check for moved TerrainInfo
	FVector CorrectLocation = FVector(HeightmapX/2, HeightmapY/2, 32767).TransformPointBy(ToWorld);
	if( (Location - CorrectLocation).SizeSquared() > 5 )
	{
		debugf(TEXT("Terrain origin is incorrect") );
		debugf(TEXT("Resetting terrain origin to (%f, %f, %f)"), CorrectLocation.X, CorrectLocation.Y, CorrectLocation.Z );
		Location = CorrectLocation;
	}

	// OLDVER: pre697 Move Heightmap array to a UTexture.
	if( OldHeightmap.Num() )
	{
		// Create a texture in the level
		FName TextureName( *FString::Printf(TEXT("%sHeightMap"), GetName() ) );
		TerrainMap = CastChecked<UTexture>(StaticConstructObject(UTexture::StaticClass(),Level->GetOuter(),TextureName,0));
		TerrainMap->Format = TEXF_G16;
		TerrainMap->Init( HeightmapX, HeightmapY );
		TerrainMap->PostLoad();
		appMemcpy( &TerrainMap->Mips(0).DataArray(0), &OldHeightmap(0), HeightmapX*HeightmapY*2 );
		OldHeightmap.Empty();
	}

	// OLDVER: make sure the bitmaps are of the appropriate size
	INT BitmapSize = HeightmapX*HeightmapY/32;
	if( QuadVisibilityBitmap.Num() != BitmapSize )
	{
		QuadVisibilityBitmap.Empty();
		QuadVisibilityBitmap.Add( BitmapSize );
		appMemset( &QuadVisibilityBitmap(0), 0xFF, BitmapSize * sizeof(DWORD) );
	}
	if( EdgeTurnBitmap.Num() != BitmapSize )
	{
		EdgeTurnBitmap.Empty();
		EdgeTurnBitmap.Add( BitmapSize );
		appMemset( &EdgeTurnBitmap(0), 0, BitmapSize * sizeof(DWORD) );
	}

	UpdateLayers();

	unguard;
}

FVector ATerrainInfo::GetVertexNormal( INT x, INT y )
{
	// (Stock 0x10456bf0.)
	FVector N;
	INT v;

	v = GetGlobalVertex(x,y);
	N = FaceNormals(v).Normal1 + FaceNormals(v).Normal2;
	if( x > 0 )
		N += FaceNormals(v-1).Normal1 + FaceNormals(v-1).Normal2;
	if( y > 0 )
	{
		v = GetGlobalVertex(x,y-1);
		N += FaceNormals(v).Normal1 + FaceNormals(v).Normal2;
		if( x > 0 )
			N += FaceNormals(v-1).Normal1 + FaceNormals(v-1).Normal2;
	}

	return Inverted ? -N.SafeNormal() : N.SafeNormal();
}

/*------------------------------------------------------------------------------
	ATerrainInfo terrain updating.
------------------------------------------------------------------------------*/

void ATerrainInfo::SetupSectors()
{
	guard(ATerrainInfo::SetupSectors);

	// See if the terrainmap has changed size.
	if( TerrainMap )
	{
		UBOOL JustPasted = (HeightmapX == 0 && HeightmapY == 0);
		HeightmapX = TerrainMap->USize;
		HeightmapY = TerrainMap->VSize;
		SectorsX = HeightmapX / Clamp(TERRAINSECTORSIZE,2,256);
		SectorsY = HeightmapY / Clamp(TERRAINSECTORSIZE,2,256);

		if( JustPasted )
		{
			// Make sure T3D pasted bitmap arrays are expanded to the required size.
			INT BitmapSize = HeightmapX*HeightmapY/32;
			if( QuadVisibilityBitmap.Num() < BitmapSize )
			{
				INT OldNum = QuadVisibilityBitmap.Num();
				QuadVisibilityBitmap.Add( BitmapSize-OldNum );
				appMemset( &QuadVisibilityBitmap(OldNum), 0xFF, (BitmapSize-OldNum) * sizeof(DWORD) );
			}
			if( EdgeTurnBitmap.Num() < BitmapSize )
			{
				debugf( TEXT("expanding edgeturn bitmap") );
				INT OldNum = EdgeTurnBitmap.Num();
				EdgeTurnBitmap.Add( BitmapSize-OldNum );
				appMemset( &EdgeTurnBitmap(OldNum), 0, (BitmapSize-OldNum) * sizeof(DWORD) );
			}
		}
	}
	else
	{
		HeightmapX = HeightmapY = 0;
		SectorsX = SectorsY = 0;
	}

	if( Sectors.Num() == SectorsX*SectorsY )
		return;

	// If the heightmap has changed size, reinitialize the bitmaps.
	INT BitmapSize = HeightmapX*HeightmapY/32;
	if( QuadVisibilityBitmap.Num() != BitmapSize )
	{
		QuadVisibilityBitmap.Empty();
		QuadVisibilityBitmap.Add( BitmapSize );
		appMemset( &QuadVisibilityBitmap(0), 0xFF, BitmapSize * sizeof(DWORD) );
	}

	if( EdgeTurnBitmap.Num() != BitmapSize )
	{
		EdgeTurnBitmap.Empty();
		EdgeTurnBitmap.Add( BitmapSize );
		appMemset( &EdgeTurnBitmap(0), 0, BitmapSize * sizeof(DWORD) );
	}

	Sectors.Empty();

	for( INT y=0;y<SectorsY;y++ )
		for( INT x=0;x<SectorsX;x++ )
			Sectors.AddItem( new(this) UTerrainSector	(	this, 
															x*TERRAINSECTORSIZE, y*TERRAINSECTORSIZE,
															x<SectorsX-1?TERRAINSECTORSIZE:TERRAINSECTORSIZE-1,
															y<SectorsY-1?TERRAINSECTORSIZE:TERRAINSECTORSIZE-1
														) );
	unguard;
}

void ATerrainInfo::UpdateLayers()
{
	// (Stock 0x10456940.)
	guard(ATerrainInfo::UpdateLayers);
	for( INT i=0;i<ARRAY_COUNT(Layers);i++ )
	{
		if( Layers[i].Texture && Layers[i].AlphaMap )
		{	
			//!!OLDVER Hack alpha in P8 textures
			if( Layers[i].AlphaMap->Format == TEXF_P8 )
				for( INT p=0;p<256;p++ )
					Layers[i].AlphaMap->Palette->Colors(p).A = Layers[i].AlphaMap->Palette->Colors(p).R;

			// Generate texture coordinates
			FCoords TexCoords = ( GMath.UnitCoords / FRotator( 0.f, Layers[i].TextureRotation, 0.f) );
			TexCoords *= ToHeightmap.Transpose();
			TexCoords.XAxis /= Layers[i].UScale;
			TexCoords.YAxis /= Layers[i].VScale;
			TexCoords.Origin += FVector( Layers[i].UPan*Layers[i].UScale, Layers[i].VPan*Layers[i].VScale, 0.f ).TransformVectorBy(ToWorld);
			switch( Layers[i].TextureMapAxis )
			{
			case TEXMAPAXIS_XY:
				break;
			case TEXMAPAXIS_XZ:
				Exchange( TexCoords.Origin.Y, TexCoords.Origin.Z );
				Exchange( TexCoords.Origin.X, TexCoords.Origin.Z );
				Exchange( TexCoords.XAxis.X, TexCoords.XAxis.Z );
				Exchange( TexCoords.YAxis.X, TexCoords.YAxis.Y );
				Exchange( TexCoords.ZAxis.Y, TexCoords.ZAxis.Z );
				break;
			case TEXMAPAXIS_YZ:
				Exchange( TexCoords.Origin.X, TexCoords.Origin.Z );
				Exchange( TexCoords.XAxis.X, TexCoords.XAxis.Z );
				Exchange( TexCoords.ZAxis.X, TexCoords.ZAxis.Z );
				break;
			}
			TexCoords = TexCoords * ( GMath.UnitCoords / Layers[i].LayerRotation );
			Layers[i].TerrainMatrix = TexCoords.Matrix();
		}
	}
	unguard;
}

void ATerrainInfo::Update( FLOAT Time, INT StartX, INT StartY, INT EndX, INT EndY, UBOOL UpdateLighting )
{
	// (Stock 0x10460760.)
	guard(ATerrainInfo::Update);

	if( EndX==0 )
		EndX = HeightmapX;
	if( EndY==0 )
		EndY = HeightmapY;

	CalcVertices( Time, StartX, StartY, EndX, EndY );
	UpdateVertexBuffers( StartX, StartY, EndX, EndY, UpdateLighting );

	// In the game the heightmap is not kept in memory.
	if( TerrainMap && !GIsEditor )
		TerrainMap->Mips(0).DataArray.Unload();

	unguard;
}

void ATerrainInfo::CalcVertices( FLOAT Time, INT StartX, INT StartY, INT EndX, INT EndY )
{
	// (Stock 0x10458250.)
	guard(ATerrainInfo::CalcVertices);

	if( !TerrainMap )
		return;

	TerrainMap->Mips(0).DataArray.Load();

	if( Vertices.Num() < HeightmapX*HeightmapY )
		Vertices.Add( HeightmapX*HeightmapY - Vertices.Num() );
	if( FaceNormals.Num() < HeightmapX*HeightmapY )
		FaceNormals.Add( HeightmapX*HeightmapY - FaceNormals.Num() );

	// Calculate face normals.
	for( INT y=StartY; y<EndY; y++ )
	{
		for( INT x=StartX; x<EndX; x++ )
		{
			Vertices(GetGlobalVertex(x, y)) = HeightmapToWorld( FVector(x, y, GetHeightmap(x, y)) );

			if( x>0 && y>0 )
			{
				if( GetEdgeTurnBitmap( x-1, y-1 ) )
				{
					// 124, 423
					FaceNormals(GetGlobalVertex(x-1, y-1)).Normal1 = FPlane( Vertices(GetGlobalVertex(x-1, y-1)), Vertices(GetGlobalVertex(x, y-1)), Vertices(GetGlobalVertex(x-1, y)) ).SafeNormal();
					FaceNormals(GetGlobalVertex(x-1, y-1)).Normal2 = FPlane( Vertices(GetGlobalVertex(x-1, y)), Vertices(GetGlobalVertex(x, y-1)), Vertices(GetGlobalVertex(x, y)) ).SafeNormal();
				}
				else
				{
					// 123, 134
					FaceNormals(GetGlobalVertex(x-1, y-1)).Normal1 = FPlane( Vertices(GetGlobalVertex(x-1, y-1)), Vertices(GetGlobalVertex(x, y-1)), Vertices(GetGlobalVertex(x, y)) ).SafeNormal();
					FaceNormals(GetGlobalVertex(x-1, y-1)).Normal2 = FPlane( Vertices(GetGlobalVertex(x-1, y-1)), Vertices(GetGlobalVertex(x, y)), Vertices(GetGlobalVertex(x-1, y)) ).SafeNormal();
				}
			}
		}
	}

	for( INT Layer=0;Layer<32&&Layers[Layer].Texture&&Layers[Layer].AlphaMap;Layer++ )
		Layers[Layer].AlphaMap->Mips(0).DataArray.Load();

	unguard;
}

void ATerrainInfo::UpdateVertexBuffers( INT StartX, INT StartY, INT EndX, INT EndY, UBOOL UpdateLighting )
{
	// (Stock 0x1045e950.)
	guard(ATerrainInfo::UpdateVertexBuffers);

	for( INT i=0;i<Sectors.Num();i++ )
	{
		if( 
			Sectors(i)->OffsetX > EndX ||
			Sectors(i)->OffsetY > EndY ||
			Sectors(i)->OffsetX+Sectors(i)->QuadsX < StartX ||
			Sectors(i)->OffsetY+Sectors(i)->QuadsY < StartY 
		  )
			continue;

		Sectors(i)->UpdateVertexBuffer();
		if( UpdateLighting )
			Sectors(i)->StaticLight(1);
	}

	unguard;
}

/*------------------------------------------------------------------------------
    Terrain	Collision
------------------------------------------------------------------------------*/

// GetTriNormal doesn't waste time calculating the FPlane.W, as done in FPlane's three-vector constructor.
static inline FVector GetTriNormal(FVector& A, FVector& B, FVector& C) 
{
	return( (( B-A)^(C-A)).SafeNormal() );
}

//
// The material of a quad for a hit: the texture of the topmost layer that is more than half opaque there, or
// of the first layer. (Stock: inline in LineCheckWithQuad, 0x10459f14, compared: the sector's render passes
// (0x60, 0x38 bytes each) from the last down to 1, Visible and GetLayerAlpha(X,Y,Layer,NULL) > 128.)
//
static UMaterial* TerrainHitMaterial( ATerrainInfo* Info, INT X, INT Y )
{
	UTerrainSector*	Sector = Info->Sectors( X/TERRAINSECTORSIZE + (Y/TERRAINSECTORSIZE) * Info->SectorsX );
	for( INT Layer=Sector->RenderPasses.Num()-1;Layer>=1;Layer-- )
		if( Sector->RenderPasses(Layer).Visible && Info->GetLayerAlpha( X, Y, Layer ) > 128 )
			return Info->Layers[Layer].Texture;
	return Info->Layers[0].Texture;
}

#if U2_RETAIL
// The stock's out-of-line FLinePlaneIntersection (0x103867f0): the step's parts stored (X also kept unrounded for
// the denominator), the plane's distance of the first point summed X, Z, Y; X's and Y's offsets stored, Z's not.
static FVector RetailLinePlaneIntersection( const FVector& Point1, const FVector& Point2, const FPlane& Plane )
{
	DOUBLE StepX = (DOUBLE)Point2.X - Point1.X;
	FLOAT StoredX = appStoredFloat( StepX );
	FLOAT StepY = appStoredFloat( (DOUBLE)Point2.Y - Point1.Y );
	FLOAT StepZ = appStoredFloat( (DOUBLE)Point2.Z - Point1.Z );
	DOUBLE Ratio = ((DOUBLE)Plane.W - (((DOUBLE)Point1.X*Plane.X + (DOUBLE)Plane.Z*Point1.Z) + (DOUBLE)Plane.Y*Point1.Y))
		/ (((DOUBLE)StepZ*Plane.Z + (DOUBLE)StepY*Plane.Y) + StepX*Plane.X);
	FLOAT OffsetX = appStoredFloat( StoredX*Ratio );
	FLOAT OffsetY = appStoredFloat( StepY*Ratio );
	return FVector( appStoredFloat( (DOUBLE)OffsetX + Point1.X ), appStoredFloat( (DOUBLE)OffsetY + Point1.Y ), appStoredFloat( StepZ*Ratio + Point1.Z ) );
}

// One edge of a terrain triangle as the stock's quad check tests a point against it (inline in 0x10458a10): the
// edge times Flip, crossed with the normal, the plane through the edge's start, every step stored.
static FLOAT RetailTerrainEdgeDot( const FVector& From, const FVector& To, const FVector& N, INT Flip, const FVector& Point )
{
	FLOAT EdgeX = appStoredFloat( (DOUBLE)To.X - From.X ), EdgeY = appStoredFloat( (DOUBLE)To.Y - From.Y ), EdgeZ = appStoredFloat( (DOUBLE)To.Z - From.Z );
	FLOAT PX = appStoredFloat( (DOUBLE)(FLOAT)Flip*EdgeX ), PY = appStoredFloat( (DOUBLE)(FLOAT)Flip*EdgeY ), PZ = appStoredFloat( (DOUBLE)(FLOAT)Flip*EdgeZ );
	FLOAT NZ = appStoredFloat( (DOUBLE)N.Y*PX - (DOUBLE)N.X*PY );
	FLOAT NY = appStoredFloat( (DOUBLE)N.X*PZ - (DOUBLE)N.Z*PX );
	FLOAT NX = appStoredFloat( (DOUBLE)N.Z*PY - (DOUBLE)N.Y*PZ );
	FLOAT W = appStoredFloat( ((DOUBLE)From.X*NX + (DOUBLE)From.Y*NY) + (DOUBLE)From.Z*NZ );
	return appStoredFloat( (((DOUBLE)Point.X*NX + (DOUBLE)Point.Y*NY) + (DOUBLE)Point.Z*NZ) - W );
}

// One triangle of the quad as the stock checks it (0x10458a10): its normal from Core's three-point plane, the
// crossing with the line through PlanePoint, the time along it and the three edges, every step stored; 1 when it
// was hit.
static UBOOL RetailTerrainTriangle( ATerrainInfo* Info, INT X, INT Y, FCheckResult& Result, const FVector& End, const FVector& Start,
	const FVector& Extent, const FVector& A, const FVector& B, const FVector& C, const FVector& PlanePoint,
	const FVector& EdgeA, const FVector& EdgeB, const FVector& EdgeC, INT Flip, const FVector& StartEnd )
{
	FPlane Tri( A, B, C );
	FVector N( Tri.X, Tri.Y, Tri.Z );
	if( !((((DOUBLE)N.X*StartEnd.X + (DOUBLE)N.Y*StartEnd.Y) + (DOUBLE)N.Z*StartEnd.Z) < -0.0001f) )
		return 0;
	FPlane Plane( N.X, N.Y, N.Z, appStoredFloat( ((DOUBLE)PlanePoint.X*N.X + (DOUBLE)PlanePoint.Y*N.Y) + (DOUBLE)PlanePoint.Z*N.Z ) );
	FVector Int = RetailLinePlaneIntersection( End, Start, Plane );
	if( Result.Actor )
	{
		FVector IntDelta( appStoredFloat( (DOUBLE)Int.X - Start.X ), appStoredFloat( (DOUBLE)Int.Y - Start.Y ), appStoredFloat( (DOUBLE)Int.Z - Start.Z ) );
		FVector HitDelta( appStoredFloat( (DOUBLE)Result.Location.X - Start.X ), appStoredFloat( (DOUBLE)Result.Location.Y - Start.Y ), appStoredFloat( (DOUBLE)Result.Location.Z - Start.Z ) );
		FLOAT IntDistSq = IntDelta.SizeSquared();
		if( HitDelta.SizeSquared() <= IntDistSq )
			return 0;
	}
	FLOAT DX = appStoredFloat( (DOUBLE)Int.X - Start.X ), DY = appStoredFloat( (DOUBLE)Int.Y - Start.Y ), DZ = appStoredFloat( (DOUBLE)Int.Z - Start.Z );
	FLOAT T = appStoredFloat( (((DOUBLE)DX*StartEnd.X + (DOUBLE)DY*StartEnd.Y) + (DOUBLE)DZ*StartEnd.Z)
		/ (((DOUBLE)StartEnd.X*StartEnd.X + (DOUBLE)StartEnd.Y*StartEnd.Y) + (DOUBLE)StartEnd.Z*StartEnd.Z) );
	if( !(T >= 0.f && T <= 1.f) )
		return 0;
	FLOAT Dot1 = RetailTerrainEdgeDot( EdgeA, EdgeB, N, Flip, Int );
	FLOAT Dot2 = RetailTerrainEdgeDot( EdgeB, EdgeC, N, Flip, Int );
	FLOAT Dot3 = RetailTerrainEdgeDot( EdgeC, EdgeA, N, Flip, Int );
	if( !(Dot1 <= Extent.X && Dot2 <= Extent.X && Dot3 <= Extent.X) )
		return 0;

	Result.Location = Int;
	Result.Normal = N;
	FVector V( appStoredFloat( (DOUBLE)End.X - Start.X ), appStoredFloat( (DOUBLE)End.Y - Start.Y ), appStoredFloat( (DOUBLE)End.Z - Start.Z ) );
	FLOAT HX = appStoredFloat( (DOUBLE)Result.Location.X - Start.X ), HY = appStoredFloat( (DOUBLE)Result.Location.Y - Start.Y ), HZ = appStoredFloat( (DOUBLE)Result.Location.Z - Start.Z );
	Result.Time = appStoredFloat( (((DOUBLE)HX*V.X + (DOUBLE)HY*V.Y) + (DOUBLE)HZ*V.Z) / (((DOUBLE)V.X*V.X + (DOUBLE)V.Y*V.Y) + (DOUBLE)V.Z*V.Z) );
	FLOAT VSize = appStoredFloat( V.Size() );
	Result.Time = Clamp( appStoredFloat( (DOUBLE)Result.Time - 0.5/VSize ), 0.f, 1.f );
	FLOAT PZ = appStoredFloat( (DOUBLE)V.Z*Result.Time ), PY = appStoredFloat( (DOUBLE)V.Y*Result.Time ), PX = appStoredFloat( (DOUBLE)V.X*Result.Time );
	Result.Location = FVector( appStoredFloat( (DOUBLE)Start.X + PX ), appStoredFloat( (DOUBLE)Start.Y + PY ), appStoredFloat( (DOUBLE)Start.Z + PZ ) );
	Result.Actor = Info;
	if( Info->Owner )
		Result.Normal = Result.Normal.TransformVectorBy( Info->Owner->ToWorld() );
	Result.Material = TerrainHitMaterial( Info, X, Y );
	return 1;
}
#endif

// (Stock 0x10458a10, compared: built without optimisation in the stock DLL; the same tests, planes and order. It
// answers 1 when it hit, after filling Result. Unlike XMP's, no bDeleteMe test.)
UBOOL ATerrainInfo::LineCheckWithQuad( INT X, INT Y, FCheckResult &Result, FVector End, FVector Start, FVector Extent, INT CheckInvisibleQuads )
{
	guard(ATerrainInfo::LineCheckWithQuad);

#if !U2_RETAIL
	if( bDeleteMe )
		return 0;
#endif

#if U2_RETAIL
	// The stock's arithmetic: every vector step stored as a float (its code keeps no value in a register across a
	// statement), the triangles' normals from Core's three-point plane.
	if( !CheckInvisibleQuads && !GetQuadVisibilityBitmap( X, Y ) )
		return 0;
	{
		INT Flip = Inverted ? -1 : 1;
		UBOOL Turned = GetEdgeTurnBitmap( X, Y );
		INT v1 = GetGlobalVertex(X,Y);
		INT v2 = v1+1;
		INT v3 = GetGlobalVertex(X+1,Y+1);
		INT v4 = v3-1;
		FLOAT ZOffset = appStoredFloat( (DOUBLE)(FLOAT)Flip * -Extent.Z );
		FVector V1( Vertices(v1).X, Vertices(v1).Y, appStoredFloat( (DOUBLE)Vertices(v1).Z - ZOffset ) );
		FVector V2( Vertices(v2).X, Vertices(v2).Y, appStoredFloat( (DOUBLE)Vertices(v2).Z - ZOffset ) );
		FVector V3( Vertices(v3).X, Vertices(v3).Y, appStoredFloat( (DOUBLE)Vertices(v3).Z - ZOffset ) );
		FVector V4( Vertices(v4).X, Vertices(v4).Y, appStoredFloat( (DOUBLE)Vertices(v4).Z - ZOffset ) );
		FVector StartEnd( appStoredFloat( (DOUBLE)End.X - Start.X ), appStoredFloat( (DOUBLE)End.Y - Start.Y ), appStoredFloat( (DOUBLE)End.Z - Start.Z ) );

		// Normal: 123, turned: 124; the plane through V1; the edges V1, V2, the third.
		UBOOL Hit1 = Turned
			? RetailTerrainTriangle( this, X, Y, Result, End, Start, Extent, V1, Inverted ? V4 : V2, Inverted ? V2 : V4, V1, V1, V2, V4, Flip, StartEnd )
			: RetailTerrainTriangle( this, X, Y, Result, End, Start, Extent, V1, Inverted ? V3 : V2, Inverted ? V2 : V3, V1, V1, V2, V3, Flip, StartEnd );
		// Normal: 134, turned: 423; the plane through V3; the edges from the first, the third and the fourth.
		UBOOL Hit2 = Turned
			? RetailTerrainTriangle( this, X, Y, Result, End, Start, Extent, V4, Inverted ? V3 : V2, Inverted ? V2 : V3, V3, V4, V2, V3, Flip, StartEnd )
			: RetailTerrainTriangle( this, X, Y, Result, End, Start, Extent, V1, Inverted ? V4 : V3, Inverted ? V3 : V4, V3, V1, V3, V4, Flip, StartEnd );
		return Hit1 || Hit2;
	}
#endif

#if !U2_RETAIL
	if( !CheckInvisibleQuads && !GetQuadVisibilityBitmap( X, Y ) )
		return 0;

	UBOOL ret = 0;
	INT Flip = Inverted ? -1 : 1;
	UBOOL Turned = GetEdgeTurnBitmap( X, Y );

#if TERRAIN_MEM
	FVector V1;
	FVector V2;
	FVector V3;
	FVector V4;

	// If Vertices is still around
	if(Vertices.Num() > 0)
	{
	INT v1 = GetGlobalVertex(X,Y);
	INT v2 = v1+1;
	INT v3 = GetGlobalVertex(X+1,Y+1);
	INT v4 = v3-1;

		V1 = Vertices(v1); 
		V2 = Vertices(v2); 
		V3 = Vertices(v3); 
		V4 = Vertices(v4);
	}
	else
	{
		V1 = GetVertexFromStreamData(X, Y)->Position;
		V2 = GetVertexFromStreamData(X+1, Y)->Position;
		V3 = GetVertexFromStreamData(X+1, Y+1)->Position;
		V4 = GetVertexFromStreamData(X, Y+1)->Position;
	}
#else
	INT v1 = GetGlobalVertex(X,Y);
	INT v2 = v1+1;
	INT v3 = GetGlobalVertex(X+1,Y+1);
	INT v4 = v3-1;

	FVector V1 = Vertices(v1); 
	FVector V2 = Vertices(v2); 
	FVector V3 = Vertices(v3); 
	FVector V4 = Vertices(v4);
#endif
	FLOAT ZExt = Flip * Extent.Z;
	V1.Z +=ZExt;
	V2.Z +=ZExt;
	V3.Z +=ZExt;
	V4.Z +=ZExt;
	
	FVector StartEnd = End - Start;

	// Normal: 123
	// Turned: 124
	FVector N = Turned ?  (Inverted ? GetTriNormal( V1, V4, V2 ) : GetTriNormal( V1, V2, V4 ))
						: (Inverted ? GetTriNormal( V1, V3, V2 ) : GetTriNormal( V1, V2, V3 ));
	if( (N|StartEnd) < -0.0001f )
	{
		FVector Int = FLinePlaneIntersection( End, Start, FPlane(V1, N) );
		if( Result.Actor == NULL ||	((Int-Start).SizeSquared() < (Result.Location-Start).SizeSquared()) )  
		{
			FLOAT T = ((Int-Start|StartEnd)/(StartEnd|StartEnd));
			if( T >=0.f && T<=1.f )
			{		
				FVector& Vert3 = Turned ? V4 : V3;
				FVector NF = N*Flip;

				FPlane Plan1 = FPlane( V1, (V2-V1)^NF );
				FLOAT Dot1 = Plan1.PlaneDot(Int);				
				if( Dot1 <= Extent.X )
				{
					FPlane Plan2 =  FPlane( V2, (Vert3-V2)^NF );
					FLOAT Dot2 = Plan2.PlaneDot(Int);
					if( Dot2 <= Extent.X ) 
					{
						FPlane Plan3 = FPlane( Vert3, (V1-Vert3)^NF );
						FLOAT Dot3 = Plan3.PlaneDot(Int);
						if( Dot3 <= Extent.X ) 
				        {
					        FVector Dir = End - Start;
					        Dir.Normalize();
					        Result.Location = Int;
					        Result.Normal	= N;
					        FVector V       = End-Start;
					        Result.Time     = ((Result.Location-Start)|V)/(V|V);
					        Result.Time		= Clamp( Result.Time - 0.5f / V.Size(), 0.f, 1.f );
					        Result.Location	= Start + V * Result.Time;
        
					        Result.Material = TerrainHitMaterial( this, X, Y );
        
					        Result.Actor	= this;
					        if ( Owner )
						        Result.Normal = Result.Normal.TransformVectorBy(Owner->ToWorld());
					        ret = 1;
				        }
			        }
		        }
	        }
		}
	}

	// Normal: 134
	// Turned: 423
	N = Turned ?  (Inverted ? GetTriNormal( V4, V3, V2 ) : GetTriNormal( V4, V2, V3 ))
				: (Inverted ? GetTriNormal( V1, V4, V3 ) : GetTriNormal( V1, V3, V4 ));
	if( (N|StartEnd) < -0.0001f )
	{	
		FVector Int = FLinePlaneIntersection( End, Start, FPlane(V3, N) );
		if( Result.Actor == NULL ||
			((Int-Start).SizeSquared() < (Result.Location-Start).SizeSquared()) )  
		{
			FLOAT T = ((Int-Start|StartEnd)/(StartEnd|StartEnd));
			if( T >=0.f && T<=1.f )
			{
				FVector& Vert1 = Turned ? V4 : V1;				
				FVector& Vert3 = Turned ? V2 : V3;
				FVector& Vert4 = Turned ? V3 : V4;
				FVector NF = N*Flip;
				FLOAT Dot1 = FPlane( Vert1, (Vert3-Vert1)^NF ).PlaneDot(Int);
				if( Dot1 <= Extent.X ) 
				{
					FLOAT Dot2 = FPlane( Vert3, (Vert4-Vert3)^NF ).PlaneDot(Int);
					if( Dot2 <= Extent.X ) 
					{
						FLOAT Dot3 = FPlane( Vert4, (Vert1-Vert4)^NF ).PlaneDot(Int);
						if( Dot3 <= Extent.X )
						{
							FVector Dir = End - Start;
							Dir.Normalize();
							Result.Location = Int;
							Result.Normal	= N;
							FVector V       = End-Start;
							Result.Time     = ((Result.Location-Start)|V)/(V|V);
							Result.Time		= Clamp( Result.Time - 0.5f / V.Size(), 0.f, 1.f );
							Result.Location	= Start + V * Result.Time;

							Result.Material = TerrainHitMaterial( this, X, Y );

							Result.Actor	= this;
							if ( Owner )
								Result.Normal = Result.Normal.TransformVectorBy(Owner->ToWorld());
							ret = 1;
						}
					}
				} 
			}
		}
	}

	return ret;
#endif
	unguard;
}

// (XMP rejects whole sectors by their boxes first; the stock line check does not.)
#define SECTORREJECTFAILED( X, Y ) 1

UBOOL ATerrainInfo::LineCheck( FCheckResult &Result, FVector InEnd, FVector InStart, FVector InExtent, INT CheckInvisibleQuads )
{
	guard(ATerrainInfo::LineCheck);
	// Stock 0x1045b2d0, compared: the retail terrain's check answers whether it hit (1 = hit, 0 = nothing: also when
	// there is no terrain), unlike UPrimitive::LineCheck; ULevel::MultiLineCheck and MultiPointCheck (through
	// PointCheck) rely on it. The quads' range, the walk along the longer axis and the early stop are the stock's.
	if( !TerrainMap || Vertices.Num()==0 )
#if U2_RETAIL
		return 0;
#else
		return 1;
#endif

	FVector End = InEnd.TransformPointBy( ToHeightmap );
	FVector Start = InStart.TransformPointBy( ToHeightmap );
	FVector HeightmapExtent = InExtent.TransformVectorBy( ToHeightmap );
	FVector TraceDir = (End - Start).SafeNormal();
#if U2_RETAIL
	FLOAT HeightmapExtentX = HeightmapExtent.X;		// (stock: as transformed, no Abs)
#else
	FLOAT HeightmapExtentX = Abs(HeightmapExtent.X);
#endif

	Start -= TraceDir*HeightmapExtentX;
	End   += TraceDir*HeightmapExtentX;

	UBOOL Hit = 0;

	if( Start.X < 0 && End.X < 0 )
		goto ReturnLineCheck;
	if( Start.Y < 0 && End.Y < 0 )
		goto ReturnLineCheck;
	if( Start.X > HeightmapX-2 && End.X > HeightmapX-2 )
		goto ReturnLineCheck;
	if( Start.Y > HeightmapY-2 && End.Y > HeightmapY-2 )
		goto ReturnLineCheck;

	{
	Result.Actor = NULL;

	INT X1 = Clamp<INT>( Start.X, 0, HeightmapX-2 );
	INT X2 = Clamp<INT>( End.X  , 0, HeightmapX-2 );

	if( X1 == X2 )
	{
		INT Y1 = Clamp<INT>( Start.Y, 0, HeightmapY-2 );
		INT Y2 = Clamp<INT>( End.Y  , 0, HeightmapY-2 );
		if( Y1 == Y2 )
		{
			Hit = SECTORREJECTFAILED(X1, Y1) && LineCheckWithQuad( X1, Y1, Result, InEnd, InStart, InExtent, CheckInvisibleQuads );
			goto ReturnLineCheck;
		}

		INT YDir = Y1 > Y2 ? -1 : 1;
		// X = mY + c
		FLOAT m = (End.X - Start.X) / (End.Y - Start.Y);
		FLOAT c = End.X - m*End.Y;
		INT HitY=0;
		for( INT y=Y1; y*YDir<=Y2*YDir; y+=YDir )
		{
			FLOAT fx1 = m*y + c;
			FLOAT fx2 = m*(y+1) + c;
			if( fx1 > fx2 )
				Exchange( fx1, fx2 );
			fx1 -= HeightmapExtentX;
			fx2 += HeightmapExtentX;
			INT x1 = Clamp<INT>( fx1, 0, HeightmapX-2 );
			INT x2 = Clamp<INT>( fx2, 0, HeightmapX-2 );
			for( INT x=x1;x<=x2;x++ )
			{
				if( SECTORREJECTFAILED(x, y) && LineCheckWithQuad( x, y, Result, InEnd, InStart, InExtent, CheckInvisibleQuads ) )
				{
					if( !Hit )
						HitY = y;
					Hit = 1;
				}
			}
			if( Hit && Abs(HitY - y) > HeightmapExtentX )
				break;
		}
	}
	else
	{
		INT XDir = X1 > X2 ? -1 : 1;
		// Y = mX + c
		FLOAT m = (End.Y - Start.Y) / (End.X - Start.X);
		FLOAT c = End.Y - m*End.X;
		INT HitX=0;
		for( INT x=X1; x*XDir<=X2*XDir; x+=XDir )
		{
			FLOAT fy1 = m*x + c;
			FLOAT fy2 = m*(x+1) + c;
			if( fy1 > fy2 )
				Exchange( fy1, fy2 );
			fy1 -= HeightmapExtentX;
			fy2 += HeightmapExtentX;
			INT y1 = Clamp<INT>( fy1, 0, HeightmapY-2 );
			INT y2 = Clamp<INT>( fy2, 0, HeightmapY-2 );
			for( INT y=y1;y<=y2;y++ )
			{
				if( SECTORREJECTFAILED(x, y) && LineCheckWithQuad( x, y, Result, InEnd, InStart, InExtent, CheckInvisibleQuads ) )
				{
					if( !Hit )
						HitX = x;
					Hit = 1;
				}
			}
			if( Hit && Abs(HitX - x) > HeightmapExtentX )
				break;
		}
	}
	}

ReturnLineCheck:
#if U2_RETAIL
	return Hit;
#else
	return !Hit;
#endif
	unguard;
}

//
//	ATerrainInfo::PointCheck
//

UBOOL ATerrainInfo::PointCheck( FCheckResult &Result, FVector InPoint, FVector InExtent, INT CheckInvisibleQuads )
{
	// (Stock 0x1045b890, compared: 1 when the terrain is hit, like LineCheck; the height is put back on the hit's
	// location.)
	guard(ATerrainInfo::PointCheck);

	if(LineCheck(Result,InPoint - FVector(0,0,InExtent.Z),InPoint + FVector(0,0,InExtent.Z),FVector(InExtent.X,InExtent.Y,0),CheckInvisibleQuads))
	{
		Result.Location.Z += InExtent.Z;
		return 1;
	}
	else
		return 0;

	unguard;
}

UBOOL ATerrainInfo::GetClosestVertex( FVector& InLocation, FVector* InOutput, INT* InX, INT* InY )
{
	FVector H = InLocation.TransformPointBy( ToHeightmap );
	INT X = appRound(H.X);
	INT Y = appRound(H.Y);

	if( InX )	*InX = X;
	if( InY )	*InY = Y;

	if( X<0 || Y<0 || X>=HeightmapX || Y>=HeightmapY )
		return 0;

	if( InOutput )
		*InOutput = Vertices( GetGlobalVertex( X, Y ) );

	return 1;
}

static UBOOL SelectVertexX( ATerrainInfo* Info, INT InX, INT InY )
{
	TArray<FSelectedTerrainVertex>& SelectedVertices = Info->SelectedVertices;
#ifndef CONSOLE
	INT i;
	for( i=0;i<SelectedVertices.Num();i++ )
		if( SelectedVertices(i).X==InX && SelectedVertices(i).Y==InY )
		{
			SelectedVertices.Remove(i);
			return 0;
		}

	i = SelectedVertices.Add();
	SelectedVertices(i).X = InX;
	SelectedVertices(i).Y = InY;
	SelectedVertices(i).Weight = 1.0f * (GTerrainTools.GetStrength()/100.f);
	SelectedVertices(i).OldHeight = Info->GetHeightmap(InX,InY);
	SelectedVertices(i).Delta = 0;
#endif
    return 1;
}

UBOOL ATerrainInfo::SelectVertex( FVector Location )
{
	guard(ATerrainInfo::SelectVertex);
#ifndef CONSOLE
	INT X, Y;
	if( !GetClosestVertex( Location, NULL, &X, &Y ) )
		return 0;

	// Capture information about the first vertex clicked.  Some brushes need this info.
	if( GTerrainTools.bFirstClick )
	{
		GTerrainTools.RefHeight = GetHeightmap(X,Y);
		GTerrainTools.bFirstClick = 0;
	}

	if( !SelectVertexX( this, X, Y ) ) return 0;

	// Select mirrored vertices

	switch( GTerrainTools.GetMirrorAxis() )
	{
		case MIRRORAXIS_X:
			if( !SelectVertexX( this, TerrainMap->USize - X, Y ) ) return 0;
			break;

		case MIRRORAXIS_Y:
			if( !SelectVertexX( this, X, TerrainMap->VSize - Y ) ) return 0;
			break;

		case MIRRORAXIS_XY:
			if( !SelectVertexX( this, TerrainMap->USize - X, Y ) ) return 0;
			if( !SelectVertexX( this, X, TerrainMap->VSize - Y ) ) return 0;
			if( !SelectVertexX( this, TerrainMap->USize - X, TerrainMap->VSize - Y ) ) return 0;
			break;
	}

#endif
	return 1;
	unguard;
}

void ATerrainInfo::ConvertHeightmapFormat()
{
	guard(ATerrainInfo::ConvertHeightmapFormat);

	if(TerrainMap->Format != TEXF_P8)	return;

	TArray<BYTE> OldData(TerrainMap->USize*TerrainMap->VSize);
	appMemcpy( &OldData(0), &TerrainMap->Mips(0).DataArray(0), TerrainMap->USize*TerrainMap->VSize);
	TerrainMap->Palette = NULL;
	TerrainMap->Format	= TEXF_G16;
	TerrainMap->Init( TerrainMap->USize, TerrainMap->VSize );
	TerrainMap->bRealtimeChanged = 1;

	for( INT i = 0 ; i < OldData.Num() ; i++ )
		*(_WORD *)(&TerrainMap->Mips(0).DataArray((i*2))) = 256*OldData(i);

	unguard;
}

// Soft select vertices on the terrain.  Verts within the InnerRadius get a full weight associated with them.
void ATerrainInfo::SoftSelect( FLOAT InnerRadius, FLOAT OuterRadius )
{
	guard(ATerrainInfo::SoftSelect);
#ifndef CONSOLE
	// Reset deltas
	for( INT i=0;i<SelectedVertices.Num();i++ )
	{
		SelectedVertices(i).Delta = 0.f;
		SelectedVertices(i).OldHeight = GetHeightmap(SelectedVertices(i).X,SelectedVertices(i).Y);
	}

	FVector R = (Rotation.Vector() * OuterRadius).TransformVectorBy( ToHeightmap );
	INT Delta = (INT)(R.Size2D() + 1);;

	INT Num = SelectedVertices.Num();

	for( INT i=0;i<Num;i++ )
	{
		FVector Vertex = Vertices( GetGlobalVertex(SelectedVertices(i).X,SelectedVertices(i).Y) );

		INT MaxDist=0;
		for( INT y=Max<INT>(0,SelectedVertices(i).Y-Delta);y<=Min<INT>(SelectedVertices(i).Y+Delta,HeightmapY-1); y++ )
			for( INT x=Max<INT>(0,SelectedVertices(i).X-Delta);x<=Min<INT>(SelectedVertices(i).X+Delta,HeightmapX-1); x++ )
			{
				FLOAT Dist = (Vertex-Vertices(GetGlobalVertex(x,y))).Size2D();
				if( Dist<OuterRadius && Dist>MaxDist )
					MaxDist = (INT) Dist;
			}

		for( INT y=Max<INT>(0,SelectedVertices(i).Y-Delta);y<=Min<INT>(SelectedVertices(i).Y+Delta,HeightmapY-1); y++ )
		{
			for( INT x=Max<INT>(0,SelectedVertices(i).X-Delta);x<=Min<INT>(SelectedVertices(i).X+Delta,HeightmapX-1); x++ )
			{
				INT GlobalVertex = GetGlobalVertex(x,y);
				FLOAT Dist = (Vertex-Vertices(GlobalVertex)).Size2D();

				FLOAT NewDist = Dist - InnerRadius;
				INT NewMaxDist = (INT)(MaxDist - InnerRadius);
				if(NewDist > NewMaxDist)
					continue;

				FLOAT Weight;
				if( Dist > InnerRadius )
					Weight = SelectedVertices(i).Weight * (0.5+(0.5f*appCos(PI*(NewDist/NewMaxDist))));
				else
					Weight = 1.0f;

				Weight *= (GTerrainTools.GetStrength()/100.f);
							
				if( Weight > 0 )
				{
					UBOOL bFound = 0;
					for( INT j=0;j<SelectedVertices.Num();j++ )
					{
						if( SelectedVertices(j).X==x && 
							SelectedVertices(j).Y==y )
						{
							bFound = 1;
							if( SelectedVertices(j).Weight < Weight )
								SelectedVertices(j).Weight = Weight;
						}
					}
					if( !bFound )
					{
						INT idx = SelectedVertices.Add();
						SelectedVertices(idx).X = x;
						SelectedVertices(idx).Y = y;
						SelectedVertices(idx).Weight = Weight;
						SelectedVertices(idx).OldHeight = GetHeightmap(x,y);
						SelectedVertices(idx).Delta = 0;
					}
				}
			}
		}
	}
#endif
	unguard;
}
void ATerrainInfo::SoftDeselect()
{
	guard(ATerrainInfo::SoftDeselect);
	for( INT i=0;i<SelectedVertices.Num();i++ )
	{
		if( SelectedVertices(i).Weight != 1.f )
		{
			SelectedVertices.Remove(i);
			--i;
		}
	}
	unguard;
}
// Selects all the vertices on the heightmap which fall inside the specified box.
void ATerrainInfo::SelectVerticesInBox( FBox& InRange )
{
	guard(ATerrainInfo::SelectVerticesInBox);

	FVector Start, End;

	Start = InRange.Min.TransformPointBy( ToHeightmap );
	End = InRange.Max.TransformPointBy( ToHeightmap );

	SelectedVertices.Empty();

	for( INT y = (INT)Start.Y ; y <= (INT)End.Y ; y++ )
	{
		for( INT x = (INT)Start.X ; x <= (INT)End.X ; x++ )
		{
			INT i = SelectedVertices.Add();
			SelectedVertices(i).X = x;
			SelectedVertices(i).Y = y;
			SelectedVertices(i).Weight = 1.0f;
			SelectedVertices(i).OldHeight = GetHeightmap(x,y);
			SelectedVertices(i).Delta = 0;
		}
	}

	unguard;
}

void ATerrainInfo::MoveVertices( FLOAT Delta )
{
	guard(ATerrainInfo::MoveVertices);
	if( !SelectedVertices.Num() )
		return;

	for( INT i=0;i<SelectedVertices.Num();i++ )
	{
		SelectedVertices(i).Delta += Delta;

		INT NewHeight = Clamp<INT>( SelectedVertices(i).OldHeight - 8.f * SelectedVertices(i).Delta * SelectedVertices(i).Weight, 0, 65535 );

		SetHeightmap( SelectedVertices(i).X, SelectedVertices(i).Y, NewHeight );
	}

	UpdateFromSelectedVertices();

	unguard;
}
void ATerrainInfo::ResetMove()
{
	guard(ATerrainInfo::ResetMove);
	if( !SelectedVertices.Num() )
		return;
	for( INT i=0;i<SelectedVertices.Num();i++ )
	{
		SelectedVertices(i).Delta = 0;
		SetHeightmap( SelectedVertices(i).X, SelectedVertices(i).Y, SelectedVertices(i).OldHeight );
	}

	UpdateFromSelectedVertices();
	unguard;
}
FBox ATerrainInfo::GetSelectedVerticesBounds()
{
	guard(ATerrainInfo::GetSelectedVerticesBounds);

	FBox BBox( FVector(HeightmapX, HeightmapY, 0), FVector(-HeightmapX, -HeightmapY, 0) );

	for( INT i = 0 ; i < SelectedVertices.Num() ; i++ )
		BBox += FVector( SelectedVertices(i).X, SelectedVertices(i).Y, 0 );

	return BBox;

	unguard;

}
// Updates the terrain to reflect changes to the selected vertices.
void ATerrainInfo::UpdateFromSelectedVertices()
{
	guard(ATerrainInfo::UpdateFromSelectedVertices);

	FBox BBox = GetSelectedVerticesBounds();

	BBox.Min.X--;
	BBox.Min.Y--;
	BBox.Max.X++;
	BBox.Max.Y++;

	// Make sure we're contained within the heightmap
	BBox.Min.X = Max<FLOAT>( BBox.Min.X, 0.f );
	BBox.Min.Y = Max<FLOAT>( BBox.Min.Y, 0.f );
	BBox.Max.X = Min<FLOAT>( BBox.Max.X, HeightmapX );
	BBox.Max.Y = Min<FLOAT>( BBox.Max.Y, HeightmapY );

	Update(0.f, BBox.Min.X, BBox.Min.Y, BBox.Max.X, BBox.Max.Y, 1 );

	unguard;
}

IMPLEMENT_CLASS(ATerrainInfo);

// Draws a shape conforming circle at a 3D location on the terrain.
static inline void DrawCircleOnTerrainX( FRenderInterface* RI, ATerrainInfo* InTerrainInfo, FVector InLocation, INT InRadius, FColor InColor )
{
	guard(DrawCircleOnTerrain);

	// Compute a decent number of sides for the radius markers, based on the radii.
	#define SIDES_MAX	32
	INT Sides = InRadius/24;
	Sides = Min( Sides, SIDES_MAX );	// Stay between 8 and SIDES_MAX
	Sides = Max( Sides,  8 );

	FVector Points[SIDES_MAX];
	FVector Origin = FVector( InRadius, 0, 0);
	FRotator StepRotation( 0, 65536/Sides, 0 );
	FCheckResult Check;
	INT Flip = InTerrainInfo->Inverted ? -1 : 1;

	for( INT x = 0 ; x < Sides ; x++ )
	{
		Points[x] = Origin.TransformVectorBy( GMath.UnitCoords * (StepRotation * x)) + InLocation;
		Points[x].Z = HALF_WORLD_MAX/2;
		
#if U2_RETAIL
		if( InTerrainInfo->LineCheck( Check, Points[x] + (FVector(0,0,-Flip)*WORLD_MAX), Points[x] - (FVector(0,0,-Flip)*WORLD_MAX), FVector(0,0,0), 1 )!=0 )	// (retail: 1 = hit)
#else
		if( InTerrainInfo->LineCheck( Check, Points[x] + (FVector(0,0,-Flip)*WORLD_MAX), Points[x] - (FVector(0,0,-Flip)*WORLD_MAX), FVector(0,0,0), 1 )==0 )
#endif
			Points[x] = Check.Location;
		else
			Points[x] = x > 0 ? Points[x-1] : InLocation;
	}

	FLineBatcher	LineBatcher(RI,0);

	for( INT x = 0 ; x < Sides ; x++ )
		LineBatcher.DrawLine( Points[x], Points[(x+1)%Sides], InColor );

	LineBatcher.Flush();

	unguard;
}

#ifndef CONSOLE
static inline void DrawCircleOnTerrain( FRenderInterface* RI, ATerrainInfo* InTerrainInfo, FVector& InLocation, INT InRadius, FColor InColor )
{
	guard(DrawCircleOnTerrain);

	DrawCircleOnTerrainX( RI, InTerrainInfo, InLocation, InRadius, InColor );

	FVector Mirror;
	Mirror = InLocation.TransformPointBy( InTerrainInfo->ToHeightmap );
	Mirror.X = InTerrainInfo->TerrainMap->USize - Mirror.X;
	Mirror.Y = InTerrainInfo->TerrainMap->VSize - Mirror.Y;
	Mirror = Mirror.TransformPointBy( InTerrainInfo->ToWorld );

	switch( GTerrainTools.GetMirrorAxis() )
	{
		case MIRRORAXIS_X:
			DrawCircleOnTerrainX( RI, InTerrainInfo, FVector( Mirror.X, InLocation.Y, InLocation.Z), InRadius, InColor );
			break;

		case MIRRORAXIS_Y:
			DrawCircleOnTerrainX( RI, InTerrainInfo, FVector( InLocation.X, Mirror.Y, InLocation.Z), InRadius, InColor );
			break;

		case MIRRORAXIS_XY:
			DrawCircleOnTerrainX( RI, InTerrainInfo, FVector( Mirror.X, InLocation.Y, InLocation.Z), InRadius, InColor );
			DrawCircleOnTerrainX( RI, InTerrainInfo, FVector( InLocation.X, Mirror.Y, InLocation.Z), InRadius, InColor );
			DrawCircleOnTerrainX( RI, InTerrainInfo, FVector( Mirror.X, Mirror.Y, InLocation.Z), InRadius, InColor );
			break;
	}

	unguard;
}
#endif

#ifndef CONSOLE
static void DrawSegmentedLine( FRenderInterface* RI, ATerrainInfo* InTerrainInfo, FVector InStart, FVector InEnd, FColor InColor )
{
	guard(DrawSegmentedLine);

	FLineBatcher	LineBatcher(RI,0);
	FVector			Start,
					End,
					Step;

	Start = InStart.TransformPointBy( InTerrainInfo->ToHeightmap );
	End = InEnd.TransformPointBy( InTerrainInfo->ToHeightmap );

	FBox Rect(0);
	Rect += Start;
	Rect += End;

	// Assumes that the line will run along either the X or Y axis.  Diagonal lines aren't supported.
	FVector LineStart, LineEnd;
	if( Rect.Max.X - Rect.Min.X )
	{
		LineStart = InTerrainInfo->Vertices( InTerrainInfo->GetGlobalVertex(Rect.Min.X, Rect.Min.Y ) );
		for( INT x = (INT)Rect.Min.X+1 ; x <= (INT)Rect.Max.X ; x++ )
		{
			LineEnd = InTerrainInfo->Vertices( InTerrainInfo->GetGlobalVertex(x, Rect.Min.Y ) );
			LineBatcher.DrawLine(LineStart,LineEnd,InColor);

			LineStart = LineEnd;
		}
	}
	else
	{
		LineStart = InTerrainInfo->Vertices( InTerrainInfo->GetGlobalVertex(Rect.Min.X, Rect.Min.Y ) );
		for( INT y = (INT)Rect.Min.Y+1 ; y <= (INT)Rect.Max.Y ; y++ )
		{
			LineEnd = InTerrainInfo->Vertices( InTerrainInfo->GetGlobalVertex(Rect.Min.X, y ) );
			LineBatcher.DrawLine(LineStart,LineEnd,InColor);

			LineStart = LineEnd;
		}
	}
	LineBatcher.Flush();

	unguard;
}

// Draws a shape conforming rectangle on the terrain.
static void DrawRectOnTerrain( FRenderInterface* RI, ATerrainInfo* InTerrainInfo, FBox InRect, FColor InColor )
{
	guard(DrawRectOnTerrain);

	DrawSegmentedLine( RI, InTerrainInfo, FVector( InRect.Min.X, InRect.Min.Y, 0), FVector( InRect.Min.X, InRect.Max.Y, 0 ), InColor );
	DrawSegmentedLine( RI, InTerrainInfo, FVector( InRect.Min.X, InRect.Max.Y, 0), FVector( InRect.Max.X, InRect.Max.Y, 0 ), InColor );
	DrawSegmentedLine( RI, InTerrainInfo, FVector( InRect.Max.X, InRect.Max.Y, 0), FVector( InRect.Max.X, InRect.Min.Y, 0 ), InColor );
	DrawSegmentedLine( RI, InTerrainInfo, FVector( InRect.Max.X, InRect.Min.Y, 0), FVector( InRect.Min.X, InRect.Min.Y, 0 ), InColor );

	unguard;
}
#endif

// Draws a vertex marker
static inline void DrawVertex( FSceneNode* SceneNode, FRenderInterface* RI, FVector& InLocation, FColor InColor )
{
	guard(DrawVertex);
#ifndef CONSOLE
	// Draw the pin.

	FLineBatcher(RI).DrawLine(InLocation,InLocation - FVector(0,0,32),InColor);

	// Draw the pinhead.

	FCanvasUtil	CanvasUtil(SceneNode->Viewport,RI);
	UTexture*	Tex = GTerrainTools.WhiteCircle;
	FPlane		P = SceneNode->Project(InLocation);
	FVector		C = CanvasUtil.ScreenToCanvas.TransformFVector(P);

	CanvasUtil.DrawTile(
			C.X - (Tex->USize/2),
			C.Y - (Tex->VSize/2),
			C.X + (Tex->USize/2),
			C.Y + (Tex->VSize/2),
			0,0,
			Tex->UClamp,Tex->VClamp,
			C.Z,
			Tex,
			//!!MAT   PF_Masked,
			InColor
			);
#endif
	unguard;
}


/*------------------------------------------------------------------------------
    Terrain Rendering.
------------------------------------------------------------------------------*/

//
// UTerrainMaterial
//
UMaterial* UTerrainMaterial::CheckFallback()
{
	return this;
}
UBOOL UTerrainMaterial::HasFallback()
{
	return 0;
}

IMPLEMENT_CLASS(UTerrainMaterial);

//
// UTerrainRenderMaterial: a shader that draws one layer of a terrain as the layer's texture, moved by the
// layer's matrix over world coordinates, times its alpha map on the second texture coordinates.
// (Nothing in the stock Engine.dll calls SetTerrain; ATerrainInfo::Render draws with UTerrainMaterial.)
//
void UTerrainRenderMaterial::SetTerrain( ATerrainInfo* TerrainInfo, INT Layer, FMatrix TextureMatrix, INT RetailUnknown1, INT RetailUnknown2 )
{
	guard(UTerrainRenderMaterial::SetTerrain);

	DECLARE_STATIC_UOBJECT( UTexMatrix, TerrainModifier, { TerrainModifier->TexCoordSource = TCS_WorldCoords; } );
	DECLARE_STATIC_UOBJECT( UTexModifier, AlphamapModifier, { AlphamapModifier->TexCoordSource = TCS_Stream1; } );
	DECLARE_STATIC_UOBJECT( UCombiner, Combiner, { Combiner->CombineOperation = CO_Multiply; } );

	TerrainModifier->Matrix		= TextureMatrix;
	TerrainModifier->Material	= TerrainInfo->Layers[Layer].Texture;
	AlphamapModifier->Material	= TerrainInfo->Layers[Layer].AlphaMap;

	Combiner->Material1		= TerrainModifier;
	Combiner->Material2		= AlphamapModifier;
	Combiner->Mask			= AlphamapModifier;
	Combiner->Modulate2X	= 1;

	Diffuse = Combiner;
	Opacity = Combiner;

	unguard;
}

IMPLEMENT_CLASS(UTerrainRenderMaterial);

#if !U2_STOCK_ABI
IMPLEMENT_CLASS(UTerrainLayersMaterial);

ENGINE_API INT GMaxSimultaneousTerrainLayers = 1;
#endif

//
//	FDynamicTerrainProjector
//
class FDynamicTerrainProjector : public FIndexBuffer
{
public:

	UTerrainSector*				Sector;
	FProjectorRenderInfo*		ProjectorInfo;
	FDynamicTerrainProjector*	Next;
	INT							MinQuadX,
								MinQuadY,
								MaxQuadX,
								MaxQuadY;

	// Only valid after GetContents.

	INT	ClippedNumTriangles,
		MinIndex,
		MaxIndex;

	// Constructor.

	FDynamicTerrainProjector(UTerrainSector* InSector,FProjectorRenderInfo* InInfo,INT InMinX,INT InMinY,INT InMaxX,INT InMaxY,FDynamicTerrainProjector* InNext)
	{
		Sector = InSector;
		ProjectorInfo = InInfo;
		MinQuadX = InMinX;
		MinQuadY = InMinY;
		MaxQuadX = InMaxX;
		MaxQuadY = InMaxY;
		Next = InNext;
		ClippedNumTriangles = 0;
		MinIndex = MAXWORD;
		MaxIndex = 0;
	}

	// FRenderResource interface.
	virtual QWORD GetCacheId() { return 0; }
	virtual INT GetRevision() { return 1; }

	// FIndexBuffer interface.
	virtual INT GetSize() { return (MaxQuadX - MinQuadX + 1) * (MaxQuadY - MinQuadY + 1) * 2 * 3 * sizeof(_WORD); }
	virtual INT GetIndexSize() { return sizeof(_WORD); }
	virtual void GetContents(INDEXDATA* Data)
	{
        guard(FDynamicTerrainProjector::GetContents);
		_WORD*	DestIndex = (_WORD*)Data;

		for( INT y=MinQuadY;y<=MaxQuadY;y++ )
		{
			for( INT x=MinQuadX;x<=MaxQuadX;x++ )
			{
				// index buffer vertex offsets
				INT v1 = Sector->GetLocalVertex(x,y);
				INT v2 = v1+1;
				INT v3 = Sector->GetLocalVertex(x+1,y+1);
				INT v4 = v3-1;

				// global vertex offsets
				INT gv1 = Sector->GetGlobalVertex(x,y);
				INT gv2 = gv1+1;
				INT gv3 = Sector->GetGlobalVertex(x+1,y+1);
				INT gv4 = gv3-1;

				FVector V1 = Sector->Info->Vertices(gv1);
				FVector V2 = Sector->Info->Vertices(gv2);
				FVector V3 = Sector->Info->Vertices(gv3);
				FVector V4 = Sector->Info->Vertices(gv4);
				INT O1 = CheckVertexForProjector( V1, ProjectorInfo->FrustumPlanes );
				INT O2 = CheckVertexForProjector( V2, ProjectorInfo->FrustumPlanes );
				INT O3 = CheckVertexForProjector( V3, ProjectorInfo->FrustumPlanes );
				INT O4 = CheckVertexForProjector( V4, ProjectorInfo->FrustumPlanes );
			
				UBOOL Turned = Sector->Info->GetEdgeTurnBitmap( x+Sector->OffsetX, y+Sector->OffsetY );

				if( Turned )
				{
					// 142
					for( INT i=0;i<6;i++ )
						if( O1&(1<<i) && O4&(1<<i) && O2&(1<<i) )
							goto SkipTri1;
					*DestIndex++ = v1;
					*DestIndex++ = v4;
					*DestIndex++ = v2;

					ClippedNumTriangles++;
					MinIndex = Min(MinIndex,v1);
					MaxIndex = Max(MaxIndex,v4);
				}
				else
				{
					// 143
					for( INT i=0;i<6;i++ )
						if( O1&(1<<i) && O4&(1<<i) && O3&(1<<i) )
							goto SkipTri1;
					*DestIndex++ = v1;
					*DestIndex++ = v4;
					*DestIndex++ = v3;

					ClippedNumTriangles++;
					MinIndex = Min(MinIndex,v1);
					MaxIndex = Max(MaxIndex,v3);
				}
				
	SkipTri1:;
				if( Turned )
				{
					// 432
					for( INT i=0;i<6;i++ )
						if( O4&(1<<i) && O3&(1<<i) && O2&(1<<i) )
							goto SkipTri2;
					*DestIndex++ = v4;
					*DestIndex++ = v3;
					*DestIndex++ = v2;

					ClippedNumTriangles++;
					MinIndex = Min(MinIndex,v2);
					MaxIndex = Max(MaxIndex,v3);
				}
				else
				{
					// 132
					for( INT i=0;i<6;i++ )
						if( O1&(1<<i) && O3&(1<<i) && O2&(1<<i) )
							goto SkipTri2;
					*DestIndex++ = v1;
					*DestIndex++ = v3;
					*DestIndex++ = v2;

					ClippedNumTriangles++;
					MinIndex = Min(MinIndex,v1);
					MaxIndex = Max(MaxIndex,v3);
				}
	SkipTri2:;
			}
		}
        unguard;
	}
};

#if !U2_STOCK_ABI
//
// A merged pass of a visible sector.
//
struct FTerrainMergedDraw
{
	UTerrainSector*		Sector;
	FTerrainMergedPass*	Pass;
	UBOOL				FirstLayer;		// has the first layer that shows in the sector, which overwrites
	INT					Order;			// the sector's
};

static INT Compare( FTerrainMergedDraw& A, FTerrainMergedDraw& B )
{
	// GenerateMergedPasses sorts the passes of a sector by their layers too.
	if( A.Pass->Layers != B.Pass->Layers )
		return A.Pass->Layers > B.Pass->Layers ? 1 : -1;
	if( A.FirstLayer != B.FirstLayer )
		return A.FirstLayer ? -1 : 1;
	return A.Order - B.Order;
}

//
// ATerrainInfo::RenderMergedPasses - draws the sectors' merged passes, those of the same layers together: the device
// changes its program and blending for a set of layers once, not in every sector.
//
void ATerrainInfo::RenderMergedPasses( FRenderInterface* RI, INT RendMap, const INT* SectorOrder, INT NumSectors )
{
	guard(ATerrainInfo::RenderMergedPasses);

	FMemMark Mark(GMem);

	for( INT s=0; s<NumSectors; s++ )
		if( !Sectors(SectorOrder[s])->HasMergedPasses )
			GenerateMergedPasses( GMaxSimultaneousTerrainLayers );

	INT MaxDraws = 0;
	for( INT s=0; s<NumSectors; s++ )
		MaxDraws += Sectors(SectorOrder[s])->MergedPasses.Num();

	FTerrainMergedDraw* Draws = New<FTerrainMergedDraw>( GMem, MaxDraws );
	INT NumDraws = 0;
	for( INT s=NumSectors-1; s>=0; s-- )
	{
		UTerrainSector* Sector = Sectors(SectorOrder[s]);
		DWORD First = 1;
		for( INT Pass=0; Pass<Sector->RenderPasses.Num() && !Sector->RenderPasses(Pass).Visible; Pass++ )
			First <<= 1;
		for( INT Pass=0; Pass<Sector->MergedPasses.Num(); Pass++ )
		{
			FTerrainMergedDraw& Draw = Draws[NumDraws];
			Draw.Sector		= Sector;
			Draw.Pass		= &Sector->MergedPasses(Pass);
			Draw.FirstLayer	= (Draw.Pass->Layers & First) != 0;
			Draw.Order		= NumDraws++;
		}
	}
	Sort( Draws, NumDraws );

	RI->EnableLighting( 0, RendMap != REN_PlainTex, 0, NULL, RendMap == REN_LightingOnly, FSphere(FVector(0,0,0),0) );
	for( INT i=0; i<NumDraws; i++ )
	{
		FTerrainMergedDraw&	Draw	= Draws[i];
		FTerrainMergedPass&	Pass	= *Draw.Pass;

		// The sector's vertices and their static lighting.
		FVertexStream* Streams[2] = { &Draw.Sector->VertexStream, &Draw.Sector->LightColorStream };
		RI->SetVertexStreams( VS_FixedFunction, Streams, 2 );

		if( i == 0 || Draws[i-1].Pass->Layers != Pass.Layers || Draws[i-1].FirstLayer != Draw.FirstLayer )
		{
			DECLARE_STATIC_UOBJECT( UTerrainLayersMaterial, Material, {} );
			Material->Layers.Empty();
			for( INT Layer=0; Layer<ARRAY_COUNT(Layers); Layer++ )
			{
				if( !(Pass.Layers & ((DWORD)1 << Layer)) )
					continue;
				FTerrainMaterialLayer& MaterialLayer = Material->Layers( Material->Layers.Add() );
				MaterialLayer.Texture		= Layers[Layer].Texture;
				MaterialLayer.AlphaWeight	= Layers[Layer].AlphaMap;
				MaterialLayer.TextureMatrix	= Layers[Layer].TerrainMatrix;
			}
			Material->Texture		= Material->Layers(0).Texture;
			Material->AlphaMap		= Material->Layers(0).AlphaWeight;
			Material->TextureMatrix	= Material->Layers(0).TextureMatrix;
			Material->FirstLayer	= Draw.FirstLayer;

			FString		ErrorString;
			UMaterial*	ErrorMaterial = NULL;
			RI->SetMaterial( Material, &ErrorString, &ErrorMaterial );
		}

		RI->SetIndexBuffer( &Pass.Indices, 0 );
		RI->DrawPrimitive( PT_TriangleList, 0, Pass.Indices.Indices.Num()/3, Pass.MinIndex, Pass.MaxIndex );
		RETAIL_STAT(GRetailStats,0xa8) += Pass.Indices.Indices.Num()/3;
	}

	Mark.Pop();

	unguard;
}
#endif

//
// ATerrainInfo::Render - render terrain
//
void ATerrainInfo::Render(FLevelSceneNode* SceneNode,FRenderInterface* RI,FVisibilityInterface* VI, FDynamicLight** DynamicLights,INT NumDynamicLights,FProjectorRenderInfo** DynamicProjectors,INT NumDynamicProjectors)
{
	// (Stock 0x10460970. The visible sectors are drawn from the nearest to the farthest, each with its own
	// vertex buffer and colours, one pass for every layer that shows in it; then the projectors on it.)
	guard(ATerrainInfo::Render);

	if( !TerrainMap )
		return;

	FStats*	Stats = GRetailStats;

	RI->PushState();

	RI->SetTransform(TT_LocalToWorld,FMatrix::Identity);

	PUSH_HIT(SceneNode->Viewport,HTerrain(this));

	FMemMark Mark(GMem);

	// Sort the sectors by distance.
	INT* SectorOrder = New<INT>(GMem,Sectors.Num());
	for( INT s=Sectors.Num()-1;s>=0;s-- )
		SectorOrder[s] = (appRound( FDist( Sectors(s)->Location, SceneNode->ViewOrigin ) ) << 16) + s;
	IntSortOrder = -1;
	Sort( SectorOrder, Sectors.Num() );
	for( INT s=Sectors.Num()-1;s>=0;s-- )
		SectorOrder[s] &= 0xFFFF;

	// In the game the merged passes of all sectors are drawn first; the editor and the wireframes draw the layers.
	INT			NumSectors	= Sectors.Num();
#if U2_STOCK_ABI
	const UBOOL	Merged		= 0;
#else
	const INT	RendMap		= SceneNode->Viewport->Actor->RendMap;
	const UBOOL	Merged		= !GIsEditor && RendMap != REN_Wire;
	if( Merged )
	{
		NumSectors = 0;
		for( INT s=0;s<Sectors.Num();s++ )
			if( VI->Visible( FBox( Sectors(SectorOrder[s])->Bounds, 8 ) ) )
				SectorOrder[NumSectors++] = SectorOrder[s];
		RenderMergedPasses( RI, RendMap, SectorOrder, NumSectors );
	}
#endif

	for( INT s=NumSectors-1;s>=0;s-- )
	{
		UTerrainSector*	Sector = Sectors(SectorOrder[s]);
		FBox			SectorBox( Sector->Bounds, 8 );

		if( !Merged && !VI->Visible(SectorBox) )
			continue;

		RETAIL_STAT(Stats,0xa4)++;

		if(GIsEditor)
			Sector->StaticLight(0);

		// Build a list of dynamic projectors hitting each sector.
		FDynamicTerrainProjector**	SectorProjectors = NewZeroed<FDynamicTerrainProjector*>(GMem,Sectors.Num());

		for(INT ProjectorIndex = 0;ProjectorIndex < NumDynamicProjectors;ProjectorIndex++)
		{
			FProjectorRenderInfo*	ProjectorInfo = DynamicProjectors[ProjectorIndex];

			check(ProjectorInfo->Projector);

			FBox	LocalBoundingBox = ProjectorInfo->Projector->Box.TransformBy(ToHeightmap);
			INT		MinX = appFloor(LocalBoundingBox.Min.X),
					MaxX = appFloor(LocalBoundingBox.Max.X),
					MinY = appFloor(LocalBoundingBox.Min.Y),
					MaxY = appFloor(LocalBoundingBox.Max.Y),
					MinSectorX = MinX / TERRAINSECTORSIZE,
					MaxSectorX = MaxX / TERRAINSECTORSIZE,
					MinSectorY = MinY / TERRAINSECTORSIZE,
					MaxSectorY = MaxY / TERRAINSECTORSIZE;

			for(INT Y = MinSectorY;Y <= MaxSectorY;Y++)
			{
				if(Y >= 0 && Y < SectorsY)
				{
					for(INT X = MinSectorX;X <= MaxSectorX;X++)
					{
						if(X >= 0 && X < SectorsX)
						{
							INT				SectorIndex = X + Y * SectorsX;
							UTerrainSector*	ProjectorSector = Sectors(SectorIndex);

							// (As the stock code has it: the test is with the box of the sector being drawn.)
							if(SectorBox.Intersect(ProjectorInfo->Projector->Box))
								SectorProjectors[SectorIndex] = new(GMem) FDynamicTerrainProjector(
																			ProjectorSector,
																			ProjectorInfo,
																			Clamp(MinX - X * TERRAINSECTORSIZE,0,ProjectorSector->QuadsX - 1),
																			Clamp(MinY - Y * TERRAINSECTORSIZE,0,ProjectorSector->QuadsY - 1),
																			Clamp(MaxX - X * TERRAINSECTORSIZE,0,ProjectorSector->QuadsX - 1),
																			Clamp(MaxY - Y * TERRAINSECTORSIZE,0,ProjectorSector->QuadsY - 1),
																			SectorProjectors[SectorIndex]
																			);
						}
					}
				}
			}
		}

		// The sector's vertices and their static lighting.
		FVertexStream*	Streams[2] = { &Sector->VertexStream, &Sector->LightColorStream };
		if( !Merged )
			RI->SetVertexStreams(VS_FixedFunction,Streams,2);

		INT	NumLayersDrawn = 0;
		for( INT Pass=0;!Merged && Pass<Sector->RenderPasses.Num();Pass++ )
		{
			FTerrainSectorRenderPass&	RenderPass = Sector->RenderPasses(Pass);

			if( !RenderPass.Visible )
				continue;

			if( Layers[Pass].AlphaMap && Layers[Pass].Texture && SceneNode->Viewport->Actor->RendMap != REN_Wire )
			{
				RI->SetIndexBuffer(&RenderPass.Indices,0);

				if( RenderPass.MinIndex == MAXINT )
				{
					// (A pass of an old file: the range of its indices was not saved.)
					RenderPass.MaxIndex = 0;
					for( INT i=0;i<RenderPass.NumIndices;i++ )
					{
						if( RenderPass.Indices.Indices(i) < RenderPass.MinIndex )
							RenderPass.MinIndex = RenderPass.Indices.Indices(i);
						if( RenderPass.Indices.Indices(i) > RenderPass.MaxIndex )
							RenderPass.MaxIndex = RenderPass.Indices.Indices(i);
					}
				}

				DECLARE_STATIC_UOBJECT( UTerrainMaterial, TerrainMaterial, {} );
				TerrainMaterial->Texture		= Layers[Pass].Texture;
				TerrainMaterial->AlphaMap		= Layers[Pass].AlphaMap;
				TerrainMaterial->TextureMatrix	= Layers[Pass].TerrainMatrix;
				TerrainMaterial->FirstLayer		= NumLayersDrawn == 0;

				FString		ErrorString;
				UMaterial*	ErrorMaterial = NULL;

				if( SceneNode->Viewport->Actor->RendMap==REN_LightingOnly )
					RI->EnableLighting(0, 1, 0, NULL, 1, FSphere(FVector(0,0,0),0));
				else if( SceneNode->Viewport->Actor->RendMap==REN_PlainTex )
					RI->EnableLighting(0, 0, 0, NULL, 0, FSphere(FVector(0,0,0),0));
				else
					RI->EnableLighting(0, 1, 0, NULL, 0, FSphere(FVector(0,0,0),0));
				RI->SetMaterial(TerrainMaterial,&ErrorString,&ErrorMaterial);

				RI->DrawPrimitive(PT_TriangleList,0,RenderPass.NumTriangles,RenderPass.MinIndex,RenderPass.MaxIndex);

				NumLayersDrawn++;
				RETAIL_STAT(Stats,0xa8) += RenderPass.NumTriangles;
			}

			// The wireframe of the layer.
			if( (GIsEditor && (ShowGrid & (1<<Pass))) || SceneNode->Viewport->Actor->RendMap == REN_Wire )
			{
				DECLARE_STATIC_UOBJECT( UShader, WireframeShader, {} );
				WireframeShader->Wireframe = 1;

				RI->EnableLighting(0,0);
				RI->SetMaterial(WireframeShader);
				RI->SetIndexBuffer(&RenderPass.Indices,0);
				RI->DrawPrimitive(PT_TriangleList,0,RenderPass.NumTriangles,RenderPass.MinIndex,RenderPass.MaxIndex);
			}
		}

		// Static projectors on the sector.
		if( Sector->Projectors.Num() )
		{
			INT	ProjectorStartCycles = appCycles();

			RI->PushState();

			for( INT i=0;i<Sector->Projectors.Num();i++ )
			{
				FStaticProjectorInfo*	ProjectorInfo = Sector->Projectors(i);

				if( !ProjectorInfo->RenderInfo->Render( Level->TimeSeconds ) )
				{
					delete ProjectorInfo;
					Sector->Projectors.Remove(i--);
					continue;
				}

				// Find an existing batch for the projector.
				FProjectorRenderBatch*	ProjectorBatch = NULL;

				for(TList<FProjectorRenderBatch*>* ProjectorBatchList = GProjectorBatchList;ProjectorBatchList;ProjectorBatchList = ProjectorBatchList->Next)
				{
					if(ProjectorBatchList->Element->ProjectedMaterial != ProjectorInfo->RenderInfo->Material)
						continue;

					if(ProjectorBatchList->Element->FramebufferBlending != ProjectorInfo->RenderInfo->FrameBufferBlendingOp)
						continue;

					if(ProjectorBatchList->Element->BaseMaterialBlending != ProjectorInfo->RenderInfo->MaterialBlendingOp)
						continue;

					if(ProjectorBatchList->Element->BaseMaterial != ProjectorInfo->BaseMaterial)
						continue;

					if(ProjectorBatchList->Element->TwoSided != ProjectorInfo->TwoSided)
						continue;

					if(ProjectorBatchList->Element->VertexBufferSize >= 100000)
						continue;

					ProjectorBatch = ProjectorBatchList->Element;
				}

				// Create a new batch if necessary.
				if(!ProjectorBatch)
				{
					ProjectorBatch = new(GSceneMem) FProjectorRenderBatch(
														ProjectorInfo->BaseMaterial,
														ProjectorInfo->RenderInfo->Material,
														(EProjectorBlending)ProjectorInfo->RenderInfo->MaterialBlendingOp,
														(EProjectorBlending)ProjectorInfo->RenderInfo->FrameBufferBlendingOp,
														ProjectorInfo->TwoSided
														);
					GProjectorBatchList = new(GSceneMem) TList<FProjectorRenderBatch*>(ProjectorBatch,GProjectorBatchList);
				}

				// Add the projector to the batch.
				ProjectorBatch->AddPrimitive(new(GSceneMem) FStaticProjectorPrimitive(ProjectorInfo));
			}

			RI->PopState();

			RETAIL_STAT(Stats,0x150) += appCycles() - ProjectorStartCycles;
		}

		// Dynamic projectors on the sector.
		if(SectorProjectors[SectorOrder[s]])
		{
			INT	ProjectorStartCycles = appCycles();

			RI->PushState();

			for( FDynamicTerrainProjector* DynamicProjector=SectorProjectors[SectorOrder[s]];DynamicProjector;DynamicProjector=DynamicProjector->Next )
			{
				// Setup blending.
				RI->EnableLighting(0,0);
				RI->SetMaterial(DynamicProjector->ProjectorInfo->GetMaterial(SceneNode,NULL));

				// Set the vertex stream / index buffer
				FVertexStream*	ProjectorStreams[1] = { &Sector->VertexStream };
				RI->SetVertexStreams(VS_FixedFunction, ProjectorStreams, 1);

				// Render the projector.
				INT BaseIndex = RI->SetDynamicIndexBuffer( DynamicProjector, 0 );

				if( DynamicProjector->ClippedNumTriangles == 0 )
					continue;

				RI->DrawPrimitive(
					PT_TriangleList,
					BaseIndex,
					DynamicProjector->ClippedNumTriangles,
					DynamicProjector->MinIndex,
					DynamicProjector->MaxIndex
					);

				RETAIL_STAT(Stats,0x14c)++;
				RETAIL_STAT(Stats,0x148) += DynamicProjector->ClippedNumTriangles;
			}

			RI->PopState();

			RETAIL_STAT(Stats,0x150) += appCycles() - ProjectorStartCycles;
		}
	}

	// Free the memory used to render terrain.
	Mark.Pop();

	POP_HIT(SceneNode->Viewport);

	RI->PopState();

	if( GIsEditor && GTerrainTools.EditorMode == EM_TerrainEdit )
	{
		FLOAT W;
		FVector V, VPA = FVector(0,0,0);
		FColor Color;
		
		//
		// Vertex being pointed at.
		//

		if( GTerrainTools.GetCurrentTerrainInfo() == this && GTerrainTools.CurrentBrush->bShowRedVertex )
		{
			Color = FColor(255,0,0);
			VPA = GTerrainTools.PointingAt + FVector(0,0,32);
			DrawVertex( SceneNode, RI, VPA, Color );
		}

		//
		// Selected vertices.
		//

		if( GTerrainTools.CurrentBrush->bShowVertices )
			for( INT i=0;i<SelectedVertices.Num();i++ )
			{
				W = SelectedVertices(i).Weight;
				Color = FColor(W*255,W*255,W*255);
				
				V = Vertices( GetGlobalVertex(SelectedVertices(i).X, SelectedVertices(i).Y ) );
				V += FVector(0,0,32);

				// If this vertex is selected AND it's the one being pointed at, tint it red.
				if( V.X == VPA.X && V.Y == VPA.Y )
					Color = FColor(255,W*128,W*128 );

				DrawVertex( SceneNode, RI, V, Color );
			}

		//
		// Circle markers.
		//

		if( GTerrainTools.GetCurrentTerrainInfo() == this )
		{
			if( GTerrainTools.CurrentBrush->bShowMarkers )
			{
				if( GTerrainTools.CurrentBrush->bUseInnerRadius )
					DrawCircleOnTerrain( RI, this, SceneNode->Viewport->TerrainPointAtLocation, GTerrainTools.GetInnerRadius(), FColor(255,255,0) );
				DrawCircleOnTerrain( RI, this, SceneNode->Viewport->TerrainPointAtLocation, GTerrainTools.GetOuterRadius(), FColor(160,160,0) );
			}

			//
			// Rectangle.
			//

			if( GTerrainTools.CurrentBrush->bShowRect )
				DrawRectOnTerrain( RI, this, GTerrainTools.CurrentBrush->GetRect(), FColor(160,160,0) );
		}
	}

	unguard;
}

void ATerrainInfo::UpdateDecorations( INT SectorIndex )
{
	guard(ATerrainInfo::UpdateDecorations);

	if ( !DecoLayerData.Num() )
	{
		guard(ATerrainInfo::UpdateDecorations::InitDecorations);
		DecoLayerData.AddZeroed( DecoLayers.Num() );
		for( INT LayerIndex=0; LayerIndex<DecoLayers.Num(); LayerIndex++ )
			DecoLayerData(LayerIndex).Sectors.AddZeroed( Sectors.Num() );
		unguard;
	}

	UTerrainSector* Sector = Sectors(SectorIndex);

	for (INT LayerIndex=0; LayerIndex<DecoLayers.Num(); LayerIndex++)
	{
		DecoLayerData(LayerIndex).Sectors(SectorIndex).DecoInfo.Empty();
		DecoLayerData(LayerIndex).Sectors(SectorIndex).Location = Sector->Location;
		DecoLayerData(LayerIndex).Sectors(SectorIndex).Radius	= Sector->Radius;

		FDecorationLayer& DecoLayer = DecoLayers(LayerIndex);
		INT Counter = 0;

		if ( !DecoLayer.StaticMesh || !DecoLayer.DensityMap )
			continue;

		UTexture* DensityMap = DecoLayer.DensityMap;
		UTexture* ScaleMap   = DecoLayer.ScaleMap;
		UTexture* ColorMap   = DecoLayer.ColorMap;

		// Initialize RNG per layer/ sector.
		appSRandInit(DecoLayer.Seed + SectorIndex);

		for (INT y=0; y<Sector->QuadsY; y++)
		{
			for (INT x=0; x<Sector->QuadsX; x++)
			{
				INT GlobalX = Sector->OffsetX + x;
				INT GlobalY = Sector->OffsetY + y;

				if( !DecoLayer.ShowOnInvisibleTerrain && !GetQuadVisibilityBitmap( GlobalX, GlobalY ) )
					continue;

				for (INT i=0; i<DecoLayer.MaxPerQuad; i++)
				{						
					FLOAT temp = GetLayerAlpha(GlobalX,GlobalY,0,DensityMap) / 255.f;			
					// (Legend: DecoLayerDensity, the configurable density of all decorations.)
					// The number that is compared is drawn first, as in the retail game: the compiler may evaluate in any order.
					const FLOAT Random = appSRand();
					if (Random < DecoLayer.DensityMultiplier.GetSRand() * DecoLayerDensity * temp)
					{
						INT TempIndex = DecoLayerData(LayerIndex).Sectors(SectorIndex).DecoInfo.AddZeroed(1);
						FDecoInfo& DecoInfo = DecoLayerData(LayerIndex).Sectors(SectorIndex).DecoInfo( TempIndex );

						FLOAT RandX = appSRand();
						FLOAT RandY = appSRand();

						FVector Normal;
						FVector Location;
								
						// Calculate Z value.
						if ( RandX > RandY )	// 1,2,4
						{
							FVector DirX = Vertices(Sector->GetGlobalVertex( x, y )) - Vertices(Sector->GetGlobalVertex( x+1, y ));
							FVector DirY = Vertices(Sector->GetGlobalVertex( x+1, y+1 )) - Vertices(Sector->GetGlobalVertex( x+1, y ));
							Location	 = Vertices(Sector->GetGlobalVertex( x+1, y )) + DirX * (1-RandX) + DirY * RandY;
							Normal		 = (DirX ^ DirY).SafeNormal();
						}
						else					// 1,4,3
						{
							FVector DirX = Vertices(Sector->GetGlobalVertex( x, y )) - Vertices(Sector->GetGlobalVertex( x, y+1 ));
							FVector DirY = Vertices(Sector->GetGlobalVertex( x+1, y+1 )) - Vertices(Sector->GetGlobalVertex( x, y+1 ));
							Location	 = Vertices(Sector->GetGlobalVertex( x, y+1 )) + DirX * RandX + DirY * (1 - RandY);
							Normal		 = (DirX ^ DirY).SafeNormal();
						}

						if (Normal.Z < 0)
							Normal *= -1;

						if( Inverted )
							Normal *= -1;

						Normal = DecoLayer.AlignToTerrain ? Normal : Inverted ? FVector(0.f,0.f,-1.f) : FVector(0.f,0.f,1.f);

						FRotator Rotation = Normal.Rotation();
						// Objects are created along Z axis and not -X
						Rotation.Pitch -= 16384;

						// Position/Rotation/Scale.
						DecoInfo.Location	= Location;
						DecoInfo.Rotation	= Rotation;
						DecoInfo.Scale		= DecoLayer.ScaleMultiplier.GetSRand();
						DecoInfo.Distance	= Counter++;

						// ScaleMap.
						if ( ScaleMap )
							DecoInfo.Scale *= GetTextureColor( GlobalX, GlobalY, ScaleMap).operator FVector();

						// Terrain lighting vs constant color.
						DecoInfo.Color = Sector->LightColorStream.Colors( Sector->GetLocalVertex(x,y) );

						// ColorMap.
						if ( ColorMap )
						{
							FVector Color = GetTextureColor(GlobalX, GlobalY, ColorMap);
							DecoInfo.Color.R *= Color.X;
							DecoInfo.Color.G *= Color.Y;
							DecoInfo.Color.B *= Color.Z;
						}
					}
				}
			}
		}
	}
	unguard;
};

static INT DecoSortOrder = 1;
static INT Compare(FDecoInfo& A, FDecoInfo& B)
{
	return (A.Distance - B.Distance) * DecoSortOrder;
}

void ATerrainInfo::RenderDecorations(FLevelSceneNode* SceneNode,FRenderInterface* RI,FVisibilityInterface* VI)
{
	guard(ATerrainInfo::RenderDecorations);

	// (Stock 0x1045ea30.)
	if( !TerrainMap || !DecoLayers.Num() )
		return;

	INT		RenderedTriangles	= 0,
			RenderedDecorations	= 0;
	FLOAT	MaxMeshExtent		= 0.f;

	// Find maximum mesh extent.
	for (INT i=0; i<DecoLayers.Num(); i++)
	{
		if ( DecoLayers(i).StaticMesh )
		{
			FVector Extent = DecoLayers(i).StaticMesh->BoundingBox.GetExtent();
			MaxMeshExtent = Max<FLOAT>( MaxMeshExtent, Extent.GetMax() * DecoLayers(i).ScaleMultiplier.GetMax().GetMax() );
		}
	}

	FVector& Origin = SceneNode->ViewOrigin;

	// Roughly sort sectors by distance. (decolayer 0 is dominant)
	INT* SectorIndices = new INT[Sectors.Num()];
	for( INT s=Sectors.Num()-1; s>=0; s-- )
		SectorIndices[s] = s + (((INT) FDist( Origin, DecoLayerData(0).Sectors(s).Location )) << 16);
	if( DecoLayers(0).DrawOrder != SORT_NoSort )
	{
		IntSortOrder = (DecoLayers(0).DrawOrder == SORT_FrontToBack) ? -1 : 1;
		Sort( SectorIndices, Sectors.Num() );
	}
	for( INT s=Sectors.Num()-1; s>=0; s-- )
		SectorIndices[s] &= 0xFFFF;
	
	// Iterate through all sectors.
	for( INT s=Sectors.Num()-1; s>=0; s-- )
	{
		UTerrainSector* Sector = Sectors(SectorIndices[s]);
		FBox			BoundingBox = FBox(Sector->Bounds,8);
			
		// Extent by maximum mesh size.
		BoundingBox = BoundingBox.ExpandBy( MaxMeshExtent );

		// We need our own visibility determination to avoid popping.
		if( !VI->Visible(BoundingBox) )
			continue;

		// Iterate through all deco layers.
		for (INT LayerIndex=0; LayerIndex<DecoLayers.Num(); LayerIndex++)
		{
			FDecorationLayer& DecoLayer = DecoLayers(LayerIndex);
					
			// Don't render if it doesn't make sense.
			if ( !DecoLayer.StaticMesh || !DecoLayer.DensityMap || !DecoLayer.ShowOnTerrain )
				continue;

			// Early out if nothing to render.
			INT Amount = DecoLayerData(LayerIndex).Sectors(SectorIndices[s]).DecoInfo.Num();
			if ( !Amount )
				continue;

			FLOAT FadeMax = DecoLayer.FadeoutRadius.GetMax();

			// Bail out if sector too far away.
			FVector SectorLocation	= DecoLayerData(LayerIndex).Sectors(SectorIndices[s]).Location;
			FLOAT	SectorRadius	= DecoLayerData(LayerIndex).Sectors(SectorIndices[s]).Radius;
			if ( FDistSquared( Origin, SectorLocation ) > Square(FadeMax + MaxMeshExtent + SectorRadius) )
				continue;

			FLOAT FadeMin = DecoLayer.FadeoutRadius.GetMin();
			FLOAT RMaxMin = 1.f;
			FLOAT FadeDist = FadeMax - FadeMin;
			if ( FadeDist )
				RMaxMin /= FadeDist;
	
			FDecoInfo* DecoInfo = &DecoLayerData(LayerIndex).Sectors(SectorIndices[s]).DecoInfo(0);
			
			INT Rendered = 0;
			for( INT DecoIndex=0; DecoIndex<Amount; DecoIndex++ )
			{
				FLOAT Distance		= FDist(Origin, DecoInfo->Location);
                DecoInfo->TempScale.Y = Distance;
				FLOAT DistanceScale = 1.f;	
								
				// Don't render if too far away.
				if ( Distance > FadeMax )
				{
					DecoInfo->TempScale.X = -1;
					DecoInfo++;
					continue;
				}

				if ( Distance > FadeMin )
					DistanceScale = 1 - (Distance - FadeMin) * RMaxMin;
				
				DecoInfo->Distance		= (DecoInfo->Distance & 0xFFFF) | (((INT) Distance) << 19);
				DecoInfo->TempScale.X	= DistanceScale;//DecoInfo->Scale * DistanceScale;
				
				DecoInfo++;
				Rendered++;
			}

			RenderedDecorations += Rendered;

			// Bail out if nothing to render.
			if ( !Rendered )
				continue;
	
			// Set vertex and index buffers.
			UStaticMesh*	StaticMesh = DecoLayers(LayerIndex).StaticMesh;
			FVertexStream*	VertexStreams[9] = { &StaticMesh->VertexStream };
			INT				NumVertexStreams = 1;

			for(INT UVIndex = 0;UVIndex < StaticMesh->UVStreams.Num();UVIndex++)
				VertexStreams[NumVertexStreams++] = &StaticMesh->UVStreams(UVIndex);

			RI->SetVertexStreams(VS_FixedFunction,VertexStreams,NumVertexStreams);
			RI->SetIndexBuffer(&StaticMesh->IndexBuffer,0);

			// Sort by section to reduce amount of state changes.
			for (INT SectionIndex=0; SectionIndex<StaticMesh->Sections.Num(); SectionIndex++)
			{
				FStaticMeshSection Section = StaticMesh->Sections(SectionIndex);
				UMaterial* Material	= StaticMesh->Materials(SectionIndex).Material ? StaticMesh->Materials(SectionIndex).Material : SceneNode->Viewport->Actor->Level->DefaultTexture->Get(SceneNode->Viewport->CurrentTime,SceneNode->Viewport);
			
				if( Section.NumPrimitives == 0 )
					continue;

				DECLARE_STATIC_UOBJECT( UColorModifier, ColorModifier, {} );
				if(SceneNode->Viewport->IsWire())
				{
					DECLARE_STATIC_UOBJECT( UShader, WireframeShader, { WireframeShader->Wireframe = 1; });
					ColorModifier->Material = WireframeShader;
				}
				else		
					ColorModifier->Material = Material;
				RI->SetMaterial( ColorModifier );

				RenderedTriangles += Rendered * Section.NumPrimitives;

				DecoInfo = &DecoLayerData(LayerIndex).Sectors(SectorIndices[s]).DecoInfo(0);

				if( DecoLayer.DrawOrder != SORT_NoSort )
				{
					DecoSortOrder = (DecoLayer.DrawOrder == SORT_FrontToBack) ? 1 : -1;
					Sort( DecoInfo, DecoLayerData(LayerIndex).Sectors(SectorIndices[s]).DecoInfo.Num() );
				}

				// Finally render them all.
				for(INT i=0; i<Amount; i++)
				{
					// Skip if not visible (too far away).
					if ( DecoInfo->TempScale.X < 0 )
					{
						DecoInfo++;
						continue;
					}
					
					FMatrix	LocalToWorld = 
						//FScaleMatrix(DecoInfo->TempScale) * 
						FScaleMatrix(DecoInfo->Scale)		*
						FRotationMatrix(DecoInfo->Rotation) *
						FTranslationMatrix(DecoInfo->Location);
					
					RI->SetTransform(TT_LocalToWorld,LocalToWorld);
					
					FColor Color(DecoInfo->Color);
					Color.A *= DecoInfo->TempScale.X;
					RI->SetGlobalColor(Color);

					RI->DrawPrimitive(
						Section.IsStrip ? PT_TriangleStrip : PT_TriangleList,
						Section.FirstIndex,
						Section.NumPrimitives,
						Section.MinVertexIndex,
						Section.MaxVertexIndex
					);

					DecoInfo++;
				}
			}
		}
	}

	delete [] SectorIndices;


	unguard;
}

/*------------------------------------------------------------------------------
	The End.
------------------------------------------------------------------------------*/

