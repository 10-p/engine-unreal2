/*=============================================================================
	UCollection.cpp: the retail Legend package's Collection, rewritten from the
	stock Legend.dll (see Legend.cpp).

	An abstract list of objects for script: the natives call two functions
	that a native child class is to replace. The retail game has none (the
	only child in its scripts is Legend's own Path, a script class), so no
	stock DLL holds another body for them.
=============================================================================*/

#include "Legend.h"

IMPLEMENT_CLASS(UCollection);

// Decompiled (0x10005350).
void UCollection::execGetItemCount( FFrame& Stack, RESULT_DECL )
{
	guard(UCollection::execGetItemCount);
	P_GET_INT_REF(CurrentItemCount);
	P_FINISH;
	*(UBOOL*)Result = GetItemCount( *CurrentItemCount );
	unguard;
}

// Decompiled (0x10005480).
void UCollection::execGetItemAt( FFrame& Stack, RESULT_DECL )
{
	guard(UCollection::execGetItemAt);
	P_GET_OBJECT_REF(UObject,Item);
	P_GET_INT(ItemIndex);
	P_FINISH;
	*(UBOOL*)Result = GetItemAt( *Item, ItemIndex );
	unguard;
}

// Decompiled (0x100055f0, 0x10005600): nothing here, no item.
UBOOL UCollection::GetItemAt( UObject*& Item, INT ItemIndex )
{
	return 0;
}
UBOOL UCollection::GetItemCount( INT& CurrentItemCount )
{
	return 0;
}
