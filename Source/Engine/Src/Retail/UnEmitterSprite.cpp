/*=============================================================================
	UnEmitterSprite.cpp: USpriteEmitter of Epic's particle system of build 829
	in the retail Unreal II (the stock UnSpriteEmitter.cpp). Written from the
	stock Engine.dll, each function's address in a comment; UT2003's source was
	the starting point.
=============================================================================*/

#include "EnginePrivate.h"
#include "UnEmitterPrivate.h"

/*-----------------------------------------------------------------------------
	USpriteEmitter.
-----------------------------------------------------------------------------*/

#define VerticesPerParticle		4
#define IndicesPerParticle		6
#define PrimitivesPerParticle	2

IMPLEMENT_CLASS(USpriteEmitter);

// (stock 0x1043a080, the same code as USparkEmitter's: no guard)
void USpriteEmitter::PostEditChange()
{
	Super::PostEditChange();
	CleanUp();
	Initialize( MaxParticles );
}

// Initializes the Emitter. (stock 0x1043a7e0)
void USpriteEmitter::Initialize( INT InMaxParticles )
{
	guard(USpriteEmitter::Initialize);
	Super::Initialize( InMaxParticles );
	RealProjectionNormal = ProjectionNormal.SafeNormal();
	unguard;
}

// CleanUp. (stock 0x1043a880)
void USpriteEmitter::CleanUp()
{
	guard(USpriteEmitter::CleanUp);
	Super::CleanUp();
	unguard;
}

//
// FSpriteParticleVertex (GetComponents stock 0x1043bbc0)
//
class FSpriteParticleVertex
{
public:

	FVector	Position;
	FColor	Color;
	FLOAT	U,
			V,
			U2,
			V2;

	static INT GetComponents(FVertexComponent* OutComponents)
	{
		OutComponents[0].Type = CT_Float3;
		OutComponents[0].Function = FVF_Position;
		OutComponents[1].Type = CT_Color;
		OutComponents[1].Function = FVF_Diffuse;
		OutComponents[2].Type = CT_Float2;
		OutComponents[2].Function = FVF_TexCoord0;
		OutComponents[3].Type = CT_Float2;
		OutComponents[3].Function = FVF_TexCoord1;

		return 4;
	}
};

//
// FSpriteParticleVertexStream (constructor stock 0x1043bc50, table 0x105368d8)
//
class FSpriteParticleVertexStream : public FParticleVertexStream<FSpriteParticleVertex>
{
public:

	USpriteEmitter*		Emitter;
	INT					NumParticles;
	FLevelSceneNode*	SceneNode;

	// Constructor.
	FSpriteParticleVertexStream(USpriteEmitter* InEmitter,INT InNumParticles,FLevelSceneNode* InSceneNode)
	{
		Emitter			= InEmitter;
		NumParticles	= InNumParticles;
		SceneNode		= InSceneNode;
	}

	// (stock 0x1043bcb0)
	virtual INT GetSize()
	{
		return NumParticles * sizeof(FSpriteParticleVertex) * VerticesPerParticle;
	}

	// Generates the sprite vertices procedurally. (stock 0x1043bcc0: the time in milliseconds goes to the
	// counter 0x24 of the owner's level's engine, UT2003's sprite setup cycles)
	virtual void GetStreamData(void* Dest)
	{
		DWORD RenderStartTime = appCycles();
		Emitter->FillVertexBuffer( (FSpriteParticleVertex*) Dest, SceneNode );
		Emitter->Owner->XLevel->Engine->Stats->RetailUnknown024 += (appCycles() - RenderStartTime) * GSecondsPerCycle * 1000.0;
	}
};

//
// FSpriteParticleIndexBuffer (table 0x105368a4)
//
class FSpriteParticleIndexBuffer : public FIndexBuffer
{
public:

	INT		NumParticles;
	QWORD	CacheId;

	// Constructor.
	FSpriteParticleIndexBuffer( INT InNumParticles )
	{
		NumParticles	= InNumParticles;
		CacheId			= MakeCacheID(CID_RenderIndices);
	}

	// (stock 0x103feac0)
	virtual QWORD GetCacheId()
	{
		return CacheId;
	}

	// (stock 0x1043bb80)
	virtual INT GetRevision()
	{
		return 1;
	}

