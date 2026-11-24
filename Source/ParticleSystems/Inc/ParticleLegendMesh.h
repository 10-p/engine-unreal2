/*=============================================================================
	ParticleLegendMesh.h: what the particle systems use of the Golem mesh
	(Legend's skeletal mesh of the retail Unreal II).

	The retail source included Engine's UnLegendMesh.h and the Golem library's
	headers (GlmLib) here; this tree has neither yet. These are the parts of
	them the stock ParticleSystems.dll uses, declared from its code: the names
	are the ones the retail source used where XMP's source still has it in
	comments (!!MERGE in AElectricGenerator.cpp and UnForces.cpp), and the
	exported names of GlmLib.dll; the slots of the virtual tables are the
	offsets the stock DLL calls through. Names marked (name?) are ours.

	!!This belongs in Engine (UnLegendMesh.h) and in a header of the Golem
	library; when they exist, include them and delete this file.
=============================================================================*/

#ifndef _INC_ParticleLegendMesh
#define _INC_ParticleLegendMesh

namespace GLM
{
	// A vector, a rotation and a frame of the Golem library (its axes: see GolemToUnreal).
	struct VVec3
	{
		FLOAT x, y, z;
		VVec3() {}
		VVec3( FLOAT InX, FLOAT InY, FLOAT InZ ) : x(InX), y(InY), z(InZ) {}
	};
	struct VMat3
	{
		VVec3 R0, R1, R2;	// rows
	};
	struct VCoords3
	{
		VMat3 r;	// rotation
		VVec3 t;	// translation
		VVec3 s;	// scale
		VCoords3()
		{
			r.R0=VVec3(1,0,0); r.R1=VVec3(0,1,0); r.R2=VVec3(0,0,1);
			t=VVec3(0,0,0);
			s=VVec3(1,1,1);
		}
	};
	// V, given in the frame C, in the frame that holds C.
	inline VVec3 operator<<( const VVec3& V, const VCoords3& C )
	{
		FLOAT X=V.x*C.s.x, Y=V.y*C.s.y, Z=V.z*C.s.z;
		return VVec3
		(	X*C.r.R0.x + Y*C.r.R1.x + Z*C.r.R2.x + C.t.x
		,	X*C.r.R0.y + Y*C.r.R1.y + Z*C.r.R2.y + C.t.y
		,	X*C.r.R0.z + Y*C.r.R1.z + Z*C.r.R2.z + C.t.z
		);
	}
	// The frame A, given in the frame C, in the frame that holds C.
	inline VCoords3 operator<<( const VCoords3& A, const VCoords3& C )
	{
		VCoords3 R;
		#define GLM_ROW(Row) \
			R.r.Row.x = A.r.Row.x*C.r.R0.x + A.r.Row.y*C.r.R1.x + A.r.Row.z*C.r.R2.x; \
			R.r.Row.y = A.r.Row.x*C.r.R0.y + A.r.Row.y*C.r.R1.y + A.r.Row.z*C.r.R2.y; \
			R.r.Row.z = A.r.Row.x*C.r.R0.z + A.r.Row.y*C.r.R1.z + A.r.Row.z*C.r.R2.z;
		GLM_ROW(R0) GLM_ROW(R1) GLM_ROW(R2)
		#undef GLM_ROW
		R.t = A.t << C;
		R.s = VVec3( A.s.x*C.s.x, A.s.y*C.s.y, A.s.z*C.s.z );
		return R;
	}

	// What an entity is asked to work out for its vertices (REntEntity::EntityVertexEval): a buffer for each
	// kind of vertex data, filled where its flags say so.
	enum { ENTVEBF_Evaluate = 1 };
	struct CEntVertexEvalBuffer
	{
		DWORD	mFlags;
		void*	mData;
		void*	mData2;		// (name?) the third argument of Init: the particle systems pass NULL
		DWORD	mFirst;
		DWORD	mCount;
		DWORD	mUnknown;
		void Init( DWORD InFlags, void* InData, void* InData2, DWORD InFirst, DWORD InCount )
		{
			mFlags=InFlags; mData=InData; mData2=InData2; mFirst=InFirst; mCount=InCount; mUnknown=0;
		}
	};
	struct CEntVertexEval
	{
		CEntVertexEvalBuffer	mPoints;
		CEntVertexEvalBuffer	mUnknownBuffers[11];	// (the normals, colours and texture coordinates: not used here)
		DWORD					mUnknown[2];
		CEntVertexEval() { appMemzero( this, sizeof(*this) ); }
	};

