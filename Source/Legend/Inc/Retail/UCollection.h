/*=============================================================================
	UCollection.h: the C++ part of the retail Legend package's Collection,
	included into the class by Retail/LegendClasses.h.

	Written from the stock Legend.dll: a public constructor and the two
	functions the script's natives call (slots 28 and 29 of the table), for
	children to replace.
=============================================================================*/

	// Constructor.
	UCollection() {}

	// UCollection interface.
	virtual UBOOL GetItemAt( UObject*& Item, INT ItemIndex );
	virtual UBOOL GetItemCount( INT& CurrentItemCount );
