/*=============================================================================
	UnRenderStaticMesh.cpp: Static mesh rendering code.
	Copyright 2002 Epic Games, Inc. All Rights Reserved.

	Revision history:
		* Created by Andrew Scheidecker
=============================================================================*/

#include "EnginePrivate.h"
#include "UnRenderPrivate.h"

//
// FSortedIndexBuffer
//

#if !defined(_MSC_VER) && (!defined(__i386__) || defined(UT_NO_X86_INTRIN))
// Not 32-bit x86: the C equivalent of the x87 sequence below (round to nearest in the current mode).
inline void FloatToInt(int *int_pointer, float f)
{
	*int_pointer = (int)lrintf(f);
}
#elif ASMLINUX
inline void FloatToInt(int *int_pointer, float f)
{
    __asm__ __volatile
    (
        "  flds    (%%eax)  \n\t"
        "  frndint          \n\t"
        "  fistp   (%%edx)  \n\t"
            : /* output to *int_pointer is done by fistp */
            : "d" (int_pointer), "a" (&f)
            : "cc", "memory"
    );
}
#else
__forceinline void FloatToInt(int *int_pointer, float f)
{
    __asm  fld  f
    __asm  mov  edx,int_pointer
    __asm  FRNDINT
    __asm  fistp dword ptr [edx];
}
#endif


class FSortedIndexBuffer : public FIndexBuffer
{
public:

	struct FTriangleSortInfo
	{
		FLOAT	SortKey;
		INT		Indices[3];

		friend INT Compare(FTriangleSortInfo& A,FTriangleSortInfo& B)
		{
			return (INT)(B.SortKey - A.SortKey);
		}
	};

	UStaticMesh*	StaticMesh;
	INT				SectionIndex;
	FVector			ViewOrigin;
    FPlane          ViewPlane;
	_WORD			MinVertexIndex;
	UBOOL			ReverseVertexOrder;

	QWORD			CacheId;

	// Constructor.

	FSortedIndexBuffer(UStaticMesh* InStaticMesh,INT InSectionIndex,FVector InViewOrigin,_WORD InMinVertexIndex,UBOOL InReverseVertexOrder = 0)
	{
		StaticMesh = InStaticMesh;
		SectionIndex = InSectionIndex;
		ViewOrigin = InViewOrigin;
		MinVertexIndex = InMinVertexIndex;
		ReverseVertexOrder = InReverseVertexOrder;
	}

	// FRenderResource interface.

	virtual QWORD GetCacheId() { return CacheId; }
	virtual INT GetRevision() { return 1; }

	// FIndexBuffer interface.

	virtual INT GetSize()
	{
		return StaticMesh->Sections(SectionIndex).NumTriangles * 3 * sizeof(_WORD);
	}
	
	virtual INT GetIndexSize()
	{
		return sizeof(_WORD);
	}

	virtual void GetContents(INDEXDATA* VoidDest)
	{
		guard(FSortedIndexBuffer::GetContents);

		_WORD* Dest = (_WORD*)VoidDest;

		FMemMark					MemMark(GSceneMem);
		FStaticMeshSection*			Section = &StaticMesh->Sections(SectionIndex);
		_WORD*						Indices = &StaticMesh->IndexBuffer.Indices(Section->FirstIndex);
		FStaticMeshVertex*			Vertices = &StaticMesh->VertexStream.Vertices(0);
		FTriangleSortInfo*			SortedTriangles = New<FTriangleSortInfo>(GSceneMem,Section->NumTriangles);

		for(INT TriangleIndex = 0;TriangleIndex < Section->NumTriangles;TriangleIndex++)
		{
#if 1
            SortedTriangles[TriangleIndex].Indices[0] = Indices[TriangleIndex * 3 + 0];
			SortedTriangles[TriangleIndex].Indices[1] = Indices[TriangleIndex * 3 + 1];
			SortedTriangles[TriangleIndex].Indices[2] = Indices[TriangleIndex * 3 + 2];

            int d0,d1,d2;
            FloatToInt( &d0, (Vertices[Indices[TriangleIndex * 3 + 0]].Position - ViewOrigin).SizeSquared());
            FloatToInt( &d1, (Vertices[Indices[TriangleIndex * 3 + 1]].Position - ViewOrigin).SizeSquared());
            FloatToInt( &d2, (Vertices[Indices[TriangleIndex * 3 + 2]].Position - ViewOrigin).SizeSquared());
            SortedTriangles[TriangleIndex].SortKey = Max(d0,Max(d1,d2));
#else
			FVector	TriangleVertices[3] =
			{
				Vertices[Indices[TriangleIndex * 3 + 0]].Position,
				Vertices[Indices[TriangleIndex * 3 + 1]].Position,
				Vertices[Indices[TriangleIndex * 3 + 2]].Position
			};

			SortedTriangles[TriangleIndex].Indices[0] = Indices[TriangleIndex * 3 + 0];
			SortedTriangles[TriangleIndex].Indices[1] = Indices[TriangleIndex * 3 + 1];
			SortedTriangles[TriangleIndex].Indices[2] = Indices[TriangleIndex * 3 + 2];
			SortedTriangles[TriangleIndex].SortKey = Max((TriangleVertices[0] - ViewOrigin).SizeSquared(),Max((TriangleVertices[1] - ViewOrigin).SizeSquared(),(TriangleVertices[2] - ViewOrigin).SizeSquared()));
#endif
		}

		Sort(SortedTriangles,Section->NumTriangles);

		for(INT TriangleIndex = 0;TriangleIndex < Section->NumTriangles;TriangleIndex++)
		{
			if(ReverseVertexOrder)
			{
				*Dest++ = SortedTriangles[TriangleIndex].Indices[2] - Section->MinVertexIndex + MinVertexIndex;
				*Dest++ = SortedTriangles[TriangleIndex].Indices[1] - Section->MinVertexIndex + MinVertexIndex;
				*Dest++ = SortedTriangles[TriangleIndex].Indices[0] - Section->MinVertexIndex + MinVertexIndex;
			}
			else
			{
				*Dest++ = SortedTriangles[TriangleIndex].Indices[0] - Section->MinVertexIndex + MinVertexIndex;
				*Dest++ = SortedTriangles[TriangleIndex].Indices[1] - Section->MinVertexIndex + MinVertexIndex;
				*Dest++ = SortedTriangles[TriangleIndex].Indices[2] - Section->MinVertexIndex + MinVertexIndex;
			}
		}

		MemMark.Pop();

		unguard;
	}
};

