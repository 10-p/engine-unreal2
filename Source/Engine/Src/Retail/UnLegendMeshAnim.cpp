/*=============================================================================
	UnLegendMeshAnim.cpp: the animation and node half of the Golem mesh of
	the retail Unreal II (U2_RETAIL; see UnLegendMesh.h and UnLegendMesh.cpp),
	from the stock Engine.dll.

	STATE (the running notes are in <work>/analysis/engine-work/ga/STATE.md).
	Written from the stock code: PlayAnim with the channel ticker's play, the
	entity play, the ticker's advance and its notification call;
	UpdateAnimation; the node transform with NodeGetTranslation, Rotation,
	Scale; MeshToWorld; SerializeState; RefreshScriptProcesses; and the parts
	of ULegendMeshInstance::GetEntity that are here: the attachment collector,
	the Karma properties and the reload of a saved state.
	Not written: the Karma callback (stock 0x1039eea0, 3490 bytes) past its
	first steps: marked RETAIL_NOT_PORTED below.
=============================================================================*/

#include "EnginePrivate.h"

#if U2_RETAIL

#include <math.h>

/*-----------------------------------------------------------------------------
	Exec variables (declared in UnLegendMesh.h: the rendering half reads
	GolemStatMode too).
-----------------------------------------------------------------------------*/

// (Stock 0x10641310, 0x10641314, 0x10641330; each registered as EXECVAR does it.)
UBOOL	bMeshTickAll			= 0;
INT		GolemStatMode			= 0;
FLOAT	GolemKarmaFootAdjust	= 0.f;
static FExecVar bMeshTickAll_execVar( TEXT("bMeshTickAll"), TEXT("UBOOL"), &bMeshTickAll );
static FExecVar GolemStatMode_execVar( TEXT("GolemStatMode"), TEXT("INT"), &GolemStatMode );
static FExecVar GolemKarmaFootAdjust_execVar( TEXT("GolemKarmaFootAdjust"), TEXT("FLOAT"), &GolemKarmaFootAdjust );

/*-----------------------------------------------------------------------------
	Engine's classes of the library's objects.
-----------------------------------------------------------------------------*/

// The node a satellite of a character is given to the library as (stock table 0x10526760: the library's node
// with Engine's destructor, 0x103aa160).
class FLegendSatelliteNode : public GLM::RGemBoneHierarchyNode
{
};

// (Stock tables 0x1052608c and 0x1052607c: the library's properties with Engine's destructors, 0x103a2980 and
// 0x103a29a0.)
class FLegendKarmaSetupProp : public GLM::RKarmaSetupProp
{
};
class FLegendKarmaImpulseProp : public GLM::RKarmaImpulseProp
{
};

/*-----------------------------------------------------------------------------
	Playing a sequence.
-----------------------------------------------------------------------------*/

//
// Starts a script on a channel of an entity: what the channel ran becomes the process being blended out, the new
// process starts where the channel's agent says. (Stock 0x1039c3c0.)
//
static void LegendEntityPlay( GLM::REntEntity* Ent, GLM::IEntAnim* Anim, DWORD Channel, FLOAT TweenTime, FLOAT* OutFrame )
{
	GLM::IEntScriptProcess* Old = Ent->EntityGetChannelProcess( Channel, true );
	if( Old )
		Old->ProcessDestroy();
	GLM::IEntScriptProcess* Cur = Ent->EntityGetChannelProcess( Channel, false );
	GLM::IEntScriptProcess* New = NULL;
	if( Anim )
	{
		New = Anim->EntScriptSpawnProcess( Ent );
		New->ProcessSetBlend( TweenTime<=0.f ? 1.f : 0.f );
		New->ProcessSetBlendTime( TweenTime );
		if( Cur )
		{
			Cur->ProcessSetBlendTime( TweenTime );
			if( TweenTime==0.f )
				Cur->ProcessSetBlend( 0.f );
		}
		GLM::IEntAgent* Agent = Ent->EntityGetAgent();
		GLM::IEntAgentChannel* Ch = Agent ? Agent->AgentGetChannel( Channel ) : NULL;
		if( Ch )
		{
			for( DWORD i=0; i<Ch->ChannelGetNotifyCount(); i++ )
			{
				const char* Text = Ch->ChannelGetNotifyText( i );
				New->ProcessAddNotify( Ch->ChannelGetNotifyTime( i ), Text );
			}
			if( Ch->ChannelGetFlags() & 0x08 )
				New->ProcessSetFlags( New->ProcessGetFlags() | 0x02 );
			if( Ch->ChannelGetFlags() & 0x40 )
				New->ProcessSetFlags( New->ProcessGetFlags() | 0x20 );
			if( Ch->ChannelGetFlags() & 0x10 )
				New->ProcessSetFlags( New->ProcessGetFlags() | 0x04 );
			if( Ch->ChannelGetFlags() & 0x20 )
				New->ProcessSetFlags( New->ProcessGetFlags() | 0x08 );

			// Where it starts: as a fraction of its length, or where the channel it keeps step with is.
			FLOAT Fraction = Ch->ChannelGetStartFraction();
			if( Ch->ChannelGetSyncChannel() )
			{
				GLM::IEntScriptProcess* Sync = Ent->EntityGetChannelProcess( Ch->ChannelGetSyncChannel()->ChannelGetIndex(), false );
				if( Sync )
				{
					GLM::IEntAnim* SyncScript = Sync->ProcessGetScript();
					FLOAT SyncFrame = Sync->ProcessGetFrame();
					Fraction = SyncFrame / SyncScript->AnimGetFrameCount();
				}
			}
			if( Fraction < 0.f )
				Fraction = 0.f;
			else if( Fraction >= 1.f )
				Fraction = 1.f;
			Fraction = (FLOAT)fmod( (DOUBLE)Fraction, 1.0 );
			New->ProcessSetFrame( New->ProcessGetScript()->AnimGetFrameCount() * Fraction );
			if( OutFrame )
				*OutFrame = Fraction;
		}
	}
	Ent->EntitySetChannelProcess( Channel, Cur, true );
	Ent->EntitySetChannelProcess( Channel, New, false );
}

