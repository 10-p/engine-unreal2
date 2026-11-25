/*=============================================================================
	UShadowBitmapMaterialFallback.h: the functions of the retail Unreal II's
	UShadowBitmapMaterialFallback, as the stock Engine.dll exports them. Both
	virtual ones are inline in the stock header (the function-local texture is
	exported with the class); the numbers are their slots in the stock table.
=============================================================================*/

	// Constructors. (Stock 0x1030a850: public, nothing of its own.)
	UShadowBitmapMaterialFallback() {}

	// UBitmapMaterial interface.

	// (stock 0x1030a7d0: a grey texture for every viewer)
	virtual FBaseTexture* GetRenderInterface()	// 40
	{
		static FSolidColorTexture InvalidShadowTexture(FColor(127,127,127));
		return &InvalidShadowTexture;
	}

	// (stock 0x1030a840: always the blob shadow)
	virtual UBitmapMaterial* Get(FTime Time,UViewport* Viewport)	// 41
	{
		return BlobShadow;
	}
