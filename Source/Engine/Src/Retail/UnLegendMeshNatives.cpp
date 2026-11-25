/*=============================================================================
	UnLegendMeshNatives.cpp: the actor's script natives that drive its mesh
	instance in the retail Unreal II (U2_RETAIL): nodes, satellites, the
	agent of a Golem character, the static mesh and particle attachments of a
	Golem mesh. Written from the stock Engine.dll (each function's address is
	in its comment; the calls through the mesh instance's table were read from
	the disassembly).

	The natives are registered by the class header (AUTOGENERATE_FUNCTION in
	Inc/Retail/EngineClasses.h, expanded in UnEngine.cpp). MeshGetNodeCount,
	MeshGetNodeIndexed and MeshSetStaticMeshAttachmentSkinsAll are in
	UnScript.cpp.

	The stock natives have no guard of their own (guardSlow here). Most go
	through UMeshInstance's interface, so they work for any mesh: the node
	ones call the instance without testing it, the satellite and agent ones
	test it and leave a zero result without one; the attachment ones are for
	Golem meshes only.

	STATE: analysis/engine-work/gn/STATE.md.
=============================================================================*/

#include "EnginePrivate.h"

#if U2_RETAIL

/*-----------------------------------------------------------------------------
	Nodes.
-----------------------------------------------------------------------------*/

// Stock 0x1041c600.
void AActor::execMeshGetNodeNamed( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshGetNodeNamed);
	P_GET_STR(InNameStr);
	P_GET_UBOOL_OPTX(InDefault,0);
	P_FINISH;
	if( Mesh )
		*(INT*)Result = ScriptIntFromPointer( Mesh->MeshGetInstance(this)->GetNodeNamed( *InNameStr, InDefault ) );
	else
		*(INT*)Result = 0;
	unguardexecSlow;
}

// The name of the node the mesh holds its weapon at (ULegendMesh::NodeWeapon), "" for other meshes. (Stock
// 0x10425690.)
void AActor::execMeshGetNodeWeapon( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshGetNodeWeapon);
	P_GET_OBJECT_OPTX(UMesh,InMesh,Mesh);
	P_FINISH;
	*(FString*)Result = TEXT("");
	if( InMesh && InMesh->IsA(ULegendMesh::StaticClass()) )
	{
		// (The stock code does not check the instance's class.)
		ULegendMeshInstance* Instance = (ULegendMeshInstance*)InMesh->MeshGetInstance(this);
		if( Instance )
		{
			GLM::REntEntity* Ent = Instance->GetEntity(0);
			if( Ent )
			{
				GLM::REntNode* Node = Ent->EntityGetNode( ((ULegendMesh*)InMesh)->NodeWeapon, false );
				if( Node )
					*(FString*)Result = appFromAnsi( Node->NodeGetName() );
			}
		}
	}
	unguardexecSlow;
}

// Stock 0x1041c750.
void AActor::execMeshNodeGetIndex( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshNodeGetIndex);
	P_GET_INT(InNode);
	P_FINISH;
	if( Mesh )
		*(INT*)Result = Mesh->MeshGetInstance(this)->NodeGetIndex( (HMeshNode)ScriptIntToPointer( InNode ) );
	else
		*(INT*)Result = 0;
	unguardexecSlow;
}

// Stock 0x1041c820.
void AActor::execMeshNodeGetTranslation( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshNodeGetTranslation);
	P_GET_INT(InNode);
	P_GET_BYTE_OPTX(InRelType,0);
	P_FINISH;
	if( Mesh )
		*(FVector*)Result = Mesh->MeshGetInstance(this)->NodeGetTranslation( (HMeshNode)ScriptIntToPointer( InNode ), (EMeshNodeRelType)InRelType );
	else
		*(FVector*)Result = FVector(0,0,0);
	unguardexecSlow;
}

