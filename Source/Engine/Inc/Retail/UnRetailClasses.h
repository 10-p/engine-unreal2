/*=============================================================================
	UnRetailClasses.h: classes of the retail Engine.dll that neither the retail
	class header (Retail/EngineClasses.h) nor XMP's Engine declares:
	- the property objects of the mesh browser (the noexport script classes
	  Engine.MeshEditProps, AnimEditProps and SequEditProps; build 829 keeps
	  them in Engine, with an A prefix although they are objects);
	- the intrinsic texture and font factories (XMP has them in Editor);
	- the render target texture, URenderTarget, and its FStaticRenderTarget.
	The members are at the offsets of the retail game's layout dump and of the
	stock constructors; the functions are the stock Engine.dll's exports
	(Src/Retail/UnRetailClasses.cpp).
=============================================================================*/
#if !U2_STOCK_ABI
#pragma pack (push,4)	// script mirrors: laid out as the script (and Visual C++'s /Zp4) lays them out, 8-byte members on 4
#endif

class ENGINE_API AMeshEditProps : public UObject
{
public:
	FVector					NewScale;				// 0x28
	FVector					NewTranslation;			// 0x34
	FRotator				NewRotation;			// 0x40
	FVector					NewMinVisBound;			// 0x4c
	FVector					NewMaxVisBound;			// 0x58
	INT						NewLODStyle;			// 0x64
	class UMeshAnimation*	NewDefaultAnimation;	// 0x68
	class UMaterial*		Material[10];			// 0x6c (Material0..Material9 in the script)
	INT						MaterialOrder[10];		// 0x94 (MaterialOrder0..9)
	FName					OrigMat[10];			// 0xbc (OrigMat0..9); 0xe4 bytes in all
	DECLARE_CLASS(AMeshEditProps,UObject,CLASS_SafeReplace,Engine)

	// UObject interface.
	void PostLoad();
	void Serialize( FArchive& Ar );
	void PostEditChange();
};

class ENGINE_API AAnimEditProps : public UObject
{
public:
	FLOAT					GlobalCompression;		// 0x28; 0x2c bytes in all
	DECLARE_CLASS(AAnimEditProps,UObject,CLASS_SafeReplace,Engine)

	// UObject interface.
	void PostLoad();
	void Serialize( FArchive& Ar );
	void PostEditChange();
};

class ENGINE_API ASequEditProps : public UObject
{
public:
	FLOAT					NewRate;				// 0x28
	FLOAT					NewCompression;			// 0x2c
	FName					NewSeqName;				// 0x30; 0x34 bytes in all
	DECLARE_CLASS(ASequEditProps,UObject,CLASS_SafeReplace,Engine)

	// UObject interface.
	void PostLoad();
	void Serialize( FArchive& Ar );
	void PostEditChange();
};

/*-----------------------------------------------------------------------------
	Texture and font import (intrinsic classes; the editor's, kept in the
	retail Engine).
-----------------------------------------------------------------------------*/

class ENGINE_API UTextureFactory : public UFactory
{
	DECLARE_CLASS(UTextureFactory,UFactory,0,Engine)
	UTextureFactory();
	void StaticConstructor();
	UObject* FactoryCreateBinary( UClass* Class, UObject* InParent, FName Name, DWORD Flags, UObject* Context, const TCHAR* Type, const BYTE*& Buffer, const BYTE* BufferEnd, FFeedbackContext* Warn );	// 29
};

class ENGINE_API UFontFactory : public UTextureFactory
{
	DECLARE_CLASS(UFontFactory,UTextureFactory,0,Engine)
	UFontFactory();
	void StaticConstructor();
	UObject* FactoryCreateBinary( UClass* Class, UObject* InParent, FName Name, DWORD Flags, UObject* Context, const TCHAR* Type, const BYTE*& Buffer, const BYTE* BufferEnd, FFeedbackContext* Warn );	// 29
};

class ENGINE_API UTrueTypeFontFactory : public UFontFactory
{
	DECLARE_CLASS(UTrueTypeFontFactory,UFontFactory,0,Engine)
	// (Stock constructor 0x1035aa80; 0xe0 bytes. XMP's without Kerning and the drop shadows.)
	FStringNoInit	FontName;		// 0x68
	FLOAT			Height;			// 0x74
	INT				USize;			// 0x78
	INT				VSize;			// 0x7c
	INT				XPad;			// 0x80
	INT				YPad;			// 0x84
	INT				Count;			// 0x88
	FLOAT			Gamma;			// 0x8c
	FStringNoInit	Chars;			// 0x90
	UBOOL			AntiAlias;		// 0x9c
	FString			UnicodeRange;	// 0xa0
	FString			Wildcard;		// 0xac
	FString			Path;			// 0xb8
	INT				Style;			// 0xc4
	INT				Italic;			// 0xc8
	INT				Underline;		// 0xcc
	INT				ExtendBoxTop;	// 0xd0
	INT				ExtendBoxBottom;// 0xd4
	INT				ExtendBoxRight;	// 0xd8
	INT				ExtendBoxLeft;	// 0xdc

	UTrueTypeFontFactory();
	void StaticConstructor();
	UObject* FactoryCreateNew( UClass* Class, UObject* InParent, FName Name, DWORD Flags, UObject* Context, FFeedbackContext* Warn );	// 30
	UTexture* CreateTextureFromDC( UFont* Font, DWORD dc, INT RowHeight, INT TextureNum );
};

/*-----------------------------------------------------------------------------
	Render target texture.
-----------------------------------------------------------------------------*/

class FStaticRenderTarget;

class ENGINE_API URenderTarget : public UTexture
{
	DECLARE_CLASS(URenderTarget,UTexture,CLASS_SafeReplace,Engine)

	// The interface used to render this texture (0xbc; 0xc0 bytes in all).
	FStaticRenderTarget* RenderTargetInterface;

	// Constructor.
	URenderTarget();

	// UObject interface.
	void Destroy();							// 11

	// UBitmapMaterial interface.
	FBaseTexture* GetRenderInterface();		// 40
};

// (Build 829's FStaticTexture under another name: 0x14 bytes, the texture first.)
class ENGINE_API FStaticRenderTarget : public FTexture
{
private:

	class URenderTarget*	Texture;		// 0x4
	QWORD					CacheId;		// 0x8
	INT						LastRevision;	// 0x10

public:

	FStaticRenderTarget(URenderTarget* InTexture);

	virtual QWORD GetCacheId();
	virtual INT GetRevision();

	// A render target, not a texture: the stock table answers GetTextureInterface (slot 4) with NULL and
	// GetRenderTargetInterface (slot 6) with the object itself (Engine.dll 0x10302220, 0x103010e0). FRenderTarget
	// adds nothing to FBaseTexture, so the object serves as one.
	virtual FTexture* GetTextureInterface() { return NULL; }
	virtual FRenderTarget* GetRenderTargetInterface() { return (FRenderTarget*)(FBaseTexture*)this; }

	virtual INT GetWidth();
	virtual INT GetHeight();
	virtual INT GetFirstMip();
	virtual INT GetNumMips();
	virtual ETextureFormat GetFormat();

	virtual ETexClampMode GetUClamp();
	virtual ETexClampMode GetVClamp();

	virtual void* GetRawTextureData(INT MipIndex);
	virtual void GetTextureData(INT MipIndex,void* Dest,INT DestStride,ETextureFormat DestFormat,UBOOL ColoredMips=0);
	// (no GetUTexture: the stock table ends with GetTextureData, slot 15)
};
#if !U2_STOCK_ABI
#pragma pack (pop)
#endif
