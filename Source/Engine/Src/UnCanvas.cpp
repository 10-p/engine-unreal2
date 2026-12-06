/*=============================================================================
	UnCanvas.cpp: Unreal canvas rendering: the retail Unreal II's.

	The retail canvas is the engine's canvas of build 829: every tile and
	every string makes its own FCanvasUtil batch (no shared one), fonts have no
	kerning and no scaling, and the script's DrawTile, DrawTileClipped, DrawText
	and DrawTextClipped are virtual functions of the canvas (slots 30 and 38 to
	40). XMP's later additions (scaled and justified text and tiles, the
	string wrapper) are not in it.

	Written from the stock Engine.dll, function by function; each one has its
	stock address.
=============================================================================*/

#include "EnginePrivate.h"
#include "UnRender.h"
#include "UnUIScale.h"

// The time the canvas takes is the level's (ULevel::CanvasCycles), not the script's that called it.
#define CANVAS_CLOCK	UnClockScriptCycles(); clock(Viewport->Actor->GetLevel()->CanvasCycles);
#define CANVAS_UNCLOCK	unclock(Viewport->Actor->GetLevel()->CanvasCycles); ClockScriptCycles();

// Makes CanvasUtil take the canvas's units: the viewport's canvas is the UI scale's size (UCanvas::Update), drawn
// scaled up to the viewport's pixels.
static void ScaleToViewport( UCanvas* Canvas, FCanvasUtil& CanvasUtil )
{
#if U2_RETAIL
	if( Canvas != Canvas->Viewport->Canvas )
		return;
	const FLOAT ScaleX = ufrontCanvasScaleX( Canvas->Viewport ), ScaleY = ufrontCanvasScaleY( Canvas->Viewport );
	if( ScaleX == 1.f && ScaleY == 1.f )
		return;
	CanvasUtil.CanvasToScreen = FScaleMatrix( FVector(ScaleX,ScaleY,1.f) ) * CanvasUtil.CanvasToScreen;
	CanvasUtil.ScreenToCanvas = CanvasUtil.CanvasToScreen.Inverse();
#endif
}

/*-----------------------------------------------------------------------------
	UCanvas scaled sprites.
-----------------------------------------------------------------------------*/

//
// Draw arbitrary aligned rectangle. (Stock 0x10376b00.)
//
void UCanvas::DrawTile
(
	UMaterial*		Material,
	FLOAT			X,
	FLOAT			Y,
	FLOAT			XL,
	FLOAT			YL,
	FLOAT			U,
	FLOAT			V,
	FLOAT			UL,
	FLOAT			VL,
	FLOAT			Z,
	FPlane			Color,
	FPlane			Fog
)
{
	guard(UCanvas::DrawTile);

	// Don't let empty textures get drawn (see TextureArray).
	if( !Material || !Material->MaterialUSize() || !Material->MaterialVSize() )
		return;

	FCanvasUtil	CanvasUtil(Viewport,Viewport->RI);
	ScaleToViewport( this, CanvasUtil );

	// A plain texture is drawn with the canvas' style.
	if( Material->IsA(UTexture::StaticClass()) )
	{
		DECLARE_STATIC_UOBJECT( UFinalBlend, FinalBlend, {} );
		FinalBlend->Material = Material;
		FinalBlend->TwoSided = 0;
		FinalBlend->ZWrite = 0;
		FinalBlend->ZTest = 0;
		FinalBlend->AlphaTest = 0;

		switch( Style )
		{
		case STY_Masked:
			FinalBlend->FrameBufferBlending = FB_Overwrite;
			FinalBlend->AlphaTest = 1;
			FinalBlend->AlphaRef = 127;
			Material = FinalBlend;
			break;
		case STY_Translucent:
			FinalBlend->FrameBufferBlending = FB_Translucent;
			Material = FinalBlend;
			break;
		case STY_Brighten:
			FinalBlend->FrameBufferBlending = FB_Brighten;
			FinalBlend->AlphaTest = 0;
			Material = FinalBlend;
			break;
		case STY_Modulated:
			FinalBlend->FrameBufferBlending = FB_Modulate;
			Material = FinalBlend;
			break;
		}
	}

	CanvasUtil.DrawTile(X,Y,X + XL,Y + YL,U,V,U + UL,V + VL,0.0f,Material,FColor(Color));

	unguard;
}