	// (stock 0x1043a8f0)
	virtual INT GetSize()
	{
		return NumParticles * sizeof(_WORD) * IndicesPerParticle;
	}

	// (stock 0x1043a900)
	virtual void GetContents(INDEXDATA* Data)
	{
		_WORD* WordData = (_WORD*)Data;
		for(INT VerticesIndex=0; VerticesIndex<NumParticles; VerticesIndex++)
		{
			*(WordData++) = 4*VerticesIndex+0;
			*(WordData++) = 4*VerticesIndex+1;
			*(WordData++) = 4*VerticesIndex+2;
			*(WordData++) = 4*VerticesIndex+2;
			*(WordData++) = 4*VerticesIndex+1;
			*(WordData++) = 4*VerticesIndex+3;
		}
	}
};

// Fills vertex buffer with data - called indirectly. (stock 0x1043a960: no guard)
INT USpriteEmitter::FillVertexBuffer( FSpriteParticleVertex* Vertices, FLevelSceneNode* SceneNode )
{
	FVector ViewLocation = SceneNode->ViewOrigin;

	FVector ProjBase     = SceneNode->Deproject(FPlane(0,0,0,1));
	FVector ProjUp		 = SceneNode->Deproject(FPlane(0,-1,0,1)) - ProjBase;
	FVector ProjRight	 = SceneNode->Deproject(FPlane(1,0,0,1)) - ProjBase;
	FVector ProjFront	 = ProjRight ^ ProjUp;

	// Transform coordinate system. (The stock code transforms the view location as a direction too.)
	if ( CoordinateSystem == PTCS_Relative )
	{
		ViewLocation	= ViewLocation	.TransformVectorBy( GMath.UnitCoords / Owner->Location / Owner->Rotation );
		ProjUp			= ProjUp		.TransformVectorBy( GMath.UnitCoords / Owner->Location / Owner->Rotation );
		ProjRight		= ProjRight		.TransformVectorBy( GMath.UnitCoords / Owner->Location / Owner->Rotation );
		ProjFront		= ProjFront		.TransformVectorBy( GMath.UnitCoords / Owner->Location / Owner->Rotation );
	}

	// Rotate normal if actor gets rotated.
	FVector RotatedProjectionNormal = RealProjectionNormal;
	if ( UseRotationFrom == PTRS_Actor && Owner)
		RotatedProjectionNormal = RotatedProjectionNormal.TransformVectorBy( GMath.UnitCoords * Owner->Rotation );

	// Better safe than sorry.
	ProjUp.Normalize();
	ProjRight.Normalize();
	ProjFront.Normalize();

	FSpriteParticleVertex* Vertex = &Vertices[0];

	for(INT Index=0; Index<ActiveParticles; Index++)
	{
		FParticle* Particle = &Particles(Index);

		if(!(Particle->Flags & PTF_Active))
			continue;

		// Color.
		FColor Color = Particle->Color;

		// Time.
		FLOAT Time			= Particle->Time;
		FLOAT RelativeTime;
		if ( Particle->MaxLifetime )
			RelativeTime	= Clamp( Time / Particle->MaxLifetime, 0.f, 1.f );
		else
			RelativeTime	= 0.f;

		// Projection code.
		FVector Up;
		FVector Right;
		FVector ProjTemp;
		FVector Direction;

		if ( UseDirectionAs == PTDU_None )
		{
			Direction = FVector(0,0,0);
		}
		else if ( UseDirectionAs == PTDU_Normal )
		{
			Direction = RotatedProjectionNormal;
		}
		else if ( UseDirectionAs == PTDU_Forward )
		{
			Direction = Particle->Location - Particle->OldLocation;
			Direction.Normalize();
		}
		else
		{
			Direction = Particle->Location - Particle->OldLocation;
			Direction.Normalize();
			if ( (UseDirectionAs == PTDU_UpAndNormal) || (UseDirectionAs == PTDU_RightAndNormal) )
			{
				ProjTemp = Direction ^ RealProjectionNormal;
			}
			else
			{
				ProjTemp = Direction ^ (Particle->Location - ViewLocation);
				ProjTemp.Normalize();
			}
		}

		FVector RotationAxis = ProjFront;
		switch ( UseDirectionAs )
		{
		case PTDU_None:
			Up	  = ProjUp    * Particle->Size.X;
			Right = ProjRight * Particle->Size.X;
			break;
		case PTDU_Up:
		case PTDU_UpAndNormal:
			Up	  = Direction * Particle->Size.Y;
			Right = ProjTemp  * Particle->Size.X;
			break;
		case PTDU_Right:
		case PTDU_RightAndNormal:
			Up    = ProjTemp  * Particle->Size.Y;
			Right = Direction * Particle->Size.X;
			break;
		case PTDU_Forward:
		case PTDU_Normal:
			Up    = (Direction ^ Direction.GetNonParallel()) * Particle->Size.Y;
			Right = (Direction ^ Up).SafeNormal() * Particle->Size.X;
			RotationAxis = Direction;
			break;
		default:
			Up	  = FVector(0,0,0);
			Right = FVector(0,0,0);
			break;
		}

		// Rotation/ Spinning.
		if ( SpinParticles )
		{
			INT Angle;
			if ( Particle->SpinsPerSecond.X < 0 )
				Angle = 0xFFFF - (appRound(Particle->StartSpin.X - Time * Particle->SpinsPerSecond.X) & 0xFFFF);
			else
				Angle = appRound(Time * Particle->SpinsPerSecond.X + Particle->StartSpin.X) & 0xFFFF;

			Up    =    Up.RotateAngleAxis(Angle, RotationAxis);
			Right = Right.RotateAngleAxis(Angle, RotationAxis);
		}

		// UV generation.
		FLOAT UMin  = 0; FLOAT UMax  = 1; FLOAT VMin  = 0; FLOAT U2Min = 0;
		FLOAT U2Max = 1; FLOAT VMax  = 1; FLOAT V2Min = 0; FLOAT V2Max = 1;

		FLOAT FU = 1.f;
		FLOAT FV = 1.f;
		INT Section = Particle->Subdivision;

		if (TextureUSubdivisions && TextureVSubdivisions)
		{
			FU	= 1.f / TextureUSubdivisions;
			FV	= 1.f / TextureVSubdivisions;

			if ( Section != -1 )
			{
				VMin  = (Section % TextureVSubdivisions) * FV;
				VMax  = Min( VMin + FV, 1.f );

				UMin  = (Section / TextureVSubdivisions) * FU;
				UMax  = Min( UMin + FU, 1.f );
			}
			else if ( Particle->MaxLifetime )
			{
				INT SubDivs	= TextureUSubdivisions * TextureVSubdivisions;

				if (UseSubdivisionScale)
				{
					INT t;
					for (t=0; t<SubdivisionScale.Num(); t++)
						if (RelativeTime <= SubdivisionScale(t))
							break;
					Section = t;
				}
				else if (SubdivisionEnd)
				{
					SubDivs = Max( 1, SubdivisionEnd - SubdivisionStart );
					Section	= appFloor(RelativeTime * SubDivs) + SubdivisionStart;
				}
				else
					Section	= appFloor(RelativeTime * SubDivs);

				Section = Clamp( Section, 0, TextureUSubdivisions * TextureVSubdivisions - 1 );

				VMin  = (Section % TextureVSubdivisions) * FV;
				VMax  = Min( VMin + FV, 1.f );

				UMin  = (Section / TextureVSubdivisions) * FU;
				UMax  = Min( UMin + FU, 1.f );

				if ( BlendBetweenSubdivisions )
				{
					if ( ++Section != SubDivs )
					{
						V2Min  = (Section % TextureVSubdivisions) * FV;
						V2Max  = V2Min + FV;

						U2Min  = (Section / TextureVSubdivisions) * FU;
						U2Max  = U2Min + FU;
					}
					else
					{
						V2Min = VMin;
						V2Max = VMax;
						U2Min = UMin;
						U2Max = UMax;
					}
					FLOAT Alpha;
					if ( UseSubdivisionScale && (SubdivisionScale.Num() > SubDivs) )
					{
						FLOAT Offset;
						if ( --Section == 0 )
							Offset = 0.f;
						else
							Offset = SubdivisionScale( Section - 1 );
						FLOAT Length = Min(1.f, SubdivisionScale( Section )) - Offset;
						Alpha  = (RelativeTime - Offset ) / Length;
					}
					else
					{
						FLOAT Temp  = RelativeTime * SubDivs;
						Alpha = Temp - appFloor(Temp);
					}
					Color.A = (BYTE)(INT)(255 * Alpha);
				}
			}
		}

		FVector ParticleLocation = Particle->Location;

		Vertex->Position	= ParticleLocation - Up - Right;
		Vertex->Color		= Color;
		Vertex->U			= UMin;
		Vertex->U2			= U2Min;
		Vertex->V			= VMax;
		Vertex->V2			= V2Max;
		Vertex++;

		Vertex->Position	= ParticleLocation - Up + Right;
		Vertex->Color		= Color;
		Vertex->U			= UMax;
		Vertex->U2			= U2Max;
		Vertex->V			= VMax;
		Vertex->V2			= V2Max;
		Vertex++;

		Vertex->Position	= ParticleLocation + Up - Right;
		Vertex->Color		= Color;
		Vertex->U			= UMin;
		Vertex->U2			= U2Min;
		Vertex->V			= VMin;
		Vertex->V2			= V2Min;
		Vertex++;

		Vertex->Position	= ParticleLocation + Up + Right;
		Vertex->Color		= Color;
		Vertex->U			= UMax;
		Vertex->U2			= U2Max;
		Vertex->V			= VMin;
		Vertex->V2			= V2Min;
		Vertex++;
	}

	return 0;
}

