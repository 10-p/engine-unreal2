/*=============================================================================
	Engine.cpp: Unreal engine package.
	Copyright 1997-1999 Epic Games, Inc. All Rights Reserved.
=============================================================================*/

#include "EnginePrivate.h"

/*-----------------------------------------------------------------------------
	Globals.
-----------------------------------------------------------------------------*/

// Global subsystems in the engine.
ENGINE_API FMemStack			GEngineMem;
ENGINE_API FMemCache			GCache;
#ifndef CONSOLE
ENGINE_API FTerrainTools		GTerrainTools;
ENGINE_API FRebuildTools		GRebuildTools;
#endif
ENGINE_API FMatineeTools		GMatineeTools;
ENGINE_API FLOAT				GRealDeltaTime=0;				/* Real DeltaTime between last tick and this one */
ENGINE_API FLOAT				GGameDeltaTime=0;				/* Game-level DeltaTime between last tick and this one (handles SLOMO, etc) */

/*-----------------------------------------------------------------------------
	Package implementation.
-----------------------------------------------------------------------------*/

IMPLEMENT_PACKAGE(Engine);

#if __clang__
// Visual C++ exports the members of TArray<BYTE> from this DLL (a template base of an exported class is exported
// with it), and the other DLLs import them. clang exports a template only where it is instantiated explicitly.
template class ENGINE_API TArray<BYTE>;
#endif


/*-----------------------------------------------------------------------------
	The end.
-----------------------------------------------------------------------------*/

