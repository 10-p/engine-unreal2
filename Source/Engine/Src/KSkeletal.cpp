/*============================================================================
	Karma Farfield
    
    - Code for generating/handling pairs of McdModels as startand stop 
	  overlapping.
============================================================================*/

#include "EnginePrivate.h"

#ifdef WITH_KARMA

#define ME_ASSERT_INERTIASCALE ((MeReal)1)

#define PROFILE_INITSKEL (0)



/////////////////////////////////// ASSET INSTANCE ////////////////////////////////////////////////


/**
 * Create an Karma instance of a MeFAsset database structure.
 * The relevant contents of the MeFAsset structure will be
 * converted into McdGeometry, McdModels, MdtBody's and MdtConstraints.
 * 
 * If @param owner is true, these Karma objects will be destroyed
 * (@see MeAssetInstanceDestroy). If @param owner is false, the
 * user is responsible for destroying them.
 *
 * A transform can be passed in to position the whole asset in
 * world space.
 */

// // //


///////////////////////////////////////////////////////////////////////////////////


/*  Take this skeletal mesh instance, try and find a Karma asset for it. Each bone needs a 
    model and a joint (except for root) for each bone. We create our own AssetParts, 
    because we need to set each model the current bone position, but use the existing 
    AssetJoints as they are specified in local coords. Model-bone and joint-bone association 
    is done on name (SkeletalMeshName.BoneName) expected in the AssetDB. A subset of the entire 
    heirarchy may be created as physics, but it must be complete (ie no gaps on route to root),
    and joints can only be created to the model of the parent bone. Also, joints are assumed
    to have child as body1 and parent as body2.
*/

/* Remove all dynamics and collision from this skeleton. */

// Take a skeleton, and apply an overall velocity to it.


// Take the ragdoll actor, and update its list of potentially-colliding triangles.

/////////////////////////// PRE/POST STEP SKELETAL ///////////////////////////////////

// - Apply gravity and buoyancy forces to each bone
// - Set damping for each bone

// - Move actor to correspond with physics root
// - Set each graphics bones relative location/rotation
// - Cap velocity

///////////////////// PHYSKARMARAGDOLL ////////////////////////


// - Joint-error safety code
// - 'VelDropBelow' event
// - Convulsions
// - Bone lifters



// As with AActor::physKarma, this assumes Karma has been updated, and will synchronise the position of
// skeletal bones to correspond with the simulation.
void AActor::physKarmaRagDoll(FLOAT deltaTime)
{
    guard(AActor::physKarma);	// (the stock function carries physKarma's guard name)
	// (Stock 0x103524b0.)
	debugf( TEXT("(Karma:) AActor::physKarmaRagDoll: This physics type is obsolete in U2 829.") );
    unguard;
}

#endif