//
// The script's DrawTile: at the canvas' position, which it moves on. (Stock 0x10374910.)
//
void UCanvas::DrawTile( UTexture* Tex, FLOAT XL, FLOAT YL, FLOAT U, FLOAT V, FLOAT UL, FLOAT VL )
{
	guard(UCanvas::DrawTileEx);
	if( !Tex )
	{
		debugf( TEXT("DrawTile: Missing Texture") );
		return;
	}
	CANVAS_CLOCK
	if( Style!=STY_None )
		DrawTile( Tex, OrgX+CurX, OrgY+CurY, XL, YL, U, V, UL, VL, Z, Color.Plane(), FPlane(0,0,0,0) );
	CANVAS_UNCLOCK
	CurX += XL + SpaceX;
	CurYL = Max(CurYL,YL);
	unguard;
}

//
// The script's DrawTileClipped: the part of the tile that is inside the clipping region. (Stock 0x10374d20.)
//
void UCanvas::DrawTileClipped( UTexture* Tex, FLOAT XL, FLOAT YL, FLOAT U, FLOAT V, FLOAT UL, FLOAT VL )
{
	guard(UCanvas::DrawTileClipped);

	if( !Tex )
	{
		debugf( TEXT("DrawTileClipped: Missing Texture") );
		return;
	}

	// Clip to ClipX and ClipY.
	if( XL > 0 && YL > 0 )
	{
		if( CurX<0 )
			{FLOAT C=CurX*UL/XL; U-=C; UL+=C; XL+=CurX; CurX=0;}
		if( CurY<0 )
			{FLOAT C=CurY*VL/YL; V-=C; VL+=C; YL+=CurY; CurY=0;}
		if( XL>ClipX-CurX )
			{UL+=(ClipX-CurX-XL)*UL/XL; XL=ClipX-CurX;}
		if( YL>ClipY-CurY )
			{VL+=(ClipY-CurY-YL)*VL/YL; YL=ClipY-CurY;}

		CANVAS_CLOCK
		if( Style!=STY_None )
			DrawTile( Tex, OrgX+CurX, OrgY+CurY, XL, YL, U, V, UL, VL, Z, Color.Plane(), FPlane(0,0,0,0) );
		CANVAS_UNCLOCK
		CurX += XL + SpaceX;
		CurYL = Max(CurYL,YL);
	}

	unguard;
}

//
// Draw titling pattern. (Stock 0x10374010.)
//
void UCanvas::DrawPattern
(
	UMaterial*		Material,
	FLOAT			X,
	FLOAT			Y,
	FLOAT			XL,
	FLOAT			YL,
	FLOAT			Scale,
	FLOAT			OrgX,
	FLOAT			OrgY,
	FLOAT			Z,
	FPlane			Color,
	FPlane			Fog
)
{
	guard(UCanvas::DrawPattern);
	DrawTile( Material, X, Y, XL, YL, (X-OrgX)*Scale + Material->MaterialUSize(), (Y-OrgY)*Scale + Material->MaterialVSize(), XL*Scale, YL*Scale, Z, Color, Fog );
	unguard;
}

//
// Draw a scaled sprite.  Takes care of clipping.
// XSize and YSize are in pixels. (Stock 0x10374130.)
//
void UCanvas::DrawIcon
(
	UMaterial*			Material,
	FLOAT				ScreenX,
	FLOAT				ScreenY,
	FLOAT				XSize,
	FLOAT				YSize,
	FLOAT				Z,
	FPlane				Color,
	FPlane				Fog
)
{
	guard(UCanvas::DrawIcon);
	DrawTile( Material, ScreenX, ScreenY, XSize, YSize, 0, 0, Material->MaterialUSize(), Material->MaterialVSize(), Z, Color, Fog );
	unguard;
}

//
// The outline of a rectangle, at the canvas' Z. (Stock 0x103744b0.)
//
void UCanvas::DrawRectangle( INT X, INT Y, INT Width, INT Height, FColor C )
{
	guard(UCanvas::DrawRectangle);
	FLineBatcher LineBatcher(Viewport->RI,1);
	FLOAT X1=X, Y1=Y, X2=X+Width, Y2=Y+Height;
	LineBatcher.DrawLine( FVector(X1,Y1,Z), FVector(X2,Y1,Z), C );
	LineBatcher.DrawLine( FVector(X2,Y1,Z), FVector(X2,Y2,Z), C );
	LineBatcher.DrawLine( FVector(X2,Y2,Z), FVector(X1,Y2,Z), C );
	LineBatcher.DrawLine( FVector(X1,Y2,Z), FVector(X1,Y1,Z), C );
	unguard;
}

