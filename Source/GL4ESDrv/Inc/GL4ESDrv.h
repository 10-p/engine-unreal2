/*=============================================================================
	GL4ESDrv.h: GL4ESDrv.GL4ESRenderDevice, the GL4ES binding of OpenGLDrv.

	UOpenGLRenderDevice is the renderer; this subclass only changes what it is bound to: an OpenGL ES 2.0
	context from SDL2Drv, and gl4es in front of it, which turns the driver's desktop OpenGL calls into
	OpenGL ES ones. It overrides the device's own binding points (Init, SetRes, MakeCurrent, FindProc) and
	nothing of the drawing.
=============================================================================*/

#ifndef _INC_GL4ESDRV
#define _INC_GL4ESDRV

#include "OpenGLDrv.h"

#define AUTO_INITIALIZE_REGISTRANTS_GL4ESDRV UGL4ESRenderDevice::StaticClass();

class UGL4ESRenderDevice : public UOpenGLRenderDevice
{
	DECLARE_CLASS(UGL4ESRenderDevice,UOpenGLRenderDevice,CLASS_Config,GL4ESDrv)
public:
	UGL4ESRenderDevice();
	// The config properties are the base class's (declared there once); this class's own ini section,
	// [GL4ESDrv.GL4ESRenderDevice], gives their values, and its compiled defaults differ in a few.
	void StaticConstructor();

	// UOpenGLRenderDevice binding.
	virtual UBOOL Init();
#if U2_RETAIL
	virtual UBOOL SetRes(UViewport* Viewport,INT NewX,INT NewY,UBOOL Fullscreen,INT ColorBytes=0);
#else
	virtual UBOOL SetRes(UViewport* Viewport,INT NewX,INT NewY,UBOOL Fullscreen,INT ColorBytes=0,UBOOL bSaveSize=true);
#endif
	virtual void MakeCurrent();
	virtual void FindProc( void*& ProcAddress, char* Name, char* SupportName, UBOOL& Supports, UBOOL AllowExt );
#if defined(__EMSCRIPTEN__)
	// The web: the viewport's WebGL context is presented by Emscripten, not by SDL.
	virtual void Present(UViewport* Viewport);
#endif
};

#endif
/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
