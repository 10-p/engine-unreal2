/*============================================================================
	Karma Constraint Actor
============================================================================*/

#include "EnginePrivate.h"

IMPLEMENT_CLASS(AKConstraint);
IMPLEMENT_CLASS(AKArt);
IMPLEMENT_CLASS(AKBSJoint);
IMPLEMENT_CLASS(AKHinge);
IMPLEMENT_CLASS(AKConeLimit);
IMPLEMENT_CLASS(AKCarWheelJoint);

#ifdef WITH_KARMA

///////////////// INIT AND TERM //////////////////////////

/*  If this is a constraint actor, find its bodies and craete it. 
    Will only do this if Physics == PHYS_Karma. 
	If attaching something to the world, it must be the second actor which is 'null'. */

/*  If a constraint has physics of PHYS_Karma, it denotes the constraint is active.
    When physics becomes anything else, we should destroy the constraint using this function. */

/*** C++ CONSTRAINT ***/

///////////////// /////////////// //////////////////////////

// Updates steering and applied driving torque.

// Updates controller (if present), and updates position.


///////////////// /////////////// //////////////////////////


// Main constraint 'Tick' function. This syncs any graphics etc. to the constraint itself.
// Note - most stuff like controller is done in prePhysKarma - applied at each simulation step.

/* KConstraint (and below) use KarmaData for MdtConstriantID instead of McdModel */
McdModelID AKConstraint::getKModel()
{
    return NULL;
}

MdtConstraintID AKConstraint::getKConstraint()
{
    return ((MdtConstraintID)(PTRINT)this->KConstraintData);
}

void AKConstraint::KUpdateConstraintParams() {}; // nothing to do for base class

void AKConstraint::PostEditChange()
{
	guard(AKConstraint::PostEditChange);
	// (Stock 0x10350a20: nothing but the parameters.)
    this->KUpdateConstraintParams();
	unguard;
}

// (Stock 0x10350980.)
void AKArt::PostEditChange()
{
	guard(AKArt::PostEditChange);
	Super::PostEditChange();
	eventKArtUpdateParams();
	unguard;
}

// Marks every constraint of the level for an update of its frames. (Stock 0x10353d10; its guard is named
// ULevel::KUpdateConstraintFrames.)
void ULevel::KForceConFrameUpdate()
{
	guard(ULevel::KUpdateConstraintFrames);
	for( INT i=iFirstDynamicActor; i<Actors.Num(); i++ )
	{
		AKConstraint* Con = Cast<AKConstraint>( Actors(i) );
		if( Con && !Con->bDeleteMe )
			Con->bKForceFrameUpdate = 1;
	}
	unguard;
}

// When we move a constraint - we need to update the position/axis held in
// local space (ie. relative to each connected actor)

void AKConstraint::CheckForErrors()
{
	guard(AKConstraint::CheckForErrors);

	Super::CheckForErrors();

	if(!this->KConstraintActor1 && !this->KConstraintActor2)
	{
		GWarn->MapCheck_Add( MCTYPE_ERROR, this, TEXT("KConstraint which does not point to any Actors."));
	}

	if((this->KConstraintActor1 && !this->KConstraintActor1->KParams) || 
		(this->KConstraintActor2 && !this->KConstraintActor2->KParams))
	{
		GWarn->MapCheck_Add( MCTYPE_ERROR, this, TEXT("KConstraint references Actor with no KParams."));
	}

	unguard;
}

#endif // WITH_KARMA

/*** UC CONSTRAINT ***/
void AKConstraint::execKGetConstraintForce( FFrame& Stack, RESULT_DECL )
{
    guard(AKConstraint::execKGetConstraintForce);

    P_GET_VECTOR_REF(Force);
    P_FINISH;
#ifdef WITH_KARMA
    MdtConstraintID constraint = this->getKConstraint();
    if(!constraint)
        return;

    /* Scale by mass _and_ distance */
    MeVector3 mforce;
    MdtConstraintGetForce(constraint, 0, mforce);
    KME2UPosition(Force, mforce);
#else
	Force->X = Force->Y = Force->Z = 0;
#endif
    unguard;
}

void AKConstraint::execKGetConstraintTorque( FFrame& Stack, RESULT_DECL )
{
    guard(AKConstraint::execKGetConstraintTorque);

    P_GET_VECTOR_REF(Torque);
    P_FINISH;
#ifdef WITH_KARMA
    MdtConstraintID constraint = this->getKConstraint();
    if(!constraint)
        return;

    MeVector3 mtorque;
    MdtConstraintGetTorque(constraint, 0, mtorque);
    KME2UPosition(Torque, mtorque);
#else
	Torque->X = Torque->Y = Torque->Z = 0;
#endif
    unguard
}