//
// Plays a sequence on this channel. A looping sequence that is asked for again while it runs only takes the new
// rate. (Stock 0x103aa7f0; the fifth argument, 0.3 from both callers, is not read.)
//
UBOOL ULegendMeshInstance::CLegendMeshTicker::Play( ULegendMeshInstance* Instance, FName Sequence, INT Channel, FLOAT Rate, FLOAT RetailUnused, FLOAT TweenTime, UBOOL bLoop, UBOOL bForce )
{
	guard(CLegendMeshTicker::Play);
	if( !Instance )
		return 0;
	GLM::REntEntity* Ent = Instance->GetEntity( 0 );
	if( !Ent )
		return 0;
	AActor* Actor = Instance->GetActor();
	if( !Actor )
		return 0;
	if( !bLoop && Rate<0.f )
		return 0;
	if( bActorChannel )
		FromActor( Actor );

	HMeshAnim Anim = NULL;
	if( Sequence!=NAME_None )
	{
		Anim = Instance->GetAnimNamed( Sequence );
		if( !Anim )
			return 0;
	}

	if( !bForce && AnimSequence==Sequence && bLoop && bAnimLoop && Actor->IsAnimating( Channel ) )
	{
		FLOAT Frames = Instance->AnimGetFrameCount( Anim );
		FLOAT AnimFps = Instance->AnimGetRate( Anim );
		AnimRate = Frames>1.f ? AnimFps/Frames*Rate : 0.f;
		if( bActorChannel )
			Actor->bAnimFinished = 0;
		bAnimNotify = 1;
		if( !Instance->AnimGetNotifyCount( Anim ) || !(Frames>1.f) || Rate==0.f )
			bAnimNotify = 0;
	}
	else
	{
		RetailUnknown2c = TweenTime<0.f ? 0.f : TweenTime;
		FLOAT StartFrame = 0.f;
		LegendEntityPlay( Ent, (GLM::IEntAnim*)Anim, Channel, RetailUnknown2c, &StartFrame );

		// The attached entities that animate with this one play their own sequence of that name.
		for( DWORD i=0; i<Ent->EntityGetAttachmentCount(); i++ )
		{
			GLM::REntAttachment* Attachment = Ent->EntityGetAttachmentIndexed( i );
			GLM::REntEntity* Attached = Attachment ? Attachment->AttachmentGetEntity() : NULL;
			if( Attached && (Attachment->AttachmentGetFlags() & 1) )
			{
				GLM::IEntAnim* AttachedAnim = NULL;
				if( Anim )
					AttachedAnim = Attached->EntityGetAnimNamed( ((GLM::IEntAnim*)Anim)->AnimGetName() );
				LegendEntityPlay( Attached, AttachedAnim, Channel, RetailUnknown2c, NULL );
			}
		}

		DeprecatedAnimSequence	= AnimSequence;
		RetailUnknown28			= bAnimLoop;
		DeprecatedAnimFrame		= AnimFrame;
		AnimFrame				= StartFrame;
		DeprecatedAnimRate		= AnimRate;
		DeprecatedAnimBlend		= AnimBlend;
		AnimSequence			= Sequence;
		AnimBlend				= 0.f;
		FLOAT Frames = 0.f;
		if( !Anim )
			AnimRate = 0.f;
		else
		{
			Frames = Instance->AnimGetFrameCount( Anim );
			FLOAT AnimFps = Instance->AnimGetRate( Anim );
			AnimRate = Frames>1.f ? AnimFps/Frames*Rate : 0.f;
		}
		bAnimLoop = bLoop;
		if( bActorChannel )
			Actor->bAnimFinished = 0;
		bAnimNotify = 1;
		if( !Instance->AnimGetNotifyCount( Anim ) || !(Frames>1.f) || Rate==0.f )
			bAnimNotify = 0;
	}
	if( bActorChannel )
		ToActor( Actor );
	return 1;
	unguard;
}

//
// (Stock 0x103ab670.)
//
UBOOL ULegendMeshInstance::PlayAnim(INT Channel,FName SequenceName, FLOAT InRate, FLOAT InTweenTime, UBOOL InLooping)
{
	guard(ULegendMeshInstance::PlayAnim);
	if( GetEntity(0) )
	{
		CLegendMeshTicker* T = GetTicker( Channel, 1 );
		if( Channel==0 && !T->bActorChannel )
		{
			T->bActorChannel = 1;
			if( GetActor() )
				T->FromActor( GetActor() );
		}
		if( !T->bEnabled )
			return T->Play( this, SequenceName, Channel, InRate, 0.3f, InTweenTime, InLooping, 0 );
	}
	return 0;
	unguard;
}

/*-----------------------------------------------------------------------------
	Advancing a channel.
-----------------------------------------------------------------------------*/

// A notification's text as the actor function it names: "Notify" and the text, up to the first space unless
// all of it is asked for. (Stock 0x1039a4d0.)
static const TCHAR* LegendNotifyFunctionText( const char* Text, UBOOL bWhole )
{
	char Buffer[256] = "Notify";
	strcat( Buffer, Text );
	if( !bWhole )
	{
		char* Space = strchr( Buffer, ' ' );
		if( Space )
			*Space = 0;
	}
	return appFromAnsi( Buffer );
}

//
// Calls the actor's function for a notification of the sequence (the process's own notifications are the
// agent's, the animation's are the script's): "Notify<text>" or, if the actor has none, "<text>". A function
// with parameters is run as a console command would be, with the rest of the text. (Stock 0x1039c640.)
//
void ULegendMeshInstance::CLegendMeshTicker::Notify( INT NotifyIndex, AActor* Actor, GLM::REntEntity* InEntity, HMeshAnim Anim, ULegendMeshInstance* Instance, GLM::IEntScriptProcess* Process, INT Channel )
{
	guard(CLegendMeshTicker::Notify);
	FName FunctionName;
	if( Process )
		FunctionName = FName( LegendNotifyFunctionText( Process->ProcessGetNotifyText( NotifyIndex ), 0 ), FNAME_Add );
	else
		FunctionName = Instance->AnimGetNotifyFunction( Anim, NotifyIndex );
	UFunction* Function = Actor->FindFunction( FunctionName, 0 );
	UBOOL bPrefixed = 1;
	if( !Function )
	{
		if( appStrnicmp( *FunctionName, TEXT("Notify"), 6 )!=0 )
			return;
		TCHAR Name[256];
		appStrcpy( Name, *FunctionName );
		FunctionName = FName( Name+6, FNAME_Add );
		Function = Actor->FindFunction( FunctionName, 0 );
		bPrefixed = 0;
		if( !Function )
			return;
	}
	if( InEntity->EntityGetChannelProcess( Channel, false )!=Process )
		return;
	Instance->RetailUnknown80 = Channel;
	if( bActorChannel )
		ToActor( Actor );
	if( Function->ParmsSize==0 )
	{
		Actor->ProcessEvent( Function, NULL, NULL );
	}
	else
	{
		UBOOL bWasExec = (Function->FunctionFlags & FUNC_Exec)!=0;
		if( !bWasExec )
			Function->FunctionFlags |= FUNC_Exec;
		FStringOutputDevice Ar;
		const TCHAR* Text = Process
			? LegendNotifyFunctionText( Process->ProcessGetNotifyText( NotifyIndex ), 1 )
			: Instance->AnimGetNotifyText( Anim, NotifyIndex );
		if( !bPrefixed )
			Text += 6;
		Actor->ScriptConsoleExec( Text, Ar, NULL );
		if( !bWasExec )
			Function->FunctionFlags &= ~FUNC_Exec;
	}
	if( bActorChannel )
		FromActor( Actor );
	unguard;
}