// Renders all active particles. (stock 0x1043bd50)
INT USpriteEmitter::RenderParticles(FDynamicActor* DynActor,FLevelSceneNode* SceneNode,TList<FDynamicLight*>* Lights,FRenderInterface* RI)
{
	guard(USpriteEmitter::RenderParticles);

	// Handles clock'ing and other high level options.
	UParticleEmitter::RenderParticles( DynActor, SceneNode, Lights, RI );

	if ( Texture == NULL )
		return 0;

	INT RenderedParticles = 0;

	// Render all active particles.
	if( ActiveParticles > 0 )
	{
		// Calculate the number of active particles.
		for(INT ParticleIndex = 0;ParticleIndex < ActiveParticles;ParticleIndex++)
		{
			FParticle*	Particle = &Particles(ParticleIndex);

			if(Particle->Flags & PTF_Active)
				RenderedParticles++;
		}

		// Bail out if nothing to render.
		if (!RenderedParticles)
			return 0;

		// Create the dynamic vertex stream and index buffer.
		FSpriteParticleVertexStream SpriteParticleVertices(this,RenderedParticles,SceneNode);
		FSpriteParticleIndexBuffer  SpriteParticleIndices(RenderedParticles);

		// Rotate & translate if needed.
		if ( CoordinateSystem == PTCS_Relative )
		{
			FMatrix	LocalToWorld = FRotationMatrix(Owner->Rotation) * FTranslationMatrix(Owner->Location);
			RI->SetTransform(TT_LocalToWorld,LocalToWorld);
		}
		else
			RI->SetTransform(TT_LocalToWorld,FMatrix::Identity);

		// Set texture and blending. (One material of the emitter class: the stock 0x107642f0.)
		DECLARE_STATIC_UOBJECT( UParticleMaterial, ParticleMaterial, {} );
		ParticleMaterial->ParticleBlending			= DrawStyle;
		ParticleMaterial->BitmapMaterial			= Texture;
		ParticleMaterial->BlendBetweenSubdivisions	= BlendBetweenSubdivisions && !UseRandomSubdivision;
		ParticleMaterial->RenderTwoSided			= 1;

		RI->EnableLighting(0,1);
		RI->SetMaterial(ParticleMaterial);

		// Set the particle vertex stream and index buffer. The particle vertices aren't actually
		// generated until now.
		INT	BaseVertexIndex = RI->SetDynamicStream(VS_FixedFunction,&SpriteParticleVertices),
			BaseIndex		= RI->SetDynamicIndexBuffer(&SpriteParticleIndices,BaseVertexIndex);

		RI->DrawPrimitive(
			PT_TriangleList,
			BaseIndex,
			RenderedParticles * PrimitivesPerParticle,
			0,
			RenderedParticles * VerticesPerParticle - 1
			);
	}

	return RenderedParticles;

	unguard;
}

/*-----------------------------------------------------------------------------
	The End.
-----------------------------------------------------------------------------*/
