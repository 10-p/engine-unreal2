/*=============================================================================
	AKConstraint.h: the C++ part of the retail game's AKConstraint.
	The retail source kept it in a file of this name, which we do not have: this
	is the cpptext block of the XMP script (Engine/Classes/KConstraint.uc), to be
	corrected against the retail DLLs where they differ.
=============================================================================*/

#ifdef WITH_KARMA
    virtual MdtConstraintID getKConstraint();	// (not const in the retail table)
    virtual McdModelID getKModel();	// (the retail AActor's is not const)


	virtual void PostEditChange();

    virtual void KUpdateConstraintParams();
	
	virtual void CheckForErrors(); // used for checking that this constraint is valid buring map build
	virtual void RenderEditorSelected(FLevelSceneNode* SceneNode,FRenderInterface* RI, FDynamicActor* FDA);

#endif
