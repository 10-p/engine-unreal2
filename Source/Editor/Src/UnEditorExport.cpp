/*=============================================================================
	UnEditorExport.cpp: what the native Editor subset (build.py EditorExport: the exporters and batchexport for
	ucc-bin) takes from UnEditor.cpp, which it does not build.
=============================================================================*/

#include "EditorPrivate.h"

// No editor engine is made natively, as in a commandlet run of the stock UCC.exe that never starts the editor:
// GEditor stays NULL.
EDITOR_API class UEditorEngine* GEditor = NULL;

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
