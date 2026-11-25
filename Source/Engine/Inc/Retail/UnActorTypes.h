/*=============================================================================
	Retail/UnActorTypes.h: types of the retail Unreal II's actor code that the
	class header (Retail/EngineClasses.h) has to know before the classes: the
	stock Engine.dll's exported functions take them.
=============================================================================*/

//
// What limits a pawn's reach tests, saved while a path search runs without the limits
// (APawn::SaveReachabilityConstraints and RestoreReachabilityConstraints; 16 bytes).
//
struct ConstrainedReachabilityT
{
	UBOOL	bCanAdjustJump;
	FLOAT	MaxJumpDownDistance;
	FLOAT	MaxJumpUpDistance;
	FLOAT	MaxJumpDistance;
};
