/*=============================================================================
	U2DialogStructs.h: the script structs of Dialog.uc that the script does not
	mark native, so the header exporter leaves them out. The stock DLL exports
	their constructors, copy constructors, assignments and destructors, so the
	retail source declared them by hand as here. The layout is the one the
	running retail game reports (analysis/layout/layout-retail.txt).

	Ending is a byte in script (an enum variable) with three bytes of padding
	after it. The stock code reads and writes all four bytes (SetAbortNodeCurrent
	compares the whole word, SetAbortNode stores it), so the retail declaration
	had the enum type there, and so does this one.
=============================================================================*/

// U2Dialog.Dialog.AbortMapT: the dialog to use when a conversation with Speaker ends in the way Ending says.
struct U2DIALOG_API FAbortMapT
{
	FString Speaker;
	EDialogEnding Ending;
	FName AbortNodeName;
};

// U2Dialog.Dialog.ResumeMapT: the dialog to resume with after a conversation with Speaker ended in that way.
struct U2DIALOG_API FResumeMapT
{
	FString Speaker;
	EDialogEnding Ending;
	FName ResumeNodeName;
};

// U2Dialog.Dialog.StatusMapT: how the last conversation with Speaker ended.
struct U2DIALOG_API FStatusMapT
{
	FString Speaker;
	EDialogEnding Ending;
};

#if U2_STOCK_ABI
static_assert( sizeof(FAbortMapT)==20 && __builtin_offsetof(FAbortMapT,Ending)==12 && __builtin_offsetof(FAbortMapT,AbortNodeName)==16, "the retail layout of AbortMapT" );
static_assert( sizeof(FResumeMapT)==20 && __builtin_offsetof(FResumeMapT,Ending)==12 && __builtin_offsetof(FResumeMapT,ResumeNodeName)==16, "the retail layout of ResumeMapT" );
static_assert( sizeof(FStatusMapT)==16 && __builtin_offsetof(FStatusMapT,Ending)==12, "the retail layout of StatusMapT" );
#endif
