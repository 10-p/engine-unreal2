/*=============================================================================
	OpenGLDrv.h: Unreal OpenGL support header.
	Copyright 2002 Epic Games, Inc. All Rights Reserved.

	Revision history:
		* Created by Daniel Vogel
		
=============================================================================*/

/*-----------------------------------------------------------------------------
	Includes.
-----------------------------------------------------------------------------*/
#ifndef HEADER_OPENGLDRV
#define HEADER_OPENGLDRV

// UE_OPENGLDRV_WGL: this build creates its own GL context through WGL (an MSVC build). Every other build,
// MinGW included, gets the context from SDL2Drv and takes the SDL path.
#if defined(WIN32) && defined(_MSC_VER)
#define UE_OPENGLDRV_WGL 1
#endif

#ifdef WIN32
#pragma pack(push,8)
#include <windows.h>	// GL/gl.h needs WINGDIAPI/APIENTRY from here on every Windows compiler
#pragma pack(pop)
#endif
#ifndef UE_OPENGLDRV_WGL
#include "SDL.h"
#endif

#include "GL/gl.h"
#include "glext.h"

#ifdef UE_OPENGLDRV_WGL
#include "wglext.h"
#endif

// HackyMcHack
#define GL_MODULATE_ADD_ATI					0x8744
#define GL_VERTEX_ARRAY_STORAGE_HINT_APPLE	0x851F
#define GL_STORAGE_CACHED_APPLE				0x85BE
#define GL_STORAGE_SHARED_APPLE				0x85BF
#define GL_VERTEX_ARRAY_RANGE_APPLE			0x851D
#define GL_VERTEX_ARRAY_BINDING_APPLE		0x85B5
#ifndef GL_POINT_SPRITE_ARB
#define GL_POINT_SPRITE_ARB					0x8861
#define GL_COORD_REPLACE_ARB				0x8862
#endif

#include "Engine.h"

/*-----------------------------------------------------------------------------
	The driver comes from the UT2004 engine. Unreal II's engine (build 2226) is
	older: what the driver uses and that engine does not declare is here.
-----------------------------------------------------------------------------*/

// The components of the quad vertex buffer (LockDynBuffer).
enum EVertexComponents
{
	VF_Position = 1 << 0,
	VF_Normal   = 1 << 1,
	VF_Diffuse  = 1 << 2,
	VF_Specular = 1 << 3,
	VF_Tex1     = 1 << 4,
	VF_Tex2     = 1 << 5,
	VF_Tex3     = 1 << 6,
	VF_Tex4     = 1 << 7,
};

FORCEINLINE INT GetResourceHashIndex(QWORD CacheId)
{
	return ((DWORD) CacheId & 0xfff) ^ (((DWORD) CacheId & 0xff00) >> 4) + (((DWORD) CacheId & 0xf0000) >> 16);
}

// UMaterial has no MaterialType hint here: the material type checks are Cast<>() (MaterialCast).
enum
{
	MT_Modifier = 0, MT_BitmapMaterial = 0, MT_Texture = 0, MT_ConstantMaterial = 0, MT_VertexColor = 0,
	MT_Combiner = 0, MT_Shader = 0, MT_TerrainMaterial = 0, MT_ProjectorMaterial = 0, MT_TexModifier = 0,
	MT_FinalBlend = 0, MT_ColorModifier = 0, MT_OpacityModifier = 0, MT_MaterialSequence = 0, MT_MaterialSwitch = 0,
	MT_ParticleMaterial = 0,
};

// Vertex colors reversed for GL_ATI_array_rev_comps_in_4_bytes (Mac OS X); FColor::RenderColor knows GIsOpenGL only.
static UBOOL GIsOpenGLRevComps = 0;

#include "FixedFunctionPrograms.h"
#include "OpenGLResource.h"
#include "OpenGLRenderInterface.h"
#include "OpenGLRenderDevice.h"

#endif

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/

