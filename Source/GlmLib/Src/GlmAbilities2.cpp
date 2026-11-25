/*=============================================================================
	GlmAbilities2.cpp: the classes of part 6b's abilities (stock
	0x101754e0-0x10176970, 0x1017acc0-0x1017ad60: their registrations,
	parameter definitions and GetClass), and the AbilityInit/Exit of the
	bone and node abilities that lie in 6b's range. AApplyBoneFrames is in
	GlmBoneFrames.cpp, the point abilities in GlmPointAbilities.cpp, the look
	abilities in GlmNodeLook.cpp.
=============================================================================*/

#include "GlmAbilities2Private.h"

namespace GLM
{

/*-----------------------------------------------------------------------------
	Registrations: every class's StaticGetClass (the class made at the first
	call, with the ability's StaticNew, then its StaticClassInit) and GetClass
	(the 5-byte jump to it) are the same code.
-----------------------------------------------------------------------------*/

#define ABIL2_REGISTRATION(Cls, StaticGetClassAddress) \
	AClass* Cls::StaticGetClass() \
	{ \
		if( !sClass ) \
		{ \
			sClass = AClass::StaticNew(); \
			sClass->ClassInit( #Cls, AAbility::StaticGetClass(), 0, (RObject* (*)())StaticNew ); \
			sClass->AddInterface( AAbility::StaticGetClass(), 0 ); \
			StaticClassInit(); \
		} \
		return sClass; \
	} \
	GLM_HOOK( StaticGetClassAddress, Cls::StaticGetClass ) \
	RClass* Cls::GetClass() { return StaticGetClass(); }
#define ABIL2_GETCLASS_HOOK(Cls, GetClassAddress) \
	GLM_HOOK_SYM( GetClassAddress, "?GetClass@" #Cls "@GLM@@UAEPAVRClass@2@XZ" )

// (Stock StaticGetClass, GetClass.)
ABIL2_REGISTRATION( ANodeActivate, 0x10176600 )			ABIL2_GETCLASS_HOOK( ANodeActivate, 0x1017acc0 )
ABIL2_REGISTRATION( ABoneRotator, 0x10176650 )			ABIL2_GETCLASS_HOOK( ABoneRotator, 0x1017acd0 )
ABIL2_REGISTRATION( ABoneRotator2, 0x101766a0 )			ABIL2_GETCLASS_HOOK( ABoneRotator2, 0x1017ace0 )
ABIL2_REGISTRATION( ABoneTranslator, 0x101766f0 )		ABIL2_GETCLASS_HOOK( ABoneTranslator, 0x1017acf0 )
ABIL2_REGISTRATION( ABoneOscillatorTest, 0x10176740 )	ABIL2_GETCLASS_HOOK( ABoneOscillatorTest, 0x1017ad00 )
ABIL2_REGISTRATION( ABoneNoiseTest, 0x10176790 )		ABIL2_GETCLASS_HOOK( ABoneNoiseTest, 0x1017ad10 )
ABIL2_REGISTRATION( ANodeScale, 0x101767e0 )			ABIL2_GETCLASS_HOOK( ANodeScale, 0x1017ad20 )
ABIL2_REGISTRATION( ANodeGravity, 0x10176830 )			// (GetClass 0x1017ad30: not reached, not hooked)
ABIL2_REGISTRATION( ANodeReach, 0x10176880 )			ABIL2_GETCLASS_HOOK( ANodeReach, 0x1017ad40 )
ABIL2_REGISTRATION( ANodeLook, 0x101768d0 )				ABIL2_GETCLASS_HOOK( ANodeLook, 0x1017ad50 )
ABIL2_REGISTRATION( ANodeLook2, 0x10176920 )			ABIL2_GETCLASS_HOOK( ANodeLook2, 0x1017ad60 )
ABIL2_REGISTRATION( APointGravity, 0x1017da20 )			ABIL2_GETCLASS_HOOK( APointGravity, 0x1017dbb0 )
ABIL2_REGISTRATION( APointShockwave, 0x1017da70 )		ABIL2_GETCLASS_HOOK( APointShockwave, 0x1017dbc0 )
ABIL2_REGISTRATION( APointRippler, 0x1017dac0 )			ABIL2_GETCLASS_HOOK( APointRippler, 0x1017dbd0 )
ABIL2_REGISTRATION( APointFlattener, 0x1017db10 )		ABIL2_GETCLASS_HOOK( APointFlattener, 0x1017dbe0 )
ABIL2_REGISTRATION( APointPlumper, 0x1017db60 )			ABIL2_GETCLASS_HOOK( APointPlumper, 0x1017dbf0 )

/*-----------------------------------------------------------------------------
	Parameter definitions (StaticClassInit).
-----------------------------------------------------------------------------*/

// The names, the category, the description (the stock's first lines of every StaticClassInit).
static AClass* Abil2ClassBegin( AClass* Class, AClass* (*GetClass)(), const char* Name, const char* ShortName, const char* Category, const char* Description )
{
	Class->mNames[0] = Name;
	Class->mNames[1] = ShortName;
	GetClass()->AbilityClassSetCategoryName( Category );
	GetClass()->mDescription = Description;
	return Class;
}

// (Stock 0x101754e0.)
void ANodeActivate::StaticClassInit()
{
	Abil2ClassBegin( StaticGetClass(), StaticGetClass, "NodeActivate", "Node Filter", "Node Abilities",
		"Excludes/Includes nodes and/or node subtrees to determine which nodes\nare currently active.  Other node-affecting abilities can look at which\nnodes are active or inactive during evaluation.  All nodes are made active\nat the start of each frame, so any deactivations will cease when this\nability terminates.  If more than one of these abilities is chained together,\nthe inclusions of the later abilities may override the exclusions of the\nprevious ones." );
	StaticGetClass()->AbilityClassAddParamString( "NodeNames", 0, "Changes the active/inactive status of the given nodes.\nThe status change is indicated by '-' and '+' characters,\nor a number between 0 and 100 followed by '%%' characters,\nprefixed to the front of a node name itself:\n\n\t-NodeName\tExclude the node by itself\n\t--NodeName\tExclude the node and all its children\n\t+NodeName\tInclude the node by itself\n\t++NodeName\tInclude the node and all its children\n\t###%%NodeName\tPartially exclude the node by itself\n\t###%%%%NodeName\tPartially exclude the node and all its children\n\t\t### is percentage where 0 is full exclusion, 100 is full inclusion\nBecause the exclusions/inclusions are performed in series,\nthe order the nodes are indicated does matter.  Node names\nwithout prefixed '-' or '+' characters, or a number and '%%'\ncombination, are ignored." );
}
GLM_HOOK( 0x101754e0, ANodeActivate::StaticClassInit )

// (Stock 0x10175550.)
void ABoneRotator::StaticClassInit()
{
	Abil2ClassBegin( StaticGetClass(), StaticGetClass, "BoneRotator", "Node Rotator", "Node Abilities",
		"Rotates a node (and its children) over time, with the rotation rate\nitself being adjustable over time.\n\nDurations are number of frames it takes to rotate the roll/pitch/yaw\nangle by a full 360 degrees (lower number means faster rotation rate).\nPositive values rotate the angle counterclockwise using Duration.\nNegative values rotate the angle clockwise using -Duration.\nZero values indicate axes that should not be rotated." );
	StaticGetClass()->AbilityClassAddParamString( "NodeName", 1, "Name of the node that should be rotated" );
	AClass::IParam* Param = StaticGetClass()->AbilityClassAddParamFloat( "RotationOffset", 3, "Rotation offset roll/pitch/yaw angles in degrees, added to the rate-computed angle" );
	Abil2SetFloats( Param, 0.f, 0.f, 0.f );
	Param->ParamSetChoices2( 3, "Roll", "Pitch", "Yaw" );
	Param = StaticGetClass()->AbilityClassAddParamFloat( "DurationStart", 3, "Starting roll/pitch/yaw rotation duration" );
	Abil2SetFloats( Param, 0.f, 0.f, 0.f );
	Param->ParamSetChoices2( 3, "Roll", "Pitch", "Yaw" );
	Param = StaticGetClass()->AbilityClassAddParamFloat( "DurationEnd", 3, "Ending roll/pitch/yaw rotation duration" );
	Abil2SetFloats( Param, 0.f, 0.f, 0.f );
	Param->ParamSetChoices2( 3, "Roll", "Pitch", "Yaw" );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "FrameCount", 1, "Number of frames between start and end; zero means use DurationEnd instantly" ), 0.f );
	Abil2SetInt( StaticGetClass()->AbilityClassAddParamBoolean( "BlendRotationOffset", 1, "Whether or not to factor in the process blending value in the initial rotation offset.\nFor backward compatibility, the default is false (do not use blending)." ), 0 );
}
GLM_HOOK( 0x10175550, ABoneRotator::StaticClassInit )

// (Stock 0x10175760.)
void ABoneRotator2::StaticClassInit()
{
	Abil2ClassBegin( StaticGetClass(), StaticGetClass, "BoneRotator2", "Node Rotator 2", "Node Abilities",
		"Rotates a node (and its children) over time, based on a starting angle\nand ending angle.  The rate itself can be adjusted by specifying the starting\nand ending rates, which affect the slope of the interpolation curve over time.\n\nThis ability is only useful for gradual rotations that require a specific starting\nand ending angle, with no wraparound.  For performing rotations that should wrap and/or\ndon't have specific ending angles, a different Ability should be used." );
	StaticGetClass()->AbilityClassAddParamString( "NodeName", 1, "Name of the node that should be rotated" );
	AClass::IParam* Param = StaticGetClass()->AbilityClassAddParamFloat( "StartRotation", 3, "Start rotation roll/pitch/yaw angles in degrees" );
	Abil2SetFloats( Param, 0.f, 0.f, 0.f );
	Param->ParamSetChoices2( 3, "Roll", "Pitch", "Yaw" );
	Param = StaticGetClass()->AbilityClassAddParamFloat( "EndRotation", 3, "End rotation roll/pitch/yaw angles in degrees" );
	Abil2SetFloats( Param, 0.f, 0.f, 0.f );
	Param->ParamSetChoices2( 3, "Roll", "Pitch", "Yaw" );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "StartRate", 1, "Slope of rotation rate curve at start" ), 1.f );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "EndRate", 1, "Slope of rotation rate curve at end" ), 1.f );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "FrameCount", 1, "Number of frames between start and end; zero jumps to end immediately" ), 0.f );
}
GLM_HOOK( 0x10175760, ABoneRotator2::StaticClassInit )

// (Stock 0x10175930.)
void ABoneTranslator::StaticClassInit()
{
	Abil2ClassBegin( StaticGetClass(), StaticGetClass, "BoneTranslator", "Node Translator", "Node Abilities",
		"Translates a node (and its children) over time, based on a starting position\nand ending position.  The rate itself can be adjusted by specifying the starting\nand ending rates, which affect the slope of the interpolation curve over time." );
	StaticGetClass()->AbilityClassAddParamString( "NodeName", 1, "Name of the node that should be translated" );
	AClass::IParam* Param = StaticGetClass()->AbilityClassAddParamFloat( "StartPosition", 3, "Starting XYZ point position" );
	Abil2SetFloats( Param, 0.f, 0.f, 0.f );
	Param->ParamSetChoices2( 3, "X", "Y", "Z" );
	Param = StaticGetClass()->AbilityClassAddParamFloat( "EndPosition", 3, "Ending XYZ point position" );
	Abil2SetFloats( Param, 0.f, 0.f, 0.f );
	Param->ParamSetChoices2( 3, "X", "Y", "Z" );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "StartRate", 1, "Slope of translation rate curve at start" ), 1.f );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "EndRate", 1, "Slope of translation rate curve at end" ), 1.f );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "FrameCount", 1, "Number of frames between start and end; zero jumps to end immediately" ), 0.f );
	Abil2SetInt( StaticGetClass()->AbilityClassAddParamBoolean( "IsRelative", 1, "True if position is relative to parent node, false if position is in world space" ), 0 );
}
GLM_HOOK( 0x10175930, ABoneTranslator::StaticClassInit )

// (Stock 0x10175b30.)
void ABoneOscillatorTest::StaticClassInit()
{
	Abil2ClassBegin( StaticGetClass(), StaticGetClass, "BoneOscillatorTest", "Node Oscillator", "Node Abilities",
		"Oscillates a node's rotation over time, using a sine wave pattern\nwith roll/pitch/yaw angles." );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "RepeatFrameCount", 1, "Number of frames it takes for the oscillation to repeat" ), 100.f );
	Abil2SetFloats( StaticGetClass()->AbilityClassAddParamFloat( "AngleDegreeLimits", 3, "Maximum angle to oscillate roll/pitch/yaw by, in degrees" ), 0.f, 5.f, 5.f );
	Abil2SetFloats( StaticGetClass()->AbilityClassAddParamFloat( "AngleRateMultipliers", 3, "Amount to multiply the rate of roll/pitch/yaw oscillation by" ), 1.f, 1.f, 1.f );
	StaticGetClass()->AbilityClassAddParamString( "EndNode", 1, "Name of end node of oscillator chain" );
	StaticGetClass()->AbilityClassAddParamString( "RootNode", 1, "Name of root node beyond which to stop oscillating; uses hierarchy root if empty" );
	Abil2SetInt( StaticGetClass()->AbilityClassAddParamBoolean( "UseProcessBlend", 1, "Whether or not to factor in the process blending value.\nFor backward compatibility, the default is false (do not use blending)." ), 0 );
}
GLM_HOOK( 0x10175b30, ABoneOscillatorTest::StaticClassInit )

// (Stock 0x10175cc0.)
void ABoneNoiseTest::StaticClassInit()
{
	Abil2ClassBegin( StaticGetClass(), StaticGetClass, "BoneNoiseTest", "Node Noise", "Node Abilities",
		"Experimental ability for performing function-composition-based rotation noise.\nUses current Node Filter state to determine which nodes to apply noise to.\n" );
	Abil2SetFloats( StaticGetClass()->AbilityClassAddParamFloat( "AngleDegreeLimits", 3, "Maximum angle to manipulate roll/pitch/yaw by, in degrees" ), 0.f, 5.f, 5.f );
	Abil2SetFloats( StaticGetClass()->AbilityClassAddParamFloat( "AngleRateMultipliers", 3, "Amount to multiply the rate of roll/pitch/yaw manipulation by" ), 1.f, 1.f, 1.f );
}
GLM_HOOK( 0x10175cc0, ABoneNoiseTest::StaticClassInit )

