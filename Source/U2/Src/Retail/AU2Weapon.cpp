/*=============================================================================
	AU2Weapon.cpp: the retail Unreal II's weapon base class, rewritten from the
	stock U2.dll (see U2.cpp).

	The weapon's tick places the weapon and its decorative effects (muzzle
	flashes, particle systems) every frame: in the view of a player who looks
	through his own eyes, at the hand node of the owner's Golem mesh otherwise.
	Legend moved it from script to C++ for speed; the script version is still in
	U2Weapon.uc, in a comment, and the functions here follow it where the stock
	code does.
=============================================================================*/

#include "U2.h"
#include "ParticleLegendMesh.h"		// (the Golem mesh: ULegendMesh, ULegendMeshInstance, GLM::REntEntity)

// The index of the node a Golem mesh holds its weapon at, which the stock DLLs read at 0x8c of ULegendMesh
// (AActor::execMeshGetNodeWeapon in Engine.dll reads the same). Our ULegendMesh declares no members yet.
static inline DWORD LegendMeshNodeWeapon( ULegendMesh* LegendMesh )
{
	return *(DWORD*)((BYTE*)LegendMesh + 0x8c);
}

/*-----------------------------------------------------------------------------
	AU2Weapon.
-----------------------------------------------------------------------------*/

//
// Whether the weapon is drawn in its owner's own view.
// (Script: U2PCOwner? && Viewport(U2PCOwner.Player)? && U2PCOwner.ViewingSelf() && !U2PCOwner.ThirdPerson().)
// Decompiled (0x10001050).
//
UBOOL AU2Weapon::IsFirstPerson()
{
	if( U2PCOwner && Owner )
	{
		APlayerController* PC = (APlayerController*)((APawn*)Owner)->Controller;
		if( PC && PC->Player && (PC->ViewTarget==PC || PC->ViewTarget==PC->Pawn) && !PC->bBehindView )
			return 1;
	}
	return 0;
}

//
// Hides the effects that the first person view draws itself (after the weapon, over a cleared depth buffer), and
// gives the effects the weapon's field of view there.
// Decompiled (0x10001180).
//
void AU2Weapon::HideFirstPersonEffects_and_UpdateEffectsFOV()
{
	guard(AU2Weapon::HideFirstPersonEffects_and_UpdateEffectsFOV);

	UBOOL bFirstPerson = IsFirstPerson();

	for( INT i=0; i<DecoEffects.Num(); i++ )
	{
		AActor* Effect = DecoEffects(i).Effect;
		if( Effect )
		{
			Effect->bHidden = bFirstPerson && !Effect->bRequiresWorldZBuffer;

			if( bFirstPerson && !DecoEffects(i).bWorldFOV )
				Effect->ActorFOV = ActorFOV;
			else
				Effect->ActorFOV = 0;
		}
	}

	unguard;
}

//
// Moves the decorative effects to their mounts on the weapon and ticks the particle systems among them.
// Decompiled (0x10001270).
//
void AU2Weapon::MoveDecos( FLOAT DeltaSeconds, UBOOL bFullUpdate )
{
	guard(AU2Weapon::MoveDecos);

	// choose correct mesh for updating attachments.
	if( IsFirstPerson() )
		Mesh = FirstPersonMesh;
	else
		Mesh = ThirdPersonMesh;

	for( INT i=0; i<DecoEffects.Num(); i++ )
	{
		AActor* Effect = DecoEffects(i).Effect;
		if( Effect )
		{
			// update attachment location for all effects except those that are bTriggerUpdateOnly (only update those the first tick after the animation has been played).
			if( DecoEffects(i).bTriggerUpdateOnly )
			{
				if( LastTriggeredAnim==DecoEffects(i).AnimSequence )
				{
					FLOAT OldAnimFrame = AnimFrame;
					AnimFrame = 0.0;
					Effect->MountParentActor = this;
					Effect->physicsMounting();
					Effect->MountParentActor = NULL;
					AnimFrame = OldAnimFrame;
				}
			}
			else if( bFullUpdate )
			{
				Effect->MountParentActor = this;
				Effect->physicsMounting();
				Effect->MountParentActor = NULL;

				// push the effect back if we're too close to anything.
				if( DecoEffects(i).PushBack != 0.f )
				{
					FCheckResult Hit(1.f);
					FVector Dir = Effect->Rotation.Vector();
					FVector End = Effect->Location;
					FVector Start = End - Dir * DecoEffects(i).PushBack;
					GetLevel()->SingleLineCheck( Hit, Owner, End, Start, TRACE_ProjTargets, FVector(0,0,0) );
					if( Hit.Actor )
					{
						Effect->SetLocation( Hit.Location - Dir );
						Effect->MountOldLocation = Effect->Location;
					}
				}
			}

			// Auto-aim for NPCs.
			if( !U2PCOwner && DecoEffects(i).AIAim>0.f )
			{
				APawn* P = Cast<APawn>(Owner);
				if( P )
					Effect->SetRotation( P->GetAimRotation() );
			}

			// Auto-aim for players.
			if( U2PCOwner && DecoEffects(i).AutoAim )
			{
				APawn* P = Cast<APawn>(Owner);
				if( P )
					Effect->SetRotation( P->GetAimRotation() );
			}

			// manually tick particle systems (after their location has been updated so particles get spawned at the correct location).
			AParticleGenerator* P = Cast<AParticleGenerator>(Effect);
			if( P )
				P->ManualTick( DeltaSeconds );
		}
	}

	LastTriggeredAnim = NAME_None;

	unguard;
}