//
// Advances the channel by a time: the blends, the frames of the sequence and of the one being blended out, the
// notifications passed, the end of the sequence. False when the instance was destroyed by something it called.
// (Stock 0x1039e8d0.)
//
bool ULegendMeshInstance::CLegendMeshTicker::Tick( FLOAT DeltaSeconds, INT Channel, GLM::REntEntity* InEntity, GLM::IEntScriptProcess* Process )
{
	if( !InEntity )
		return 0;
	ULegendMeshInstance* Instance = (ULegendMeshInstance*)InEntity->EntityGetOwner();
	AActor* Actor = NULL;
	if( Instance && (Actor=Instance->GetActor())!=NULL )
	{
		if( Actor->bDeleteMe )
			Actor = NULL;
		else if( bActorChannel )
			FromActor( Actor );
	}
	GLM::IEntScriptProcess* Cur = InEntity->EntityGetChannelProcess( Channel, false );
	GLM::IEntScriptProcess* Old = InEntity->EntityGetChannelProcess( Channel, true );

	// The sequence blends in...
	if( AnimBlend < 1.f )
	{
		FLOAT BlendTime = Cur ? Cur->ProcessGetBlendTime() : 0.f;
		UBOOL bBlend = 1, bHold = 0;
		if( Cur )
		{
			if( Cur->ProcessGetFlags() & 0x04 )
				bBlend = 0;
			if( Cur->ProcessGetFlags() & 0x10 )
				bHold = 1;
		}
		if( !bHold )
		{
			if( BlendTime>0.f && bBlend )
			{
				AnimBlend += DeltaSeconds / BlendTime;
				if( AnimBlend > 1.f )
					AnimBlend = 1.f;
			}
			else AnimBlend = 1.f;
		}
	}
	// ...and the one before it out.
	if( DeprecatedAnimBlend > 0.f )
	{
		FLOAT BlendTime = Old ? Old->ProcessGetBlendTime() : 0.f;
		UBOOL bBlend = 1, bHold = 0;
		if( Old )
		{
			if( !Cur && (Old->ProcessGetFlags() & 0x08) )
				bBlend = 0;
			if( Old->ProcessGetFlags() & 0x10 )
				bHold = 1;
		}
		if( !bHold )
		{
			if( BlendTime>0.f && bBlend )
			{
				DeprecatedAnimBlend -= DeltaSeconds / BlendTime;
				if( DeprecatedAnimBlend < 0.f )
					DeprecatedAnimBlend = 0.f;
			}
			else DeprecatedAnimBlend = 0.f;
		}
	}

	if( !Actor )
		return 1;
	if( Actor->IsAnimating( Channel ) )
	{
		// The frames go on: by the rate, or with a rate below 0 by the actor's speed.
		FLOAT OldFrame = AnimFrame;
		UBOOL bAdvance = 1;
		if( Process && (Process->ProcessGetFlags() & 0x02) && AnimBlend<1.f )
			bAdvance = 0;
		UBOOL bAdvanceOld = 1;
		if( Old && (Old->ProcessGetFlags() & 0x20) && AnimBlend<1.f )
			bAdvanceOld = 0;
		if( bAdvance )
		{
			if( AnimRate >= 0.f )
				AnimFrame += DeltaSeconds * AnimRate;
			else
				AnimFrame += Max( 0.3f, -(Actor->Velocity.Size() * AnimRate) ) * DeltaSeconds;
		}
		if( bAdvanceOld )
		{
			if( DeprecatedAnimRate >= 0.f )
				DeprecatedAnimFrame += DeltaSeconds * DeprecatedAnimRate;
			else
				DeprecatedAnimFrame += Max( 0.3f, -(Actor->Velocity.Size() * DeprecatedAnimRate) ) * DeltaSeconds;
		}

		// The notifications between the frame it was at and the one it is at now.
		UBOOL bNotify = bAnimNotify;
		HMeshAnim Anim;
		if( ((Process && Process->ProcessGetNotifyCount()) || bNotify) && Actor->Mesh && (Anim=Instance->GetAnimNamed( AnimSequence ))!=NULL )
		{
			if( Process )
			{
				for( DWORD i=0; i<Process->ProcessGetNotifyCount(); i++ )
				{
					FLOAT Time = Process->ProcessGetNotifyTime( i );
					if( OldFrame<Time && Time<=AnimFrame )
					{
						Notify( i, Actor, InEntity, Anim, Instance, Process, Channel );
						if( !Instance->IsValid() )
							return 0;
					}
				}
			}
			else
			{
				for( INT i=0; i<Instance->AnimGetNotifyCount( Anim ); i++ )
				{
					FLOAT Time = Instance->AnimGetNotifyTime( Anim, i );
					if( OldFrame<Time && Time<=AnimFrame )
					{
						Notify( i, Actor, InEntity, Anim, Instance, NULL, Channel );
						if( !Instance->IsValid() )
							return 0;
					}
				}
			}
		}

		// The last frame of each of the two sequences (of N frames it is at 1-1/N).
		FLOAT LastFrame = 0.f;
		if( AnimSequence!=NAME_None )
		{
			HMeshAnim Seq = Cur ? (HMeshAnim)Cur->ProcessGetScript() : Instance->GetAnimNamed( AnimSequence );
			if( Seq )
			{
				FLOAT Frames = Instance->AnimGetFrameCount( Seq );
				if( Frames > 1.f )
					LastFrame = 1.f - 1.f/Frames;
			}
		}
		FLOAT OldLastFrame = 0.f;
		if( DeprecatedAnimSequence!=NAME_None )
		{
			HMeshAnim Seq = Old ? (HMeshAnim)Old->ProcessGetScript() : Instance->GetAnimNamed( DeprecatedAnimSequence );
			if( Seq )
			{
				FLOAT Frames = Instance->AnimGetFrameCount( Seq );
				if( Frames > 1.f )
					OldLastFrame = 1.f - 1.f/Frames;
			}
		}

		// The end of the sequence: it goes round or stops there, and the actor is told once.
		if( AnimFrame >= LastFrame )
		{
			if( bAnimLoop )
				AnimFrame = (FLOAT)fmod( (DOUBLE)AnimFrame, 1.0 );
			else
			{
				AnimFrame = LastFrame;
				AnimRate = 0.f;
			}
			if( OldFrame<LastFrame && InEntity->EntityGetChannelProcess( Channel, false )==Process )
			{
				Instance->RetailUnknown84 = Channel;
				if( bActorChannel )
					ToActor( Actor );
				Actor->NotifyAnimEnd( Channel );
				if( !Instance->IsValid() )
					return 0;
				if( bActorChannel )
					FromActor( Actor );
			}
		}
		if( DeprecatedAnimFrame >= 1.f )
		{
			if( RetailUnknown28 )
				DeprecatedAnimFrame = (FLOAT)fmod( (DOUBLE)DeprecatedAnimFrame, 1.0 );
			else
			{
				DeprecatedAnimFrame = OldLastFrame;
				DeprecatedAnimRate = 0.f;
			}
		}
	}
	if( bActorChannel )
		ToActor( Actor );
	return 1;
}