/* Sync any parameters from the Unreal constraint structure into the Karma structs. */
void AKConstraint::execKUpdateConstraintParams( FFrame& Stack, RESULT_DECL )
{
    guard(AKConstraint::execKGetConstraintTorque);

    P_FINISH;
#ifdef WITH_KARMA
    this->KUpdateConstraintParams();
#endif
	unguard;
}

//////////////////////////////////////////////////////////
////// CONSTRAINT SPECIFIC KUPDATECONSTRAINTPARAMS ///////
//////////////////////////////////////////////////////////

#ifdef WITH_KARMA
/*** CONE LIMIT ***/
void AKConeLimit::KUpdateConstraintParams()
{
	guard(AKConeLimit::execKUpdateParams);

	if(this->bDeleteMe)
		return;

    if(!this->KConstraintData)
        return;

	MdtConeLimitID cl = (MdtConstraintDCastConeLimit(this->getKConstraint()));
	if(!cl)
		return;

    MdtConeLimitSetConeHalfAngle(cl, K_U2Rad * this->KHalfAngle);
    MdtConeLimitSetStiffness(cl, this->KStiffness);
    MdtConeLimitSetDamping(cl, this->KDamping);

	unguard;
}

/*** HINGE ***/
void AKHinge::KUpdateConstraintParams()
{
	guard(AKConeLimit::execKUpdateParams);

    if(!this->KConstraintData)
        return;

	MdtHingeID h = (MdtConstraintDCastHinge(this->getKConstraint()));
	if(!h)
		return;

	MdtLimitID lim = MdtHingeGetLimit(h);
	
	MeReal des = (this->KUseAltDesired == 1) ? this->KAltDesiredAngle : this->KDesiredAngle;

	MdtSingleLimitSetStop(MdtLimitGetLowerLimit(lim), K_U2Rad * des);
	MdtSingleLimitSetStiffness(MdtLimitGetLowerLimit(lim), this->KStiffness);
	MdtSingleLimitSetDamping(MdtLimitGetLowerLimit(lim), this->KDamping);
	
	MdtSingleLimitSetStop(MdtLimitGetUpperLimit(lim), K_U2Rad * des);
	MdtSingleLimitSetStiffness(MdtLimitGetUpperLimit(lim), this->KStiffness);
	MdtSingleLimitSetDamping(MdtLimitGetUpperLimit(lim), this->KDamping);

    if(this->KHingeType == HT_Normal)
    {
        MdtLimitActivateLimits(lim, 0);
    }
    else if(this->KHingeType == HT_Springy)
    {
		MdtLimitActivateLimits(lim, 1);
    }
    else if(this->KHingeType == HT_Motor)
    {
        MdtLimitActivateLimits(lim, 0);
        MdtLimitSetLimitedForceMotor(lim, K_U2Rad * KDesiredAngVel, KMaxTorque);
    }
    else if(this->KHingeType == HT_Controlled)
    {
        MdtLimitActivateLimits(lim, 0);

		/* See the AActor::physKarma (in KPhysic.cpp) for where controller is updated each frame. */
    }

	unguard;
}

/*** CAR WHEEL ***/
void AKCarWheelJoint::KUpdateConstraintParams()
{
	guard(AKConeLimit::execKUpdateParams);

	if(!this->KConstraintData)
        return;

    MdtCarWheelID cw = (MdtConstraintDCastCarWheel(this->getKConstraint()));
    if(!cw)
        return;

    /* Update steering controller */
    if(this->bKSteeringLocked)
        MdtCarWheelSetSteeringLock(cw, 1);
    else
        MdtCarWheelSetSteeringLock(cw, 0);
    
    /* Set suspension parameters from script structures. */
    MdtCarWheelSetSuspension(cw, this->KSuspStiffness, this->KSuspDamping, 0, 
        this->KSuspLowLimit, this->KSuspHighLimit, this->KSuspRef);

	unguard;
}

#endif

// Draws the selected constraint in the editor: a line to each of the two actors it joins. (Stock 0x104030f0;
// later engines draw the line to the named bone of a skeletal mesh.)
void AKConstraint::RenderEditorSelected(FLevelSceneNode* SceneNode,FRenderInterface* RI, FDynamicActor* FDA)
{
	guard(AKConstraint::RenderEditorSelected);

	if( SceneNode->Viewport->Actor->ShowFlags&SHOW_EventLines )
	{
		UEngine* Engine = SceneNode->Viewport->GetOuterUClient()->Engine;
		FLineBatcher LineBatcher(RI);
		if(KConstraintActor1)
			LineBatcher.DrawLine( Location, KConstraintActor1->Location, Engine->C_ConstraintLine );
		if(KConstraintActor2)
			LineBatcher.DrawLine( Location, KConstraintActor2->Location, Engine->C_ConstraintLine );
	}

	AActor::RenderEditorSelected(SceneNode, RI, FDA);

	unguard;
}