	// A model's vertex (which point it is at) and triangle.
	struct SEntModelVertex
	{
		_WORD	mPointIndex;
		_WORD	mUnknown[3];
	};
	struct SEntModelTrisTri
	{
		_WORD	mUnknown;
		_WORD	mVerts[3];
	};

	class IEntModelTris
	{
	public:
		virtual DWORD TrisGetTriangleCount()=0;	// slot 0 (+0x0)
		virtual SEntModelTrisTri* TrisGetTriangles()=0;	// slot 1 (+0x4)
	};
	class IEntModelLevel
	{
	public:
		virtual void IEntModelLevel_Slot0()=0;
		virtual void IEntModelLevel_Slot1()=0;
		virtual void IEntModelLevel_Slot2()=0;
		virtual void IEntModelLevel_Slot3()=0;
		virtual void IEntModelLevel_Slot4()=0;
		virtual void IEntModelLevel_Slot5()=0;
		virtual void IEntModelLevel_Slot6()=0;
		virtual IEntModelTris* LevelGetTris()=0;	// slot 7 (+0x1c)
	};
	class IEntModel
	{
	public:
		virtual void IEntModel_Slot0()=0;
		virtual SEntModelVertex* ModelGetVertices()=0;	// slot 1 (+0x4)
		virtual void IEntModel_Slot2()=0;
		virtual void IEntModel_Slot3()=0;
		virtual void IEntModel_Slot4()=0;
		virtual void IEntModel_Slot5()=0;
		virtual IEntModelLevel* ModelGetLevelForDetail( FLOAT Detail )=0;	// slot 6 (+0x18)
	};

	// A node of an entity (a bone). It is an item of a tree (TDatTreeItem<REntNode>, at +0x14): the stock DLL
	// imports the four Tree functions below from GlmLib.dll; they are written out here, from GlmLib's code,
	// so this package links without an import library of GlmLib.
	class REntNode;
	struct TDatTreeLink
	{
		TDatTreeLink*	mPrev;
		TDatTreeLink*	mNext;
		REntNode*		mOwner;
	};
	class REntNode
	{
	public:
		virtual void REntNode_Slot0()=0;
		virtual void REntNode_Slot1()=0;
		virtual void REntNode_Slot2()=0;
		virtual void REntNode_Slot3()=0;
		virtual void REntNode_Slot4()=0;
		virtual void REntNode_Slot5()=0;
		virtual void REntNode_Slot6()=0;
		virtual DWORD NodeGetIndex()=0;	// slot 7 (+0x1c)
		virtual void REntNode_Slot8()=0;
		virtual void REntNode_Slot9()=0;
		virtual void REntNode_Slot10()=0;
		virtual VCoords3 NodeGetCoords( bool bUnknown )=0;	// slot 11 (+0x2c)
		BYTE			mUnknown[0x10];
		// TDatTreeItem<REntNode>:
		TDatTreeLink	mParentLink;	// (name?) this node in the list of its parent's children
		REntNode*		mParent;
		TDatTreeLink	mChildren;		// the list of children: a ring through this
		REntNode* TreeGetParent()
		{
			return mParent;
		}
		bool TreeHasChildren()
		{
			return mChildren.mNext != &mChildren;
		}
		DWORD TreeGetChildCount()
		{
			DWORD Count=0;
			for( TDatTreeLink* Link=mChildren.mNext; Link!=&mChildren; Link=Link->mNext )
				Count++;
			return Count;
		}
		REntNode* TreeGetChild( DWORD Index )
		{
			TDatTreeLink* Link=mChildren.mNext;
			for( ; Link!=&mChildren && Index; Index-- )
				Link = Link->mNext;
			return Link!=&mChildren ? Link->mOwner : NULL;
		}
	};