/*-----------------------------------------------------------------------------
	UpdateAnimation.
-----------------------------------------------------------------------------*/

//
// A tick of the character: its satellites become nodes of the entity, the agent chooses what each of its
// channels plays, the channels advance, and the entity's processes are brought up to date if anything will look
// at them before it is drawn. (Stock 0x103aae90.)
//
UBOOL ULegendMeshInstance::UpdateAnimation(FLOAT DeltaSeconds)
{
	guard(ULegendMeshInstance::UpdateAnimation);
	if( !GetEntity(0) )
		return 0;

	// The actors and points the character keeps track of, as nodes of the entity by their names.
	if( OurActor && !OurActor->bDeleteMe )
	{
		guard(UpdateSatellites);
		FScale ActorScale( FVector(OurActor->DrawScale,OurActor->DrawScale,OurActor->DrawScale), 0.f, SHEER_None );
		FCoords ActorCoords = GMath.UnitCoords * (OurActor->Location + OurActor->PrePivot) * OurActor->Rotation * ActorScale;
		for( INT i=0; i<Satellites.Num(); i++ )
		{
			FSatellite& Sat = Satellites(i);
			if( !Sat.ActorIsValid() )
				Sat.SetActor( NULL );
			if( Sat.Actor )
			{
				Sat.Location = Sat.Actor->Location;
				if( Sat.Actor->IsA(APawn::StaticClass()) )
					Sat.Location.Z += ((APawn*)Sat.Actor)->EyeHeight;
				if( Sat.Actor==OurActor )
					Sat.Location += OurActor->Rotation.Vector() * 50000.f;	// (itself: a point far ahead)
			}
			const char* NodeName = appToAnsi( *Sat.Name );
			GLM::REntNode* Node = Entity->EntityGetNodeNamed( NodeName, false );
			if( !Node )
			{
				Node = (new FLegendSatelliteNode)->Node();
				Node->NodeSetName( NodeName );
				Entity->EntitySetNode( Entity->EntityGetNodeCount(), Node );
			}
			// The point in the entity's own frame (the library's axes: x is Unreal's -Y, y its Z, z its X).
			FVector Local = Sat.Location.TransformPointBy( ActorCoords.Inverse() );
			GLM::VVec3 Point( -Local.Y, Local.Z, Local.X );
			GLM::VCoords3 NodeCoords = Node->NodeGetCoords( true );
			GLM::VCoords3 Origin = Entity->EntityGetOriginCoords();
			FLOAT Dx = Point.x - Origin.t.x;
			FLOAT Dy = Point.y - Origin.t.y;
			FLOAT Dz = Point.z - Origin.t.z;
			NodeCoords.t.x = (Dx*Origin.r.R0.x + Dy*Origin.r.R0.y + Dz*Origin.r.R0.z) / Origin.s.x;
			NodeCoords.t.y = (Dx*Origin.r.R1.x + Dy*Origin.r.R1.y + Dz*Origin.r.R1.z) / Origin.s.y;
			NodeCoords.t.z = (Dx*Origin.r.R2.x + Dy*Origin.r.R2.y + Dz*Origin.r.R2.z) / Origin.s.z;
			Node->NodeSetCoords( NodeCoords, true );
		}
		unguard;
	}

	// The agent: its "Default" action runs, and each enabled channel plays the script the agent bound to it.
	guard(UpdateAgent);
	GLM::IEntAgent* Agent = Entity->EntityGetAgent();
	if( Agent )
	{
		Agent->AgentUpdate( DeltaSeconds );
		GLM::IEntAgentAction* Default = Agent->AgentGetActionNamed( "Default" );
		if( Default )
			Default->ActionCall( Agent );
		for( INT i=0; i<Tickers.Num(); i++ )
		{
			CLegendMeshTicker* T = &Tickers(i);
			if( !T->bEnabled )
				continue;
			if( i==0 )
			{
				T->bActorChannel = 1;
				if( OurActor && !OurActor->bDeleteMe )
					T->FromActor( OurActor );
			}
			GLM::IEntAgentChannel* Ch = Agent->AgentGetChannel( i );
			if( Ch )
			{
				FName Sequence( NAME_None );
				GLM::CGemRefString ScriptName( Ch->ChannelGetScriptName() );
				if( ScriptName.mRef )
					Sequence = FName( appFromAnsi(*ScriptName), FNAME_Add );
				UBOOL bAgain = (Ch->ChannelGetFlags()>>1) & 1;
				if( T->AnimSequence!=Sequence || bAgain )
				{
					UBOOL bLoop = Ch->ChannelGetFlags() & 1;
					FLOAT BlendTime = Ch->ChannelGetScriptBlendTime();
					FLOAT Rate = Ch->ChannelGetScriptRate();
					T->Play( this, Sequence, i, Rate, 0.3f, BlendTime, bLoop, bAgain );
				}
			}
		}
	}
	unguard;

	// The channels advance. What they call (notifications, the end of a sequence) may ask for this instance to
	// be deleted: that waits until they are done.
	SetStatus( 1 );
	for( INT i=0; i<Tickers.Num(); i++ )
	{
		guard(TickerTick);
		if( !Tickers(i).Tick( DeltaSeconds, i, Entity, Entity->EntityGetChannelProcess( i, false ) ) )
			return 1;
		unguard;
	}
	if( GetStatus() & 2 )
	{
		DeleteUObject();
		return 1;
	}
	SetStatus( 0 );

	// The attached entities that do not animate with this one run their own scripts round and round.
	guard(UpdateAttachments);
	for( DWORD a=0; a<Entity->EntityGetAttachmentCount(); a++ )
	{
		GLM::REntAttachment* Attachment = Entity->EntityGetAttachmentIndexed( a );
		GLM::REntEntity* Attached = Attachment ? Attachment->AttachmentGetEntity() : NULL;
		if( !Attached || (Attachment->AttachmentGetFlags() & 4) || (Attachment->AttachmentGetFlags() & 1) )
			continue;
		for( DWORD n=0; n<Attached->EntityGetNodeCount(); n++ )
		{
			GLM::REntNode* Node = Attached->EntityGetNode( n, false );
			if( Node )
				Node->NodeSetBlend( 1.f );
		}
		for( DWORD c=0; c<Attached->EntityGetChannelCount(); c++ )
		{
			GLM::IEntScriptProcess* P = Attached->EntityGetChannelProcess( c, false );
			if( !P )
				continue;
			P->ProcessSetBlend( 1.f );
			GLM::IEntAnim* Script = P->ProcessGetScript();
			if( Script && Script->AnimGetFrameCount()>0.f )
			{
				FLOAT Frame = P->ProcessGetFrame();
				Frame = Script->AnimGetRate()*DeltaSeconds + Frame;
				Frame = (FLOAT)fmod( (DOUBLE)Frame, (DOUBLE)Script->AnimGetFrameCount() );
				P->ProcessSetFrame( Frame );
				P->ProcessUpdate();
				if( !IsValid() )
					return 1;
			}
		}
	}
	unguard;

	if( !bMeshTickAll && RetailUnknown8c<=0 && (!OurActor || !OurActor->bMeshAlwaysRefresh || OurActor->bDeleteMe) )
	{
		// Nothing needs the pose before the mesh is drawn: the drawing refreshes it.
		RetailUnknown74 = -1;
		RetailUnknown78 = -1;
	}
	else RefreshScriptProcesses( 7 );
	return 1;
	unguard;
}

