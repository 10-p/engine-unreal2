/*=============================================================================
	UnRetailClasses.cpp: registrations of the retail Engine.u's native classes
	that XMP's Engine does not have (the retail Engine.u cannot load without
	them), and the few functions of their own the stock Engine.dll has.

	Classes declared by the retail class header (Inc/Retail/EngineClasses.h):
	ADecal, ALevelLoadingView, AProjectileSoundProxy, AWaveGenerator,
	UParticleMaterial, UShadowBitmapMaterialFallback (its two functions are
	inline in Inc/Retail/UShadowBitmapMaterialFallback.h). The noexport editor
	classes (the mesh browser's property objects) and the intrinsic ones (the
	texture and font factories, the render target) are declared in
	Inc/Retail/UnRetailClasses.h.

	Each function is written from the stock Engine.dll, its address in a comment.
=============================================================================*/

#include "EnginePrivate.h"

/*-----------------------------------------------------------------------------
	Classes with nothing of their own but the registration.
-----------------------------------------------------------------------------*/

IMPLEMENT_CLASS(ADecal);
IMPLEMENT_CLASS(ALevelLoadingView);
IMPLEMENT_CLASS(AProjectileSoundProxy);
IMPLEMENT_CLASS(UParticleMaterial);
IMPLEMENT_CLASS(UShadowBitmapMaterialFallback);

/*-----------------------------------------------------------------------------
	AWaveGenerator.
-----------------------------------------------------------------------------*/

IMPLEMENT_CLASS(AWaveGenerator);

// (stock 0x1034de40, folded with UModel::PotentiallyVisible: "return 1", no guard. The wave generator neither
// ticks its script nor moves: whatever the script declares is driven from elsewhere.)
INT AWaveGenerator::Tick( FLOAT DeltaTime, ELevelTick TickType )
{
	return 1;
}

/*-----------------------------------------------------------------------------
	The mesh browser's property objects (noexport script classes).
-----------------------------------------------------------------------------*/

IMPLEMENT_CLASS(AMeshEditProps);
IMPLEMENT_CLASS(AAnimEditProps);
IMPLEMENT_CLASS(ASequEditProps);

// (The three PostLoad are the stock's empty function 0x10439a10.)
void AMeshEditProps::PostLoad()
{
}
void AAnimEditProps::PostLoad()
{
}
void ASequEditProps::PostLoad()
{
}

// (stock 0x10439a20)
void AMeshEditProps::PostEditChange()
{
	guard(AMeshEditProps::PostEditChange);
	Super::PostEditChange();
	unguard;
}

// (stock 0x10439ad0)
void AAnimEditProps::PostEditChange()
{
	guard(AAnimEditProps::PostEditChange);
	Super::PostEditChange();
	unguard;
}

// (stock 0x10439b90)
void ASequEditProps::PostEditChange()
{
	guard(ASequEditProps::PostEditChange);
	Super::PostEditChange();
	unguard;
}

// (stock 0x10439c00: the values travel only through transient archives - copy, undo)
void AMeshEditProps::Serialize( FArchive& Ar )
{
	guard(AMeshEditProps::Serialize);
	Super::Serialize( Ar );
	if( !Ar.IsPersistent() )
	{
		Ar << NewScale << NewTranslation << NewRotation << NewMinVisBound << NewMaxVisBound << NewLODStyle;
		Ar << *(UObject**)&NewDefaultAnimation;
		for( INT i=0; i<ARRAY_COUNT(Material); i++ )
			Ar << *(UObject**)&Material[i];
		for( INT i=0; i<ARRAY_COUNT(MaterialOrder); i++ )
			Ar << MaterialOrder[i];
		for( INT i=0; i<ARRAY_COUNT(OrigMat); i++ )
			Ar << OrigMat[i];
	}
	unguard;
}

// (stock 0x10439f30)
void AAnimEditProps::Serialize( FArchive& Ar )
{
	guard(AAnimEditProps::Serialize);
	Super::Serialize( Ar );
	if( !Ar.IsPersistent() )
		Ar << GlobalCompression;
	unguard;
}