//
//	CalculateStaticMeshLighting (stock 0x10408ef0)
//

void CalculateStaticMeshLighting(UStaticMesh* StaticMesh,UStaticMeshInstance* StaticMeshInstance,FDynamicActor* Owner)
{
	guard(CalculateStaticMeshLighting);

	// Update the static lighting stream.

	appMemzero(&StaticMeshInstance->ColorStream.Colors(0),StaticMeshInstance->ColorStream.Colors.Num() * sizeof(FColor));
	StaticMeshInstance->ColorStream.Revision++;

	for(INT LightIndex = 0;LightIndex < StaticMeshInstance->Lights.Num();LightIndex++)
	{
		FStaticMeshLightInfo*	LightInfo = &StaticMeshInstance->Lights(LightIndex);

		LightInfo->Applied = 0;

		if(LightInfo->LightActor)
		{
			FDynamicLight*	Light = LightInfo->LightActor->GetLightRenderData();

			if(Light && !Light->Changed && !Light->Dynamic)
			{
				FStaticMeshVertex*	VertexPtr = &StaticMesh->VertexStream.Vertices(0);
				FColor*				ColorPtr = &StaticMeshInstance->ColorStream.Colors(0);
				BYTE*				BitPtr = LightInfo->VisibilityBits.Num() ? &LightInfo->VisibilityBits(0) : NULL;
				BYTE				BitMask = 1;

				for(INT VertexIndex = 0;VertexIndex < StaticMesh->VertexStream.Vertices.Num();VertexIndex++)
				{
					FVector	SamplePoint = Owner->LocalToWorld.TransformFVector(VertexPtr->Position),
							SampleNormal = Owner->LocalToWorld.TransformNormal(VertexPtr->Normal).SafeNormal();

					// (Retail: the light's colour times its intensity, without the actor's ScaleGlow.)
					if(*BitPtr & BitMask)
						*ColorPtr += FColor(Light->Color * Light->SampleIntensity(SamplePoint,SampleNormal));

					ColorPtr++;
					VertexPtr++;
					BitMask <<= 1;

					if(!BitMask)
					{
						BitPtr++;
						BitMask = 1;
					}
				}

				LightInfo->Applied = 1;
			}
		}
	}

	// Blend the vertex color/alpha into the color stream.

	FColor*	SrcPtr = &StaticMesh->ColorStream.Colors(0);
	FColor*	DestPtr = &StaticMeshInstance->ColorStream.Colors(0);

	for(INT VertexIndex = 0;VertexIndex < StaticMesh->VertexStream.Vertices.Num();VertexIndex++)
	{
		if(StaticMesh->UseVertexColor)
		{
			DestPtr->R = (BYTE) ((INT)SrcPtr->R * (INT)DestPtr->R / (INT)255);
			DestPtr->G = (BYTE) ((INT)SrcPtr->G * (INT)DestPtr->G / (INT)255);
			DestPtr->B = (BYTE) ((INT)SrcPtr->B * (INT)DestPtr->B / (INT)255);
		}

		DestPtr->A = SrcPtr->A;

		SrcPtr++;
		DestPtr++;
	}

	unguard;
}