/*-----------------------------------------------------------------------------
	RefreshScriptProcesses.
-----------------------------------------------------------------------------*/

// One channel's two processes of an entity, set to the ticker's frames and blends and run. False when the
// instance was destroyed by something a process called. (Twice in stock 0x103a2ad0.)
static UBOOL LegendRefreshChannel( ULegendMeshInstance* Instance, GLM::REntEntity* Ent, INT Channel, FLOAT Frame, FLOAT Blend, FLOAT OldFrame, FLOAT OldBlend, UBOOL bOldFirst )
{
	GLM::IEntScriptProcess* Old = Ent->EntityGetChannelProcess( Channel, true );
	GLM::IEntScriptProcess* Cur = bOldFirst ? Ent->EntityGetChannelProcess( Channel, false ) : NULL;
	if( Old )
	{
		if( OldBlend > 0.f )
		{
			if( OldFrame < 0.f )
				OldFrame = 0.f;
			Old->ProcessSetFrame( Old->ProcessGetScript()->AnimGetFrameCount() * OldFrame );
			Old->ProcessSetBlend( OldBlend );
			Old->ProcessUpdate();
			if( !Instance->IsValid() )
				return 0;
		}
		else
		{
			// Blended out: gone.
			Old->ProcessDestroy();
			Ent->EntitySetChannelProcess( Channel, NULL, true );
		}
	}
	if( !bOldFirst )
		Cur = Ent->EntityGetChannelProcess( Channel, false );
	if( Cur )
	{
		if( Frame < 0.f )
			Frame = 0.f;
		Cur->ProcessSetFrame( Cur->ProcessGetScript()->AnimGetFrameCount() * Frame );
		Cur->ProcessSetBlend( Blend );
		Cur->ProcessUpdate();
		if( !Instance->IsValid() )
			return 0;
	}
	return 1;
}

//
// Brings the entity's processes to where the tickers are (bit 0 of the flags) and those of the attached
// entities that animate with it (bit 1); with all of 7 at most once a tick. (Stock 0x103a2ad0.)
//
void ULegendMeshInstance::RefreshScriptProcesses( DWORD Flags )
{
	guard(ULegendMeshInstance::RefreshScriptProcesses);
	if( RetailUnknown74==((INT*)&GTicks)[0] && RetailUnknown78==((INT*)&GTicks)[1] )
		return;
	if( !GetEntity(0) )
		return;
	DWORD Cycles = 0;
	if( GolemStatMode==5 )
		clock(Cycles);
	if( Flags==7 )
	{
		RetailUnknown74 = ((INT*)&GTicks)[0];
		RetailUnknown78 = ((INT*)&GTicks)[1];
	}
	if( Flags & 1 )
	{
		for( DWORD n=0; n<Entity->EntityGetNodeCount(); n++ )
		{
			GLM::REntNode* Node = Entity->EntityGetNode( n, false );
			if( Node )
				Node->NodeSetBlend( 1.f );
		}
		for( INT i=0; i<Tickers.Num(); i++ )
		{
			CLegendMeshTicker& T = Tickers(i);
			FLOAT Frame = T.AnimFrame;
			if( T.bActorChannel && GetActor() )
				Frame = GetActor()->AnimFrame;
			if( !LegendRefreshChannel( this, Entity, i, Frame, T.AnimBlend, T.DeprecatedAnimFrame, T.DeprecatedAnimBlend, 1 ) )
				return;
		}
	}
	if( Flags & 2 )
	{
		for( DWORD a=0; a<Entity->EntityGetAttachmentCount(); a++ )
		{
			GLM::REntAttachment* Attachment = Entity->EntityGetAttachmentIndexed( a );
			GLM::REntEntity* Attached = Attachment ? Attachment->AttachmentGetEntity() : NULL;
			if( !Attached || !(Attachment->AttachmentGetFlags() & 1) )
				continue;
			for( DWORD n=0; n<Attached->EntityGetNodeCount(); n++ )
			{
				GLM::REntNode* Node = Attached->EntityGetNode( n, false );
				if( Node )
					Node->NodeSetBlend( 1.f );
			}
			for( INT i=0; i<Tickers.Num(); i++ )
			{
				CLegendMeshTicker& T = Tickers(i);
				FLOAT Frame = T.AnimFrame;
				if( T.bActorChannel && GetActor() )
					Frame = GetActor()->AnimFrame;
				if( !LegendRefreshChannel( this, Attached, i, Frame, T.AnimBlend, T.DeprecatedAnimFrame, T.DeprecatedAnimBlend, 0 ) )
					return;
			}
		}
	}
	if( GolemStatMode==5 )
		unclock(Cycles);
	if( OurActor && OurActor->XLevel && OurActor->XLevel->Engine && OurActor->XLevel->Engine->Stats )
		OurActor->XLevel->Engine->Stats->Mesh_RenderCycles += Cycles;
	unguard;
}

