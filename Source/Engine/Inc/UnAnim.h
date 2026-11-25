/*=============================================================================
	UnAnim.h: 

	Revision history:
		* Created by Erik de Neve
		* Moved FMeshAnimNotify/FMeshAnimSeq from UnMesh.h to UnAnim.h
=============================================================================*/

#if SUPPORTS_PRAGMA_PACK
#pragma pack (push,4)
#endif


/*-----------------------------------------------------------------------------
	FMeshAnimNotify.
-----------------------------------------------------------------------------*/

// An actor notification event associated with an animation sequence.
// (The retail game's: a time and the name of the actor function to call, 8 bytes. It has no notify objects.)
struct FMeshAnimNotify
{
	FLOAT	Time;						// Time to occur, 0.0-1.0.
	FName	Function;					// Name of the actor function to call.
	friend FArchive &operator<<( FArchive& Ar, FMeshAnimNotify& N );

	FMeshAnimNotify()
		: Time(0.0), Function(NAME_None) {}
};

/*-----------------------------------------------------------------------------
	FMeshAnimSeq.
-----------------------------------------------------------------------------*/

// Information about one animation sequence associated with a mesh,
// a group of contiguous frames.
// (The retail game's: 60 bytes, as the stock serializer 0x10438280 and constructor 0x10438320 lay it out. The
// five names after Groups are Legend's: the mesh instances' AnimGetSlotName, AnimGetBaseName, AnimGetVersionName
// and AnimGetExtInfoName return them - stock ULodMeshInstance, 0x103bc630 on.)
struct FMeshAnimSeq
{
	FName					Name;			// 0x00: Sequence's name.
	TArray<FName>			Groups;			// 0x04: Groups.
	FName					SlotName;		// 0x10
	FName					BaseName;		// 0x14
	FName					VersionName;	// 0x18
	FName					ExtInfoName[2];	// 0x1c: 0 the weapon's, 1 the posture's (Golem: "AnimWeaponExt", "AnimPostureExt")
	INT						StartFrame;		// 0x24: Starting frame number.
	INT						NumFrames;		// 0x28: Number of frames in sequence.
	FLOAT					Rate;			// 0x2c: Playback rate in frames per second.
	TArray<FMeshAnimNotify> Notifys;		// 0x30: Notifications.

	void AddGroup(FName NewGroup)
	{
		if( NewGroup != NAME_None )
			Groups.AddUniqueItem(NewGroup);
	}

	friend FArchive &operator<<( FArchive& Ar, FMeshAnimSeq& A );

	FMeshAnimSeq()
		: Name(NAME_None), Groups(), SlotName(NAME_None), BaseName(NAME_None), VersionName(NAME_None), StartFrame(0), NumFrames(0), Rate(30.0f), Notifys()
	{
		ExtInfoName[0] = ExtInfoName[1] = NAME_None;
	}

	void Erase()
	{
		guard(FMeshAnimSeq::Erase);
		Groups.Empty();
		Notifys.Empty();		
		unguard;
	}	
};
#if U2_STOCK_ABI
static_assert( sizeof(FMeshAnimNotify)==8 && sizeof(FMeshAnimSeq)==0x3c && __builtin_offsetof(FMeshAnimSeq,Notifys)==0x30, "the retail layout" );
#endif


/*-----------------------------------------------------------------------------
FAnimRep
struct used for replicating animation information to net clients
*/
struct FAnimRep
{
	FName AnimSequence;
	UBOOL bAnimLoop:1 GCC_PACK(4);
	BYTE AnimRate GCC_PACK(4);
	BYTE AnimFrame;
	BYTE TweenRate;
};

#if SUPPORTS_PRAGMA_PACK
#pragma pack (pop)
#endif

/*----------------------------------------------------------------------------
	The End.
----------------------------------------------------------------------------*/