// (Stock 0x10175dd0.)
void ANodeScale::StaticClassInit()
{
	Abil2ClassBegin( StaticGetClass(), StaticGetClass, "NodeScale", "Node Scaler", "Node Abilities",
		"Scales a set of nodes (and their children) over time, between two scale factors" );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "ScaleStart", 1, "Starting scale factor" ), 1.f );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "ScaleEnd", 1, "Ending scale factor" ), 1.f );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "FrameCount", 1, "Number of frames between start and end; zero means use ScaleEnd instantly" ), 0.f );
	StaticGetClass()->AbilityClassAddParamString( "NodeNames", 0, "Names of nodes to scale" );
	Abil2SetInt( StaticGetClass()->AbilityClassAddParamBoolean( "UseProcessBlend", 1, "Whether or not to factor in the process blending value.\nFor backward compatibility, the default is false (do not use blending)." ), 0 );
}
GLM_HOOK( 0x10175dd0, ANodeScale::StaticClassInit )

// (Stock 0x10175ef0.)
void ANodeGravity::StaticClassInit()
{
	Abil2ClassBegin( StaticGetClass(), StaticGetClass, "NodeGravity", "Node Gravity Well", "Node Abilities",
		"Experimental ability for performing a gravity effect on the\nentity's nodes.  Not very effective, and made largely obsolete\nwith the addition of the (more useful) Point Gravity Well ability." );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "Radius", 1, "Unit radius of effect" ), 100.f );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "Strength", 1, "Effect strength" ), 10.f );
	StaticGetClass()->AbilityClassAddParamString( "GravityNode", 1, "Name of node acting as the center of gravity" );
}
GLM_HOOK( 0x10175ef0, ANodeGravity::StaticClassInit )

// (Stock 0x10175fb0.)
void ANodeReach::StaticClassInit()
{
	Abil2ClassBegin( StaticGetClass(), StaticGetClass, "NodeReach", "Node IK Reach", "Node Abilities",
		"Performs a very simplistic Cyclic Coordinate Descent based\nInverse Kinematics (IK) operation on a node chain, attempting to\nget the end node to reach the given target node.  Not recommended\nfor use unless the desired alterations are relatively minor." );
	StaticGetClass()->AbilityClassAddParamString( "TargetNode", 1, "Name of target node to reach for" );
	StaticGetClass()->AbilityClassAddParamString( "EndNode", 1, "Name of end effector node that should reach towards the target" );
	StaticGetClass()->AbilityClassAddParamString( "RootNode", 1, "Name of root node beyond which to stop reaching; uses hierarchy root if empty" );
	Abil2SetInt( StaticGetClass()->AbilityClassAddParamInteger( "Iterations", 1, "Number of iterations to repeat the reach process at each evaluation" ), 1 );
}
GLM_HOOK( 0x10175fb0, ANodeReach::StaticClassInit )

// (Stock 0x10176070.)
void ANodeLook::StaticClassInit()
{
	Abil2ClassBegin( StaticGetClass(), StaticGetClass, "NodeLook", "Node Look At", "Node Abilities",
		"Performs a \"look at\" operation on the given node, orienting it\ntowards the target node over time.  This ability has been superceded\nby the new and improved \"Node Look At 2\" ability, which should be\nused instead for new assets requiring \"look at\" functionality." );
	StaticGetClass()->AbilityClassAddParamString( "TargetNode", 1, "Name of target node to look at" );
	StaticGetClass()->AbilityClassAddParamString( "LookNode", 1, "Name of node that should look at the target" );
	AClass::IParam* Param = StaticGetClass()->AbilityClassAddParamFloat( "RotScale", 3, "Roll/Pitch/Yaw scale factors to adjust rotation amount" );
	Abil2SetFloats( Param, 1.f, 1.f, 1.f );
	Param->ParamSetChoices2( 3, "Roll", "Pitch", "Yaw" );
	Param = StaticGetClass()->AbilityClassAddParamFloat( "RotSpeed", 3, "Roll/Pitch/Yaw speed factors to adjust rate of rotation over time" );
	Abil2SetFloats( Param, 1.f, 1.f, 1.f );
	Param->ParamSetChoices2( 3, "Roll", "Pitch", "Yaw" );
	Param = StaticGetClass()->AbilityClassAddParamFloat( "RotClamp", 3, "Roll/Pitch/Yaw +/- angle limits in degrees" );
	Abil2SetFloats( Param, 180.f, 180.f, 180.f );
	Param->ParamSetChoices2( 3, "Roll", "Pitch", "Yaw" );
	Abil2SetInt( StaticGetClass()->AbilityClassAddParamBoolean( "IsRelative", 1, "Whether or not the adjustment should be relative to current orientation" ), 0 );
	Abil2SetInt( StaticGetClass()->AbilityClassAddParamBoolean( "AffectChildren", 1, "Whether or not the adjustment should take the node's children along with it" ), 1 );
	Abil2SetInt( StaticGetClass()->AbilityClassAddParamBoolean( "LocalOrigin", 1, "Use the local node origin for the base of rotation rather than the entity origin itself" ), 1 );
	Abil2SetInt( StaticGetClass()->AbilityClassAddParamBoolean( "UseDefault", 1, "Whether or not the adjustment should be based on the default bone pose or not,\n\tused only when IsRelative is true" ), 0 );
	Abil2SetInt( StaticGetClass()->AbilityClassAddParamBoolean( "UseProcessBlend", 1, "Whether or not to factor in the process blending value.\nFor backward compatibility, the default is false (do not use blending)." ), 0 );
}
GLM_HOOK( 0x10176070, ANodeLook::StaticClassInit )

// (Stock 0x10176330.)
void ANodeLook2::StaticClassInit()
{
	Abil2ClassBegin( StaticGetClass(), StaticGetClass, "NodeLook2", "Node Look At 2", "Node Abilities",
		"Performs a \"look at\" operation on the given node, orienting it towards\nthe target node over time. \"Node Look At 2\" has similar parameters as the\nfirst \"Node Look At\" ability, but with an improved underlying implementation\nto make the clamping and interpolation behavior more robust.  Since the\ndetails of these changes make the results slightly different, the decision\nwas made to add the improvements in the form of this new ability, rather than\nmodify the original Node Look At behavior in a way that was potentially not\nbackwards-compatible.  So existing assets can continue to use the old ability\nwithout worry, while new assets can (and should) use this new & improved ability\nwhen applicable." );
	StaticGetClass()->AbilityClassAddParamString( "TargetNode", 1, "Name of target node to look at" );
	StaticGetClass()->AbilityClassAddParamString( "LookNode", 1, "Name of node that should look at the target" );
	AClass::IParam* Param = StaticGetClass()->AbilityClassAddParamFloat( "RotScale", 2, "Pitch/Yaw scale factors to adjust rotation amount" );
	Param->ParamGetValue( 0, true )->ValueSetFloat( 1.f );
	Param->ParamGetValue( 1, true )->ValueSetFloat( 1.f );
	Param->ParamSetChoices2( 2, "Pitch", "Yaw" );
	Param = StaticGetClass()->AbilityClassAddParamFloat( "RotSpeed", 2, "Pitch/Yaw speed factors to adjust rate of rotation over time" );
	Param->ParamGetValue( 0, true )->ValueSetFloat( 1.f );
	Param->ParamGetValue( 1, true )->ValueSetFloat( 1.f );
	Param->ParamSetChoices2( 2, "Pitch", "Yaw" );
	Param = StaticGetClass()->AbilityClassAddParamFloat( "RotClamp", 2, "Pitch/Yaw +/- angle limits in degrees" );
	Param->ParamGetValue( 0, true )->ValueSetFloat( 180.f );
	Param->ParamGetValue( 1, true )->ValueSetFloat( 180.f );
	Param->ParamSetChoices2( 2, "Pitch", "Yaw" );
	Abil2SetInt( StaticGetClass()->AbilityClassAddParamBoolean( "IsRelative", 1, "Whether or not the adjustment should be relative to current orientation" ), 0 );
	Abil2SetInt( StaticGetClass()->AbilityClassAddParamBoolean( "AffectChildren", 1, "Whether or not the adjustment should take the node's children along with it" ), 1 );
	Abil2SetInt( StaticGetClass()->AbilityClassAddParamBoolean( "LocalOrigin", 1, "Use the local node origin for the base of rotation rather than the entity origin itself" ), 1 );
	Abil2SetInt( StaticGetClass()->AbilityClassAddParamBoolean( "UseDefault", 1, "Whether or not the adjustment should be based on the default bone pose or not" ), 0 );
	Abil2SetInt( StaticGetClass()->AbilityClassAddParamBoolean( "UseProcessBlend", 1, "Whether or not to factor in the process blending value" ), 0 );
	StaticGetClass()->AbilityClassAddParamString( "ClampBaseNode", 1, "Name of node used to determine base angles for clamping, if any" );
}
GLM_HOOK( 0x10176330, ANodeLook2::StaticClassInit )

// (Stock 0x1017d4c0.)
void APointGravity::StaticClassInit()
{
	Abil2ClassBegin( StaticGetClass(), StaticGetClass, "PointGravity", "Point Gravity Well", "Vertex Abilities",
		"Performs a gravity effect on the points of the mesh surface." );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "Radius", 1, "Unit radius of effect" ), 100.f );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "Strength", 1, "Effect strength" ), 10.f );
	StaticGetClass()->AbilityClassAddParamString( "GravityNode", 1, "Name of node acting as the center of gravity" );
}
GLM_HOOK( 0x1017d4c0, APointGravity::StaticClassInit )

// (Stock 0x1017d580.)
void APointShockwave::StaticClassInit()
{
	Abil2ClassBegin( StaticGetClass(), StaticGetClass, "PointShockwave", "Point Shockwave", "Vertex Abilities",
		"Creates a spherical shockwave effect on the points of the mesh\nsurface, emanating from the given node." );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "Radius", 1, "Unit radius of end of shockwave" ), 1000.f );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "ShockFrameCount", 1, "Number of frames for shockwave to expand from center to radius" ), 30.f );
	StaticGetClass()->AbilityClassAddParamString( "ShockNode", 1, "Name of node acting as the center of the shockwave" );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "Thickness", 1, "Unit thickness of shockwave around the current radius" ), 20.f );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "Strength", 1, "Strength of shockwave deformation" ), 20.f );
}
GLM_HOOK( 0x1017d580, APointShockwave::StaticClassInit )

// (Stock 0x1017d6a0.)
void APointRippler::StaticClassInit()
{
	Abil2ClassBegin( StaticGetClass(), StaticGetClass, "PointRippler", "Point Rippler", "Vertex Abilities",
		"Performs a vertical ripple effect on the points of the mesh surface." );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "Radius", 1, "Unit radius of end of rippler" ), 1000.f );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "RippleFrameCount", 1, "Number of frames for rippler to expand from center to radius" ), 30.f );
	StaticGetClass()->AbilityClassAddParamString( "RippleNode", 1, "Name of node acting as the center of the rippler" );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "Thickness", 1, "Unit thickness of rippler around the current radius" ), 20.f );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "Strength", 1, "Strength of rippler deformation" ), 20.f );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "NormalWarpFactor", 1, "Factor to multiply amount that the vertex normals are warped by" ), 1.f );
}
GLM_HOOK( 0x1017d6a0, APointRippler::StaticClassInit )

// (Stock 0x1017d7f0.)
void APointFlattener::StaticClassInit()
{
	Abil2ClassBegin( StaticGetClass(), StaticGetClass, "PointFlattener", "Point Flattener", "Vertex Abilities",
		"Flattens and collapses the points of the mesh surface along a given axis." );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "VertOffset", 1, "Vertical offset to start flattening process" ), 0.f );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "VertHeight", 1, "Vertical height to move over the course of the flattening process" ), 0.f );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "VertThickness", 1, "Vertical height thickness to flatten from center" ), 0.f );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "FlattenFrameCount", 1, "Number of frames for flattener to use from full to flattened.\nA negative count inverts the process, from flattened to full" ), 30.f );
	AClass::IParam* Param = StaticGetClass()->AbilityClassAddParamInteger( "VertAxis", 1, "Axis that's treated as \"vertical\" upward, for flattening purposes" );
	Param->ParamSetChoices( 6, "PosX", "NegX", "PosY", "NegY", "PosZ", "NegZ" );
	Abil2SetInt( Param, 2 );
	Abil2SetInt( StaticGetClass()->AbilityClassAddParamBoolean( "UseRootAdjust", 1, "Adjust the flattening axes according to the root bone rotation" ), 0 );
}
GLM_HOOK( 0x1017d7f0, APointFlattener::StaticClassInit )

// (Stock 0x1017d970.)
void APointPlumper::StaticClassInit()
{
	Abil2ClassBegin( StaticGetClass(), StaticGetClass, "PointPlumper", "Point Plumper", "Vertex Abilities",
		"Performs a \"plumping\" of the points of the mesh surface outward\nbased on the vertex normal and the depth of the node in the node\nhierarchy." );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "Radius", 1, "Unit radius of plumping" ), 10.f );
	Abil2SetFloat( StaticGetClass()->AbilityClassAddParamFloat( "PlumpFrameCount", 1, "Number of frames for plumping to expand from center to radius; must be nonzero" ), 30.f );
}
GLM_HOOK( 0x1017d970, APointPlumper::StaticClassInit )

/*-----------------------------------------------------------------------------
	AbilityInit/Exit of the bone and node abilities (6b's range).
-----------------------------------------------------------------------------*/

// (Stock 0x10168060.)
bool ABoneOscillatorTest::AbilityInit()
{
	mRepeatFrameCount = Abil2Param( mParams, "RepeatFrameCount" )->ValueGetFloat();
	mAngleDegreeLimits[0] = Abil2Param( mParams, "AngleDegreeLimits", 0 )->ValueGetFloat();
	mAngleDegreeLimits[1] = Abil2Param( mParams, "AngleDegreeLimits", 1 )->ValueGetFloat();
	mAngleDegreeLimits[2] = Abil2Param( mParams, "AngleDegreeLimits", 2 )->ValueGetFloat();
	mAngleRateMultipliers[0] = Abil2Param( mParams, "AngleRateMultipliers", 0 )->ValueGetFloat();
	mAngleRateMultipliers[1] = Abil2Param( mParams, "AngleRateMultipliers", 1 )->ValueGetFloat();
	mAngleRateMultipliers[2] = Abil2Param( mParams, "AngleRateMultipliers", 2 )->ValueGetFloat();
	mUseProcessBlend = Abil2Param( mParams, "UseProcessBlend" )->ValueGetInt()!=0;
	return true;
}
GLM_HOOK_SYM( 0x10168060, "?AbilityInit@ABoneOscillatorTest@GLM@@UAE_NXZ" )