// (Both do nothing in the stock DLL: they share the code of an empty function.)
void UCanvas::GetDrawBounds( INT& X, INT& Y, INT& Width, INT& Height )
{
}
void UCanvas::SetDrawBounds( INT X, INT Y, INT Width, INT Height )
{
}

/*-----------------------------------------------------------------------------
	Clip window.
-----------------------------------------------------------------------------*/

// (Stock 0x10374230.)
void UCanvas::SetClip( INT X, INT Y, INT XL, INT YL )
{
	guard(UCanvas::SetClip);

	CurX  = 0;
	CurY  = 0;
	OrgX  = X;
	OrgY  = Y;
	ClipX = XL;
	ClipY = YL;

	unguard;
}

// (Stock 0x103110b0.)
void UCanvas::SetFont( UFont* InFont, INT Unknown )
{
	Font = InFont;
}

/*-----------------------------------------------------------------------------
	UCanvas basic text functions.
-----------------------------------------------------------------------------*/

//
// Draw a string of characters, with a batch for every texture of the font.
// - returns pixels drawn
// (Stock 0x10376d20.)
//
static INT DrawString
(
	UCanvas*		Canvas,
	UFont*			Font,
	INT				DrawX,
	INT				DrawY,
	const TCHAR*	Text,
	FPlane			Color,
	UBOOL			bClip,
	UBOOL			bHandleApersand
)
{
	guardSlow(DrawString);

	TArray<FCanvasUtil> CanvasUtils;
	for( INT t=0; t<Font->Textures.Num(); t++ )
		ScaleToViewport( Canvas, *new(CanvasUtils)FCanvasUtil(Canvas->Viewport,Canvas->Viewport->RI) );

	// Draw all characters in string.
	INT LineX = 0;
	INT bDrawUnderline = 0;
	INT UnderlineWidth = 0;
	for( INT i=0; Text[i]; i++ )
	{
		INT bUnderlineNext = 0;
		INT Ch = (TCHARU)Font->RemapChar(Text[i]);

		// Handle ampersand underlining.
		if( bHandleApersand )
		{
			if( bDrawUnderline )
				Ch = (TCHARU)Font->RemapChar('_');
			if( Text[i]=='&' )
			{
				if( !Text[i+1] )
					break;
				if( Text[i+1]!='&' )
				{
					bUnderlineNext = 1;
					Ch = (TCHARU)Font->RemapChar(Text[i+1]);
				}
			}
		}

		// Process character if it's valid.
		if( Ch < Font->Characters.Num() )
		{
			FFontCharacter& Char = Font->Characters(Ch);
			UTexture* Tex;
			if( Char.TextureIndex < Font->Textures.Num() && (Tex=Font->Textures(Char.TextureIndex))!=NULL )
			{
				// Compute character width.
				INT CharWidth;
				if( bDrawUnderline )
					CharWidth = Min(UnderlineWidth, Char.USize);
				else
					CharWidth = Char.USize;

				// Prepare for clipping.
				INT X      = LineX + DrawX;
				INT Y      = DrawY;
				INT CU     = Char.StartU;
				INT CV     = Char.StartV;
				INT CUSize = CharWidth;
				INT CVSize = Char.VSize;

				// Draw if it passes clip test.
				if
				(	(!bClip)
				||	(X+CUSize>0 && X<=Canvas->ClipX && Y+CVSize>0 && Y<=Canvas->ClipY) )
				{
					if( bClip )
					{
						if( X        < 0.f           ) { CU-=X; CUSize+=X; X=0;  }
						if( Y        < 0.f           ) { CV-=Y; CVSize+=Y; Y=0;  }
						if( X+CUSize > Canvas->ClipX ) { CUSize=(INT) (Canvas->ClipX-X); }
						if( Y+CVSize > Canvas->ClipY ) { CVSize=(INT) (Canvas->ClipY-Y); }
					}

					FLOAT		TileX = Canvas->OrgX + X,
								TileY = Canvas->OrgY + Y;
					CanvasUtils(Char.TextureIndex).DrawTile(
						TileX,TileY,
						TileX + CUSize,TileY + CVSize,
						CU,CV,
						CU + CUSize,CV + CVSize,
						0.0f,
						Tex,
						FColor(Color)
						);
				}

				// Update underline status.
				if( bDrawUnderline )
					CharWidth = UnderlineWidth;

				if( !bUnderlineNext )
					LineX += (INT) (CharWidth + Canvas->SpaceX);
				else
					UnderlineWidth = Char.USize;

				bDrawUnderline = bUnderlineNext;
			}
		}
	}

	return LineX;
	unguardSlow;
}