// Stock 0x1041c950.
void AActor::execMeshNodeSetTranslation( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshNodeSetTranslation);
	P_GET_INT(InNode);
	P_GET_VECTOR(InTranslation);
	P_GET_BYTE_OPTX(InRelType,0);
	P_FINISH;
	if( Mesh )
		Mesh->MeshGetInstance(this)->NodeSetTranslation( (HMeshNode)ScriptIntToPointer( InNode ), InTranslation, (EMeshNodeRelType)InRelType );
	unguardexecSlow;
}

// Stock 0x1041ca80.
void AActor::execMeshNodeGetRotation( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshNodeGetRotation);
	P_GET_INT(InNode);
	P_GET_BYTE_OPTX(InRelType,0);
	P_FINISH;
	if( Mesh )
		*(FRotator*)Result = Mesh->MeshGetInstance(this)->NodeGetRotation( (HMeshNode)ScriptIntToPointer( InNode ), (EMeshNodeRelType)InRelType );
	else
		*(FRotator*)Result = FRotator(0,0,0);
	unguardexecSlow;
}

// Stock 0x1041cba0.
void AActor::execMeshNodeSetRotation( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshNodeSetRotation);
	P_GET_INT(InNode);
	P_GET_ROTATOR(InRotation);
	P_GET_BYTE_OPTX(InRelType,0);
	P_FINISH;
	if( Mesh )
		Mesh->MeshGetInstance(this)->NodeSetRotation( (HMeshNode)ScriptIntToPointer( InNode ), InRotation, (EMeshNodeRelType)InRelType );
	unguardexecSlow;
}

// Stock 0x1041ccd0.
void AActor::execMeshNodeGetScale( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshNodeGetScale);
	P_GET_INT(InNode);
	P_GET_BYTE_OPTX(InRelType,0);
	P_FINISH;
	if( Mesh )
		*(FVector*)Result = Mesh->MeshGetInstance(this)->NodeGetScale( (HMeshNode)ScriptIntToPointer( InNode ), (EMeshNodeRelType)InRelType );
	else
		*(FVector*)Result = FVector(1,1,1);
	unguardexecSlow;
}

// Stock 0x1041ce00.
void AActor::execMeshNodeSetScale( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshNodeSetScale);
	P_GET_INT(InNode);
	P_GET_VECTOR(InScale);
	P_GET_BYTE_OPTX(InRelType,0);
	P_FINISH;
	if( Mesh )
		Mesh->MeshGetInstance(this)->NodeSetScale( (HMeshNode)ScriptIntToPointer( InNode ), InScale, (EMeshNodeRelType)InRelType );
	unguardexecSlow;
}

/*-----------------------------------------------------------------------------
	Satellites.
-----------------------------------------------------------------------------*/

// Stock 0x1041cf30.
void AActor::execMeshGetSatelliteActor( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshGetSatelliteActor);
	P_GET_NAME(InSatelliteName);
	P_FINISH;
	*(AActor**)Result = NULL;
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(AActor**)Result = Instance->GetSatelliteActor( InSatelliteName );
	unguardexecSlow;
}

// Stock 0x1041d000.
void AActor::execMeshGetSatelliteLocation( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshGetSatelliteLocation);
	P_GET_NAME(InSatelliteName);
	P_FINISH;
	*(FVector*)Result = FVector(0,0,0);
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(FVector*)Result = Instance->GetSatelliteLocation( InSatelliteName );
	unguardexecSlow;
}

// Stock 0x1041d110.
void AActor::execMeshSetSatellite( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshSetSatellite);
	P_GET_NAME(InSatelliteName);
	P_GET_ACTOR(InTargetActor);
	P_GET_VECTOR_OPTX(InTargetLocation,FVector(0,0,0));
	P_FINISH;
	*(INT*)Result = 0;
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(INT*)Result = Instance->SetSatellite( InSatelliteName, InTargetActor, InTargetLocation );
	unguardexecSlow;
}

/*-----------------------------------------------------------------------------
	The agent.
-----------------------------------------------------------------------------*/

// Stock 0x1041d270.
void AActor::execMeshAgentEnableChannel( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshAgentEnableChannel);
	P_GET_INT(InChannelIndex);
	P_GET_UBOOL(InEnable);
	P_FINISH;
	*(UBOOL*)Result = 0;
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(UBOOL*)Result = Instance->AgentEnableChannel( InChannelIndex, InEnable );
	unguardexecSlow;
}