/*-----------------------------------------------------------------------------
	Nodes.
-----------------------------------------------------------------------------*/

//
// Where a node is, as Unreal has it: relative to the world (0), to the actor (1), or as the node's own frame
// says (2 and 3). The library's axes are x = Unreal's -Y, y = Z, z = X. (Stock 0x1039b710: it takes the node,
// the actor and the place for the scale in registers.)
//
static UBOOL LegendNodeTransform( AActor* Actor, GLM::REntEntity* Ent, GLM::REntNode* Node, INT RelType, FVector& OutTranslation, FRotator& OutRotation, FVector& OutScale )
{
	GLM::VCoords3 C;
	switch( RelType )
	{
	case 0:
	case 1:
		if( Node )
			C = Node->NodeGetCoords( true );
		C = C << Ent->EntityGetOriginCoords();
		break;
	case 2:
		if( Node )
			C = Node->NodeGetCoords( false );
		break;
	case 3:
		if( Node )
		{
			C = Node->NodeGetCoords( false );
			// (The stock code asks for the frame of the model's node of that index too and does nothing with it.)
			GLM::REntNode* ModelNode = Ent->EntityGetNode( Node->NodeGetIndex(), true );
			if( ModelNode )
				ModelNode->NodeGetCoords( false );
		}
		break;
	}

	FVector Translation( C.t.z, -C.t.x, C.t.y );
	FVector Axis0( C.r.R0.z, -C.r.R0.x, C.r.R0.y );
	FVector Axis1( C.r.R1.z, -C.r.R1.x, C.r.R1.y );
	FVector Axis2( C.r.R2.z, -C.r.R2.x, C.r.R2.y );
	FVector Scale( C.s.z, C.s.x, C.s.y );
	if( RelType==0 )
	{
		FScale ActorScale( FVector(Actor->DrawScale,Actor->DrawScale,Actor->DrawScale), 0.f, SHEER_None );
		FCoords ActorCoords = GMath.UnitCoords * (Actor->Location + Actor->PrePivot) * Actor->Rotation * ActorScale;
		Translation = Translation.TransformPointBy( ActorCoords );
		Axis0 = Axis0.TransformVectorBy( ActorCoords );
		Axis1 = Axis1.TransformVectorBy( ActorCoords );
		Axis2 = Axis2.TransformVectorBy( ActorCoords );
	}
	FCoords RotationCoords( FVector(0,0,0) );
	RotationCoords.XAxis = Axis2;
	RotationCoords.YAxis = -Axis0;
	RotationCoords.ZAxis = Axis1;
	FRotator Rotation = RotationCoords.OrthoRotation();
	if( RelType!=0 )
	{
		OutTranslation = Translation;
		OutRotation = Rotation;
		OutScale = Scale;
		return 1;
	}
	// (As the stock code does it for the world: the rotation taken once more through a frame turned by it.)
	FCoords WorldCoords( FVector(0,0,0) );
	WorldCoords *= Rotation;
	FVector Offset = FVector(0,0,0).TransformPointBy( WorldCoords );
	Offset.X = Translation.X + Offset.X;
	Offset.Y = Translation.Y + Offset.Y;
	Offset.Z = Translation.Z + Offset.Z;
	WorldCoords *= FRotator(0,0,0);
	WorldCoords = WorldCoords.Transpose();
	OutTranslation = Offset;
	OutRotation = WorldCoords.OrthoRotation();
	OutScale = Scale;
	return 1;
}

// (Stock 0x103a3500, 0x103a35e0, 0x103a36d0.)
FVector ULegendMeshInstance::NodeGetTranslation(HMeshNode InNode, EMeshNodeRelType InRelType)
{
	guard(ULegendMeshInstance::NodeGetTranslation);
	FVector Translation, Scale;
	FRotator Rotation;
	AActor* Actor = GetActor();
	if( !LegendNodeTransform( Actor, GetEntity(0), (GLM::REntNode*)InNode, InRelType, Translation, Rotation, Scale ) )
		return FVector(0,0,0);
	return Translation;
	unguard;
}
FRotator ULegendMeshInstance::NodeGetRotation(HMeshNode InNode, EMeshNodeRelType InRelType)
{
	guard(ULegendMeshInstance::NodeGetRotation);
	FVector Translation, Scale;
	FRotator Rotation;
	AActor* Actor = GetActor();
	if( !LegendNodeTransform( Actor, GetEntity(0), (GLM::REntNode*)InNode, InRelType, Translation, Rotation, Scale ) )
		return FRotator(0,0,0);
	return Rotation;
	unguard;
}
FVector ULegendMeshInstance::NodeGetScale(HMeshNode InNode, EMeshNodeRelType InRelType)
{
	guard(ULegendMeshInstance::NodeGetScale);
	FVector Translation, Scale;
	FRotator Rotation;
	AActor* Actor = GetActor();
	if( !LegendNodeTransform( Actor, GetEntity(0), (GLM::REntNode*)InNode, InRelType, Translation, Rotation, Scale ) )
		return FVector(1,1,1);
	return Scale;
	unguard;
}

//
// (Stock 0x1039dd00: the actor's scale, rotation and place; it does not test for an actor.)
//
FMatrix ULegendMeshInstance::MeshToWorld()
{
	AActor* Actor = GetActor();
	return FScaleMatrix( Actor->DrawScale3D * Actor->DrawScale ) * FRotationMatrix( Actor->Rotation ) * FTranslationMatrix( Actor->Location + Actor->PrePivot );
}

/*-----------------------------------------------------------------------------
	SerializeState.
-----------------------------------------------------------------------------*/