// (stock 0x10439fd0)
void ASequEditProps::Serialize( FArchive& Ar )
{
	guard(ASequEditProps::Serialize);
	Super::Serialize( Ar );
	if( !Ar.IsPersistent() )
		Ar << NewRate << NewCompression << NewSeqName;
	unguard;
}

/*-----------------------------------------------------------------------------
	Texture and font import (intrinsic classes; only the editor uses them).
-----------------------------------------------------------------------------*/

IMPLEMENT_CLASS(UTextureFactory);
IMPLEMENT_CLASS(UFontFactory);
IMPLEMENT_CLASS(UTrueTypeFontFactory);

// (stock 0x1035be70)
void UTextureFactory::StaticConstructor()
{
	guard(UTextureFactory::StaticConstructor);
	SupportedClass = UTexture::StaticClass();
	new(Formats)FString(TEXT("bmp;Bitmap files;pcx;PC Painbrush files"));
	bCreateNew = 0;
	unguard;
}

// (stock 0x1035be30)
UTextureFactory::UTextureFactory()
{
	guard(UTextureFactory::UTextureFactory);
	unguard;
}

// (stock 0x1035bf40, 3605 bytes: BMP (8 bit), PCX (8 and 24 bit, RLE), TGA (16, 24, 32 bit) and DDS (DXT1/3/5)
// import, close to UT2003's Editor/Src/UnEdFact.cpp. Editor only: not ported - nothing in the game imports.)
UObject* UTextureFactory::FactoryCreateBinary( UClass* Class, UObject* InParent, FName Name, DWORD Flags, UObject* Context, const TCHAR* Type, const BYTE*& Buffer, const BYTE* BufferEnd, FFeedbackContext* Warn )
{
	RETAIL_NOT_PORTED( TEXT("UTextureFactory::FactoryCreateBinary (stock 0x1035bf40)") );
	return NULL;
}

// (stock 0x1035a2a0, no guard)
void UFontFactory::StaticConstructor()
{
	SupportedClass = UFont::StaticClass();
}

// (stock 0x1035a2b0)
UFontFactory::UFontFactory()
{
	guard(UFontFactory::UFontFactory);
	unguard;
}

// A glyph box border pixel of a font bitmap, always read in the first mipmap: 255 in a palettized one, the
// colour B,G,R = 0xdb,0x00,0x6b in an RGBA one (inline in the stock helpers below).
static inline UBOOL IsFontBorder( UTexture* Texture, INT X, INT Y )
{
	BYTE* Data = &Texture->Mips(0).DataArray(0);
	if( Texture->Format == TEXF_RGBA8 )
	{
		BYTE* Pixel = Data + (X + Y * Texture->USize) * 4;
		return Pixel[0] == 0xdb && Pixel[1] == 0x00 && Pixel[2] == 0x6b;
	}
	return Data[X + Y * Texture->USize] == 255;
}

// (stock 0x1035a0a0, Y in a register, no guard) UT2003's ScanFontBox: the glyph box whose upper left corner is
// X,Y; its size in XL,YL.
static UBOOL ScanFontBox( UTexture* Texture, INT X, INT Y, INT& XL, INT& YL )
{
	INT NewXL = 1;
	while( IsFontBorder(Texture,X+NewXL,Y) && !IsFontBorder(Texture,X+NewXL,Y+1) )
		NewXL++;
	if( !IsFontBorder(Texture,X+NewXL,Y) )
		return 0;
	INT NewYL = 1;
	while( IsFontBorder(Texture,X,Y+NewYL) && !IsFontBorder(Texture,X+1,Y+NewYL) )
		NewYL++;
	if( !IsFontBorder(Texture,X,Y+NewYL) )
		return 0;
	XL = NewXL - 1;
	YL = NewYL - 1;
	return 1;
}