// Stock 0x1041d380.
void AActor::execMeshAgentSetInputCurValue( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshAgentSetInputCurValue);
	P_GET_NAME(InInputName);
	P_GET_NAME(InInputValue);
	P_FINISH;
	*(UBOOL*)Result = 0;
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(UBOOL*)Result = Instance->AgentSetInputCurValue( InInputName, InInputValue );
	unguardexecSlow;
}

// Stock 0x1041d490.
void AActor::execMeshAgentGetInputCurValue( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshAgentGetInputCurValue);
	P_GET_NAME(InInputName);
	P_FINISH;
	*(FName*)Result = NAME_None;
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(FName*)Result = Instance->AgentGetInputCurValue( InInputName );
	unguardexecSlow;
}

// Stock 0x1041d570.
void AActor::execMeshAgentSetInputLock( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshAgentSetInputLock);
	P_GET_NAME(InInputName);
	P_GET_UBOOL(InLocked);
	P_FINISH;
	*(UBOOL*)Result = 0;
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(UBOOL*)Result = Instance->AgentSetInputLock( InInputName, InLocked );
	unguardexecSlow;
}

// Stock 0x1041d680.
void AActor::execMeshAgentCallAction( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshAgentCallAction);
	P_GET_NAME(InActionName);
	P_FINISH;
	*(FLOAT*)Result = 0.f;
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(FLOAT*)Result = Instance->AgentCallAction( InActionName );
	unguardexecSlow;
}

// Stock 0x1041d750.
void AActor::execMeshAgentImmediateAction( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshAgentImmediateAction);
	P_GET_STR(InActionText);
	P_FINISH;
	*(FLOAT*)Result = 0.f;
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(FLOAT*)Result = Instance->AgentImmediateAction( *InActionText );
	unguardexecSlow;
}

// Stock 0x1041d860.
void AActor::execMeshAgentResetChannel( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshAgentResetChannel);
	P_GET_INT(InChannelIndex);
	P_FINISH;
	*(UBOOL*)Result = 0;
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(UBOOL*)Result = Instance->AgentResetChannel( InChannelIndex );
	unguardexecSlow;
}

// Stock 0x1041d930.
void AActor::execMeshAgentGetChannelBoundLevel( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshAgentGetChannelBoundLevel);
	P_GET_INT(InChannelIndex);
	P_FINISH;
	*(INT*)Result = 0;
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(INT*)Result = Instance->AgentGetChannelBoundLevel( InChannelIndex );
	unguardexecSlow;
}

// Stock 0x1041da00.
void AActor::execMeshAgentGetChannelBoundTime( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshAgentGetChannelBoundTime);
	P_GET_INT(InChannelIndex);
	P_FINISH;
	*(FLOAT*)Result = 0.f;
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(FLOAT*)Result = Instance->AgentGetChannelBoundTime( InChannelIndex );
	unguardexecSlow;
}

// Stock 0x1041dad0.
void AActor::execMeshAgentGetChannelBoundAction( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshAgentGetChannelBoundAction);
	P_GET_INT(InChannelIndex);
	P_FINISH;
	*(FName*)Result = NAME_None;
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(FName*)Result = Instance->AgentGetChannelBoundAction( InChannelIndex );
	unguardexecSlow;
}

// Stock 0x1041dbb0.
void AActor::execMeshAgentGetChannelScriptName( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshAgentGetChannelScriptName);
	P_GET_INT(InChannelIndex);
	P_FINISH;
	*(FName*)Result = NAME_None;
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(FName*)Result = Instance->AgentGetChannelScriptName( InChannelIndex );
	unguardexecSlow;
}

// Stock 0x1041dc90.
void AActor::execMeshAgentGetChannelCount( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshAgentGetChannelCount);
	P_FINISH;
	*(INT*)Result = 0;
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(INT*)Result = Instance->AgentGetChannelCount();
	unguardexecSlow;
}