//
// The animation state for a saved game: the tickers, and the entity's own state as the library writes it into
// a memory file. Loading keeps that file for GetEntity, which gives it to the entity. Returns the number of
// bytes. (Stock 0x103aab90.)
//
DWORD ULegendMeshInstance::SerializeState( FArchive& Ar )
{
	guard(ULegendMeshInstance::SerializeState);
	INT Start = Ar.Tell();
	if( Ar.IsSaving() )
	{
		BYTE bHasState = 1;
		Ar.Serialize( &bHasState, 1 );
		INT Count = Tickers.Num();
		Ar.ByteOrderSerialize( &Count, sizeof(Count) );
		for( INT i=0; i<Tickers.Num(); i++ )
		{
			if( Tickers(i).bActorChannel && OurActor )
				Tickers(i).FromActor( OurActor );
			Ar << Tickers(i);
		}

		// The processes as the tickers have them, whether or not they were refreshed this tick.
		INT Saved74 = RetailUnknown74, Saved78 = RetailUnknown78;
		RetailUnknown74 = -1;
		RetailUnknown78 = -1;
		RefreshScriptProcesses( 7 );
		RetailUnknown74 = Saved74;
		RetailUnknown78 = Saved78;

		GLM::IFileReadWrite* File = GLM::MEM_CreateMemoryFile( NULL, 0 );
		if( Entity )
			Entity->EntitySaveState( File );
		INT Size = File->FileGetSize();
		Ar.ByteOrderSerialize( &Size, sizeof(Size) );
		if( Size > 0 )
			Ar.Serialize( File->FileGetData(), Size );
		File->FileClose();
	}
	else if( Ar.IsLoading() )
	{
		BYTE bHasState = 0;
		Ar.Serialize( &bHasState, 1 );
		if( bHasState==1 )
		{
			INT Count = 0;
			Ar.ByteOrderSerialize( &Count, sizeof(Count) );
			for( INT i=0; i<Count; i++ )
			{
				CLegendMeshTicker* T = GetTicker( i, 1 );
				Ar << *T;
				if( T->bActorChannel && OurActor )
					T->ToActor( OurActor );
			}
			INT Size = 0;
			Ar.ByteOrderSerialize( &Size, sizeof(Size) );
			INT Pos = Ar.Tell();
			if( Size > 0 )
			{
				void* Buffer = GLM::MEM_GetAlloc()->MemAlloc( Size );
				Ar.Serialize( Buffer, Size );
				GLM::IFileReadWrite* File = (GLM::IFileReadWrite*)RetailUnknown90;
				if( File )
					File->FileClose();
				File = GLM::MEM_CreateMemoryFile( NULL, 0 );
				RetailUnknown90 = File;
				File->FileWrite( Buffer, Size );
				File->FileSeek( 0 );
				GLM::MEM_GetAlloc()->MemFree( Buffer );
				Ar.Seek( Pos + Size );
			}
		}
	}
	return Ar.Tell() - Start;
	unguard;
}

/*-----------------------------------------------------------------------------
	The parts of ULegendMeshInstance::GetEntity that are here.
-----------------------------------------------------------------------------*/