// The statistics object of the engine. (The stock module reads it through a pointer of its own, 0x1063cce8,
// which UEngine::Init sets together with UEngine::Stats.)
#define STATICMESH_STATS (UTexture::__Client->Engine->Stats)

//
//	DrawSection (stock 0x104086f0)
//

void DrawSection(UStaticMesh* StaticMesh,INT SectionIndex,UMaterial* Material,FRenderInterface* RI)
{
	FStaticMeshSection*	Section = &StaticMesh->Sections(SectionIndex);

	if(Section->NumPrimitives > 0)
	{
		RI->SetMaterial(Material);

		// Render the section.
		RI->DrawPrimitive(
			Section->IsStrip ? PT_TriangleStrip : PT_TriangleList,
			Section->FirstIndex,
			Section->NumPrimitives,
			Section->MinVertexIndex,
			Section->MaxVertexIndex
			);
	}

	STATICMESH_STATS->StaticMesh_Sections++;
	STATICMESH_STATS->StaticMesh_Triangles += Section->NumTriangles;
}

//
//	DrawSortedSection (stock 0x10408770)
//

void DrawSortedSection(FLevelSceneNode* SceneNode,FDynamicActor* Owner,UStaticMesh* StaticMesh,INT SectionIndex,UMaterial* Material,FRenderInterface* RI)
{
	FStaticMeshSection*	Section = &StaticMesh->Sections(SectionIndex);

	if(Section->NumPrimitives > 0)
	{
		RI->SetMaterial(Material);

		// Sort the triangles back to front.

		INT					SortStartTime = appCycles();

		FSortedIndexBuffer	IndexBuffer(StaticMesh,SectionIndex,Owner->WorldToLocal.TransformFVector(SceneNode->ViewOrigin),Section->MinVertexIndex);

		INT	BaseIndex = RI->SetDynamicIndexBuffer(&IndexBuffer,0);

		STATICMESH_STATS->StaticMesh_SortedSections++;
		STATICMESH_STATS->StaticMesh_SortedTriangles += Section->NumTriangles;
		STATICMESH_STATS->StaticMesh_SortCycles += (appCycles() - SortStartTime);

		// Render the section.
		RI->DrawPrimitive(
			Section->IsStrip ? PT_TriangleStrip : PT_TriangleList,
			BaseIndex,
			Section->NumPrimitives,
			Section->MinVertexIndex,
			Section->MaxVertexIndex
			);
	}

	STATICMESH_STATS->StaticMesh_Sections++;
	STATICMESH_STATS->StaticMesh_Triangles += Section->NumTriangles;
}

//
//	StyleStaticMeshMaterial - retail: a static mesh actor whose Style is not STY_Normal is drawn through a
//	final blend that gives its material the frame buffer blending of the style (inline in the stock
//	RenderStaticMesh, once for the batched and once for the unbatched sections).
//

static UMaterial* StyleStaticMeshMaterial(UFinalBlend* StyleBlend,AActor* Actor,UMaterial* Material)
{
	StyleBlend->Material = Material;
	StyleBlend->TwoSided = 1;

	switch(Actor->Style)
	{
	case STY_Translucent:
		StyleBlend->FrameBufferBlending = FB_Translucent;
		StyleBlend->ZWrite = 0;
		StyleBlend->ZTest = 1;
		StyleBlend->AlphaTest = 0;
		break;
	case STY_Brighten:
		StyleBlend->FrameBufferBlending = FB_Brighten;
		StyleBlend->ZWrite = 0;
		StyleBlend->ZTest = 1;
		StyleBlend->AlphaTest = 0;
		break;
	case STY_Modulated:
		StyleBlend->FrameBufferBlending = FB_Modulate;
		StyleBlend->ZWrite = 0;
		StyleBlend->ZTest = 1;
		StyleBlend->AlphaTest = 0;
		break;
	case STY_Alpha:
		StyleBlend->FrameBufferBlending = FB_AlphaBlend;
		StyleBlend->ZWrite = 0;
		StyleBlend->ZTest = 1;
		StyleBlend->AlphaTest = 1;
		StyleBlend->AlphaRef = 0;
		break;
	case STY_Masked:
		StyleBlend->FrameBufferBlending = FB_Overwrite;
		StyleBlend->ZWrite = 1;
		StyleBlend->ZTest = 1;
		StyleBlend->AlphaTest = 1;
		StyleBlend->AlphaRef = 127;
		break;
	}

	return StyleBlend;
}

//
//	RenderStaticMesh (stock 0x104097b0)
//

