/*=============================================================================
	U2Structs.h: the script structs of the retail U2 package that the script
	does not mark native, so the header exporter leaves them out, and that the
	stock U2.dll exports with constructors of their own. Included by
	Retail/U2Classes.h in front of the class that uses them.
=============================================================================*/

// U2.SoundTable.SoundInfoT: a sound of a voice package and the slot it is for.
struct U2_API FSoundInfoT
{
	FString SoundString;		// name for actual sound to play
	BYTE SoundTableSlot;		// sound category (can have multiple sounds per slot)
	BITFIELD bPlayed:1 GCC_PACK(4);	// this sound has been already played (for LRU) (a unit of its own, as Visual C++ lays it out)

	// Decompiled (0x100020c0).
	FSoundInfoT()
	{
		bPlayed = 0;
		SoundTableSlot = 0;
	}
	// Decompiled (0x100020e0).
	FSoundInfoT( FString InSoundString, BYTE InSoundTableSlot )
	:	SoundString( InSoundString )
	,	SoundTableSlot( InSoundTableSlot )
	{
		bPlayed = 0;
	}
};
#if U2_STOCK_ABI
static_assert( sizeof(FSoundInfoT)==20 && __builtin_offsetof(FSoundInfoT,SoundTableSlot)==12, "the retail layout of SoundInfoT" );
#endif
