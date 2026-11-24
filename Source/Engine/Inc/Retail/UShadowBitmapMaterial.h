/*=============================================================================
	UShadowBitmapMaterial.h: the C++ part of the retail game's UShadowBitmapMaterial.
	The retail source kept it in a file of this name, which we do not have: this
	is the cpptext block of the XMP script (Engine/Classes/ShadowBitmapMaterial.uc), to be
	corrected against the retail DLLs where they differ.
=============================================================================*/

	virtual void Destroy();

	virtual FBaseTexture* GetRenderInterface();
	virtual UBitmapMaterial* Get(FTime Time,UViewport* Viewport);