//
// Get a character's dimensions.
//
static inline void GetCharSize( UFont* Font, TCHAR InCh, INT& Width, INT& Height )
{
	guardSlow(GetCharSize);
	Width = 0;
	Height = 0;
	INT Ch    = (TCHARU)Font->RemapChar(InCh);
	if( Ch < Font->Characters.Num() )
	{
		FFontCharacter& Char = Font->Characters(Ch);
		Width = Char.USize;
		Height = Char.VSize;
	}
	unguardSlow;
}

//
// The size of a string in one line: the widths of its characters and the tallest one, with the font's padding.
// UCanvas::TextSize and UConsole::TextSize are this (one piece of code in the stock DLL: 0x10377290).
//
static void StaticTextSize( UFont* Font, const TCHAR* Text, FLOAT &XL, FLOAT &YL )
{
	if( Font )
	{
		INT W = 0, H = 0;
		for( ; *Text; Text++ )
		{
			INT ChW, ChH;
			GetCharSize( Font, *Text, ChW, ChH );
			W += ChW;
			if( H < ChH )
				H = ChH;
		}
		XL = Font->XPad + W;
		YL = Font->YPad + H;
	}
}

//
// Compute size and optionally print text with word wrap. (Stock 0x103772b0.)
//!!For the next generation, redesign to ignore CurX,CurY.
//
void VARARGS UCanvas::WrappedPrint( ERenderStyle Style, INT& XL, INT& YL, UFont* Font, UBOOL Center, const TCHAR* Text )
{
	guard(UCanvas::WrappedPrint);
	if( ClipX<0 || ClipY<0 )
		return;
	check(Font);
	FPlane DrawColor = Color.Plane();

	// Process each word until the current line overflows.
	XL = YL = 0;
	do
	{
		INT iCleanWordEnd=0, iTestWord;
		INT TestXL= (INT) CurX, CleanXL=0;
		INT TestYL=0,    CleanYL=0;
		UBOOL GotWord=0;
		for( iTestWord=0; Text[iTestWord]!=0 && Text[iTestWord]!='\n'; )
		{
			INT ChW, ChH;
			GetCharSize( Font, Text[iTestWord], ChW, ChH );
			TestXL              += (INT) (ChW + SpaceX);
			TestYL               = Max(TestYL,(INT) (ChH + SpaceY));
			if( TestXL>ClipX )
				break;
			iTestWord++;
			UBOOL WordBreak = Text[iTestWord]==' ' || Text[iTestWord]=='\n' || Text[iTestWord]==0;
			if( WordBreak || !GotWord )
			{
				iCleanWordEnd = iTestWord;
				CleanXL       = TestXL;
				CleanYL       = TestYL;
				GotWord       = GotWord || WordBreak;
			}
		}
		if( iCleanWordEnd==0 )
			break;

		// Sucessfully split this line, now draw it.
		if( Style!=STY_None && OrgY+CurY<Viewport->SizeY && OrgY+CurY+CleanYL>0 )
		{
			FString TextLine(Text);
			INT LineX = Center ? (INT) (CurX+(ClipX-CleanXL)/2) : (INT) CurX;
			LineX += DrawString( this, Font, LineX, (INT) CurY, *(TextLine.Left(iCleanWordEnd)), DrawColor, 0, 0 );
			CurX = LineX;
		}

		// Update position.
		CurX  = 0;
		CurY += CleanYL;
		YL   += CleanYL;
		XL    = Max(XL,CleanXL);
		Text += iCleanWordEnd;

		// Skip whitespace after word wrap.
		while( *Text==' ' )
			Text++;
	}
	while( *Text );
	unguard;
}

