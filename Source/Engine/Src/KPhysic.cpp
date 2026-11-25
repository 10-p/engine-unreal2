/*============================================================================
	Karma Integration
    
    - PHYS_Karma & PHYS_KarmaRagDoll funcs
	- Other C++ Karma-related member functions.
============================================================================*/
#include "EnginePrivate.h"

#ifdef WITH_KARMA

#endif



/*****************************************************/

// Create a default KarmaParams for a newly created AKActor (as long as its not a constraint)
void AKActor::Spawned()
{
	guard(AKActor::Spawned);
	// (Stock 0x10353c60: no test for constraints.)
    if( KParams == NULL )
		KParams = ConstructObject<UKarmaParams>( UKarmaParams::StaticClass(), this->GetOuter() );
	unguard;
}

/*****************************************************/


#ifdef WITH_KARMA

// Returns actors model (or NULL if it has none, or is a constraint.
McdModelID AActor::getKModel()	// (not const in the retail table; stock 0x10352410)
{
    if(!this->KParams)
        return 0;

    return ((McdModelID)(PTRINT)this->KParams->KarmaData);
}

// Ensure this actor is awake (ie being simulated).





	

// Update any MdtBody's mass properties using the UnrealScript version.
// Need to call this after changing mass, damping, inertia tensor, com-position, KScale(3D), stay-upright etc.
void UKarmaParams::PostEditChange()
{
	guard(UKarmaParams::PostEditChange);

	// (The retail game's, stock 0x10353de0: build 829's form, one scale, no stay-upright stiffness or damping.)
	McdModelID model = (McdModelID)(PTRINT)this->KarmaData;
	if(!model)
		return;

	MdtBodyID body = McdModelGetBody(model);
	if(!body)
		return;

	MeMatrix3 I;
	MeVector3 com;

	UKarmaParamsRBFull* fullParams = Cast<UKarmaParamsRBFull>(this);
	if(!fullParams)
	{
		// Mass properties came with the body: take them back out of it, for a mass and scale of one.
		MdtBodyGetInertiaTensor(body, I);
		MeMatrix3Scale(I, 1.f / (MdtBodyGetMass(body) * KScale * KScale));
		MeMatrix4 comTM;
		MdtBodyGetCenterOfMassRelativeTransform(body, comTM);
		com[0] = comTM[3][0] / KScale;
		com[1] = comTM[3][1] / KScale;
		com[2] = comTM[3][2] / KScale;
	}
	else
	{
		// A 'full' Karma Params: inertia tensor and com-offset from the script.
		I[0][0] =			fullParams->KInertiaTensor[0];
		I[0][1] = I[1][0] = fullParams->KInertiaTensor[1];
		I[0][2] = I[2][0] = fullParams->KInertiaTensor[2];
		I[1][1] =			fullParams->KInertiaTensor[3];
		I[1][2] = I[2][1] = fullParams->KInertiaTensor[4];
		I[2][2] =			fullParams->KInertiaTensor[5];
		com[0] = fullParams->KCOMOffset.X;
		com[1] = fullParams->KCOMOffset.Y;
		com[2] = fullParams->KCOMOffset.Z;
	}

	// Centre-of-mass position. Can only do this if there are no constraints.
	if(!MeDictFirst(&body->constraintDict))
	{
		MeMatrix4 comTM;
		MeMatrix4TMMakeIdentity(comTM);
		comTM[3][0] = com[0] * KScale;
		comTM[3][1] = com[1] * KScale;
		comTM[3][2] = com[2] * KScale;
		MdtBodySetCenterOfMassRelativeTransform(body, comTM);
	}

	MeMatrix3Scale(I, KMass * KScale * KScale);
	MdtBodySetInertiaTensor(body, I);
	MdtBodySetMass(body, this->KMass);

    // Damping
    MdtBodySetAngularVelocityDamping(body, this->KAngularDamping);
    MdtBodySetLinearVelocityDamping(body, this->KLinearDamping);

	// Stay upright stuff: an Angular3 constraint keeps this thing upright.
	if(this->KStayUpright)
	{
		MdtAngular3ID ang3 = (MdtAngular3ID)(PTRINT)this->KAng3;

		if(!ang3) // need to create it
		{
			ang3 = MdtAngular3Create(MdtBodyGetWorld(body));
			MdtAngular3SetBodies(ang3, body, 0);
			
			MdtConstraintID mdtCon = MdtAngular3QuaConstraint(ang3);

			MdtConstraintBodySetAxesRel(mdtCon, 0, 
				0, 0, 1, 
				1, 0, 0);
			
			MdtConstraintBodySetAxesRel(mdtCon, 1, 
				0, 0, 1, 
				1, 0, 0);

			MdtAngular3Enable(ang3);

			this->KAng3 = (PTRINT)ang3;
		}

		if(MdtAngular3RotationIsEnabled(ang3) && !this->KAllowRotate)
			MdtAngular3EnableRotation(ang3, 0);
		else if(!MdtAngular3RotationIsEnabled(ang3) && this->KAllowRotate)
			MdtAngular3EnableRotation(ang3, 1);
	}
	else
	{
		// need to destroy it
		if(this->KAng3)
		{		
			MdtAngular3ID ang3 = (MdtAngular3ID)(PTRINT)this->KAng3;

			MdtAngular3Disable(ang3);
			MdtAngular3Destroy(ang3);
			this->KAng3 = 0;
		}
	}

    unguard;
}

/////////////////////////// PRE/POST STEP ///////////////////////////////////

// This is called just before this actor is simulated. 
// You CAN change damping and add forces.
// You CANNOT create or destroy anything.

// Called just after the actor has finished being simulated.



// THe Karma collision detection/contact generation/simulation for this frame should have been called already by 
// this point. This function moves the graphics to where the physics are, and applys user forces etc.
// It also updates the position of constraints, and updates any controlling code.
void AActor::physKarma(FLOAT deltaTime)
{
    guard(AActor::physKarma);
	// (Stock 0x10352420.)
	debugf( TEXT("(Karma:) AActor::physKarma: This physics type is obsolete in U2 829.") );
    unguard;
}


//////////// AKVEHICLE C++ ////////////////






#endif // WITH_KARMA

// Handy function for plotting script variables onto screen graph.