// Stock 0x1041dd10.
void AActor::execMeshAgentGetChannelName( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshAgentGetChannelName);
	P_GET_INT(InChannelIndex);
	P_FINISH;
	*(FName*)Result = NAME_None;
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(FName*)Result = Instance->AgentGetChannelName( InChannelIndex );
	unguardexecSlow;
}

// Stock 0x1041ddf0.
void AActor::execMeshAgentGetInputCount( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshAgentGetInputCount);
	P_FINISH;
	*(INT*)Result = 0;
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(INT*)Result = Instance->AgentGetInputCount();
	unguardexecSlow;
}

// Stock 0x1041de70.
void AActor::execMeshAgentGetInputName( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshAgentGetInputName);
	P_GET_INT(InInputIndex);
	P_FINISH;
	*(FName*)Result = NAME_None;
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(FName*)Result = Instance->AgentGetInputName( InInputIndex );
	unguardexecSlow;
}

// Stock 0x1041df50.
void AActor::execMeshAgentGetInputValueCount( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshAgentGetInputValueCount);
	P_GET_INT(InInputIndex);
	P_FINISH;
	*(INT*)Result = 0;
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(INT*)Result = Instance->AgentGetInputValueCount( InInputIndex );
	unguardexecSlow;
}

// Stock 0x1041e020.
void AActor::execMeshAgentGetInputValueName( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshAgentGetInputValueName);
	P_GET_INT(InInputIndex);
	P_GET_INT(InValueIndex);
	P_FINISH;
	*(FName*)Result = NAME_None;
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(FName*)Result = Instance->AgentGetInputValueName( InInputIndex, InValueIndex );
	unguardexecSlow;
}

// Stock 0x1041e140.
void AActor::execMeshAgentGetActionCount( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshAgentGetActionCount);
	P_FINISH;
	*(INT*)Result = 0;
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(INT*)Result = Instance->AgentGetActionCount();
	unguardexecSlow;
}

// Stock 0x1041e1c0.
void AActor::execMeshAgentGetActionName( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshAgentGetActionName);
	P_GET_INT(InActionIndex);
	P_FINISH;
	*(FName*)Result = NAME_None;
	UMeshInstance* Instance;
	if( Mesh && (Instance=Mesh->MeshGetInstance(this))!=NULL )
		*(FName*)Result = Instance->AgentGetActionName( InActionIndex );
	unguardexecSlow;
}

/*-----------------------------------------------------------------------------
	Script processes and attachments of a Golem mesh.
-----------------------------------------------------------------------------*/

// Stock 0x104257a0.
void AActor::execRefreshAllScriptProcesses( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execRefreshAllScriptProcesses);
	P_FINISH;
	if( Mesh )
	{
		// (As the stock code: the call is made even when the instance is not a Golem one, on NULL.)
		ULegendMeshInstance* Instance = Cast<ULegendMeshInstance>( Mesh->MeshGetInstance(this) );
		Instance->RefreshScriptProcesses( 7 );
	}
	unguardexecSlow;
}

// The offset of a static mesh attached to the mesh's own entity (the first of ULegendMesh::StaticMeshAttachments).
// (Stock 0x10425840.)
void AActor::execMeshGetStaticMeshAttachmentOffset( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshGetStaticMeshAttachmentOffset);
	P_GET_INT(AttachmentIndex);
	P_FINISH;
	*(FVector*)Result = FVector(0,0,0);
	if( Mesh && Mesh->IsA(ULegendMesh::StaticClass()) )
	{
		ULegendMesh* LegendMesh = (ULegendMesh*)Mesh;
		ULegendMeshInstance* Instance = CastChecked<ULegendMeshInstance>( Mesh->MeshGetInstance(this) );
		if( Instance->GetEntity(0)
		&&	LegendMesh->StaticMeshAttachments.Num()
		&&	AttachmentIndex>=0
		&&	AttachmentIndex<LegendMesh->StaticMeshAttachments(0).Num() )
			*(FVector*)Result = LegendMesh->StaticMeshAttachments(0)(AttachmentIndex).Offset;
	}
	unguardexecSlow;
}