//
// Calculate the length of a string built from a font, starting at a specified
// position and counting up to the specified number of characters (-1 = infinite).
// (Stock 0x10377640.)
//
void VARARGS UCanvas::WrappedStrLenf( UFont* Font, INT& XL, INT& YL, const TCHAR* Fmt, ... )
{
	TCHAR Text[4096];
	GET_VARARGS( Text, ARRAY_COUNT(Text), Fmt, Fmt );

	guard(UCanvas::WrappedStrLenf);
	WrappedPrint( STY_None, XL, YL, Font, 0, Text );
	unguard;
}

//
// Wrapped printf. (Stock 0x103776f0.)
//
void VARARGS UCanvas::WrappedPrintf( UFont* Font, UBOOL Center, const TCHAR* Fmt, ... )
{
	TCHAR Text[4096];
	GET_VARARGS( Text, ARRAY_COUNT(Text), Fmt, Fmt );

	guard(UCanvas::WrappedPrintf);
	INT XL=0, YL=0;
	WrappedPrint( STY_Normal, XL, YL, Font, Center, Text );
	unguard;
}

//
// The script's DrawText: wrapped text at the canvas' position, which it moves on. (Stock 0x103777b0.)
//
void UCanvas::DrawText( FString Text, INT CR )
{
	guard(UCanvas::DrawText);
	if( !Font )
	{
		debugf( NAME_Warning, TEXT("DrawText: No font") );
		return;
	}
	CANVAS_CLOCK
	INT XL=0, YL=0;
	if( Style!=STY_None )
		WrappedPrint( (ERenderStyle)Style, XL, YL, Font, bCenter, *Text );
	CurX += XL;
	CurYL = Max(CurYL,(FLOAT)YL);
	if( CR )
	{
		CurX  = 0;
		CurY += CurYL;
		CurYL = 0;
	}
	CANVAS_UNCLOCK
	unguard;
}

//
// The script's DrawTextClipped: one line, clipped to the clipping region. (Stock 0x10377930.)
//
void UCanvas::DrawTextClipped( FString Text, INT bCheckHotKey )
{
	guard(UCanvas::DrawTextClipped);
	if( !Font )
	{
		debugf( TEXT("DrawTextClipped: No font") );
		return;
	}
	FPlane DrawColor = Color.Plane();
	CANVAS_CLOCK
	DrawString( this, Font, (INT) CurX, (INT) CurY, *Text, DrawColor, 1, bCheckHotKey );
	CANVAS_UNCLOCK
	unguard;
}

// (Stock 0x10377290.)
void UCanvas::TextSize( UFont* Font, const TCHAR* Text, FLOAT &XL, FLOAT &YL )
{
	StaticTextSize( Font, Text, XL, YL );
}

// (The same code in the stock DLL.)
void UConsole::TextSize( UFont* Font, const TCHAR* Text, FLOAT &XL, FLOAT &YL )
{
	StaticTextSize( Font, Text, XL, YL );
}

/*-----------------------------------------------------------------------------
	UCanvas object functions.
-----------------------------------------------------------------------------*/

// (Stock 0x10374260.)
void UCanvas::Init( UViewport* InViewport )
{
	guard(UCanvas::Init);
	Viewport = InViewport;
	unguard;
}

// (Stock 0x103746c0.)
void UCanvas::Update()
{
	guard(UCanvas::Update);

	// Call UnrealScript to reset.
	eventReset();

	// Copy size parameters from viewport.
#if U2_RETAIL
	// The UI scale: the canvas is the viewport's size divided by it, drawn scaled up (ScaleToViewport).
	const FLOAT Scale = ufrontUIScale( Viewport->SizeX, Viewport->SizeY );
	ClipX = SizeX = Scale != 1.f ? Max( 1, appRound( Viewport->SizeX / Scale ) ) : Viewport->SizeX;
	ClipY = SizeY = Scale != 1.f ? Max( 1, appRound( Viewport->SizeY / Scale ) ) : Viewport->SizeY;
#else
	ClipX = SizeX = Viewport->SizeX;
	ClipY = SizeY = Viewport->SizeY;
#endif

	unguard;
}

/*-----------------------------------------------------------------------------
	UCanvas natives.
-----------------------------------------------------------------------------*/