// (Stock 0x10168c00.)
bool ABoneNoiseTest::AbilityInit()
{
	mAngleDegreeLimits[0] = Abil2Param( mParams, "AngleDegreeLimits", 0 )->ValueGetFloat();
	mAngleDegreeLimits[1] = Abil2Param( mParams, "AngleDegreeLimits", 1 )->ValueGetFloat();
	mAngleDegreeLimits[2] = Abil2Param( mParams, "AngleDegreeLimits", 2 )->ValueGetFloat();
	mAngleRateMultipliers[0] = Abil2Param( mParams, "AngleRateMultipliers", 0 )->ValueGetFloat();
	mAngleRateMultipliers[1] = Abil2Param( mParams, "AngleRateMultipliers", 1 )->ValueGetFloat();
	mAngleRateMultipliers[2] = Abil2Param( mParams, "AngleRateMultipliers", 2 )->ValueGetFloat();
	return true;
}
GLM_HOOK_SYM( 0x10168c00, "?AbilityInit@ABoneNoiseTest@GLM@@UAE_NXZ" )

// (Stock 0x10168e40.)
bool ANodeScale::AbilityInit()
{
	mScaleStart = Abil2Param( mParams, "ScaleStart" )->ValueGetFloat();
	mScaleEnd = Abil2Param( mParams, "ScaleEnd" )->ValueGetFloat();
	mFrameCount = Abil2Param( mParams, "FrameCount" )->ValueGetFloat();
	mUseProcessBlend = Abil2Param( mParams, "UseProcessBlend" )->ValueGetInt()!=0;
	return true;
}
GLM_HOOK_SYM( 0x10168e40, "?AbilityInit@ANodeScale@GLM@@UAE_NXZ" )

// The nodes back to scale 1 (stock 0x10168f90).
bool ANodeScale::AbilityExit()
{
	return ApplyScale( 1.f, 1.f );
}
GLM_HOOK_SYM( 0x10168f90, "?AbilityExit@ANodeScale@GLM@@UAE_NXZ" )

// (Stock 0x10168fa0: not reached, ANodeGravity is never made; not hooked.)
bool ANodeGravity::AbilityInit()
{
	mRadius = Abil2Param( mParams, "Radius" )->ValueGetFloat();
	mStrength = Abil2Param( mParams, "Strength" )->ValueGetFloat();
	return true;
}

// (Stock 0x10169360.)
bool ANodeReach::AbilityInit()
{
	mIterations = Abil2Param( mParams, "Iterations" )->ValueGetInt();
	return true;
}
GLM_HOOK_SYM( 0x10169360, "?AbilityInit@ANodeReach@GLM@@UAE_NXZ" )

/*-----------------------------------------------------------------------------
	ANodeScale.
-----------------------------------------------------------------------------*/

//
// Every node named in "NodeNames" (any case) scaled to Scale, or, with Blend below 1, to its own x scale blended
// towards Scale (the same value for all three axes, as the stock). (Stock 0x10168ce0.)
//
bool ANodeScale::ApplyScale( float Scale, float Blend )
{
	REntEntity* Entity = Abil2Entity( mThread );
	if( !Entity )
		return false;
	AClass::IParam* Names = mParams->FindParam( "NodeNames" );
	if( !Names || !Names->ParamGetValueCount() )
		return false;
	for( GlmUnsignedLong i=0; i<Entity->EntityGetNodeCount(); i++ )
	{
		REntNode* Node = Entity->EntityGetNode( i, false );
		if( !Node )
			continue;
		for( GlmUnsignedLong j=0; j<Names->ParamGetValueCount(); j++ )
		{
			const char* Name = Names->ParamGetValue( j, true )->ValueGetString();
			if( _stricmp( Node->NodeGetName(), Name ) )
				continue;
			VCoords3 Coords = Node->NodeGetCoords( false );
			if( Blend >= 1.f )
			{
				Coords.s.x = Scale;
				Coords.s.y = Scale;
				Coords.s.z = Scale;
			}
			else
			{
				float S = (1.f - Blend)*Coords.s.x + Scale*Blend;
				Coords.s.x = S;
				Coords.s.y = S;
				Coords.s.z = S;
			}
			Node->NodeSetCoords( Coords, false );
			break;
		}
	}
	return true;
}
GLM_HOOK( 0x10168ce0, ANodeScale::ApplyScale )

//
// The scale along ScaleStart to ScaleEnd, repeating every FrameCount frames (ScaleEnd at once without), by the
// process's blend when UseProcessBlend (nothing when that is not above 0). (Stock 0x10168ee0.)
//
bool ANodeScale::AbilityEval()
{
	float Blend;
	if( mUseProcessBlend )
	{
		Blend = mThread->ThreadGetProcess()->ProcessGetBlend();
		if( Blend <= 0.f )
			return true;
		if( Blend > 1.f )
			Blend = 1.f;
	}
	else
		Blend = 1.f;
	float Scale;
	if( mFrameCount > 0.f )
	{
		double T = fmod( (double)mThread->ThreadGetTime() / (double)mFrameCount, 1.0 );	// (_CIfmod)
		Scale = (float)((1.0 - T)*mScaleStart + T*mScaleEnd);
	}
	else
		Scale = mScaleEnd;
	return ApplyScale( Scale, Blend );
}
GLM_HOOK_SYM( 0x10168ee0, "?AbilityEval@ANodeScale@GLM@@UAE_NXZ" )

/*-----------------------------------------------------------------------------
	ABoneTranslator.
-----------------------------------------------------------------------------*/

//
// The node "NodeName" moved by StartPosition..EndPosition at the share of the way its rate curve gives for the
// thread's time over FrameCount: added to its translation, in its parent's frame (IsRelative) or the entity's.
// The process's blend is asked for and not used, as in the stock. (Stock 0x10175180.)
//
bool ABoneTranslator::AbilityEval()
{
	REntEntity* Entity = Abil2Entity( mThread );
	if( !Entity )
		return false;
	const char* Name = Abil2Param( mParams, "NodeName" )->ValueGetString();
	REntNode* Node = Entity->EntityGetNodeNamed( Name, false );
	if( !Node )
		return false;
	float T = mThread->ThreadGetTime();
	mThread->ThreadGetProcess()->ProcessGetBlend();
	if( !(T >= mFrameCount) )
		T = T / mFrameCount;
	else
		T = 1.f;
	T = mRate.SplineEval( T );
	if( T < 0.f )
		T = 0.f;
	else if( T > 1.f )
		T = 1.f;
	VCoords3 Coords = Node->NodeGetCoords( !mIsRelative );
	float K = 1.f - T;
	float SX = K*mStartPosition[0], SY = K*mStartPosition[1], SZ = K*mStartPosition[2];
	float EX = T*mEndPosition[0], EY = T*mEndPosition[1], EZ = T*mEndPosition[2];
	Coords.t.x = (SX + EX) + Coords.t.x;
	Coords.t.y = Coords.t.y + (EY + SY);
	Coords.t.z = Coords.t.z + (EZ + SZ);
	Node->NodeSetCoords( Coords, !mIsRelative );
	return true;
}
GLM_HOOK_SYM( 0x10175180, "?AbilityEval@ABoneTranslator@GLM@@UAE_NXZ" )

/*-----------------------------------------------------------------------------
	ABoneOscillatorTest.
-----------------------------------------------------------------------------*/