// (stock 0x10359f30, the texture in a register, no guard) The borders are cleared: in an RGBA bitmap the whole
// pixel of each mipmap where the first mipmap has the border colour, in a palettized one every 255.
static void ClearFontBorders( UTexture* Texture )
{
	if( Texture->Format == TEXF_RGBA8 )
	{
		for( INT i=0; i<Texture->Mips.Num(); i++ )
		{
			BYTE* Data = &Texture->Mips(i).DataArray(0);
			for( INT Y=0; Y<Texture->VSize; Y++ )
				for( INT X=0; X<Texture->USize; X++ )
					if( IsFontBorder(Texture,X,Y) )
					{
						BYTE* Pixel = Data + (X + Y * Texture->USize) * 4;
						Pixel[0] = 0;
						Pixel[1] = 0;
						Pixel[2] = 0;
						Pixel[3] = 0;
					}
		}
	}
	else
	{
		for( INT i=0; i<Texture->Mips.Num(); i++ )
			for( INT j=0; j<Texture->Mips(i).DataArray.Num(); j++ )
				if( Texture->Mips(i).DataArray(j) == 255 )
					Texture->Mips(i).DataArray(j) = 0;
	}
}

// (stock 0x105c8618) Codepage 850 -> Latin-1 (UT2003's FontRemap).
static BYTE FontRemap[256] =
{
	  0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14, 15,
	 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
	 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47,
	 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63,
	 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79,
	 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95,
	 96, 97, 98, 99,100,101,102,103,104,105,106,107,108,109,110,111,
	112,113,114,115,116,117,118,119,120,121,122,123,124,125,126,127,
	  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
	  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
	 26,173,184,156,207,190,124,245, 28,184,166,174,170,196,169,238,
	248,241,253,252,239,230,244,250,247,251,248,175,172,171,243,168,
	183,181,182,199,142,143,146,128,212,144,210,211,222,214,215,216,
	209,165,227,224,226,229,153,158,157,235,233,234,154,237,231,225,
	133,160,131,196,132,134,145,135,138,130,136,137,141,161,140,139,
	208,164,149,162,147,228,148,246,155,151,163,150,129,236,232,152,
};

// (stock 0x1035aef0: UT2003's font import for the retail font - characters and textures in the font - with
// RGBA bitmaps too; in the stock it lives in TTFontImport.cpp)
UObject* UFontFactory::FactoryCreateBinary( UClass* Class, UObject* InParent, FName Name, DWORD Flags, UObject* Context, const TCHAR* Type, const BYTE*& Buffer, const BYTE* BufferEnd, FFeedbackContext* Warn )
{
	guard(UFontFactory::FactoryCreateBinary);
	check(Class==UFont::StaticClass());
	UFont* Font = new( InParent, Name, Flags )UFont;
	UTexture* Texture = CastChecked<UTexture>( UTextureFactory::FactoryCreateBinary( UTexture::StaticClass(), Font, NAME_None, 0, Context, Type, Buffer, BufferEnd, Warn ) );
	Font->Textures.AddItem( Texture );
	if( !Texture )
		return NULL;
	if( Texture->Format == TEXF_RGBA8 )
		Texture->bAlphaTexture = 1;
	else
		Texture->bMasked = 1;
	Font->Characters.AddZeroed( 256 );

	// Scan in all glyphs, starting at 32.
	INT i = 32;
	INT Y = 0;
	do
	{
		INT X = 0;
		while( !IsFontBorder(Texture,X,Y) && Y<Texture->VSize )
		{
			X++;
			if( X >= Texture->USize )
			{
				X = 0;
				if( ++Y >= Texture->VSize )
					break;
			}
		}

		// All glyphs in this row.
		if( Y < Texture->VSize )
		{
			INT XL=0, YL=0, MaxYL=0;
			while( i<Font->Characters.Num() && ScanFontBox(Texture,X,Y,XL,YL) )
			{
				Font->Characters(i).StartU = X+1;
				Font->Characters(i).StartV = Y+1;
				Font->Characters(i).USize  = XL;
				Font->Characters(i).VSize  = YL;
				X += XL + 1;
				i++;
				if( YL > MaxYL )
					MaxYL = YL;
			}
			Y += MaxYL + 1;
		}
	} while( i<Font->Characters.Num() && Y<Texture->VSize );

	ClearFontBorders( Texture );

	// Remap old fonts.
	TArray<FFontCharacter> Old = Font->Characters;
	for( i=0; i<Font->Characters.Num(); i++ )
		Font->Characters(i) = Old(FontRemap[i]);
	return Font;
	unguard;
}