// (Stock 0x10374270.)
void UCanvas::execStrLen( FFrame& Stack, RESULT_DECL )
{
	guard(UCanvas::execStrLen);
	P_GET_STR(InText);
	P_GET_FLOAT_REF(XL);
	P_GET_FLOAT_REF(YL);
	P_FINISH;

	INT XLi, YLi;
	INT OldCurX, OldCurY;
	OldCurX = (INT) CurX;
	OldCurY = (INT) CurY;
	CurX = 0;
	CurY = 0;
	WrappedStrLenf( Font, XLi, YLi, TEXT("%s"), *InText );
	CurY = OldCurY;
	CurX = OldCurX;
	*XL = XLi;
	*YL = YLi;

	unguardexec;
}
IMPLEMENT_FUNCTION( UCanvas, 464, execStrLen );

// (Stock 0x10374780.)
void UCanvas::execDrawText( FFrame& Stack, RESULT_DECL )
{
	guard(UCanvas::execDrawText);
	P_GET_STR(InText);
	P_GET_UBOOL_OPTX(CR,1);
	P_FINISH;
	DrawText( InText, CR );
	unguardexec;
}
IMPLEMENT_FUNCTION( UCanvas, 465, execDrawText );

// (Stock 0x10374a90.)
void UCanvas::execDrawTile( FFrame& Stack, RESULT_DECL )
{
	guard(UCanvas::execDrawTile);
	P_GET_OBJECT(UTexture,Tex);
	P_GET_FLOAT(XL);
	P_GET_FLOAT(YL);
	P_GET_FLOAT(U);
	P_GET_FLOAT(V);
	P_GET_FLOAT(UL);
	P_GET_FLOAT(VL);
	P_FINISH;
	DrawTile( Tex, XL, YL, U, V, UL, VL );
	unguardexec;
}
IMPLEMENT_FUNCTION( UCanvas, 466, execDrawTile );

// (Stock 0x10376030.)
void UCanvas::execDrawActor( FFrame& Stack, RESULT_DECL )
{
	guard(UCanvas::execDrawActor);
	P_GET_OBJECT(AActor,Actor);
	P_GET_UBOOL(WireFrame);
	P_GET_UBOOL_OPTX(ClearZ,0);
	P_GET_FLOAT_OPTX(DisplayFOV,Viewport->Actor->FovAngle);
	P_FINISH;

	// Determine the camera actor, location and rotation.
	AActor*		CameraActor		= Viewport->Actor;
	FVector		CameraLocation	= CameraActor->Location;
	FRotator	CameraRotation	= CameraActor->Rotation;
	Viewport->Actor->eventPlayerCalcView(CameraActor,CameraLocation,CameraRotation);

	CANVAS_CLOCK

	// Save the rendering mode: a wireframe actor is drawn with the viewport's mode changed.
	INT SavedRendMap = Viewport->Actor->RendMap;
	if( WireFrame )
		Viewport->Actor->RendMap = REN_Wire;
	if( ClearZ )
		Viewport->RI->Clear(0,FColor(0,0,0),1,1.0f,0,0);

#if U2_RETAIL
	// AutoFOV: widened like the world's view (an actor with its own FOV takes the same in FDynamicActor::Render).
	DisplayFOV = ufrontActorFov( DisplayFOV, Viewport );
#endif
	FActorSceneNode(Viewport,Actor,CameraActor,CameraLocation,CameraRotation,DisplayFOV).Render(Viewport->RI);

	Viewport->Actor->RendMap = SavedRendMap;

	CANVAS_UNCLOCK
	unguardexec;
}
IMPLEMENT_FUNCTION( UCanvas, 467, execDrawActor );

// (Stock 0x10374f90.)
void UCanvas::execDrawTileClipped( FFrame& Stack, RESULT_DECL )
{
	guard(UCanvas::execDrawTileClipped);
	P_GET_OBJECT(UTexture,Tex);
	P_GET_FLOAT(XL);
	P_GET_FLOAT(YL);
	P_GET_FLOAT(U);
	P_GET_FLOAT(V);
	P_GET_FLOAT(UL);
	P_GET_FLOAT(VL);
	P_FINISH;
	DrawTileClipped( Tex, XL, YL, U, V, UL, VL );
	unguardexec;
}
IMPLEMENT_FUNCTION( UCanvas, 468, execDrawTileClipped );

// (Stock 0x10375220.)
void UCanvas::execDrawTextClipped( FFrame& Stack, RESULT_DECL )
{
	guard(UCanvas::execDrawTextClipped);
	P_GET_STR(InText);
	P_GET_UBOOL_OPTX(CheckHotKey, 0);
	P_FINISH;
	DrawTextClipped( InText, CheckHotKey );
	unguardexec;
}
IMPLEMENT_FUNCTION( UCanvas, 469, execDrawTextClipped );