void RenderStaticMesh(FDynamicActor* Owner,FLevelSceneNode* SceneNode,TList<FDynamicLight*>* Lights,TList<FProjectorRenderInfo*>* Projectors,FRenderInterface* RI)
{
	guard(RenderStaticMesh);

	FStats*					Stats = STATICMESH_STATS;
	INT						StartCycles = appCycles();

	AActor*					Actor = Owner->Actor;
	UStaticMesh*			StaticMesh = Actor->StaticMesh;
	UStaticMeshInstance*	StaticMeshInstance = NULL;

	if(!StaticMesh->VertexStream.Vertices.Num())
		return;

	if(Actor->bSelected && (SceneNode->Viewport->Actor->ShowFlags & SHOW_SelectionHighlight))
	{
		// Highlight the static mesh.

		RI->EnableLighting(1,1,0,NULL,SceneNode->Viewport->Actor->RendMap == REN_LightingOnly,Owner->BoundingSphere);
		RI->SetAmbientLight(FColor(102,255,102));
	}
	else if(!SceneNode->Viewport->IsLit())
	{
		// Disable lighting for this staticmesh.

		RI->EnableLighting(1,1,0,NULL,SceneNode->Viewport->Actor->RendMap == REN_LightingOnly,Owner->BoundingSphere);
		RI->SetAmbientLight(FColor(255,255,255));
	}
	else if(Actor->bUnlit)
	{
		// An unlit static mesh: its glow is its brightness.

		RI->EnableLighting(1,1,0,NULL,SceneNode->Viewport->Actor->RendMap == REN_LightingOnly,Owner->BoundingSphere);
		RI->SetAmbientLight(FColor(255,255,255).Scale(Actor->ScaleGlow));
	}
	else if(!SceneNode->Viewport->IsWire())
	{
		if(Actor->StaticMeshInstance)
		{
			// Verify the actor's instance lighting matches the static mesh.

			UBOOL	Matches = 1;

			if(Actor->StaticMeshInstance->ColorStream.Colors.Num() != StaticMesh->VertexStream.Vertices.Num())
				Matches = 0;

			if(Matches)
			{
				for(INT LightIndex = 0;LightIndex < Actor->StaticMeshInstance->Lights.Num();LightIndex++)
					if(Actor->StaticMeshInstance->Lights(LightIndex).VisibilityBits.Num() != (StaticMesh->VertexStream.Vertices.Num() + 7) / 8)
					{
						Matches = 0;
						break;
					}
			}

			if(Matches)
				StaticMeshInstance = Actor->StaticMeshInstance;
		}

		if(StaticMeshInstance)
		{
			// Determine whether the static lighting stream needs to be updated.

			UBOOL	UpdateStaticLighting = 0;

			for(INT LightIndex = 0;LightIndex < StaticMeshInstance->Lights.Num();LightIndex++)
			{
				FStaticMeshLightInfo*	LightInfo = &StaticMeshInstance->Lights(LightIndex);

				if( !LightInfo->LightActor )
				{
					StaticMeshInstance->Lights.Remove(LightIndex);
					LightIndex = Min(0,LightIndex-1);
					continue;
				}

				FDynamicLight*			Light = LightInfo->LightActor->GetLightRenderData();

				if((!Light || Light->Dynamic || Light->Changed) == LightInfo->Applied)
				{
					UpdateStaticLighting = 1;
					break;
				}
			}

			// Update the static lighting.

			if(UpdateStaticLighting)
				CalculateStaticMeshLighting(StaticMesh,StaticMeshInstance,Owner);
		}

		// Set the hardware lights for the actor.

		FSphere	LightSphere = Owner->BoundingSphere;

		if(Owner->Actor->StaticSectionBatches.Num() != StaticMesh->Sections.Num())
		{
			RI->EnableLighting(1,1,1,NULL,SceneNode->Viewport->Actor->RendMap == REN_LightingOnly,LightSphere);
			RI->SetAmbientLight(Owner->AmbientColor);
		}
		else
		{
			UBOOL	UseHardwareLighting = 0;

			for(TList<FDynamicLight*>* LightList = Lights;LightList;LightList = LightList->Next)
				if(!StaticMeshInstance || LightList->Element->Dynamic || LightList->Element->Changed)
				{
					UseHardwareLighting = 1;
					break;
				}

			RI->EnableLighting(UseHardwareLighting,1,1,NULL,SceneNode->Viewport->Actor->RendMap == REN_LightingOnly,LightSphere);
			RI->SetAmbientLight(FColor(0,0,0));
		}

		INT	NumHardwareLights = 0;

		for(TList<FDynamicLight*>* LightList = Lights;LightList;LightList = LightList->Next)
			if(!StaticMeshInstance || LightList->Element->Dynamic || LightList->Element->Changed)
				RI->SetLight(NumHardwareLights++,LightList->Element);
	}

	if(SceneNode->Viewport->IsWire())
	{
		// Set the local to world transform.

		RI->SetTransform(TT_LocalToWorld,Owner->LocalToWorld);

		// Determine the wireframe color.

		UEngine*	Engine = SceneNode->Viewport->GetOuterUClient()->Engine;
		FColor		WireColor = Actor->IsA(AMover::StaticClass()) ? Engine->C_Mover : Engine->C_StaticMesh;

		RI->EnableLighting(1,0,0,NULL,0,Owner->BoundingSphere);

		if(Actor->bSelected && (SceneNode->Viewport->Actor->ShowFlags & SHOW_SelectionHighlight))
			RI->SetAmbientLight(WireColor);
		else
			RI->SetAmbientLight(FColor(WireColor.Plane() * 0.5f));

		static FSolidColorTexture	WhiteTexture(FColor(255,255,255));

		DECLARE_STATIC_UOBJECT( UProxyBitmapMaterial, HACKGAH, { HACKGAH->SetTextureInterface(&WhiteTexture); } );
		DECLARE_STATIC_UOBJECT( UFinalBlend, LineMaterial, { LineMaterial->Material = HACKGAH; } );

		RI->SetMaterial(LineMaterial);

		// Set the vertex stream and index buffer.

		FVertexStream*	VertexStreams[1] = { &StaticMesh->VertexStream };

		RI->SetVertexStreams(VS_FixedFunction,VertexStreams,1);
		RI->SetIndexBuffer(&StaticMesh->WireframeIndexBuffer,0);

		// Draw the wireframe static mesh.

		RI->DrawPrimitive(
			PT_LineList,
			0,
			StaticMesh->WireframeIndexBuffer.Indices.Num() / 2,
			0,
			StaticMesh->VertexStream.Vertices.Num() - 1
			);
	}
	else
	{
		// Set the vertex streams and index buffer.

		if(Owner->Actor->StaticSectionBatches.Num() == StaticMesh->Sections.Num())
		{
			RI->SetCullMode(CM_CW);

			for(INT Pass = 0;Pass < 2;Pass++)
			{
				for(INT SectionIndex = 0;SectionIndex < StaticMesh->Sections.Num();SectionIndex++)
				{
					FBatchReference&	Ref = Owner->Actor->StaticSectionBatches(SectionIndex);

					if(Ref.ElementIndex != INDEX_NONE)
					{
						FStaticMeshBatch&	Batch = SceneNode->Level->StaticMeshBatches(Ref.BatchIndex);

						UMaterial*	Material = StaticMesh->GetSkin(Owner->Actor,SectionIndex);
						UBOOL		RequiresSorting = Material->RequiresSorting() && (Owner->BoundingSphere - SceneNode->ViewOrigin).SizeSquared() < Square(8192.0f);

						if(Owner->Actor->Style != STY_Normal)
						{
							DECLARE_STATIC_UOBJECT( UFinalBlend, BatchedStyleBlend, {} );
							Material = StyleStaticMeshMaterial(BatchedStyleBlend,Owner->Actor,Material);
						}

						RI->SetMaterial(Material);

						FVertexStream*	VertexStreams[1] = { &Batch.Vertices };

						RI->SetVertexStreams(VS_FixedFunction,VertexStreams,1);

						FStaticMeshBatch::FBatchElement&	Element = Batch.Elements(Ref.ElementIndex);

						if(Element.NumPrimitives > 0)
						{
							INT	BaseIndex;

							if(Pass == 0 && !RequiresSorting)
							{
								Stats->StaticMesh_Sections++;
								Stats->StaticMesh_Triangles += Element.NumPrimitives;

								RI->SetIndexBuffer(&Batch.Indices,0);
								BaseIndex = Element.FirstIndex;
							}
							else if(Pass == 1 && RequiresSorting)
							{
								Stats->StaticMesh_SortedSections++;
								Stats->StaticMesh_SortedTriangles += Element.NumPrimitives;
								Stats->StaticMesh_Sections++;
								Stats->StaticMesh_Triangles += Element.NumPrimitives;

								// Build a sorted index buffer.

								FSortedIndexBuffer	IndexBuffer(StaticMesh,SectionIndex,Owner->WorldToLocal.TransformFVector(SceneNode->ViewOrigin),Element.MinVertexIndex,Owner->Determinant < 0.0f);
								BaseIndex = RI->SetDynamicIndexBuffer(&IndexBuffer,0);
							}
							else
								continue;

							// Render the section.

							RI->DrawPrimitive(
								PT_TriangleList,
								BaseIndex,
								Element.NumPrimitives,
								Element.MinVertexIndex,
								Element.MaxVertexIndex
								);

							// Render the projectors hitting the section.

							AActor* ProjectorBase = Owner->Actor->GetProjectorBase();
							if(ProjectorBase && ProjectorBase->Projectors.Num() && !SceneNode->Viewport->IsWire())
							{
								INT	ProjectorStartCycles = appCycles();

								RI->PushState();

								for(INT ProjectorIndex = 0;ProjectorIndex < ProjectorBase->Projectors.Num();ProjectorIndex++)
								{
									FProjectorRenderInfo*	ProjectorInfo = ProjectorBase->Projectors(ProjectorIndex);

									if(!ProjectorInfo->Render( Owner->Actor->Level->TimeSeconds ))
									{
										ProjectorBase->Projectors.Remove(ProjectorIndex--);
										continue;
									}

									// Setup blending.

									RI->EnableLighting(0,0);
									RI->SetMaterial(ProjectorInfo->GetMaterial(SceneNode,StaticMesh->GetSkin(Owner->Actor,SectionIndex)));

									// Render the projector.

									RI->DrawPrimitive(
										PT_TriangleList,
										BaseIndex,
										Element.NumPrimitives,
										Element.MinVertexIndex,
										Element.MaxVertexIndex
										);

									Stats->Projector_Projectors++;
									Stats->Projector_Triangles += Element.NumPrimitives;
								}

								RI->PopState();

								Stats->Projector_RenderCycles += appCycles() - ProjectorStartCycles;
							}

							// Render the dynamic projectors hitting the static mesh.

							if(!SceneNode->Viewport->IsWire())
							{
								INT	ProjectorStartCycles = appCycles();

								RI->PushState();

								for(TList<FProjectorRenderInfo*>* ProjectorList = Projectors;ProjectorList;ProjectorList = ProjectorList->Next)
								{
									FProjectorRenderInfo*	ProjectorInfo = ProjectorList->Element;

									if(!ProjectorInfo->Render( Owner->Actor->Level->TimeSeconds ))
										continue;

									// Setup blending.

									RI->EnableLighting(0,0);
									RI->SetMaterial(ProjectorInfo->GetMaterial(SceneNode,Material));

									// Render the projector.

									RI->DrawPrimitive(
										PT_TriangleList,
										BaseIndex,
										Element.NumPrimitives,
										Element.MinVertexIndex,
										Element.MaxVertexIndex
									);

									Stats->Projector_Projectors++;
									Stats->Projector_Triangles += Element.NumPrimitives;
								}

								RI->PopState();

								Stats->Projector_RenderCycles += appCycles() - ProjectorStartCycles;
							}
						}
					}
				}
			}
		}
		else
		{
			// Set the local to world transform.

			RI->SetTransform(TT_LocalToWorld,Owner->LocalToWorld);

			// Determine the required UV streams.

			BYTE	RequiredUVStreams = 0;

			for(INT MaterialIndex = 0;MaterialIndex < StaticMesh->Materials.Num();MaterialIndex++)
				RequiredUVStreams |= StaticMesh->GetSkin(Owner->Actor,MaterialIndex)->RequiredUVStreams();

			// Set the vertex streams.

			FVertexStream*	VertexStreams[16];
			INT				NumVertexStreams = 0;

			VertexStreams[NumVertexStreams++] = &StaticMesh->VertexStream;

			if(StaticMesh->UseVertexColor)
				VertexStreams[NumVertexStreams++] = &StaticMesh->ColorStream;
			else
				VertexStreams[NumVertexStreams++] = &StaticMesh->AlphaStream;

			if(StaticMeshInstance)
				VertexStreams[NumVertexStreams++] = &StaticMeshInstance->ColorStream;

			BYTE UVStreamMask = 0xff;

			for(INT UVIndex = 0;UVIndex < StaticMesh->UVStreams.Num();UVIndex++,UVStreamMask <<= 1)
				if(RequiredUVStreams & UVStreamMask)
					VertexStreams[NumVertexStreams++] = &StaticMesh->UVStreams(UVIndex);

			RI->SetVertexStreams(VS_FixedFunction,VertexStreams,NumVertexStreams);
			RI->SetIndexBuffer(&StaticMesh->IndexBuffer,0);

			// Draw the static mesh normally.

			for(INT Pass = 0;Pass < 2;Pass++)
			{
				for(INT SectionIndex = 0;SectionIndex < StaticMesh->Sections.Num();SectionIndex++)
				{
					UMaterial*	Material = StaticMesh->GetSkin(Owner->Actor,SectionIndex);
					UBOOL		RequiresSorting = Material->RequiresSorting() && (Owner->BoundingSphere - SceneNode->ViewOrigin).SizeSquared() < Square(8192.0f);

					if(Owner->Actor->Style != STY_Normal)
					{
						DECLARE_STATIC_UOBJECT( UFinalBlend, StyleBlend, {} );
						Material = StyleStaticMeshMaterial(StyleBlend,Owner->Actor,Material);
					}

					if(Pass == 0 && !RequiresSorting)
						DrawSection(StaticMesh,SectionIndex,Material,RI);
					else if(Pass == 1 && RequiresSorting)
						DrawSortedSection(SceneNode,Owner,StaticMesh,SectionIndex,Material,RI);
				}
			}

			// Render the projectors hitting the static mesh.
			AActor* ProjectorBase = Owner->Actor->GetProjectorBase();
			if(ProjectorBase && ProjectorBase->Projectors.Num() && !SceneNode->Viewport->IsWire())
			{
				INT	ProjectorStartCycles = appCycles();

				RI->SetIndexBuffer(&StaticMesh->IndexBuffer,0);

				for(INT ProjectorIndex = 0;ProjectorIndex < ProjectorBase->Projectors.Num();ProjectorIndex++)
				{
					FProjectorRenderInfo*	ProjectorInfo = ProjectorBase->Projectors(ProjectorIndex);

					if(!ProjectorInfo->Render( Owner->Actor->Level->TimeSeconds ))
					{
						ProjectorBase->Projectors.Remove(ProjectorIndex--);
						continue;
					}

					for(INT SectionIndex = 0;SectionIndex < StaticMesh->Sections.Num();SectionIndex++)
					{
						FStaticMeshSection*	Section = &StaticMesh->Sections(SectionIndex);

						if( Section->NumPrimitives <= 0 )
							continue;

						// Setup blending.

						RI->EnableLighting(0,0);

						// Render the projector.

						DrawSection(StaticMesh,SectionIndex,ProjectorInfo->GetMaterial(SceneNode,StaticMesh->GetSkin(Owner->Actor,SectionIndex)),RI);

						Stats->Projector_Projectors++;
						Stats->Projector_Triangles += Section->NumPrimitives;
					}
				}

				Stats->Projector_RenderCycles += appCycles() - ProjectorStartCycles;
			}

			// Render the dynamic projectors hitting the static mesh.
			if(!SceneNode->Viewport->IsWire())
			{
				INT	ProjectorStartCycles = appCycles();

				RI->SetIndexBuffer(&StaticMesh->IndexBuffer,0);

				for(TList<FProjectorRenderInfo*>* ProjectorList = Projectors;ProjectorList;ProjectorList = ProjectorList->Next)
				{
					FProjectorRenderInfo*	ProjectorInfo = ProjectorList->Element;

					if(!ProjectorInfo->Render( Owner->Actor->Level->TimeSeconds ))
						continue;

					for(INT SectionIndex = 0;SectionIndex < StaticMesh->Sections.Num();SectionIndex++)
					{
						FStaticMeshSection*	Section = &StaticMesh->Sections(SectionIndex);

						if( Section->NumPrimitives <= 0 )
							continue;

						// Setup blending.

						RI->EnableLighting(0,0);

						// Render the projector.

						DrawSection(StaticMesh,SectionIndex,ProjectorInfo->GetMaterial(SceneNode,StaticMesh->GetSkin(Owner->Actor,SectionIndex)),RI);

						Stats->Projector_Projectors++;
						Stats->Projector_Triangles += Section->NumPrimitives;
					}
				}

				Stats->Projector_RenderCycles += appCycles() - ProjectorStartCycles;
			}
		}
	}

	// Batch projectors on this static mesh.

	if(!SceneNode->Viewport->IsWire())
	{
		for(INT ProjectorIndex = 0;ProjectorIndex < Actor->StaticMeshProjectors.Num();ProjectorIndex++)
		{
			FStaticProjectorInfo*	ProjectorInfo = Actor->StaticMeshProjectors(ProjectorIndex);

			if(!ProjectorInfo->RenderInfo->Render( Owner->Actor->Level->TimeSeconds ))
			{
				delete Actor->StaticMeshProjectors(ProjectorIndex);
				Actor->StaticMeshProjectors.Remove(ProjectorIndex--);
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
	}

	// Draw the vertex normals.

	if(SceneNode->Viewport->bShowNormals)
	{
		FLineBatcher	LineBatcher(RI);

		for(INT VertexIndex = 0;VertexIndex < StaticMesh->VertexStream.Vertices.Num();VertexIndex++)
		{
			FStaticMeshVertex&	Vertex = StaticMesh->VertexStream.Vertices(VertexIndex);

			LineBatcher.DrawLine(Vertex.Position,Vertex.Position + Vertex.Normal * 8.0f,FColor(255,255,0));
		}
	}

	// If we have a simple collision model, and its being used, draw it.
	// (Karma's collision primitives are not drawn here in the retail game.)
	if(SceneNode->Viewport->Actor->ShowFlags & SHOW_Collision &&
		StaticMesh->CollisionModel && 
		(StaticMesh->UseSimpleBoxCollision || StaticMesh->UseSimpleLineCollision) )
	{
		UEngine* Engine = SceneNode->Viewport->GetOuterUClient()->Engine;

		for(INT NodeIndex = 0;NodeIndex < StaticMesh->CollisionModel->Nodes.Num();NodeIndex++)
		{
			FBspNode&	Node = StaticMesh->CollisionModel->Nodes(NodeIndex);

			for(INT VertexIndex = 0;VertexIndex < Node.NumVertices;VertexIndex++)
			{
				FLineBatcher(RI).DrawLine(
					StaticMesh->CollisionModel->Points(StaticMesh->CollisionModel->Verts(Node.iVertPool + VertexIndex).pVertex),
					StaticMesh->CollisionModel->Points(StaticMesh->CollisionModel->Verts(Node.iVertPool + ((VertexIndex + 1) % Node.NumVertices)).pVertex),
					Engine->C_ScaleBoxHi
					);
			}
		}
	}

	Stats->StaticMesh_RenderCycles += appCycles() - StartCycles;

	unguard;
}

//
//	RenderBatchedStaticMesh
//

void RenderBatchedStaticMesh(FStaticMeshBatchList& BatchList,FDynamicActor* DynamicActor,FLevelSceneNode* SceneNode,FRenderInterface* RI)
{
	guard(RenderBatchedStaticMesh);

	AActor*			Actor = DynamicActor->Actor;
	UStaticMesh*	StaticMesh = Actor->StaticMesh;

	if( !StaticMesh ) 
		return;

	// Batch the static mesh's sections for rendering.

	if(Actor->StaticSectionBatches.Num() == StaticMesh->Sections.Num())
	{
		for(INT SectionIndex = 0;SectionIndex < StaticMesh->Sections.Num();SectionIndex++)
		{
			FBatchReference&	Ref = Actor->StaticSectionBatches(SectionIndex);

			if(Ref.ElementIndex != INDEX_NONE)
			{
				if(!BatchList.VisibleBatchElements[Ref.BatchIndex])
				{
					BatchList.VisibleBatchElements[Ref.BatchIndex] = New<INT>(GSceneMem,SceneNode->Level->StaticMeshBatches(Ref.BatchIndex).Elements.Num());
					BatchList.NumVisibleBatchElements[Ref.BatchIndex] = 0;
					BatchList.Batches[BatchList.NumBatches++] = Ref.BatchIndex;
				}

				BatchList.VisibleBatchElements[Ref.BatchIndex][BatchList.NumVisibleBatchElements[Ref.BatchIndex]++] = Ref.ElementIndex;
			}
		}
	}

	// Batch projectors on this static mesh.

	AActor* ProjectorBase = SceneNode->Viewport->IsWire() ? NULL : Actor->GetProjectorBase();

	if(ProjectorBase)
	{
		for(INT ProjectorIndex = 0;ProjectorIndex < ProjectorBase->StaticMeshProjectors.Num();ProjectorIndex++)
		{
			FStaticProjectorInfo*	ProjectorInfo = ProjectorBase->StaticMeshProjectors(ProjectorIndex);

			if(!ProjectorInfo->RenderInfo->Render( DynamicActor->Actor->Level->TimeSeconds ))
			{
				delete ProjectorBase->StaticMeshProjectors(ProjectorIndex);
				ProjectorBase->StaticMeshProjectors.Remove(ProjectorIndex--);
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
	}

	// If we have a simple collision model, and its being used, draw it.

	if(SceneNode->Viewport->Actor->ShowFlags & SHOW_Collision &&
		StaticMesh->CollisionModel && 
		(StaticMesh->UseSimpleBoxCollision || StaticMesh->UseSimpleLineCollision) )
	{
		UEngine* Engine = SceneNode->Viewport->GetOuterUClient()->Engine;

		RI->PushState();
		RI->SetTransform(TT_LocalToWorld,DynamicActor->LocalToWorld);

		for(INT NodeIndex = 0;NodeIndex < StaticMesh->CollisionModel->Nodes.Num();NodeIndex++)
		{
			FBspNode&	Node = StaticMesh->CollisionModel->Nodes(NodeIndex);

			for(INT VertexIndex = 0;VertexIndex < Node.NumVertices;VertexIndex++)
			{
				FLineBatcher(RI).DrawLine(
					StaticMesh->CollisionModel->Points(StaticMesh->CollisionModel->Verts(Node.iVertPool + VertexIndex).pVertex),
					StaticMesh->CollisionModel->Points(StaticMesh->CollisionModel->Verts(Node.iVertPool + ((VertexIndex + 1) % Node.NumVertices)).pVertex),
					Engine->C_ScaleBoxHi
					);
			}
		}

		RI->PopState();
	}

	unguard;
}