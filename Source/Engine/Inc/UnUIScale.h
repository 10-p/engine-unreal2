/*=============================================================================
	UnUIScale.h: the UI scale.

	The viewport's canvas is the viewport's size divided by the UI scale
	(UCanvas::Update): script, the HUD, the menus and the console place things
	in the canvas's units, and the canvas and the UI's renderer draw them scaled
	up to the viewport's pixels. [ufront.UIScale] UIScale in the system ini: 0
	picks it from the viewport's height (2 from 1620 rows, 3 from 4320), another
	value is the scale; either keeps the canvas at least 640x480. The console
	command UISCALE <n> sets and saves it, UISCALE alone prints it (the HUD
	options' UI Scale). Any other canvas (scripted textures, camera effects)
	keeps its target's pixels.
=============================================================================*/

#ifndef _INC_UNUISCALE
#define _INC_UNUISCALE

#if U2_RETAIL

// The UI scale of a viewport of SizeX by SizeY pixels.
FLOAT ufrontUIScale( INT SizeX, INT SizeY );
// The setting ([ufront.UIScale] UIScale; 0: by the viewport's height), and setting and saving it.
FLOAT ufrontUIScaleSetting();
void ufrontSetUIScale( FLOAT Scale );

// The viewport's pixels per unit of its canvas, across and down: 1 until the canvas has a size.
inline FLOAT ufrontCanvasScaleX( UViewport* Viewport )
{
	return Viewport && Viewport->Canvas && Viewport->Canvas->SizeX > 0 ? (FLOAT)Viewport->SizeX / Viewport->Canvas->SizeX : 1.f;
}
inline FLOAT ufrontCanvasScaleY( UViewport* Viewport )
{
	return Viewport && Viewport->Canvas && Viewport->Canvas->SizeY > 0 ? (FLOAT)Viewport->SizeY / Viewport->Canvas->SizeY : 1.f;
}

#endif

#endif