// (Stock 0x10377a90.)
void UCanvas::execTextSize( FFrame& Stack, RESULT_DECL )
{
	guard(UCanvas::execTextSize);
	P_GET_STR(InText);
	P_GET_FLOAT_REF(XL);
	P_GET_FLOAT_REF(YL);
	P_FINISH;

	if( !Font )
	{
		Stack.Logf( TEXT("TextSize: No font") );
		return;
	}
	TextSize( Font, *InText, *XL, *YL );

	unguardexec;
}
IMPLEMENT_FUNCTION( UCanvas, 470, execTextSize );

void UConsole::execTextSize( FFrame& Stack, RESULT_DECL )
{
	guard(UConsole::execTextSize);
	P_GET_OBJECT(UFont,Font);
	P_GET_STR(InText);
	P_GET_FLOAT_REF(XL);
	P_GET_FLOAT_REF(YL);
	P_FINISH;

	if( !Font )
	{
		Stack.Logf( TEXT("TextSize: No font") );
		return;
	}
	TextSize( Font, *InText, *XL, *YL );

	unguardexec;
}
IMPLEMENT_FUNCTION( UConsole, INDEX_NONE, execTextSize );

// (Stock 0x103753b0.)
void UCanvas::execDrawPortal( FFrame& Stack, RESULT_DECL )
{
	guard(UCanvas::execDrawPortal);
	P_GET_INT(X);
	P_GET_INT(Y);
	P_GET_INT(Width);
	P_GET_INT(Height);
	P_GET_OBJECT(AActor,CamActor);
	P_GET_VECTOR(CamLocation);
	P_GET_ROTATOR(CamRotation);
	P_GET_INT_OPTX(FOV, 90);
	P_GET_UBOOL_OPTX(ClearZ, 1);
	P_FINISH;

	// Save state.
	CANVAS_CLOCK
	Viewport->RI->PushState();

	FLOAT	SavedFovAngle = Viewport->Actor->FovAngle;

	// Clear the portal viewport.
	FCanvasUtil PortalUtil(Viewport,Viewport->RI);
	ScaleToViewport( this, PortalUtil );
	PortalUtil.DrawTile(
		X,Y,
		X + Width,Y + Height,
		0,0,
		0,0,
		1,
		NULL,
		FColor(0,0,0)
		);
	PortalUtil.Flush();

#if U2_RETAIL
	// The portal in the viewport's pixels.
	if( this == Viewport->Canvas )
	{
		const FLOAT ScaleX = ufrontCanvasScaleX( Viewport ), ScaleY = ufrontCanvasScaleY( Viewport );
		X		= appRound( X * ScaleX );
		Y		= appRound( Y * ScaleY );
		Width	= appRound( Width * ScaleX );
		Height	= appRound( Height * ScaleY );
	}
#endif
	Viewport->RI->SetViewport(X,Y,Width,Height);

	// Render the scene.
	FCameraSceneNode	SceneNode(Viewport,CamActor,CamLocation,CamRotation,FOV);

	Viewport->Actor->FovAngle = FOV;

	SceneNode.Render(Viewport->RI);

	// Restore state.
	Viewport->Actor->FovAngle = SavedFovAngle;
	Viewport->RI->PopState();
	CANVAS_UNCLOCK

	unguardexec;
}
IMPLEMENT_FUNCTION( UCanvas, 480, execDrawPortal );

// (Stock 0x10375870.)
void UCanvas::execGetDrawBounds( FFrame& Stack, RESULT_DECL )
{
	guard(UCanvas::execGetDrawBounds);
	P_GET_INT_REF(X);
	P_GET_INT_REF(Y);
	P_GET_INT_REF(Width);
	P_GET_INT_REF(Height);
	P_FINISH;
	GetDrawBounds( *X, *Y, *Width, *Height );
	unguardexec;
}
IMPLEMENT_FUNCTION( UCanvas, INDEX_NONE, execGetDrawBounds );

// (Stock 0x10375b20.)
void UCanvas::execSetDrawBounds( FFrame& Stack, RESULT_DECL )
{
	guard(UCanvas::execSetDrawBounds);
	P_GET_INT(X);
	P_GET_INT(Y);
	P_GET_INT(Width);
	P_GET_INT(Height);
	P_FINISH;
	SetDrawBounds( X, Y, Width, Height );
	unguardexec;
}
IMPLEMENT_FUNCTION( UCanvas, INDEX_NONE, execSetDrawBounds );