// (stock 0x1035a2f0: XMP's Editor/Src/TTFontImport.cpp without Kerning and the drop shadows)
void UTrueTypeFontFactory::StaticConstructor()
{
	guard(UTrueTypeFontFactory::StaticConstructor);

	SupportedClass		= UFont::StaticClass();
	bCreateNew			= 1;
	bShowPropertySheet	= 1;
	bShowCategories		= 0;
	AutoPriority        = -1;
	Description			= TEXT("Font Imported From TrueType");
	InContextCommand	= TEXT("Import TrueType Font");
	OutOfContextCommand	= TEXT("Import TrueType Font");
	FontName			= TEXT("MS Sans Serif");
	Height				= 16.0;
	USize				= 256;
	VSize				= 256;
	XPad				= 1;
	YPad				= 1;
	Gamma				= 0.7f;
	Count				= 256;
	AntiAlias			= 0;
	Chars				= TEXT("");
	Wildcard			= TEXT("");
	Path				= TEXT("");
	Style				= 400;	// (FW_NORMAL)
	Italic				= 0;
	Underline			= 0;
	new(GetClass(),TEXT("Style"),             RF_Public)UIntProperty  (CPP_PROPERTY(Style            ), TEXT(""), CPF_Edit );
	new(GetClass(),TEXT("Italic"),            RF_Public)UBoolProperty (CPP_PROPERTY(Italic           ), TEXT(""), CPF_Edit );
	new(GetClass(),TEXT("Underline"),         RF_Public)UBoolProperty (CPP_PROPERTY(Underline        ), TEXT(""), CPF_Edit );
	new(GetClass(),TEXT("FontName"),          RF_Public)UStrProperty  (CPP_PROPERTY(FontName         ), TEXT(""), CPF_Edit );
	new(GetClass(),TEXT("Height"),            RF_Public)UFloatProperty(CPP_PROPERTY(Height           ), TEXT(""), CPF_Edit );
	new(GetClass(),TEXT("USize"),             RF_Public)UIntProperty  (CPP_PROPERTY(USize            ), TEXT(""), CPF_Edit );
	new(GetClass(),TEXT("VSize"),             RF_Public)UIntProperty  (CPP_PROPERTY(VSize            ), TEXT(""), CPF_Edit );
	new(GetClass(),TEXT("XPad"),              RF_Public)UIntProperty  (CPP_PROPERTY(XPad             ), TEXT(""), CPF_Edit );
	new(GetClass(),TEXT("YPad"),              RF_Public)UIntProperty  (CPP_PROPERTY(YPad             ), TEXT(""), CPF_Edit );
	new(GetClass(),TEXT("Count"),             RF_Public)UIntProperty  (CPP_PROPERTY(Count            ), TEXT(""), CPF_Edit );
	new(GetClass(),TEXT("Gamma"),             RF_Public)UFloatProperty(CPP_PROPERTY(Gamma            ), TEXT(""), CPF_Edit );
	new(GetClass(),TEXT("Chars"),             RF_Public)UStrProperty  (CPP_PROPERTY(Chars            ), TEXT(""), CPF_Edit );
	new(GetClass(),TEXT("AntiAlias"),         RF_Public)UBoolProperty (CPP_PROPERTY(AntiAlias        ), TEXT(""), CPF_Edit );
	new(GetClass(),TEXT("UnicodeRange"),      RF_Public)UStrProperty  (CPP_PROPERTY(UnicodeRange     ), TEXT(""), CPF_Edit );
	new(GetClass(),TEXT("Path"),              RF_Public)UStrProperty  (CPP_PROPERTY(Path             ), TEXT(""), CPF_Edit );
	new(GetClass(),TEXT("Wildcard"),          RF_Public)UStrProperty  (CPP_PROPERTY(Wildcard         ), TEXT(""), CPF_Edit );
	new(GetClass(),TEXT("ExtendBoxTop"),      RF_Public)UIntProperty  (CPP_PROPERTY(ExtendBoxTop     ), TEXT(""), CPF_Edit );
	new(GetClass(),TEXT("ExtendBoxBottom"),   RF_Public)UIntProperty  (CPP_PROPERTY(ExtendBoxBottom  ), TEXT(""), CPF_Edit );
	new(GetClass(),TEXT("ExtendBoxRight"),    RF_Public)UIntProperty  (CPP_PROPERTY(ExtendBoxRight   ), TEXT(""), CPF_Edit );
	new(GetClass(),TEXT("ExtendBoxLeft"),     RF_Public)UIntProperty  (CPP_PROPERTY(ExtendBoxLeft    ), TEXT(""), CPF_Edit );

	unguard;
}

