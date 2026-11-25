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

// (stock 0x1035bf40, 3605 bytes: BMP and PCX import; XMP's Editor/Src/UnEdFact.cpp has a larger one)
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

// (stock 0x1035aef0, 696 bytes: a font from a bitmap)
UObject* UFontFactory::FactoryCreateBinary( UClass* Class, UObject* InParent, FName Name, DWORD Flags, UObject* Context, const TCHAR* Type, const BYTE*& Buffer, const BYTE* BufferEnd, FFeedbackContext* Warn )
{
	RETAIL_NOT_PORTED( TEXT("UFontFactory::FactoryCreateBinary (stock 0x1035aef0)") );
	return NULL;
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

// (stock 0x10466ac0, 1402 bytes: build 829's FStaticTexture::GetTextureData - coloured mips, DXT blocks copied
// with a check of the formats ("UnTex.cpp" line 2241), the rest converted)
void FStaticRenderTarget::GetTextureData(INT MipIndex,void* Dest,INT DestStride,ETextureFormat DestFormat,UBOOL ColoredMips)
{
	RETAIL_NOT_PORTED( TEXT("FStaticRenderTarget::GetTextureData (stock 0x10466ac0)") );
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