//
// What a Golem mesh carries besides its own geometry, from the values of its entity (or of an entity attached
// to it): static meshes ("AttachStaticMesh" 0, 1... with a node, an offset, a rotation in degrees and a scale),
// particle generators ("AttachParticle" 0, 1...) and the materials of its sections ("Material" 0, 1...). Each
// list ends at the first thing that is not found. (Stock 0x103a05e0; the blueprint is not read.)
//
#define LEGEND_PROP(Type,Name,Index,Default) \
	( Props=Ent->EntityGetProps(), Props->PropGet##Type( Props->PropFind( Name, Index ), Default ) )
void LegendCollectAttachments( GLM::RGemBlueprintBase* Blueprint, GLM::REntEntity* Ent, TArray<ULegendMesh::FStaticMeshAttachment>* StaticMeshes, TArray<ULegendMesh::FParticleAttachment>* Particles, TArray<UMaterial*>* Skins )
{
	GLM::IEntProps* Props;
	INT i = 0;
	const char* MeshName = LEGEND_PROP( String, "AttachStaticMesh", 0, NULL );
	const char* NodeName = LEGEND_PROP( String, "AttachStaticMeshNode", 0, NULL );
	while( MeshName && NodeName )
	{
		UObject* StaticMesh = UObject::StaticLoadObject( UStaticMesh::StaticClass(), NULL, appFromAnsi(MeshName), NULL, LOAD_NoWarn, NULL );
		if( StaticMesh && !StaticMesh->IsA(UStaticMesh::StaticClass()) )
			StaticMesh = NULL;
		GLM::REntNode* Node = Ent->EntityGetNodeNamed( NodeName, false );
		GLM::REntNode* ModelNode = Ent->EntityGetNodeNamed( NodeName, true );
		if( !StaticMesh )
			GLog->Logf( NAME_Warning, TEXT("StaticMesh attachment not found: %s"), appFromAnsi(MeshName) );
		if( !Node )
			GLog->Logf( NAME_Warning, TEXT("StaticMesh attachment node not found: %s"), appFromAnsi(NodeName) );
		if( !ModelNode )
			GLog->Logf( NAME_Warning, TEXT("StaticMesh attachment node(default) not found: %s"), appFromAnsi(NodeName) );
		if( !StaticMesh || !Node || !ModelNode )
			break;

		FLOAT OffsetY = LEGEND_PROP( Float, "AttachStaticMeshOffsetY", i, 0.f );
		FLOAT OffsetX = LEGEND_PROP( Float, "AttachStaticMeshOffsetX", i, 0.f );
		FLOAT OffsetZ = LEGEND_PROP( Float, "AttachStaticMeshOffsetZ", i, 0.f );
		INT Yaw   = LEGEND_PROP( Int, "AttachStaticMeshOffsetYaw", i, 0 );
		INT Pitch = LEGEND_PROP( Int, "AttachStaticMeshOffsetPitch", i, 0 );
		INT Roll  = LEGEND_PROP( Int, "AttachStaticMeshOffsetRoll", i, 0 );
		FRotator Rotation( Pitch*65536/360, Yaw*65536/360, Roll*65536/360 );
		FLOAT Scale = LEGEND_PROP( Float, "OriginScale", 0, 1.f );
		Scale = LEGEND_PROP( Float, "AttachStaticMeshScale", i, 1.f ) * Scale;
		INT bUseDelta = LEGEND_PROP( Int, "AttachStaticMeshUseDelta", i, 0 );

		// (Stock 0x103a0400. Both indices are the model's node's.)
		ULegendMesh::FStaticMeshAttachment* Item = new(*StaticMeshes) ULegendMesh::FStaticMeshAttachment;
		INT ModelNodeIndex = ModelNode->NodeGetIndex();
		Item->StaticMesh	= (UStaticMesh*)StaticMesh;
		Item->NodeIndex		= ModelNode->NodeGetIndex();
		Item->DefNodeIndex	= ModelNodeIndex;
		Item->Offset		= FVector( OffsetX, OffsetY, OffsetZ );
		Item->Rotation		= Rotation;
		Item->Scale			= Scale;
		Item->bUseDelta		= bUseDelta;

		i++;
		MeshName = LEGEND_PROP( String, "AttachStaticMesh", i, NULL );
		NodeName = LEGEND_PROP( String, "AttachStaticMeshNode", i, NULL );
	}

	i = 0;
	const char* ParticleRef  = LEGEND_PROP( String, "AttachParticle", 0, NULL );
	const char* ParticleName = LEGEND_PROP( String, "AttachParticleName", 0, NULL );
	NodeName = LEGEND_PROP( String, "AttachParticleNode", 0, NULL );
	while( ParticleRef && ParticleName && NodeName )
	{
		UObject* Template = UObject::StaticLoadObject( AActor::StaticClass(), NULL, appFromAnsi(ParticleRef), NULL, LOAD_NoWarn, NULL );
		if( Template && !Template->IsA(AActor::StaticClass()) )
			Template = NULL;
		FName Name( appFromAnsi(ParticleName), FNAME_Add );
		GLM::REntNode* Node = Ent->EntityGetNodeNamed( NodeName, false );
		if( !Template || !Template->IsA( TEXT("ParticleGenerator") ) )
			GLog->Logf( NAME_Warning, TEXT("Particle attachment not found: %s"), appFromAnsi(ParticleRef) );
		if( !Node )
			GLog->Logf( NAME_Warning, TEXT("Particle attachment node not found: %s"), appFromAnsi(NodeName) );
		if( !Template || !Node )
			break;

		FLOAT OffsetY = LEGEND_PROP( Float, "AttachParticleOffsetY", i, 0.f );
		FLOAT OffsetX = LEGEND_PROP( Float, "AttachParticleOffsetX", i, 0.f );
		FLOAT OffsetZ = LEGEND_PROP( Float, "AttachParticleOffsetZ", i, 0.f );
		INT Yaw   = LEGEND_PROP( Int, "AttachParticleOffsetYaw", i, 0 );
		INT Pitch = LEGEND_PROP( Int, "AttachParticleOffsetPitch", i, 0 );
		INT Roll  = LEGEND_PROP( Int, "AttachParticleOffsetRoll", i, 0 );
		FRotator Rotation( Pitch*65536/360, Yaw*65536/360, Roll*65536/360 );
		INT bTriggerUpdateOnly = LEGEND_PROP( Int, "AttachParticleTriggerUpdateOnly", i, 0 );

		ULegendMesh::FParticleAttachment* Item = &(*Particles)( Particles->Add() );
		Item->NodeIndex				= Node->NodeGetIndex();
		Item->Name					= Name;
		Item->Template				= Template;
		Item->Offset				= FVector( OffsetX, OffsetY, OffsetZ );
		Item->Rotation				= Rotation;
		Item->bTriggerUpdateOnly	= bTriggerUpdateOnly;

		i++;
		ParticleRef  = LEGEND_PROP( String, "AttachParticle", i, NULL );
		ParticleName = LEGEND_PROP( String, "AttachParticleName", i, NULL );
		NodeName     = LEGEND_PROP( String, "AttachParticleNode", i, NULL );
	}

	i = 0;
	for( const char* MaterialName = LEGEND_PROP( String, "Material", 0, NULL ); MaterialName; MaterialName = LEGEND_PROP( String, "Material", i, NULL ) )
	{
		UObject* Material = UObject::StaticLoadObject( UMaterial::StaticClass(), NULL, appFromAnsi(MaterialName), NULL, LOAD_NoWarn, NULL );
		if( !Material || !Material->IsA(UMaterial::StaticClass()) )
		{
			GLog->Logf( NAME_Warning, TEXT("Material not found: %s"), appFromAnsi(MaterialName) );
			break;
		}
		Skins->AddItem( (UMaterial*)Material );
		i++;
	}
}
#undef LEGEND_PROP

//
// Engine's answer to what a ragdoll of an entity tells it (the callback of the "KarmaSetup" property; the events
// seen in the stock code are 0, 2 and 5: started, moved, ended). (Stock 0x1039eea0, 3490 bytes.)
//
static void __cdecl LegendKarmaEvent( INT Event, GLM::IEntKarmaEvent* Info )
{
	// !!NOT PORTED: the stock function takes the actor out of its own physics and collision when the ragdoll
	// starts (event 0), moves it after the ragdoll's root and sets the entity's origin frame from it each step
	// (event 2), and counts the entity's ragdolls in the instance (0x8c: up on 0, down on 5). Until it is
	// written a Golem ragdoll runs in the library but the actor does not follow it.
	RETAIL_NOT_PORTED( TEXT("ULegendMeshInstance Karma callback (stock 0x1039eea0)") );
}

//
// What the entity needs to become a ragdoll: Engine's Karma framework, the level's world, collision space and
// bridge, Engine's memory functions for the SDK, and the callback above. Nothing without Karma or a level.
// (In stock ULegendMeshInstance::GetEntity, 0x103a24ad to 0x103a25b6.)
//
void LegendGiveKarmaProps( ULegendMeshInstance* Instance )
{
	AActor* Actor = Instance->OurActor;
	ULevel* Level = Actor ? Actor->XLevel : NULL;
	if( KGData && KGData->Framework && Level )
	{
		FLegendKarmaSetupProp* Setup = new FLegendKarmaSetupProp;
		Setup->mOwner			= Instance->OurActor;
		Setup->mFramework		= &KGData->Framework;
		Setup->mSpace			= &Level->KSpace;
		Setup->mBridge			= &Level->KBridge;
		Setup->mMemoryApi		= &MeMemoryAPI;
		Setup->mPoolApi			= &MePoolAPI;
		Setup->mCallback		= LegendKarmaEvent;
		Setup->mWorld			= &Level->KWorld;
		Setup->mCallbackOwner	= Instance->OurActor;
		Instance->Entity->EntitySetProperty( "KarmaSetup", Setup, 0 );
		Instance->Entity->EntitySetProperty( "KarmaImpulse", new FLegendKarmaImpulseProp, 0 );
	}
}

//
// The state SerializeState loaded goes to the entity and to each attached entity that animates with it, and the
// memory file is closed. (In stock ULegendMeshInstance::GetEntity, 0x103a28ad on.)
//
void LegendLoadSavedState( ULegendMeshInstance* Instance )
{
	GLM::IFileReadWrite* File = (GLM::IFileReadWrite*)Instance->RetailUnknown90;
	if( File )
	{
		GLM::REntEntity* Ent = Instance->Entity;
		Ent->EntityLoadState( File );
		for( DWORD i=0; i<Ent->EntityGetAttachmentCount(); i++ )
		{
			GLM::REntAttachment* Attachment = Ent->EntityGetAttachmentIndexed( i );
			GLM::REntEntity* Attached = Attachment ? Attachment->AttachmentGetEntity() : NULL;
			if( Attached && (Attachment->AttachmentGetFlags() & 1) )
			{
				File->FileSeek( 0 );
				Attached->EntityLoadState( File );
			}
		}
		File->FileClose();
		Instance->RetailUnknown90 = NULL;
	}
}

#endif

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