// Moves a static mesh attached to the mesh's own entity: the mesh's attachment, for all its instances. (Stock
// 0x10425990.)
void AActor::execMeshSetStaticMeshAttachmentOffset( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshSetStaticMeshAttachmentOffset);
	P_GET_INT(AttachmentIndex);
	P_GET_VECTOR(Offset);
	P_FINISH;
	if( Mesh && Mesh->IsA(ULegendMesh::StaticClass()) )
	{
		ULegendMesh* LegendMesh = (ULegendMesh*)Mesh;
		ULegendMeshInstance* Instance = CastChecked<ULegendMeshInstance>( Mesh->MeshGetInstance(this) );
		if( Instance->GetEntity(0)
		&&	LegendMesh->StaticMeshAttachments.Num()
		&&	AttachmentIndex>=0
		&&	AttachmentIndex<LegendMesh->StaticMeshAttachments(0).Num() )
			LegendMesh->StaticMeshAttachments(0)(AttachmentIndex).Offset = Offset;
	}
	unguardexecSlow;
}

// One skin of a static mesh attached to the mesh's own entity, for this instance only (its skins grow to hold the
// index; the index is not tested for being negative). (Stock 0x10425ae0.)
void AActor::execMeshSetStaticMeshAttachmentSkin( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshSetStaticMeshAttachmentSkin);
	P_GET_INT(AttachmentIndex);
	P_GET_INT(SkinIndex);
	P_GET_OBJECT(UMaterial,Skin);
	P_FINISH;
	if( Mesh && Mesh->IsA(ULegendMesh::StaticClass()) )
	{
		ULegendMeshInstance* Instance = CastChecked<ULegendMeshInstance>( Mesh->MeshGetInstance(this) );
		if( Instance->GetEntity(0)
		&&	AttachmentIndex>=0
		&&	AttachmentIndex<Instance->StaticMeshStates(0).Num() )
		{
			TArray<UMaterial*>& Skins = Instance->StaticMeshStates(0)(AttachmentIndex);
			if( SkinIndex+1 > Skins.Num() )
				Skins.Add( SkinIndex+1-Skins.Num() );
			Instance->StaticMeshStates(0)(AttachmentIndex)(SkinIndex) = Skin;
		}
	}
	unguardexecSlow;
}

// The particle generators of this instance attached under a name ("AttachParticleName"), in the order of the mesh's
// ParticleAttachments; a generator that only updates when triggered is told to be placed once more (AmbientGlow 2,
// as ULegendMeshInstance::Render reads it). (Stock 0x1042a290.)
void AActor::execMeshGetAttachments( FFrame& Stack, RESULT_DECL )
{
	guardSlow(AActor::execMeshGetAttachments);
	P_GET_STR(InName);
	P_GET_DYNARRAY_REF(AActor*,Attachments);
	P_FINISH;
	FName Name( *InName, FNAME_Find );
	ULegendMesh* LegendMesh = (Mesh && Mesh->IsA(ULegendMesh::StaticClass())) ? (ULegendMesh*)Mesh : NULL;
	if( Name!=NAME_None && LegendMesh )
	{
		ULegendMeshInstance* Instance = CastChecked<ULegendMeshInstance>( LegendMesh->MeshGetInstance(this) );
		for( INT i=0; i<LegendMesh->ParticleAttachments.Num(); i++ )
		{
			TArray<ULegendMesh::FParticleAttachment>& Particles = LegendMesh->ParticleAttachments(i);
			TArray<AActor*>& Actors = Instance->ParticleActors(i);
			for( INT j=0; j<Particles.Num(); j++ )
			{
				if( Particles(j).Name==Name && Actors(j) )
				{
					INT Index = Attachments->Add();
					(*Attachments)(Index) = Actors(j);
					if( Particles(j).bTriggerUpdateOnly )
						Actors(j)->AmbientGlow = 2;
				}
			}
		}
	}
	unguardexecSlow;
}

#endif

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