// (Stock 0x10375d00.)
void UCanvas::execDrawRectangle( FFrame& Stack, RESULT_DECL )
{
	guard(UCanvas::execDrawRectangle);
	P_GET_INT(X);
	P_GET_INT(Y);
	P_GET_INT(Width);
	P_GET_INT(Height);
	P_GET_STRUCT_OPTX(FColor,C,FColor(0,255,0,255));
	P_FINISH;
	DrawRectangle( X, Y, Width, Height, C );
	unguardexec;
}
IMPLEMENT_FUNCTION( UCanvas, INDEX_NONE, execDrawRectangle );

//
// Translate a world vector in to X/Y screen coordinates. (Stock 0x10376380.)
//
void UCanvas::execProject(FFrame& Stack,RESULT_DECL)
{
	guard(UCanvas::execProject);
	P_GET_VECTOR(V);
	P_FINISH;

	// (Stock: a canvas without a viewport gives the vector back as it is, with a warning.)
	if( !Viewport )
	{
		*(FVector*)Result = V;
		debugf( TEXT("UCanvas::execProject: Unable to get viewport") );
		return;
	}

	APlayerController*	CameraActor		= Viewport->Actor;
	FVector				CameraLocation	= CameraActor->Location;
	FRotator			CameraRotation	= CameraActor->Rotation;
	AActor*				ViewActor		= CameraActor;

	CameraActor->eventPlayerCalcView(ViewActor,CameraLocation,CameraRotation);

#if U2_RETAIL
	// AutoFOV: projected as the view is drawn, so a mark lands on what it marks.
	FCameraSceneNode	SceneNode(Viewport, ViewActor, CameraLocation, CameraRotation,ufrontEffectiveFov(CameraActor->FovAngle,Viewport->SizeX,Viewport->SizeY));
#else
	FCameraSceneNode	SceneNode(Viewport, ViewActor, CameraLocation, CameraRotation,CameraActor->FovAngle);
#endif
	FCanvasUtil			CanvasUtil(Viewport, Viewport->RI);
	ScaleToViewport( this, CanvasUtil );

	*(FVector*)Result = CanvasUtil.ScreenToCanvas.TransformFVector(SceneNode.Project(V));

	unguardexec;
}
IMPLEMENT_FUNCTION( UCanvas, INDEX_NONE, execProject );

//
// Translate X/Y screen coordinates in to a world vector. (Stock 0x103766f0.)
//
void UCanvas::execDeProject(FFrame& Stack,RESULT_DECL)
{
	guard(UCanvas::execDeProject);
	P_GET_VECTOR(V);
	P_FINISH;

	// (Stock: a canvas without a viewport gives the vector back as it is, with a warning.)
	if( !Viewport )
	{
		*(FVector*)Result = V;
		debugf( TEXT("UCanvas::execProject: Unable to get viewport") );
		return;
	}

	APlayerController*	CameraActor		= Viewport->Actor;
	FVector				CameraLocation	= CameraActor->Location;
	FRotator			CameraRotation	= CameraActor->Rotation;
	AActor*				ViewActor		= CameraActor;

	CameraActor->eventPlayerCalcView(ViewActor,CameraLocation,CameraRotation);

#if U2_RETAIL
	FCameraSceneNode	SceneNode(Viewport, ViewActor, CameraLocation, CameraRotation,ufrontEffectiveFov(CameraActor->FovAngle,Viewport->SizeX,Viewport->SizeY));
#else
	FCameraSceneNode	SceneNode(Viewport, ViewActor, CameraLocation, CameraRotation,CameraActor->FovAngle);
#endif
	FCanvasUtil			CanvasUtil(Viewport, Viewport->RI);
	ScaleToViewport( this, CanvasUtil );

	FPlane	P(CanvasUtil.CanvasToScreen.TransformFVector(V),NEAR_CLIPPING_PLANE);
	FVector Direction = SceneNode.Deproject(P);
	Direction = Direction - CameraLocation;
	Direction.SafeNormal();
	*(FVector*)Result = Direction;

	unguardexec;
}
IMPLEMENT_FUNCTION( UCanvas, INDEX_NONE, execDeProject );

IMPLEMENT_CLASS(UCanvas);

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