//
// The name of the node at which a Golem mesh (the weapon's own, when none is given) holds its weapon.
// Decompiled (0x10001610).
//
FString AU2Weapon::MeshGetNodeWeapon( UMesh* InMesh )
{
	guard(AU2Weapon::MeshGetNodeWeapon);

	if( !InMesh )
		InMesh = Mesh;

	ULegendMesh* LegendMesh = Cast<ULegendMesh>(InMesh);
	if( LegendMesh )
	{
		ULegendMeshInstance* Inst = (ULegendMeshInstance*)LegendMesh->MeshGetInstance(this);
		if( Inst )
		{
			GLM::REntEntity* Entity = Inst->GetEntity(0);
			if( Entity )
			{
				GLM::REntNode* Node = Entity->EntityGetNode( LegendMeshNodeWeapon(LegendMesh), false );
				if( Node )
					return appFromAnsi( Node->NodeGetName() );
			}
		}
	}
	return TEXT("");

	unguard;
}

//
// Places the weapon: in front of the camera of a player who looks through his own eyes, in the hand of its
// owner's mesh otherwise.
// Decompiled (0x10001830).
//
void AU2Weapon::MoveWeapon()
{
	guard(AU2Weapon::MoveWeapon);

	if( bLockLocation )
		return;

	// Fix ARL: If we don't have an Owner, why do we even exist?
	if( !Cast<APawn>(Owner) )
		return;

	if( IsFirstPerson() )
	{
		APawn* P = Cast<APawn>(Owner);

		FVector NextLocation = P->Location + P->eventCalcDrawOffset(this);
		FRotator NextRotation = P->Controller ? P->Controller->Rotation : P->Rotation;	// (APawn::GetViewRotation)

		APlayerController* PC = Cast<APlayerController>(P->Controller);
		if( PC && PC->LeanOffset != FVector(0,0,0) )
		{
			FVector LeanOffset = PC->LeanOffset;
			FLOAT LeanSize = LeanOffset.Size();
			NextLocation += LeanOffset;
			if( !PlayerViewOffset.IsZero() )
				NextLocation -= (LeanSize * (1.f/32.f) * PlayerViewOffset.Size()) * NextRotation.Vector();
			NextRotation.Pitch -= LeanSize * (1.f/48.f) * 8192.f;
		}

		SetRotation( NextRotation + RotationOffset );

		if( Location != FVector(0,0,0) )
			NextLocation += LocationOffset.TransformVectorBy( GMath.UnitCoords * (Rotation - RotationOffset) );
		SetLocation( NextLocation );
	}
	else
	{
		MountParentActor	= Owner;
		MountParentTag		= Owner->Tag;
		MountParentNode		= MeshGetNodeWeapon( NULL );
		MountOrgLocation	= FVector(0,0,0);
		MountOrgRotation	= FRotator(0,0,0);
		MountOldLocation	= Location;
		MountOldRotation	= Rotation;

		// Fix ARL: Node isn't set yet?  Need to force this or something.
		if( MountParentNode==TEXT("") )
			MountParentNode = TEXT("handpointr02");

		physicsMounting();

		MountParentActor	= NULL;
	}

	unguard;
}

//
// The weapon's tick (the script's Tick, moved to C++).
// Decompiled (0x10001c70).
//
void AU2Weapon::TickSpecial( FLOAT DeltaSeconds )
{
	guard(AU2Weapon::TickSpecial);

	Super::TickSpecial( DeltaSeconds );

	if( !Mesh || bDisableTick )
		return;

	ALevelInfo* Level = GetLevel()->GetLevelInfo();
	check(Level);

	// UnsetFireSkin (copied from the script for performance reasons).
	if( Level->TimeSeconds - FireSkinTime > 0.08f )
	{
		if( FlashSkin )
			MeshSetStaticMeshAttachmentSkinsAll( NULL );
		FireSkinTime = 1000000000.f;
	}

	if( !Owner || !Owner->bStasis )
	{
		HideFirstPersonEffects_and_UpdateEffectsFOV();

		UBOOL bFullUpdate = 0;
		if(	U2PCOwner
		||	(Owner && Owner->DrawType==DT_Mesh && (Level->TimeSeconds - Owner->LastRenderTime) < 0.25f)
		||	(Level->TimeSeconds - LastFullUpdateTime) > 1.f )
		{
			LastFullUpdateTime = Level->TimeSeconds;
			bFullUpdate = 1;
			MoveWeapon();
		}

		MoveDecos( DeltaSeconds, bFullUpdate );
	}

	// Set correct mesh.
	if( IsFirstPerson() )
		Mesh = FirstPersonMesh;
	else
		Mesh = ThirdPersonMesh;

	unguard;
}

IMPLEMENT_CLASS(AU2Weapon);

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