	// Something attached to an entity at one of its nodes (a weapon in a hand).
	class REntEntity;
	class REntAttachment
	{
	public:
		virtual void REntAttachment_Slot0()=0;
		virtual void REntAttachment_Slot1()=0;
		virtual void REntAttachment_Slot2()=0;
		virtual void REntAttachment_Slot3()=0;
		virtual void REntAttachment_Slot4()=0;
		virtual void REntAttachment_Slot5()=0;
		virtual void REntAttachment_Slot6()=0;
		virtual void REntAttachment_Slot7()=0;
		virtual void REntAttachment_Slot8()=0;
		virtual void REntAttachment_Slot9()=0;
		virtual void REntAttachment_Slot10()=0;
		virtual REntNode* AttachmentGetNode()=0;		// (name?) the node it is attached at, or NULL	// slot 11 (+0x2c)
		virtual void REntAttachment_Slot12()=0;
		virtual REntEntity* AttachmentGetEntity()=0;	// (name?) the attached entity	// slot 13 (+0x34)
		virtual void REntAttachment_Slot14()=0;
		virtual void REntAttachment_Slot15()=0;
		virtual VCoords3 AttachmentGetCoords( bool bUnknown )=0;	// (name?) its frame at that node	// slot 16 (+0x40)
		virtual void REntAttachment_Slot17()=0;
		virtual void REntAttachment_Slot18()=0;
		virtual void REntAttachment_Slot19()=0;
		virtual void REntAttachment_Slot20()=0;
		virtual void REntAttachment_Slot21()=0;
		virtual void REntAttachment_Slot22()=0;
		virtual VCoords3 AttachmentModifiersUpdateCoords( const VCoords3& Coords )=0;	// slot 23 (+0x5c)
	};

	// An instance of a Golem mesh.
	class REntEntity
	{
	public:
		virtual void REntEntity_Slot0()=0;
		virtual void REntEntity_Slot1()=0;
		virtual void REntEntity_Slot2()=0;
		virtual void REntEntity_Slot3()=0;
		virtual void REntEntity_Slot4()=0;
		virtual void REntEntity_Slot5()=0;
		virtual IEntModel* EntityGetModel()=0;	// slot 6 (+0x18)
		virtual void REntEntity_Slot7()=0;
		virtual VCoords3 EntityGetOriginCoords()=0;	// slot 8 (+0x20)
		virtual void EntitySetOriginCoords( const VCoords3& Coords )=0;	// (name?)	// slot 9 (+0x24)
		virtual void REntEntity_Slot10()=0;
		virtual void REntEntity_Slot11()=0;
		virtual void REntEntity_Slot12()=0;
		virtual void REntEntity_Slot13()=0;
		virtual void REntEntity_Slot14()=0;
		virtual void REntEntity_Slot15()=0;
		virtual void REntEntity_Slot16()=0;
		virtual void REntEntity_Slot17()=0;
		virtual void REntEntity_Slot18()=0;
		virtual DWORD EntityGetNodeCount()=0;	// slot 19 (+0x4c)
		virtual void REntEntity_Slot20()=0;
		virtual REntNode* EntityGetNode( DWORD Index, bool bDefinition )=0;	// slot 21 (+0x54)
		virtual void REntEntity_Slot22()=0;
		virtual void REntEntity_Slot23()=0;
		virtual void REntEntity_Slot24()=0;
		virtual void REntEntity_Slot25()=0;
		virtual void REntEntity_Slot26()=0;
		virtual void REntEntity_Slot27()=0;
		virtual REntAttachment* EntityGetAttachment( const char* Name )=0;	// (name?)	// slot 28 (+0x70)
		virtual DWORD EntityGetPointCount()=0;	// slot 29 (+0x74)
		virtual void REntEntity_Slot30()=0;
		virtual void REntEntity_Slot31()=0;
		virtual void REntEntity_Slot32()=0;
		virtual void REntEntity_Slot33()=0;
		virtual bool EntityVertexEval( CEntVertexEval& Eval )=0;	// slot 34 (+0x88)
	};
}

// Golem's axes in Unreal's.
inline FVector GolemToUnreal( const FVector &V ){ return FVector(V.Z,-V.X,V.Y); }
//inline FVector UnrealToGolem( const FVector &V ){ return FVector(-V.Y,V.Z,V.X); }

// Engine's Golem mesh classes: only what is used of them here (the classes and GetEntity are Engine.dll's).
class ENGINE_API ULegendMesh : public UMesh
{
	DECLARE_CLASS(ULegendMesh,UMesh,0,Engine)
};
class ENGINE_API ULegendMeshInstance : public UMeshInstance
{
	DECLARE_CLASS(ULegendMeshInstance,UMeshInstance,0,Engine)
	GLM::REntEntity* GetEntity( INT Unknown=0 );	// (every caller here passes 0)
};

#endif