// (stock 0x1035aa80: only the string members' constructors)
UTrueTypeFontFactory::UTrueTypeFontFactory()
{
}

// (stock 0x1035b240, 2993 bytes: renders a Windows TrueType font into font pages; XMP's TTFontImport.cpp
// is a later form of it)
UObject* UTrueTypeFontFactory::FactoryCreateNew( UClass* Class, UObject* InParent, FName Name, DWORD Flags, UObject* Context, FFeedbackContext* Warn )
{
	RETAIL_NOT_PORTED( TEXT("UTrueTypeFontFactory::FactoryCreateNew (stock 0x1035b240)") );
	return NULL;
}

// (stock 0x1035ab20, 684 bytes)
UTexture* UTrueTypeFontFactory::CreateTextureFromDC( UFont* Font, DWORD dc, INT RowHeight, INT TextureNum )
{
	RETAIL_NOT_PORTED( TEXT("UTrueTypeFontFactory::CreateTextureFromDC (stock 0x1035ab20)") );
	return NULL;
}

/*-----------------------------------------------------------------------------
	URenderTarget and FStaticRenderTarget (build 829's FStaticTexture under
	another name; nothing in the stock DLLs creates one).
-----------------------------------------------------------------------------*/

IMPLEMENT_CLASS(URenderTarget);

// (stock 0x10469ce0)
URenderTarget::URenderTarget()
{
	guard(URenderTarget::URenderTarget);
	RenderTargetInterface = new FStaticRenderTarget(this);
	unguard;
}

// (stock 0x10467130)
void URenderTarget::Destroy()
{
	guard(URenderTarget::Destroy);
	delete RenderTargetInterface;
	RenderTargetInterface = NULL;
	Super::Destroy();
	unguard;
}

// (stock 0x104650c0)
FBaseTexture* URenderTarget::GetRenderInterface()
{
	return RenderTargetInterface;
}

// (stock 0x10467a80)
FStaticRenderTarget::FStaticRenderTarget(URenderTarget* InTexture)
{
	Texture = InTexture;
	CacheId = MakeCacheID(CID_RenderTexture,Texture);
	LastRevision = 1;
}

// (stock 0x103feac0, folded with FStaticCubemap's)
QWORD FStaticRenderTarget::GetCacheId()
{
	return CacheId;
}

// (stock 0x10465030)
INT FStaticRenderTarget::GetRevision()
{
	if(Texture->bRealtimeChanged)
	{
		LastRevision++;
		Texture->bRealtimeChanged = 0;
	}
	return LastRevision;
}

// (stock 0x10465050)
INT FStaticRenderTarget::GetWidth()
{
	return Texture->USize;
}

// (stock 0x10465060)
INT FStaticRenderTarget::GetHeight()
{
	return Texture->VSize;
}