//
// The chain from the node "EndNode" up to "RootNode" (or the hierarchy's root) turned back and forth: three angles
// (a sine of the thread's time with period RepeatFrameCount, times each rate multiplier; at most AngleDegreeLimits
// degrees; by the process's blend with UseProcessBlend) made rotations about constant axes and multiplied, and each
// node's rows multiplied by the result. The math below is the stock's inline code statement by statement (generated
// from its x87 code: each stock store is one float; the stock's multiplications by the constant axes' zeros are
// kept, as they decide signs of zero). (Stock 0x10168180.)
//
bool ABoneOscillatorTest::AbilityEval()
{
	REntEntity* Entity = Abil2Entity( mThread );
	if( !Entity || mRepeatFrameCount==0.f )
		return false;
	float Blend;
	if( mUseProcessBlend )
	{
		Blend = mThread->ThreadGetProcess()->ProcessGetBlend();
		if( Blend <= 0.f )
			return true;
	}
	else
		Blend = 1.f;
	REntNode* EndNode = Entity->EntityGetNodeNamed( Abil2Param( mParams, "EndNode" )->ValueGetString(), false );
	if( !EndNode )
		return false;
	REntNode* RootNode = Entity->EntityGetNodeNamed( Abil2Param( mParams, "RootNode" )->ValueGetString(), false );
	float Time = mThread->ThreadGetTime();

	const float s_b4_1 = (float)(((((Abil2Fsin(((((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[0]) * ABIL2_PI) * Time) + ((((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[0]) * ABIL2_PI) * Time))) * mAngleDegreeLimits[0]) * ABIL2_PI) * ABIL2_DEG) * Blend);	// 168293
	const float s_b0_1 = (float)(((((Abil2Fsin(((((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[1]) * ABIL2_PI) * Time) + ((((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[1]) * ABIL2_PI) * Time))) * mAngleDegreeLimits[1]) * ABIL2_PI) * ABIL2_DEG) * Blend);	// 1682bb
	const float s_a8_1 = (float)(0.0f * (1.0f / Abil2SqrtD(1.0f)));	// 1682f9
	const float s_a0_1 = (float)(1.0f / Abil2SqrtD(1.0f));	// 1682ff
	const float s_cc_1 = (float)(s_b4_1 * 0.5f);	// 16830d
	const float s_d4_3 = (float)(Abil2Fsin(s_b4_1 * 0.5f));	// 168313
	const float s_a8_2 = (float)((Abil2Fsin(s_b4_1 * 0.5f)) * s_a8_1);	// 16831b
	const float s_d4_4 = (float)((s_a0_1 * s_d4_3) + (s_a0_1 * s_d4_3));	// 168339
	const float s_cc_2 = (float)(Abil2Fcos(s_cc_1) + Abil2Fcos(s_cc_1));	// 168341
	const float s_d0_1 = (float)((s_a8_2 + s_a8_2) * s_a8_2);	// 16834f
	const float s_c8_1 = (float)(((0.0f * (1.0f / Abil2SqrtD(1.0f))) * s_d4_3) * (((0.0f * (1.0f / Abil2SqrtD(1.0f))) * s_d4_3) + ((0.0f * (1.0f / Abil2SqrtD(1.0f))) * s_d4_3)));	// 168357
	const float s_b8_1 = (float)((s_a0_1 * s_d4_3) * s_d4_4);	// 168361
	const float s_88_1 = (float)((((0.0f * (1.0f / Abil2SqrtD(1.0f))) * s_d4_3) + ((0.0f * (1.0f / Abil2SqrtD(1.0f))) * s_d4_3)) * s_a8_2);	// 168369
	const float s_c0_1 = (float)(s_d4_4 * s_a8_2);	// 168375
	const float s_c4_1 = (float)(s_cc_2 * s_a8_2);	// 168381
	const float s_bc_1 = (float)(((0.0f * (1.0f / Abil2SqrtD(1.0f))) * s_d4_3) * s_d4_4);	// 16838b
	const float s_d4_5 = (float)(((0.0f * (1.0f / Abil2SqrtD(1.0f))) * s_d4_3) * s_cc_2);	// 168395
	const float s_94_1 = (float)(((s_a0_1 * s_d4_3) * s_cc_2) + s_88_1);	// 1683b1
	const float s_90_1 = (float)(s_c0_1 - s_d4_5);	// 1683bd
	const float s_40_1 = (float)(s_bc_1 + s_c4_1);	// 1683dd
	const float s_50_1 = (float)(s_bc_1 - s_c4_1);	// 1683f4
	const float s_4c_1 = (float)(1.0f - (s_c8_1 + s_d0_1));	// 168409
	const float s_c0_2 = (float)((s_88_1 - ((s_a0_1 * s_d4_3) * s_cc_2)) * 0.0f);	// 168418
	const float s_d0_2 = (float)((1.0f - (s_b8_1 + s_c8_1)) * 0.0f);	// 168424
	const float s_84_1 = (float)((((1.0f - (s_b8_1 + s_c8_1)) * 0.0f) + (s_d4_5 + s_c0_1)) + s_c0_2);	// 16842e
	const float s_b8_2 = (float)((1.0f - (s_b8_1 + s_d0_1)) * 0.0f);	// 16843a
	const float s_c8_2 = (float)(s_94_1 * 0.0f);	// 168448
	const float s_80_1 = (float)((s_50_1 + s_c8_2) + s_b8_2);	// 16845b
	const float s_88_2 = (float)(s_40_1 * 0.0f);	// 16846c
	const float s_c4_2 = (float)(s_90_1 * 0.0f);	// 16847a
	const float s_7c_1 = (float)((s_4c_1 + s_c4_2) + s_88_2);	// 16848d
	const float s_bc_2 = (float)((s_d4_5 + s_c0_1) * 0.0f);	// 168497
	const float s_6c_1 = (float)(((s_88_1 - ((s_a0_1 * s_d4_3) * s_cc_2)) + s_bc_2) + s_d0_2);	// 1684a5
	const float s_d0_3 = (float)(s_50_1 * 0.0f);	// 1684b6
	const float s_68_1 = (float)(((1.0f - (s_b8_1 + s_d0_1)) + s_d0_3) + s_c8_2);	// 1684c2
	const float s_c8_3 = (float)(s_4c_1 * 0.0f);	// 1684d3
	const float s_64_1 = (float)((s_40_1 + s_c8_3) + s_c4_2);	// 1684e6
	const float s_a8_3 = (float)(1.0f / Abil2SqrtD(1.0f));	// 168511
	const float s_a0_2 = (float)((1.0f / Abil2SqrtD(1.0f)) * 0.0f);	// 16851f
	const float s_d0_4 = (float)(s_b0_1 * 0.5f);	// 16852d
	const float s_cc_3 = (float)(Abil2Fsin(s_b0_1 * 0.5f));	// 168533
	const float s_a8_4 = (float)((Abil2Fsin(s_b0_1 * 0.5f)) * s_a8_3);	// 16853b
	const float s_a4_1 = (float)(((1.0f / Abil2SqrtD(1.0f)) * 0.0f) * s_cc_3);	// 168543
	const float s_d0_5 = (float)(s_a4_1 + s_a4_1);	// 16855b
	const float s_cc_4 = (float)((s_a0_2 * s_cc_3) + (s_a0_2 * s_cc_3));	// 168563
	const float s_d4_6 = (float)(Abil2Fcos(s_d0_4) + Abil2Fcos(s_d0_4));	// 168569
	const float s_8c_1 = (float)(s_a4_1 * s_d0_5);	// 16857f
	const float s_c4_3 = (float)((s_a0_2 * s_cc_3) * s_cc_4);	// 168589
	const float s_d0_6 = (float)(s_d0_5 * s_a8_4);	// 168595
	const float s_c0_3 = (float)(s_cc_4 * s_a8_4);	// 1685a1
	const float s_88_3 = (float)(s_d4_6 * s_a8_4);	// 1685ad
	const float s_b8_3 = (float)(s_a4_1 * s_cc_4);	// 1685b9
	const float s_bc_3 = (float)(s_a4_1 * s_d4_6);	// 1685c5
	const float s_c8_4 = (float)((s_a0_2 * s_cc_3) * s_d4_6);	// 1685cf
	const float s_78_1 = (float)(1.0f - (s_c4_3 + s_8c_1));	// 1685e1
	const float s_74_1 = (float)(s_c8_4 + s_d0_6);	// 1685ed
	const float s_70_1 = (float)(s_c0_3 - s_bc_3);	// 1685f9
	const float s_b4_2 = (float)(s_d0_6 - s_c8_4);	// 168605
	const float s_b0_2 = (float)(1.0f - (s_c4_3 + ((s_a8_4 + s_a8_4) * s_a8_4)));	// 168615
	const float s_ac_1 = (float)(s_b8_3 + s_88_3);	// 168621
	const float s_60_1 = (float)(s_bc_3 + s_c0_3);	// 16862d
	const float s_5c_1 = (float)(s_b8_3 - s_88_3);	// 16863c
	const float s_58_1 = (float)(1.0f - (s_8c_1 + ((s_a8_4 + s_a8_4) * s_a8_4)));	// 16864f
	const float s_98_1 = (float)(((s_78_1 * s_84_1) + (s_7c_1 * s_60_1)) + (s_80_1 * s_b4_2));	// 168677
	const float s_94_2 = (float)(((s_5c_1 * s_7c_1) + (s_b0_2 * s_80_1)) + (s_74_1 * s_84_1));	// 16869a
	const float s_90_2 = (float)(((s_58_1 * s_7c_1) + (s_ac_1 * s_80_1)) + (s_70_1 * s_84_1));	// 1686bd
	const float s_84_2 = (float)(((s_78_1 * s_6c_1) + (s_64_1 * s_60_1)) + (s_68_1 * s_b4_2));	// 1686e3
	const float s_80_2 = (float)(((s_5c_1 * s_64_1) + (s_b0_2 * s_68_1)) + (s_74_1 * s_6c_1));	// 168709
	const float s_7c_2 = (float)(((s_58_1 * s_64_1) + (s_ac_1 * s_68_1)) + (s_70_1 * s_6c_1));	// 16872f
	const float s_6c_2 = (float)(((s_60_1 * ((s_90_1 + s_c8_3) + s_88_2)) + (((s_94_1 + s_d0_3) + s_b8_2) * s_b4_2)) + (s_78_1 * (((1.0f - (s_b8_1 + s_c8_1)) + s_bc_2) + s_c0_2)));	// 16874c
	const float s_68_2 = (float)(((s_74_1 * (((1.0f - (s_b8_1 + s_c8_1)) + s_bc_2) + s_c0_2)) + (s_5c_1 * ((s_90_1 + s_c8_3) + s_88_2))) + (s_b0_2 * ((s_94_1 + s_d0_3) + s_b8_2)));	// 168769
	const float s_64_2 = (float)(((s_70_1 * (((1.0f - (s_b8_1 + s_c8_1)) + s_bc_2) + s_c0_2)) + (s_58_1 * ((s_90_1 + s_c8_3) + s_88_2))) + (s_ac_1 * ((s_94_1 + s_d0_3) + s_b8_2)));	// 168786
	const float s_a8_5 = (float)(0.0f * (1.0f / Abil2SqrtD(1.0f)));	// 16879b
	const float s_a4_2 = (float)(1.0f / Abil2SqrtD(1.0f));	// 1687a1
	const float s_8c_2 = (float)((((((Abil2Fsin((Time * (((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[2]) * ABIL2_PI)) + (Time * (((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[2]) * ABIL2_PI)))) * mAngleDegreeLimits[2]) * ABIL2_PI) * ABIL2_DEG) * Blend) * 0.5f);	// 1687ad
	const float s_a8_6 = (float)(s_a8_5 * (Abil2Fsin((((((Abil2Fsin((Time * (((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[2]) * ABIL2_PI)) + (Time * (((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[2]) * ABIL2_PI)))) * mAngleDegreeLimits[2]) * ABIL2_PI) * ABIL2_DEG) * Blend) * 0.5f)));	// 1687b9
	const float s_a4_3 = (float)(s_a4_2 * (Abil2Fsin((((((Abil2Fsin((Time * (((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[2]) * ABIL2_PI)) + (Time * (((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[2]) * ABIL2_PI)))) * mAngleDegreeLimits[2]) * ABIL2_PI) * ABIL2_DEG) * Blend) * 0.5f)));	// 1687c3
	const float s_cc_5 = (float)(((0.0f * (1.0f / Abil2SqrtD(1.0f))) * (Abil2Fsin((((((Abil2Fsin((Time * (((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[2]) * ABIL2_PI)) + (Time * (((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[2]) * ABIL2_PI)))) * mAngleDegreeLimits[2]) * ABIL2_PI) * ABIL2_DEG) * Blend) * 0.5f))) + ((0.0f * (1.0f / Abil2SqrtD(1.0f))) * (Abil2Fsin((((((Abil2Fsin((Time * (((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[2]) * ABIL2_PI)) + (Time * (((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[2]) * ABIL2_PI)))) * mAngleDegreeLimits[2]) * ABIL2_PI) * ABIL2_DEG) * Blend) * 0.5f))));	// 1687d9
	const float s_d4_7 = (float)(Abil2Fcos(s_8c_2) + Abil2Fcos(s_8c_2));	// 1687e1
	const float s_b8_4 = (float)((s_a8_6 + s_a8_6) * s_a8_6);	// 1687ef
	const float s_c0_4 = (float)(s_a4_3 * (s_a4_3 + s_a4_3));	// 1687f9
	const float s_8c_3 = (float)(((0.0f * (1.0f / Abil2SqrtD(1.0f))) * (Abil2Fsin((((((Abil2Fsin((Time * (((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[2]) * ABIL2_PI)) + (Time * (((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[2]) * ABIL2_PI)))) * mAngleDegreeLimits[2]) * ABIL2_PI) * ABIL2_DEG) * Blend) * 0.5f))) * s_cc_5);	// 168803
	const float s_c8_5 = (float)(s_cc_5 * s_a8_6);	// 168813
	const float s_bc_4 = (float)(s_d4_7 * s_a8_6);	// 16881f
	const float s_c4_4 = (float)(s_a4_3 * s_cc_5);	// 16882b
	const float s_d0_7 = (float)(s_a4_3 * s_d4_7);	// 168837
	const float s_b4_3 = (float)(1.0f - (s_8c_3 + s_c0_4));	// 16884f
	const float s_b0_3 = (float)((((0.0f * (1.0f / Abil2SqrtD(1.0f))) * (Abil2Fsin((((((Abil2Fsin((Time * (((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[2]) * ABIL2_PI)) + (Time * (((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[2]) * ABIL2_PI)))) * mAngleDegreeLimits[2]) * ABIL2_PI) * ABIL2_DEG) * Blend) * 0.5f))) * s_d4_7) + ((s_a4_3 + s_a4_3) * s_a8_6));	// 168857
	const float s_ac_2 = (float)(s_c8_5 - s_d0_7);	// 168863
	const float s_40_2 = (float)(s_c4_4 + s_bc_4);	// 16887f
	const float s_50_2 = (float)(s_c4_4 - s_bc_4);	// 168896
	const float s_4c_2 = (float)(1.0f - (s_c0_4 + s_b8_4));	// 1688ab
	const float s_60_2 = (float)(((s_90_2 * (s_d0_7 + s_c8_5)) + (s_94_2 * (((s_a4_3 + s_a4_3) * s_a8_6) - (((0.0f * (1.0f / Abil2SqrtD(1.0f))) * (Abil2Fsin((((((Abil2Fsin((Time * (((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[2]) * ABIL2_PI)) + (Time * (((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[2]) * ABIL2_PI)))) * mAngleDegreeLimits[2]) * ABIL2_PI) * ABIL2_DEG) * Blend) * 0.5f))) * s_d4_7)))) + (s_b4_3 * s_98_1));	// 1688ca
	const float s_5c_2 = (float)(((s_b0_3 * s_98_1) + (s_50_2 * s_90_2)) + ((1.0f - (s_8c_3 + s_b8_4)) * s_94_2));	// 1688ee
	const float s_58_2 = (float)(((s_ac_2 * s_98_1) + (s_4c_2 * s_90_2)) + (s_40_2 * s_94_2));	// 168917
	const float s_98_2 = (float)(((s_7c_2 * (s_d0_7 + s_c8_5)) + (s_80_2 * (((s_a4_3 + s_a4_3) * s_a8_6) - (((0.0f * (1.0f / Abil2SqrtD(1.0f))) * (Abil2Fsin((((((Abil2Fsin((Time * (((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[2]) * ABIL2_PI)) + (Time * (((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[2]) * ABIL2_PI)))) * mAngleDegreeLimits[2]) * ABIL2_PI) * ABIL2_DEG) * Blend) * 0.5f))) * s_d4_7)))) + (s_b4_3 * s_84_2));	// 168936
	const float s_94_3 = (float)(((s_b0_3 * s_84_2) + (s_50_2 * s_7c_2)) + ((1.0f - (s_8c_3 + s_b8_4)) * s_80_2));	// 168957
	const float s_90_3 = (float)(((s_ac_2 * s_84_2) + (s_4c_2 * s_7c_2)) + (s_40_2 * s_80_2));	// 16897d
	const float s_78_2 = (float)(((s_64_2 * (s_d0_7 + s_c8_5)) + (s_68_2 * (((s_a4_3 + s_a4_3) * s_a8_6) - (((0.0f * (1.0f / Abil2SqrtD(1.0f))) * (Abil2Fsin((((((Abil2Fsin((Time * (((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[2]) * ABIL2_PI)) + (Time * (((1.0f / mRepeatFrameCount) * mAngleRateMultipliers[2]) * ABIL2_PI)))) * mAngleDegreeLimits[2]) * ABIL2_PI) * ABIL2_DEG) * Blend) * 0.5f))) * s_d4_7)))) + (s_b4_3 * s_6c_2));	// 16899f
	const float s_74_2 = (float)(((s_b0_3 * s_6c_2) + (s_50_2 * s_64_2)) + ((1.0f - (s_8c_3 + s_b8_4)) * s_68_2));	// 1689c2
	const float s_70_2 = (float)(((s_ac_2 * s_6c_2) + (s_4c_2 * s_64_2)) + (s_40_2 * s_68_2));	// 1689ea

	// The rotation's rows (K[row][column]), applied to every node of the chain from the end up.
	const float K00 = s_78_2, K01 = s_74_2, K02 = s_70_2;
	const float K10 = s_98_2, K11 = s_94_3, K12 = s_90_3;
	const float K20 = s_60_2, K21 = s_5c_2, K22 = s_58_2;
	REntNode* Node = EndNode;
	do
	{
		VCoords3 C = Node->NodeGetCoords( false );
		float ZZ = ((C.r.vZ.x*K02) + (C.r.vZ.y*K12)) + (C.r.vZ.z*K22);
		float YZ = ((C.r.vY.x*K02) + (C.r.vY.y*K12)) + (C.r.vY.z*K22);
		float XZ = ((C.r.vX.y*K12) + (C.r.vX.z*K22)) + (K02*C.r.vX.x);
		float XX = ((C.r.vX.y*K10) + (C.r.vX.z*K20)) + (C.r.vX.x*K00);
		float XY = ((C.r.vX.y*K11) + (C.r.vX.z*K21)) + (K01*C.r.vX.x);
		float YX = ((C.r.vY.x*K00) + (C.r.vY.y*K10)) + (C.r.vY.z*K20);
		float YY = ((C.r.vY.x*K01) + (C.r.vY.y*K11)) + (C.r.vY.z*K21);
		float ZX = ((C.r.vZ.x*K00) + (C.r.vZ.y*K10)) + (C.r.vZ.z*K20);
		float ZY = ((C.r.vZ.x*K01) + (C.r.vZ.y*K11)) + (C.r.vZ.z*K21);
		C.r.vX.x = XX; C.r.vX.y = XY; C.r.vX.z = XZ;
		C.r.vY.x = YX; C.r.vY.y = YY; C.r.vY.z = YZ;
		C.r.vZ.x = ZX; C.r.vZ.y = ZY; C.r.vZ.z = ZZ;
		Node->NodeSetCoords( C, false );
		if( Node==RootNode )
			break;
		Node = Abil2Tree( Node )->mParent;
	}
	while( Node );
	return true;
}
GLM_HOOK_SYM( 0x10168180, "?AbilityEval@ABoneOscillatorTest@GLM@@UAE_NXZ" )

/*-----------------------------------------------------------------------------
	ANodeReach.
-----------------------------------------------------------------------------*/

//
// Cyclic coordinate descent: Iterations times, each node from the parent of the node "EndNode" up to "RootNode" (or
// the hierarchy's root) is turned so that the end node comes nearer to the node "TargetNode", by at most 15 degrees
// a step, until the end is within 1 unit of the target. A node's turn is the rotation from its direction to the end
// to its direction to the target (about their cross product), made rows; it is put into the node's own frame through
// the model's frames of the node and of its parent (the default pose: Entity->EntityGetNode(Index, true)). The math
// is the stock's x87 code store by store (x87c.py -d: see GlmAbilities2Private.h), the stock's multiplications by
// the zeros of its constant axes kept. (Stock 0x10169390.)
//
bool ANodeReach::AbilityEval()
{
	REntEntity* Entity = Abil2Entity( mThread );
	if( !Entity )
		return false;
	REntNode* Target = Entity->EntityGetNodeNamed( Abil2Param( mParams, "TargetNode" )->ValueGetString(), false );
	if( !Target )
		return false;
	REntNode* End = Entity->EntityGetNodeNamed( Abil2Param( mParams, "EndNode" )->ValueGetString(), false );
	if( !End )
		return false;
	REntNode* Root = Entity->EntityGetNodeNamed( Abil2Param( mParams, "RootNode" )->ValueGetString(), false );
	for( GlmUnsignedLong Iteration=0; Iteration<(GlmUnsignedLong)mIterations; Iteration++ )
	{
		for( REntNode* Node=Abil2Tree( End )->mParent; Node; Node=Abil2Tree( Node )->mParent )
		{
			VCoords3 TC = Target->NodeGetCoords( true );
			VCoords3 EC = End->NodeGetCoords( true );
			VCoords3 NC = Node->NodeGetCoords( true );
			const double Tx = TC.t.x, Ty = TC.t.y, Tz = TC.t.z;
			const double Ex = EC.t.x, Ey = EC.t.y, Ez = EC.t.z;
			const double Nx = NC.t.x, Ny = NC.t.y, Nz = NC.t.z;
			if( Abil2SqrtD( (((Tz - Ez) * (Tz - Ez)) + ((Ty - Ey) * (Ty - Ey))) + ((Tx - Ex) * (Tx - Ex)) ) < 1.0 )	// 16950b
				break;
			REntNode* Model = Entity->EntityGetNode( Node->NodeGetIndex(), true );
			if( !Model )
				continue;

			// The turn (rows R, the identity when the two directions are (anti)parallel): A the unit direction to the
			// end, B to the target, the axis A x B.
			double R00 = 1.0, R01 = 0.0, R02 = 0.0;
			double R10 = 0.0, R11 = 1.0, R12 = 0.0;
			double R20 = 0.0, R21 = 0.0, R22 = 1.0;
			const double s_308_1 = (float)(Ez - Nz);	// 169599
			const double s_32c_1 = (float)(1.0 / (Abil2SqrtD((((Ez - Nz) * s_308_1) + ((Ey - Ny) * (Ey - Ny))) + ((Ex - Nx) * (Ex - Nx)))));	// 1695c5
			const double s_310_1 = (float)((Ex - Nx) * s_32c_1);	// 1695cf
			const double s_30c_1 = (float)((Ey - Ny) * s_32c_1);	// 1695d7
			const double s_308_2 = (float)(s_308_1 * s_32c_1);	// 1695e3
			const double s_2f0_1 = (float)(Tz - Nz);	// 169611
			const double s_32c_2 = (float)(1.0 / (Abil2SqrtD((((Tz - Nz) * s_2f0_1) + ((Ty - Ny) * (Ty - Ny))) + ((Tx - Nx) * (Tx - Nx)))));	// 16962d
			const double s_2f8_1 = (float)((Tx - Nx) * s_32c_2);	// 169637
			const double s_2f4_1 = (float)((Ty - Ny) * s_32c_2);	// 16963f
			const double s_2f0_2 = (float)(s_2f0_1 * s_32c_2);	// 16964b
			const double s_320_1 = (float)((((s_2f0_1 * s_32c_2) * s_308_2) + (s_2f4_1 * s_30c_1)) + (s_2f8_1 * s_310_1));	// 169667
			const double s_328_1 = (float)((((s_2f0_1 * s_32c_2) * s_308_2) + (s_2f4_1 * s_30c_1)) + (s_2f8_1 * s_310_1));	// 16966b
			if( 1.0 - (double)1e-6f > (double)Abil2Abs( (float)s_328_1 ) )	// 169688 (0x1022e574)
			{
				const double s_2fc_1 = (float)((s_2f4_1 * s_310_1) - (s_30c_1 * s_2f8_1));	// 1696cd
				const double s_32c_3 = (float)(1.0 / (Abil2SqrtD(((((s_2f0_2 * s_30c_1) - (s_2f4_1 * s_308_2)) * ((s_2f0_2 * s_30c_1) - (s_2f4_1 * s_308_2))) + (s_2fc_1 * s_2fc_1)) + (((s_308_2 * s_2f8_1) - (s_2f0_2 * s_310_1)) * ((s_308_2 * s_2f8_1) - (s_2f0_2 * s_310_1))))));	// 1696ed
				const double s_304_1 = (float)(((s_2f0_2 * s_30c_1) - (s_2f4_1 * s_308_2)) * s_32c_3);	// 1696f7
				const double s_300_1 = (float)(((s_308_2 * s_2f8_1) - (s_2f0_2 * s_310_1)) * s_32c_3);	// 1696ff
				const double s_2fc_2 = (float)(s_2fc_1 * s_32c_3);	// 16970b
				// The angle: the arc cosine kept within -15 and 15 degrees (constants 0x1022e88c, 0x1022e888).
				double Angle = Abil2Acos( s_320_1 );	// 169713
				const double s_324_1 = (float)((ABIL2_PI * -15.0) * ABIL2_DEG);	// 16972a
				if( Angle < s_324_1 )
					Angle = s_324_1;
				else
				{
					const double s_324_2 = (float)((ABIL2_PI * 15.0) * ABIL2_DEG);	// 169753
					if( Angle > s_324_2 )
						Angle = s_324_2;
				}
				const double s_28c_1 = (float)(s_304_1 * (1.0 / (Abil2SqrtD(((s_304_1 * s_304_1) + (s_2fc_2 * s_2fc_2)) + (s_300_1 * s_300_1)))));	// 169792
				const double s_288_1 = (float)(s_300_1 * (1.0 / (Abil2SqrtD(((s_304_1 * s_304_1) + (s_2fc_2 * s_2fc_2)) + (s_300_1 * s_300_1)))));	// 16979f
				const double s_284_1 = (float)(s_2fc_2 * (1.0 / (Abil2SqrtD(((s_304_1 * s_304_1) + (s_2fc_2 * s_2fc_2)) + (s_300_1 * s_300_1)))));	// 1697ac
				const double s_28c_2 = (float)(s_28c_1 * (Abil2Fsin(Angle * 0.5)));	// 1697c8
				const double s_288_2 = (float)(s_288_1 * (Abil2Fsin(Angle * 0.5)));	// 1697d8
				const double s_32c_4 = (float)(((Abil2Fsin(Angle * 0.5)) * s_284_1) + ((Abil2Fsin(Angle * 0.5)) * s_284_1));	// 1697f7
				const double s_324_3 = (float)((Abil2Fcos(Angle * 0.5)) + (Abil2Fcos(Angle * 0.5)));	// 1697ff
				const double s_328_3 = (float)((s_28c_2 + s_28c_2) * s_28c_2);	// 169813
				const double s_320_2 = (float)(s_288_2 * (s_288_2 + s_288_2));	// 169820
				const double s_1bc_1 = (float)(((Abil2Fsin(Angle * 0.5)) * s_284_1) * s_32c_4);	// 16982a
				const double s_1c0_1 = (float)((s_288_2 + s_288_2) * s_28c_2);	// 169838
				const double s_314_1 = (float)(s_32c_4 * s_28c_2);	// 16984a
				const double s_31c_1 = (float)(s_324_3 * s_28c_2);	// 169859
				const double s_318_1 = (float)(s_288_2 * s_32c_4);	// 169868
				const double s_32c_5 = (float)(s_288_2 * s_324_3);	// 169877
				const double s_118_1 = (float)(s_314_1 - s_32c_5);	// 1698a1
				const double s_154_1 = (float)(s_1c0_1 - (((Abil2Fsin(Angle * 0.5)) * s_284_1) * s_324_3));	// 1698b1
				const double s_150_1 = (float)(1.0 - (s_1bc_1 + s_328_3));	// 1698df
				const double s_14c_1 = (float)(s_318_1 + s_31c_1);	// 1698f9
				const double s_144_1 = (float)(s_32c_5 + s_314_1);	// 169913
				const double s_140_1 = (float)(s_318_1 - s_31c_1);	// 16992d
				const double s_13c_1 = (float)(1.0 - (s_320_2 + s_328_3));	// 16994d
				R00 = (float)(1.0 - (s_1bc_1 + s_320_2));	// 169961
				R01 = (float)((((Abil2Fsin(Angle * 0.5)) * s_284_1) * s_324_3) + s_1c0_1);	// 169965
				R02 = s_118_1;	R10 = s_154_1;	R11 = s_150_1;	// (copies 1698c3-16995d)
				R12 = s_14c_1;	R20 = s_144_1;	R21 = s_140_1;
				R22 = s_13c_1;
			}

			// The model's frame of the node (M), the node's own frame (L), the model's parent's axes (P, the identity
			// for a root); L's axes become the product of them with the turn.
			VCoords3 MC = Model->NodeGetCoords( true );
			VCoords3 L = Node->NodeGetCoords( false );
			double P00 = 1.0, P01 = 0.0, P02 = 0.0;
			double P10 = 0.0, P11 = 1.0, P12 = 0.0;
			double P20 = 0.0, P21 = 0.0, P22 = 1.0;
			if( REntNode* Parent = Abil2Tree( Model )->mParent )
			{
				VCoords3 PC = Parent->NodeGetCoords( true );
				P00 = PC.r.vX.x; P01 = PC.r.vX.y; P02 = PC.r.vX.z;
				P10 = PC.r.vY.x; P11 = PC.r.vY.y; P12 = PC.r.vY.z;
				P20 = PC.r.vZ.x; P21 = PC.r.vZ.y; P22 = PC.r.vZ.z;
			}
			const double M00 = MC.r.vX.x, M01 = MC.r.vX.y, M02 = MC.r.vX.z;
			const double M10 = MC.r.vY.x, M11 = MC.r.vY.y, M12 = MC.r.vY.z;
			const double M20 = MC.r.vZ.x, M21 = MC.r.vZ.y, M22 = MC.r.vZ.z;
			const double L00 = L.r.vX.x, L01 = L.r.vX.y, L02 = L.r.vX.z;
			const double L10 = L.r.vY.x, L11 = L.r.vY.y, L12 = L.r.vY.z;
			const double L20 = L.r.vZ.x, L21 = L.r.vZ.y, L22 = L.r.vZ.z;
			const double s_130_1 = (float)(((L21 * P12) + (L22 * P22)) + (L20 * P02));	// 169ace
			const double s_198_1 = (float)(((L11 * P11) + (L12 * P21)) + (L10 * P01));	// 169b2b
			const double s_194_1 = (float)(((L11 * P12) + (L12 * P22)) + (L10 * P02));	// 169b5d
			const double s_1a4_1 = (float)(((L01 * P11) + (L02 * P21)) + (P01 * L00));	// 169bba
			const double s_1a0_1 = (float)(((L01 * P12) + (L02 * P22)) + (P02 * L00));	// 169bec
			const double s_228_1 = (float)(((M00 * 0.0) + (M01 * 0.0)) + M02);	// 169c18
			const double s_31c_2 = (float)(M11 * 0.0);	// 169c2c
			const double s_224_1 = (float)((s_31c_2 + (M10 * 0.0)) + M12);	// 169c4a
			const double s_314_2 = (float)(M21 * 0.0);	// 169c5e
			const double s_328_4 = (float)(M20 * 0.0);	// 169c6f
			const double s_220_1 = (float)((M22 + s_328_4) + s_314_2);	// 169c82
			const double s_320_3 = (float)(M02 * 0.0);	// 169c96
			const double s_240_1 = (float)(((M00 * 0.0) + M01) + s_320_3);	// 169ca7
			const double s_318_2 = (float)(M12 * 0.0);	// 169cbb
			const double s_23c_1 = (float)(((M10 * 0.0) + M11) + s_318_2);	// 169cca
			const double s_238_1 = (float)((M21 + (M22 * 0.0)) + s_328_4);	// 169ceb
			const double s_210_1 = (float)(((M01 * 0.0) + M00) + s_320_3);	// 169cff
			const double s_20c_1 = (float)((s_31c_2 + M10) + s_318_2);	// 169d15
			const double s_208_1 = (float)((M20 + (M22 * 0.0)) + s_314_2);	// 169d29
			const double s_264_1 = (float)(((s_224_1 * (((L11 * P10) + (L12 * P20)) + (L10 * P00))) + (s_220_1 * (((L21 * P10) + (L22 * P20)) + (L20 * P00)))) + (s_228_1 * (((L00 * P00) + (L01 * P10)) + (L02 * P20))));	// 169d51
			const double s_260_1 = (float)(((s_1a4_1 * s_228_1) + (s_224_1 * s_198_1)) + (s_220_1 * (((L21 * P11) + (L22 * P21)) + (L20 * P01))));	// 169d81
			const double s_25c_1 = (float)(((s_1a0_1 * s_228_1) + (s_224_1 * s_194_1)) + (s_220_1 * s_130_1));	// 169db6
			const double s_24c_1 = (float)(((s_23c_1 * (((L11 * P10) + (L12 * P20)) + (L10 * P00))) + (s_238_1 * (((L21 * P10) + (L22 * P20)) + (L20 * P00)))) + (s_240_1 * (((L00 * P00) + (L01 * P10)) + (L02 * P20))));	// 169ddc
			const double s_248_1 = (float)(((s_1a4_1 * s_240_1) + (s_23c_1 * s_198_1)) + (s_238_1 * (((L21 * P11) + (L22 * P21)) + (L20 * P01))));	// 169e0c
			const double s_244_1 = (float)(((s_1a0_1 * s_240_1) + (s_23c_1 * s_194_1)) + (s_238_1 * s_130_1));	// 169e41
			const double s_12c_1 = (float)(((s_20c_1 * (((L11 * P10) + (L12 * P20)) + (L10 * P00))) + (s_208_1 * (((L21 * P10) + (L22 * P20)) + (L20 * P00)))) + (s_210_1 * (((L00 * P00) + (L01 * P10)) + (L02 * P20))));	// 169e67
			const double s_27c_1 = (float)(((R20 * s_25c_1) + (R10 * s_260_1)) + (s_264_1 * R00));	// 169ef2
			const double s_278_1 = (float)(((R01 * s_264_1) + (R21 * s_25c_1)) + (R11 * s_260_1));	// 169f1e
			const double s_274_1 = (float)(((R02 * s_264_1) + (R22 * s_25c_1)) + (R12 * s_260_1));	// 169f4a
			const double s_234_1 = (float)(((R20 * s_244_1) + (R10 * s_248_1)) + (s_24c_1 * R00));	// 169f76
			const double s_230_1 = (float)(((R01 * s_24c_1) + (R21 * s_244_1)) + (R11 * s_248_1));	// 169fa2
			const double s_22c_1 = (float)(((R02 * s_24c_1) + (R22 * s_244_1)) + (R12 * s_248_1));	// 169fce
			const double s_1b4_1 = (float)(((R20 * (((s_1a0_1 * s_210_1) + (s_20c_1 * s_194_1)) + (s_208_1 * s_130_1))) + (R10 * (((s_1a4_1 * s_210_1) + (s_20c_1 * s_198_1)) + (s_208_1 * (((L21 * P11) + (L22 * P21)) + (L20 * P01)))))) + (s_12c_1 * R00));	// 169ff0
			const double s_1b0_1 = (float)(((R01 * s_12c_1) + (R21 * (((s_1a0_1 * s_210_1) + (s_20c_1 * s_194_1)) + (s_208_1 * s_130_1)))) + (R11 * (((s_1a4_1 * s_210_1) + (s_20c_1 * s_198_1)) + (s_208_1 * (((L21 * P11) + (L22 * P21)) + (L20 * P01))))));	// 16a012
			const double s_270_1 = (float)(((M20 * s_1b4_1) + (M21 * s_234_1)) + (M22 * s_27c_1));	// 16a066
			const double s_26c_1 = (float)(((M20 * s_1b0_1) + (M21 * s_230_1)) + (M22 * s_278_1));	// 16a09b
			const double s_268_1 = (float)(((M20 * (((R02 * s_12c_1) + (R22 * (((s_1a0_1 * s_210_1) + (s_20c_1 * s_194_1)) + (s_208_1 * s_130_1)))) + (R12 * (((s_1a4_1 * s_210_1) + (s_20c_1 * s_198_1)) + (s_208_1 * (((L21 * P11) + (L22 * P21)) + (L20 * P01))))))) + (M21 * s_22c_1)) + (M22 * s_274_1));	// 16a0cb
			const double s_21c_1 = (float)(((M10 * s_1b4_1) + (M11 * s_234_1)) + (M12 * s_27c_1));	// 16a100
			const double s_218_1 = (float)(((M10 * s_1b0_1) + (M11 * s_230_1)) + (M12 * s_278_1));	// 16a135
			const double s_214_1 = (float)(((M10 * (((R02 * s_12c_1) + (R22 * (((s_1a0_1 * s_210_1) + (s_20c_1 * s_194_1)) + (s_208_1 * s_130_1)))) + (R12 * (((s_1a4_1 * s_210_1) + (s_20c_1 * s_198_1)) + (s_208_1 * (((L21 * P11) + (L22 * P21)) + (L20 * P01))))))) + (M11 * s_22c_1)) + (M12 * s_274_1));	// 16a165
			const double s_258_1 = (float)(((s_1b4_1 * M00) + (M01 * s_234_1)) + (M02 * s_27c_1));	// 16a19a
			const double s_254_1 = (float)(((s_1b0_1 * M00) + (s_230_1 * M01)) + (s_278_1 * M02));	// 16a1cf
			const double s_250_1 = (float)((((((R02 * s_12c_1) + (R22 * (((s_1a0_1 * s_210_1) + (s_20c_1 * s_194_1)) + (s_208_1 * s_130_1)))) + (R12 * (((s_1a4_1 * s_210_1) + (s_20c_1 * s_198_1)) + (s_208_1 * (((L21 * P11) + (L22 * P21)) + (L20 * P01)))))) * M00) + (s_22c_1 * M01)) + (s_274_1 * M02));	// 16a1fd
			const double s_10c_1 = (float)(((s_26c_1 * P21) + (s_268_1 * P22)) + (P20 * s_270_1));	// 16a285
			const double s_f4_1 = (float)(((s_218_1 * P21) + (s_214_1 * P22)) + (P20 * s_21c_1));	// 16a30d
			const double s_100_1 = (float)(((s_254_1 * P21) + (s_250_1 * P22)) + (P20 * s_258_1));	// 16a395
			const double s_190_1 = (float)(((s_250_1 * P02) + (s_254_1 * P01)) + (s_258_1 * P00));	// 16a39e
			const double s_18c_1 = (float)(((s_254_1 * P11) + (s_250_1 * P12)) + (P10 * s_258_1));	// 16a3a5
			const double s_184_1 = (float)(((s_214_1 * P02) + (s_218_1 * P01)) + (s_21c_1 * P00));	// 16a3bc
			const double s_180_1 = (float)(((s_218_1 * P11) + (s_214_1 * P12)) + (P10 * s_21c_1));	// 16a3ca
			const double s_178_1 = (float)(((s_268_1 * P02) + (s_26c_1 * P01)) + (s_270_1 * P00));	// 16a3dc
			const double s_174_1 = (float)(((s_26c_1 * P11) + (s_268_1 * P12)) + (P10 * s_270_1));	// 16a3f8
			L.r.vX.x = (float)s_190_1; L.r.vX.y = (float)s_18c_1; L.r.vX.z = (float)s_100_1;
			L.r.vY.x = (float)s_184_1; L.r.vY.y = (float)s_180_1; L.r.vY.z = (float)s_f4_1;
			L.r.vZ.x = (float)s_178_1; L.r.vZ.y = (float)s_174_1; L.r.vZ.z = (float)s_10c_1;
			Node->NodeSetCoords( L, false );
			if( Node==Root )
				break;
		}
	}
	return true;
}
GLM_HOOK_SYM( 0x10169390, "?AbilityEval@ANodeReach@GLM@@UAE_NXZ" )

/*-----------------------------------------------------------------------------
	ABoneRotator2.
-----------------------------------------------------------------------------*/

//
// The node "NodeName" turned by a rotation between StartRotation and EndRotation (roll/pitch/yaw in radians), at the
// share of the way its rate curve gives for the thread's time over FrameCount (kept within 0 and 1): each of the two
// rotations is three axis-angle rotations about constant axes made rows and multiplied, the two made quaternions and
// blended (slerp, weights 1 - F and F), and the node's own axes multiplied by the result. The process's blend is
// asked for and not used, as in the stock. The math is the stock's x87 code store by store (x87c.py -d: see
// GlmAbilities2Private.h), its multiplications by the constant axes' zeros kept. (Stock 0x10173690.)
//
bool ABoneRotator2::AbilityEval()
{
	REntEntity* Entity = Abil2Entity( mThread );
	if( !Entity )
		return false;
	REntNode* Node = Entity->EntityGetNodeNamed( Abil2Param( mParams, "NodeName" )->ValueGetString(), false );
	if( !Node )
		return false;
	float T = Abil2Round( mThread->ThreadGetTime() );
	mThread->ThreadGetProcess()->ProcessGetBlend();
	if( !(T >= mFrameCount) )
		T = (float)((double)T / mFrameCount);
	else
		T = 1.f;
	float F = Abil2Round( mRate.SplineEval( T ) );
	if( F < 0.f )
		F = 0.f;
	else if( F > 1.f )
		F = 1.f;
	const double SR0 = mStartRotation[0], SR1 = mStartRotation[1], SR2 = mStartRotation[2];
	const double ER0 = mEndRotation[0], ER1 = mEndRotation[1], ER2 = mEndRotation[2];

	// The start rotation's rows (s_48_1.., s_78_1.., s_88_1..) and the end rotation's (s_c0_4 and two kept in
	// registers, s_a8_3.., s_100_3..).
	const double s_124_1 = (float)(0.0 * (1.0 / Abil2SqrtD(1.0)));	// 1737a5
	const double s_11c_1 = (float)(1.0 / Abil2SqrtD(1.0));	// 1737ab
	const double s_128_1 = (float)(SR0 * 0.5);	// 1737b9
	const double s_130_4 = (float)(Abil2Fsin(SR0 * 0.5));	// 1737bf
	const double s_124_2 = (float)((Abil2Fsin(SR0 * 0.5)) * s_124_1);	// 1737c7
	const double s_130_5 = (float)((s_11c_1 * s_130_4) + (s_11c_1 * s_130_4));	// 1737e5
	const double s_128_2 = (float)(Abil2Fcos(s_128_1) + Abil2Fcos(s_128_1));	// 1737ed
	const double s_12c_2 = (float)((s_124_2 + s_124_2) * s_124_2);	// 1737fb
	const double s_114_1 = (float)(((0.0 * (1.0 / Abil2SqrtD(1.0))) * s_130_4) * (((0.0 * (1.0 / Abil2SqrtD(1.0))) * s_130_4) + ((0.0 * (1.0 / Abil2SqrtD(1.0))) * s_130_4)));	// 173803
	const double s_f0_1 = (float)((s_11c_1 * s_130_4) * s_130_5);	// 17380d
	const double s_ec_1 = (float)((((0.0 * (1.0 / Abil2SqrtD(1.0))) * s_130_4) + ((0.0 * (1.0 / Abil2SqrtD(1.0))) * s_130_4)) * s_124_2);	// 173815
	const double s_10c_1 = (float)(s_130_5 * s_124_2);	// 173821
	const double s_108_1 = (float)(s_128_2 * s_124_2);	// 17382d
	const double s_110_1 = (float)(((0.0 * (1.0 / Abil2SqrtD(1.0))) * s_130_4) * s_130_5);	// 173837
	const double s_130_6 = (float)(((0.0 * (1.0 / Abil2SqrtD(1.0))) * s_130_4) * s_128_2);	// 173841
	const double s_e4_1 = (float)(((s_11c_1 * s_130_4) * s_128_2) + s_ec_1);	// 17385d
	const double s_e0_1 = (float)(s_10c_1 - s_130_6);	// 173869
	const double s_f8_1 = (float)(s_110_1 + s_108_1);	// 173889
	const double s_90_1 = (float)(1.0 - (s_114_1 + s_12c_2));	// 1738ab
	const double s_10c_2 = (float)((s_ec_1 - ((s_11c_1 * s_130_4) * s_128_2)) * 0.0);	// 1738ba
	const double s_12c_3 = (float)((1.0 - (s_f0_1 + s_114_1)) * 0.0);	// 1738c6
	const double s_b4_1 = (float)((((1.0 - (s_f0_1 + s_114_1)) * 0.0) + s_10c_2) + (s_130_6 + s_10c_1));	// 1738d0
	const double s_f0_2 = (float)((1.0 - (s_f0_1 + s_12c_2)) * 0.0);	// 1738df
	const double s_114_2 = (float)(s_e4_1 * 0.0);	// 1738ed
	const double s_b0_1 = (float)(((s_e4_1 * 0.0) + (s_110_1 - s_108_1)) + s_f0_2);	// 1738f7
	const double s_ec_2 = (float)(s_f8_1 * 0.0);	// 173908
	const double s_108_2 = (float)(s_e0_1 * 0.0);	// 173916
	const double s_ac_1 = (float)((s_90_1 + s_108_2) + s_ec_2);	// 173929
	const double s_110_2 = (float)((s_130_6 + s_10c_1) * 0.0);	// 173938
	const double s_cc_1 = (float)((((s_130_6 + s_10c_1) * 0.0) + s_12c_3) + (s_ec_1 - ((s_11c_1 * s_130_4) * s_128_2)));	// 173942
	const double s_12c_4 = (float)((s_110_1 - s_108_1) * 0.0);	// 17394c
	const double s_c8_1 = (float)(((1.0 - (s_f0_1 + s_12c_2)) + s_12c_4) + s_114_2);	// 173958
	const double s_114_3 = (float)(s_90_1 * 0.0);	// 17396b
	const double s_c4_1 = (float)((s_f8_1 + s_114_3) + s_108_2);	// 17397b
	const double s_124_3 = (float)(1.0 / Abil2SqrtD(1.0));	// 1739aa
	const double s_120_1 = (float)((1.0 / Abil2SqrtD(1.0)) * 0.0);	// 1739b4
	const double s_12c_5 = (float)(SR1 * 0.5);	// 1739c0
	const double s_124_4 = (float)(s_124_3 * (Abil2Fsin(SR1 * 0.5)));	// 1739cc
	const double s_120_2 = (float)(s_120_1 * (Abil2Fsin(SR1 * 0.5)));	// 1739d6
	const double s_11c_2 = (float)(((1.0 / Abil2SqrtD(1.0)) * 0.0) * (Abil2Fsin(SR1 * 0.5)));	// 1739de
	const double s_130_7 = (float)(s_11c_2 + s_11c_2);	// 1739f6
	const double s_128_3 = (float)(Abil2Fcos(s_12c_5) + Abil2Fcos(s_12c_5));	// 1739fe
	const double s_f0_3 = (float)((s_124_4 + s_124_4) * s_124_4);	// 173a0c
	const double s_10c_3 = (float)(s_120_2 * (s_120_2 + s_120_2));	// 173a16
	const double s_114_4 = (float)(s_11c_2 * s_130_7);	// 173a22
	const double s_110_3 = (float)(s_128_3 * s_124_4);	// 173a3a
	const double s_108_3 = (float)(s_120_2 * s_130_7);	// 173a46
	const double s_12c_6 = (float)(s_11c_2 * s_128_3);	// 173a5a
	const double s_d8_1 = (float)(1.0 - (s_114_4 + s_10c_3));	// 173a6c
	const double s_d4_1 = (float)(s_12c_6 + ((s_120_2 + s_120_2) * s_124_4));	// 173a76
	const double s_d0_1 = (float)((s_130_7 * s_124_4) - (s_120_2 * s_128_3));	// 173a7e
	const double s_a8_1 = (float)(((s_120_2 + s_120_2) * s_124_4) - s_12c_6);	// 173a88
	const double s_a4_1 = (float)(1.0 - (s_114_4 + s_f0_3));	// 173a9d
	const double s_a0_1 = (float)(s_108_3 + s_110_3);	// 173aac
	const double s_100_1 = (float)((s_120_2 * s_128_3) + (s_130_7 * s_124_4));	// 173ab7
	const double s_f8_2 = (float)(1.0 - (s_10c_3 + s_f0_3));	// 173ad3
	const double s_c0_1 = (float)(((s_d8_1 * s_b4_1) + (s_ac_1 * s_100_1)) + (s_b0_1 * s_a8_1));	// 173aff
	const double s_bc_1 = (float)(((s_d4_1 * s_b4_1) + ((s_108_3 - s_110_3) * s_ac_1)) + (s_a4_1 * s_b0_1));	// 173b2c
	const double s_b8_1 = (float)(((s_d0_1 * s_b4_1) + (s_f8_2 * s_ac_1)) + (s_a0_1 * s_b0_1));	// 173b5b
	const double s_b4_2 = (float)(((s_d8_1 * s_cc_1) + (s_c4_1 * s_100_1)) + (s_c8_1 * s_a8_1));	// 173b81
	const double s_b0_2 = (float)(((s_c4_1 * (s_108_3 - s_110_3)) + (s_a4_1 * s_c8_1)) + (s_d4_1 * s_cc_1));	// 173ba5
	const double s_ac_2 = (float)(((s_f8_2 * s_c4_1) + (s_a0_1 * s_c8_1)) + (s_d0_1 * s_cc_1));	// 173bcb
	const double s_cc_2 = (float)(((s_d8_1 * ((s_110_2 + s_10c_2) + (1.0 - (s_f0_1 + s_114_1)))) + (((s_e0_1 + s_114_3) + s_ec_2) * s_100_1)) + (((s_e4_1 + s_12c_4) + s_f0_2) * s_a8_1));	// 173beb
	const double s_c8_2 = (float)((((s_108_3 - s_110_3) * ((s_e0_1 + s_114_3) + s_ec_2)) + (s_a4_1 * ((s_e4_1 + s_12c_4) + s_f0_2))) + (s_d4_1 * ((s_110_2 + s_10c_2) + (1.0 - (s_f0_1 + s_114_1)))));	// 173c04
	const double s_124_5 = (float)(0.0 * (1.0 / Abil2SqrtD(1.0)));	// 173c34
	const double s_120_3 = (float)(1.0 / Abil2SqrtD(1.0));	// 173c3a
	const double s_12c_7 = (float)(SR2 * 0.5);	// 173c46
	const double s_124_6 = (float)(s_124_5 * (Abil2Fsin(SR2 * 0.5)));	// 173c52
	const double s_120_4 = (float)(s_120_3 * (Abil2Fsin(SR2 * 0.5)));	// 173c5c
	const double s_130_8 = (float)(((0.0 * (1.0 / Abil2SqrtD(1.0))) * (Abil2Fsin(SR2 * 0.5))) + ((0.0 * (1.0 / Abil2SqrtD(1.0))) * (Abil2Fsin(SR2 * 0.5))));	// 173c72
	const double s_128_4 = (float)(Abil2Fcos(s_12c_7) + Abil2Fcos(s_12c_7));	// 173c7a
	const double s_ec_3 = (float)((s_124_6 + s_124_6) * s_124_6);	// 173c88
	const double s_f0_4 = (float)(s_120_4 * (s_120_4 + s_120_4));	// 173c92
	const double s_12c_8 = (float)(((0.0 * (1.0 / Abil2SqrtD(1.0))) * (Abil2Fsin(SR2 * 0.5))) * s_130_8);	// 173c9c
	const double s_108_4 = (float)(s_130_8 * s_124_6);	// 173cac
	const double s_10c_4 = (float)(s_128_4 * s_124_6);	// 173cb8
	const double s_110_4 = (float)(s_120_4 * s_130_8);	// 173cc4
	const double s_114_5 = (float)(s_120_4 * s_128_4);	// 173cd0
	const double s_d8_2 = (float)(1.0 - (s_12c_8 + s_f0_4));	// 173ce8
	const double s_d4_2 = (float)((((0.0 * (1.0 / Abil2SqrtD(1.0))) * (Abil2Fsin(SR2 * 0.5))) * s_128_4) + ((s_120_4 + s_120_4) * s_124_6));	// 173cf0
	const double s_d0_2 = (float)(s_108_4 - s_114_5);	// 173cfc
	const double s_e0_2 = (float)(s_110_4 + s_10c_4);	// 173d18
	const double s_fc_1 = (float)(s_110_4 - s_10c_4);	// 173d2c
	const double s_f8_3 = (float)(1.0 - (s_f0_4 + s_ec_3));	// 173d3e
	const double s_88_1 = (float)(((s_b8_1 * (s_114_5 + s_108_4)) + (s_bc_1 * (((s_120_4 + s_120_4) * s_124_6) - (((0.0 * (1.0 / Abil2SqrtD(1.0))) * (Abil2Fsin(SR2 * 0.5))) * s_128_4)))) + (s_d8_2 * s_c0_1));	// 173d63
	const double s_84_1 = (float)(((s_fc_1 * s_b8_1) + ((1.0 - (s_12c_8 + s_ec_3)) * s_bc_1)) + (s_d4_2 * s_c0_1));	// 173d8d
	const double s_80_1 = (float)(((s_f8_3 * s_b8_1) + (s_e0_2 * s_bc_1)) + (s_d0_2 * s_c0_1));	// 173db9
	const double s_78_1 = (float)(((s_ac_2 * (s_114_5 + s_108_4)) + (s_b0_2 * (((s_120_4 + s_120_4) * s_124_6) - (((0.0 * (1.0 / Abil2SqrtD(1.0))) * (Abil2Fsin(SR2 * 0.5))) * s_128_4)))) + (s_d8_2 * s_b4_2));	// 173de1
	const double s_74_1 = (float)(((s_fc_1 * s_ac_2) + ((1.0 - (s_12c_8 + s_ec_3)) * s_b0_2)) + (s_d4_2 * s_b4_2));	// 173e0b
	const double s_70_1 = (float)(((s_f8_3 * s_ac_2) + (s_e0_2 * s_b0_2)) + (s_d0_2 * s_b4_2));	// 173e37
	const double s_48_1 = (float)((((((s_f8_2 * ((s_e0_1 + s_114_3) + s_ec_2)) + (s_a0_1 * ((s_e4_1 + s_12c_4) + s_f0_2))) + (s_d0_1 * ((s_110_2 + s_10c_2) + (1.0 - (s_f0_1 + s_114_1))))) * (s_114_5 + s_108_4)) + (s_c8_2 * (((s_120_4 + s_120_4) * s_124_6) - (((0.0 * (1.0 / Abil2SqrtD(1.0))) * (Abil2Fsin(SR2 * 0.5))) * s_128_4)))) + (s_d8_2 * s_cc_2));	// 173e54
	const double s_44_1 = (float)(((s_fc_1 * (((s_f8_2 * ((s_e0_1 + s_114_3) + s_ec_2)) + (s_a0_1 * ((s_e4_1 + s_12c_4) + s_f0_2))) + (s_d0_1 * ((s_110_2 + s_10c_2) + (1.0 - (s_f0_1 + s_114_1)))))) + ((1.0 - (s_12c_8 + s_ec_3)) * s_c8_2)) + (s_d4_2 * s_cc_2));	// 173e75
	const double s_40_1 = (float)(((s_f8_3 * (((s_f8_2 * ((s_e0_1 + s_114_3) + s_ec_2)) + (s_a0_1 * ((s_e4_1 + s_12c_4) + s_f0_2))) + (s_d0_1 * ((s_110_2 + s_10c_2) + (1.0 - (s_f0_1 + s_114_1)))))) + (s_e0_2 * s_c8_2)) + (s_d0_2 * s_cc_2));	// 173e98
	const double s_124_7 = (float)(0.0 * (1.0 / Abil2SqrtD(1.0)));	// 173eae
	const double s_120_5 = (float)(0.0 * (1.0 / Abil2SqrtD(1.0)));	// 173eb2
	const double s_12c_9 = (float)(ER0 * 0.5);	// 173ebe
	const double s_124_8 = (float)(s_124_7 * (Abil2Fsin(ER0 * 0.5)));	// 173eca
	const double s_120_6 = (float)(s_120_5 * (Abil2Fsin(ER0 * 0.5)));	// 173ed4
	const double s_130_9 = (float)(((1.0 / Abil2SqrtD(1.0)) * (Abil2Fsin(ER0 * 0.5))) + ((1.0 / Abil2SqrtD(1.0)) * (Abil2Fsin(ER0 * 0.5))));	// 173eea
	const double s_128_5 = (float)(Abil2Fcos(s_12c_9) + Abil2Fcos(s_12c_9));	// 173ef2
	const double s_ec_4 = (float)((s_124_8 + s_124_8) * s_124_8);	// 173f00
	const double s_f0_5 = (float)(s_120_6 * (s_120_6 + s_120_6));	// 173f0a
	const double s_12c_10 = (float)(((1.0 / Abil2SqrtD(1.0)) * (Abil2Fsin(ER0 * 0.5))) * s_130_9);	// 173f14
	const double s_108_5 = (float)(s_130_9 * s_124_8);	// 173f24
	const double s_10c_5 = (float)(s_128_5 * s_124_8);	// 173f30
	const double s_110_5 = (float)(s_120_6 * s_130_9);	// 173f3c
	const double s_114_6 = (float)(s_120_6 * s_128_5);	// 173f48
	const double s_100_2 = (float)(1.0 - (s_12c_10 + s_f0_5));	// 173f60
	const double s_fc_2 = (float)((((1.0 / Abil2SqrtD(1.0)) * (Abil2Fsin(ER0 * 0.5))) * s_128_5) + ((s_120_6 + s_120_6) * s_124_8));	// 173f68
	const double s_f8_4 = (float)(s_108_5 - s_114_6);	// 173f74
	const double s_e0_3 = (float)(s_110_5 + s_10c_5);	// 173f90
	const double s_90_2 = (float)(1.0 - (s_f0_5 + s_ec_4));	// 173fb2
	const double s_110_6 = (float)((((s_120_6 + s_120_6) * s_124_8) - (((1.0 / Abil2SqrtD(1.0)) * (Abil2Fsin(ER0 * 0.5))) * s_128_5)) * 0.0);	// 173fc1
	const double s_c0_2 = (float)(((s_114_6 + s_108_5) + (s_100_2 * 0.0)) + s_110_6);	// 173fd7
	const double s_f0_6 = (float)((1.0 - (s_12c_10 + s_ec_4)) * 0.0);	// 173fe6
	const double s_12c_11 = (float)(s_fc_2 * 0.0);	// 173ff4
	const double s_bc_2 = (float)(((s_110_5 - s_10c_5) + s_12c_11) + s_f0_6);	// 174002
	const double s_ec_5 = (float)(s_e0_3 * 0.0);	// 174013
	const double s_114_7 = (float)(s_f8_4 * 0.0);	// 174021
	const double s_b8_2 = (float)((s_90_2 + s_114_7) + s_ec_5);	// 174034
	const double s_108_6 = (float)((s_114_6 + s_108_5) * 0.0);	// 174043
	const double s_cc_3 = (float)(((((s_120_6 + s_120_6) * s_124_8) - (((1.0 / Abil2SqrtD(1.0)) * (Abil2Fsin(ER0 * 0.5))) * s_128_5)) + s_108_6) + (s_100_2 * 0.0));	// 17404f
	const double s_10c_6 = (float)((s_110_5 - s_10c_5) * 0.0);	// 17405d
	const double s_c4_2 = (float)((s_e0_3 + (s_90_2 * 0.0)) + s_114_7);	// 174080
	const double s_e8_1 = (float)((s_100_2 + s_108_6) + s_110_6);	// 174090
	const double s_e4_2 = (float)((s_fc_2 + s_10c_6) + s_f0_6);	// 1740a0
	const double s_124_9 = (float)(1.0 / Abil2SqrtD(1.0));	// 1740b1
	const double s_120_7 = (float)((1.0 / Abil2SqrtD(1.0)) * 0.0);	// 1740bb
	const double s_12c_12 = (float)(ER1 * 0.5);	// 1740c7
	const double s_124_10 = (float)(s_124_9 * (Abil2Fsin(ER1 * 0.5)));	// 1740d3
	const double s_120_8 = (float)(s_120_7 * (Abil2Fsin(ER1 * 0.5)));	// 1740dd
	const double s_130_10 = (float)((((1.0 / Abil2SqrtD(1.0)) * 0.0) * (Abil2Fsin(ER1 * 0.5))) + (((1.0 / Abil2SqrtD(1.0)) * 0.0) * (Abil2Fsin(ER1 * 0.5))));	// 1740f3
	const double s_128_6 = (float)(Abil2Fcos(s_12c_12) + Abil2Fcos(s_12c_12));	// 1740fb
	const double s_ec_6 = (float)((s_124_10 + s_124_10) * s_124_10);	// 174109
	const double s_f0_7 = (float)(s_120_8 * (s_120_8 + s_120_8));	// 174113
	const double s_12c_13 = (float)(s_130_10 * (((1.0 / Abil2SqrtD(1.0)) * 0.0) * (Abil2Fsin(ER1 * 0.5))));	// 17411d
	const double s_108_7 = (float)(s_130_10 * s_124_10);	// 17412d
	const double s_10c_7 = (float)(s_128_6 * s_124_10);	// 174139
	const double s_110_7 = (float)(s_130_10 * s_120_8);	// 174145
	const double s_114_8 = (float)(s_128_6 * s_120_8);	// 174151
	const double s_d8_3 = (float)(1.0 - (s_12c_13 + s_f0_7));	// 174169
	const double s_d4_3 = (float)((s_128_6 * (((1.0 / Abil2SqrtD(1.0)) * 0.0) * (Abil2Fsin(ER1 * 0.5)))) + ((s_120_8 + s_120_8) * s_124_10));	// 174171
	const double s_d0_3 = (float)(s_108_7 - s_114_8);	// 17417d
	const double s_90_3 = (float)(s_110_7 + s_10c_7);	// 17419f
	const double s_fc_3 = (float)(s_110_7 - s_10c_7);	// 1741b6
	const double s_f8_5 = (float)(1.0 - (s_f0_7 + s_ec_6));	// 1741c8
	const double s_a8_2 = (float)(((s_d8_3 * s_c0_2) + ((s_114_8 + s_108_7) * s_b8_2)) + ((((s_120_8 + s_120_8) * s_124_10) - (s_128_6 * (((1.0 / Abil2SqrtD(1.0)) * 0.0) * (Abil2Fsin(ER1 * 0.5))))) * s_bc_2));	// 1741ed
	const double s_a4_2 = (float)(((s_c0_2 * s_d4_3) + (s_fc_3 * s_b8_2)) + ((1.0 - (s_12c_13 + s_ec_6)) * s_bc_2));	// 174217
	const double s_a0_2 = (float)(((s_c0_2 * s_d0_3) + (s_f8_5 * s_b8_2)) + (s_90_3 * s_bc_2));	// 174246
	const double s_c0_3 = (float)(((s_d8_3 * s_cc_3) + ((s_114_8 + s_108_7) * s_c4_2)) + ((((s_120_8 + s_120_8) * s_124_10) - (s_128_6 * (((1.0 / Abil2SqrtD(1.0)) * 0.0) * (Abil2Fsin(ER1 * 0.5))))) * (((1.0 - (s_12c_10 + s_ec_4)) + s_10c_6) + s_12c_11)));	// 174263
	const double s_bc_3 = (float)(((s_cc_3 * s_d4_3) + (s_fc_3 * s_c4_2)) + ((1.0 - (s_12c_13 + s_ec_6)) * (((1.0 - (s_12c_10 + s_ec_4)) + s_10c_6) + s_12c_11)));	// 174289
	const double s_b8_3 = (float)(((s_cc_3 * s_d0_3) + (s_f8_5 * s_c4_2)) + (s_90_3 * (((1.0 - (s_12c_10 + s_ec_4)) + s_10c_6) + s_12c_11)));	// 1742ad
	const double s_b4_3 = (float)(((s_d8_3 * s_e8_1) + ((s_114_8 + s_108_7) * (((s_90_2 * 0.0) + s_f8_4) + s_ec_5))) + ((((s_120_8 + s_120_8) * s_124_10) - (s_128_6 * (((1.0 / Abil2SqrtD(1.0)) * 0.0) * (Abil2Fsin(ER1 * 0.5))))) * s_e4_2));	// 1742cc
	const double s_b0_3 = (float)(((s_e8_1 * s_d4_3) + (s_fc_3 * (((s_90_2 * 0.0) + s_f8_4) + s_ec_5))) + ((1.0 - (s_12c_13 + s_ec_6)) * s_e4_2));	// 1742eb
	const double s_ac_3 = (float)(((s_e8_1 * s_d0_3) + (s_f8_5 * (((s_90_2 * 0.0) + s_f8_4) + s_ec_5))) + (s_90_3 * s_e4_2));	// 17430f
	const double s_124_11 = (float)(0.0 * (1.0 / Abil2SqrtD(1.0)));	// 174322
	const double s_120_9 = (float)(1.0 / Abil2SqrtD(1.0));	// 174328
	const double s_124_12 = (float)(s_124_11 * (Abil2Fsin(ER2 * 0.5)));	// 174340
	const double s_120_10 = (float)(s_120_9 * (Abil2Fsin(ER2 * 0.5)));	// 17434a
	const double s_11c_3 = (float)((Abil2Fsin(ER2 * 0.5)) * (0.0 * (1.0 / Abil2SqrtD(1.0))));	// 174350
	const double s_130_11 = (float)(s_11c_3 + s_11c_3);	// 174364
	const double s_128_7 = (float)((Abil2Fcos(ER2 * 0.5)) + (Abil2Fcos(ER2 * 0.5)));	// 17436c
	const double s_10c_8 = (float)((s_124_12 + s_124_12) * s_124_12);	// 17437a
	const double s_110_8 = (float)(s_120_10 * (s_120_10 + s_120_10));	// 174384
	const double s_12c_15 = (float)(s_130_11 * s_11c_3);	// 174390
	const double s_108_8 = (float)(s_128_7 * s_124_12);	// 1743a8
	const double s_114_9 = (float)(s_130_11 * s_120_10);	// 1743b4
	const double s_d8_4 = (float)(1.0 - (s_12c_15 + s_110_8));	// 1743d6
	const double s_d4_4 = (float)((s_128_7 * s_11c_3) + ((s_120_10 + s_120_10) * s_124_12));	// 1743de
	const double s_d0_4 = (float)((s_130_11 * s_124_12) - (s_128_7 * s_120_10));	// 1743e6
	const double s_cc_4 = (float)(((s_120_10 + s_120_10) * s_124_12) - (s_128_7 * s_11c_3));	// 1743ee
	const double s_c8_3 = (float)(1.0 - (s_12c_15 + s_10c_8));	// 174402
	const double s_c4_3 = (float)(s_114_9 + s_108_8);	// 17440e
	const double s_90_4 = (float)(1.0 - (s_110_8 + s_10c_8));	// 17442a
	const double s_100_3 = (float)(((s_d8_4 * s_a8_2) + (((s_128_7 * s_120_10) + (s_130_11 * s_124_12)) * s_a0_2)) + (s_cc_4 * s_a4_2));	// 174454
	const double s_fc_4 = (float)(((s_a8_2 * s_d4_4) + ((s_114_9 - s_108_8) * s_a0_2)) + (s_c8_3 * s_a4_2));	// 17447b
	const double s_f8_6 = (float)(((s_a8_2 * s_d0_4) + (s_90_4 * s_a0_2)) + (s_c4_3 * s_a4_2));	// 1744a7
	const double s_a8_3 = (float)(((s_d8_4 * s_c0_3) + (((s_128_7 * s_120_10) + (s_130_11 * s_124_12)) * s_b8_3)) + (s_cc_4 * s_bc_3));	// 1744ce
	const double s_a4_3 = (float)(((s_c0_3 * s_d4_4) + ((s_114_9 - s_108_8) * s_b8_3)) + (s_c8_3 * s_bc_3));	// 1744f8
	const double s_a0_3 = (float)(((s_c0_3 * s_d0_4) + (s_90_4 * s_b8_3)) + (s_c4_3 * s_bc_3));	// 174527
	const double s_c0_4 = (float)(((s_d8_4 * s_b4_3) + (((s_128_7 * s_120_10) + (s_130_11 * s_124_12)) * s_ac_3)) + (s_cc_4 * s_b0_3));	// 174553
	const double E01 = ((s_b4_3 * s_d4_4) + ((s_114_9 - s_108_8) * s_ac_3)) + (s_c8_3 * s_b0_3);	// (registers)
	const double E02 = ((s_b4_3 * s_d0_4) + (s_90_4 * s_ac_3)) + (s_c4_3 * s_b0_3);

	// Both made quaternions: the rows made unit vectors (the start's copy sums the squares z, y, x, the end's x, z, y).
	double U[3][3], Q1[4], Q2[4];
	Abil2UnitRowD( s_48_1, s_44_1, s_40_1, SUM3_ZYX, U[0] );	// 174609
	Abil2UnitRowD( s_78_1, s_74_1, s_70_1, SUM3_ZYX, U[1] );
	Abil2UnitRowD( s_88_1, s_84_1, s_80_1, SUM3_ZYX, U[2] );
	Abil2RowsQuatD( U, Q1, false );	// 174702
	Abil2UnitRowD( s_c0_4, E01, E02, SUM3_XZY, U[0] );	// 1748a4
	Abil2UnitRowD( s_a8_3, s_a4_3, s_a0_3, SUM3_XZY, U[1] );
	Abil2UnitRowD( s_100_3, s_fc_4, s_f8_6, SUM3_XZY, U[2] );
	Abil2RowsQuatD( U, Q2, true );	// 174976

	// The blend (inline; 174ad2-174e74): the start itself when every component is within 1e-3.
	const double WA = (float)(1.0 - F);
	const double x1 = Q1[0], y1 = Q1[1], z1 = Q1[2], w1 = Q1[3];
	const double x2 = Q2[0], y2 = Q2[1], z2 = Q2[2], w2 = Q2[3];
	double Qx, Qy, Qz, Qw;
	if( Abil2Abs( (float)(w1 - w2) ) <= ABIL2_EPSILON && Abil2Abs( (float)(x1 - x2) ) <= ABIL2_EPSILON
	&&	Abil2Abs( (float)(y1 - y2) ) <= ABIL2_EPSILON && Abil2Abs( (float)(z1 - z2) ) <= ABIL2_EPSILON )
	{
		Qx = x1;
		Qy = y1;
		Qz = z1;
		Qw = w1;
	}
	else
	{
		// The end turned to the start's side (C).
		const double Cos = (((x1 * x2) + (z2 * z1)) + (y2 * y1)) + (w2 * w1);
		double CosF = (float)Cos;
		double Cx = (float)x2, Cy = y2, Cz = z2, Cw = w2;
		if( Cos < 0.0 )
		{
			CosF = -CosF;
			Cx = (float)-x2;
			Cy = -y2;
			Cz = -z2;
			Cw = -w2;
		}
		bool Slerped = false;
		if( 1.0 - CosF > ABIL2_EPSILON )
		{
			const double Angle = Abil2Acos( CosF );
			const double AngleF = (float)Angle;
			if( Angle >= ABIL2_EPSILON && (double)ABIL2_PI - AngleF >= ABIL2_EPSILON && _finite( AngleF ) )
			{
				const double Inv = 1.0 / Abil2Fsin( AngleF );
				const double SA = Abil2Fsin( AngleF * WA ) * Inv;
				const double SB = Abil2Fsin( AngleF * F ) * Inv;
				Qw = (float)((Cw * SB) + (w1 * SA));
				const double TX = (float)(Cx * SB), TY = (float)(Cy * SB), TZ = (float)(Cz * SB);
				const double AX = (float)(x1 * SA), AY = (float)(y1 * SA);
				Qx = (float)(AX + TX);
				Qy = (float)(AY + TY);
				Qz = (float)((z1 * SA) + TZ);
				Slerped = true;
			}
		}
		if( !Slerped )
		{
			// A straight blend made unit.
			const double W = (Cw * F) + (w1 * WA);
			const double X = (float)((WA * x1) + (Cx * F));
			const double Y = (float)(y1 * WA) + (Cy * F);
			const double Z = (float)(z1 * WA) + (float)(Cz * F);
			const double Inv = (float)(1.0 / Abil2SqrtD( (((Z * Z) + (Y * Y)) + (X * X)) + (W * W) ));
			Qx = (float)(X * Inv);
			Qy = (float)(Y * Inv);
			Qz = (float)(Z * Inv);
			Qw = (float)(W * Inv);
		}
	}

	// The node's own axes (L) times the rows of the blend.
	VCoords3 L = Node->NodeGetCoords( false );
	const double L00 = L.r.vX.x, L01 = L.r.vX.y, L02 = L.r.vX.z;
	const double L10 = L.r.vY.x, L11 = L.r.vY.y, L12 = L.r.vY.z;
	const double L20 = L.r.vZ.x, L21 = L.r.vZ.y, L22 = L.r.vZ.z;
	const double s_130_15 = (float)(Qw + Qw);	// 174e97
	const double s_10c_9 = (float)((Qx + Qx) * Qx);	// 174ea5
	const double s_110_9 = (float)(Qy * (Qy + Qy));	// 174eaf
	const double s_12c_16 = (float)(Qz * (Qz + Qz));	// 174eb9
	const double s_104_10 = (float)((Qy + Qy) * Qx);	// 174ec3
	const double s_114_10 = (float)(Qx * (Qz + Qz));	// 174ecd
	const double s_108_9 = (float)(s_130_15 * Qx);	// 174ed9
	const double s_100_7 = (float)(1.0 - (s_12c_16 + s_110_9));	// 174eff
	const double s_fc_8 = (float)(s_104_10 + (Qz * s_130_15));	// 174f09
	const double s_f8_11 = (float)(s_114_10 - (Qy * s_130_15));	// 174f13
	const double s_78_2 = (float)(s_104_10 - (Qz * s_130_15));	// 174f1d
	const double s_74_2 = (float)(1.0 - (s_12c_16 + s_10c_9));	// 174f34
	const double s_70_2 = (float)(((Qz + Qz) * Qy) + s_108_9);	// 174f41
	const double s_88_4 = (float)((Qy * s_130_15) + s_114_10);	// 174f4c
	const double s_84_4 = (float)(((Qz + Qz) * Qy) - s_108_9);	// 174f57
	const double s_80_4 = (float)(1.0 - (s_110_9 + s_10c_9));	// 174f6c
	const double s_40_2 = (float)(((L22 * s_80_4) + (L21 * s_70_2)) + (L20 * s_f8_11));	// 174ff4
	const double s_e0_9 = (float)(((L12 * s_80_4) + (L11 * s_70_2)) + (L10 * s_f8_11));	// 17507c
	const double s_90_8 = (float)(((s_f8_11 * L00) + (L02 * s_80_4)) + (L01 * s_70_2));	// 175101
	const double s_3c_1 = (float)(((L02 * s_88_4) + (L01 * s_78_2)) + (L00 * s_100_7));	// 17510a
	const double s_38_1 = (float)(((s_fc_8 * L00) + (L02 * s_84_4)) + (L01 * s_74_2));	// 175118
	const double s_30_1 = (float)(((L12 * s_88_4) + (L11 * s_78_2)) + (L10 * s_100_7));	// 17512c
	const double s_2c_1 = (float)(((L12 * s_84_4) + (L11 * s_74_2)) + (L10 * s_fc_8));	// 17513a
	const double s_24_1 = (float)(((L22 * s_88_4) + (L21 * s_78_2)) + (L20 * s_100_7));	// 17514c
	const double s_20_1 = (float)(((L22 * s_84_4) + (L21 * s_74_2)) + (L20 * s_fc_8));	// 175161
	L.r.vX.x = (float)s_3c_1; L.r.vX.y = (float)s_38_1; L.r.vX.z = (float)s_90_8;
	L.r.vY.x = (float)s_30_1; L.r.vY.y = (float)s_2c_1; L.r.vY.z = (float)s_e0_9;
	L.r.vZ.x = (float)s_24_1; L.r.vZ.y = (float)s_20_1; L.r.vZ.z = (float)s_40_2;
	Node->NodeSetCoords( L, false );
	return true;
}
GLM_HOOK_SYM( 0x10173690, "?AbilityEval@ABoneRotator2@GLM@@UAE_NXZ" )

} // namespace GLM