// (stock 0x104669e0: as FStaticTexture::GetFirstMip 0x10466290)
INT FStaticRenderTarget::GetFirstMip()
{
	return Min<BYTE>( Texture->Mips.Num()-1, (&UTexture::__Client->NoneDetail)[Texture->LODSet] );
}

// (stock 0x10465070)
INT FStaticRenderTarget::GetNumMips()
{
	return Texture->Mips.Num();
}

// (stock 0x10465080)
ETextureFormat FStaticRenderTarget::GetFormat()
{
	return (ETextureFormat) Texture->Format;
}

// (stock 0x10465090)
ETexClampMode FStaticRenderTarget::GetUClamp()
{
	return (ETexClampMode) Texture->UClampMode;
}

// (stock 0x104650a0)
ETexClampMode FStaticRenderTarget::GetVClamp()
{
	return (ETexClampMode) Texture->VClampMode;
}

// (stock 0x10466a20)
void* FStaticRenderTarget::GetRawTextureData(INT MipIndex)
{
	guard(FStaticRenderTarget::GetRawTextureData);
	if(!Texture->bParametric)
		Texture->Mips(MipIndex).DataArray.Load();
	return &Texture->Mips(MipIndex).DataArray(0);
	unguard;
}

// (stock 0x10466ac0: build 829's FStaticTexture::GetTextureData - the retail FStaticTexture's (UnTex.cpp, stock
// 0x10466370) without its check for missing data, and DXT rows always copied one by one. No retail package
// holds a render target and no stock DLL makes one: the game never calls this.)
void FStaticRenderTarget::GetTextureData(INT MipIndex,void* Dest,INT DestStride,ETextureFormat DestFormat,UBOOL ColoredMips)
{
	guard(FStaticRenderTarget::GetTextureData);

	FMipmap&		Mipmap = Texture->Mips(MipIndex);
	ETextureFormat	SourceFormat = (ETextureFormat) Texture->Format;

	if(!Texture->bParametric)
		Mipmap.DataArray.Load();

	if( ColoredMips )
	{
		// The colour runs from blue for the first mipmap to red for the last; the 16 bit colour of the DXT
		// blocks is the 555 one, in the block's upper half.
		INT		NumMips = Texture->Mips.Num();
		INT		Middle = Abs( MipIndex - (NumMips / 2) / NumMips );
		FLOAT	Fraction = MipIndex * 255.f / NumMips;
		FColor	MipColor;
		MipColor.B = (BYTE)(INT)( 255.f - Fraction );
		MipColor.G = (BYTE)(INT)( Middle * 255.f );
		MipColor.R = (BYTE)(INT)( Fraction );
		MipColor.A = 128;

		if( DestFormat == TEXF_DXT1 )
		{
			QWORD	ColorPattern = (QWORD)MipColor.HiColor555() << 32;
			INT		USize		= Max(Mipmap.USize,4),
					VSize		= Max(Mipmap.VSize,4),
					NumRows		= VSize / 4,
					NumColums	= USize / 4;
			BYTE*	Dummy		= (BYTE*) Dest;
			for( INT Y=0; Y<NumRows; Y++ )
			{
				QWORD* DestData = (QWORD*) Dummy;
				for( INT X=0; X<NumColums; X++ )
					*(DestData++) = ColorPattern;
				Dummy += DestStride;
			}
		}
		else if( (DestFormat == TEXF_DXT3) || (DestFormat == TEXF_DXT5) )
		{
			// Alpha is set to 0.5.
			QWORD	ColorPattern = (QWORD)MipColor.HiColor555() << 32,
#if __GNUG__
					AlphaPattern = (DestFormat == TEXF_DXT3) ? 0x7777777777777777LLU : 0x8081ffffffffffffLLU;
#else
					AlphaPattern = (DestFormat == TEXF_DXT3) ? 0x7777777777777777 : 0x8081ffffffffffff;
#endif
			INT		USize		= Max(Mipmap.USize,4),
					VSize		= Max(Mipmap.VSize,4),
					NumRows		= VSize / 4,
					NumColums	= USize / 4;
			BYTE*	Dummy		= (BYTE*) Dest;
			for( INT Y=0; Y<NumRows; Y++ )
			{
				QWORD* DestData = (QWORD*) Dummy;
				for( INT X=0; X<NumColums; X++ )
				{
					*(DestData++) = AlphaPattern;
					*(DestData++) = ColorPattern;
				}
				Dummy += DestStride;
			}
		}
		else if( DestFormat == TEXF_RGBA8 )
		{
			DWORD	Color = MipColor.DWColor();
			DWORD*	DestData = (DWORD*) Dest;
			for( INT i=DestStride * Mipmap.VSize / 4; i>0; --i )
				*(DestData++) = Color;
		}
	}
	else if( DestFormat == TEXF_DXT1 || DestFormat == TEXF_DXT3 || DestFormat == TEXF_DXT5 )
	{
		check(SourceFormat == DestFormat);

		BYTE*	SourceData = &Mipmap.DataArray(0);
		BYTE*	DestData = (BYTE*) Dest;
		INT		USize = Max(Mipmap.USize,4),
				VSize = Max(Mipmap.VSize,4),
				NumRows = VSize / 4,
				SourceStride = GetBytesPerPixel(SourceFormat,USize) * 4;

		for( INT Y=0; Y<NumRows; Y++ )
		{
			appMemcpy(DestData,SourceData,SourceStride);
			SourceData += SourceStride;
			DestData += DestStride;
		}
	}
	else if( SourceFormat == DestFormat )
	{
		// No format conversion.
		BYTE*	SourceData = &Mipmap.DataArray(0);
		BYTE*	DestData = (BYTE*) Dest;
		INT		SourceStride = GetBytesPerPixel(SourceFormat,Mipmap.USize);

		if( SourceStride == DestStride )
			appMemcpy(DestData,SourceData,SourceStride * Mipmap.VSize);
		else
		{
			for( INT Y=0; Y<Mipmap.VSize; Y++ )
			{
				appMemcpy(DestData,SourceData,SourceStride);
				SourceData += SourceStride;
				DestData += DestStride;
			}
		}
	}
	else if( SourceFormat == TEXF_P8 && DestFormat == TEXF_RGBA8 )
	{
		// Expand palettized texture to 32-bit RGBA (stock palette 0x107689d0).
		static DWORD	Palette[256];
		BYTE*			SourceData = &Mipmap.DataArray(0);

		appMemcpy(Palette,&Texture->Palette->Colors(0),Texture->Palette->Colors.Num() * sizeof(FColor));
		if(Texture->bMasked)
			Palette[0] = 0;

		DWORD*	DestData = (DWORD*) Dest;
		INT		Width = Mipmap.USize,
				DestSkip = DestStride / sizeof(DWORD),
				Height = Mipmap.VSize;

		for( INT Y=0; Y<Height; Y++ )
		{
			for( INT X=0; X<Width; X++ )
				DestData[X] = Palette[SourceData[X]];
			DestData += DestSkip;
			SourceData += Width;
		}
	}
	else if( SourceFormat == TEXF_G16 && DestFormat == TEXF_RGBA8 )
	{
		// Expand 16-bit greyscale to 32-bit RGBA.
		_WORD*	SourceData = (_WORD*) &Mipmap.DataArray(0);
		FColor*	DestData = (FColor*) Dest;

		for( INT Y=0; Y<Mipmap.VSize; Y++ )
		{
			for( INT X=0; X<Mipmap.USize; X++ )
			{
				BYTE	Intensity = (*SourceData++) >> 8;
				*DestData++ = FColor(Intensity,Intensity,Intensity,255);
			}
			DestData += (DestStride - Mipmap.USize * sizeof(FColor)) / sizeof(FColor);
		}
	}

	if(!GIsEditor && !Texture->bParametric)
		Mipmap.DataArray.Unload();

	unguardf((TEXT("%s"),Texture->GetPathName()));
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
