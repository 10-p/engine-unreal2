/*=============================================================================
	D3DXCompat.cpp: the four D3DX8 functions the driver uses, for builds without d3dx8.lib.

	D3DX8 exists only as an MSVC static library. The matrix functions are written out here; the shader
	assembler is borrowed from d3dx9_36.dll when the system has one (its assembler emits the same token
	stream for the DirectX 8 shader versions), and fails otherwise.
=============================================================================*/

#if !_MSC_VER

#include "D3DDrv.h"

D3DXMATRIX* WINAPI D3DXMatrixMultiply( D3DXMATRIX* Out, CONST D3DXMATRIX* M1, CONST D3DXMATRIX* M2 )
{
	D3DXMATRIX R;
	for( INT i=0; i<4; i++ )
		for( INT j=0; j<4; j++ )
			R.m[i][j] = M1->m[i][0]*M2->m[0][j] + M1->m[i][1]*M2->m[1][j] + M1->m[i][2]*M2->m[2][j] + M1->m[i][3]*M2->m[3][j];
	*Out = R;
	return Out;
}

D3DXMATRIX* WINAPI D3DXMatrixTranspose( D3DXMATRIX* Out, CONST D3DXMATRIX* M )
{
	D3DXMATRIX R;
	for( INT i=0; i<4; i++ )
		for( INT j=0; j<4; j++ )
			R.m[i][j] = M->m[j][i];
	*Out = R;
	return Out;
}

D3DXMATRIX* WINAPI D3DXMatrixInverse( D3DXMATRIX* Out, FLOAT* Determinant, CONST D3DXMATRIX* M )
{
	// Cofactor expansion on the 2x2 sub-determinants of the two row pairs.
	const FLOAT (*m)[4] = M->m;
	FLOAT s0 = m[0][0]*m[1][1] - m[1][0]*m[0][1];
	FLOAT s1 = m[0][0]*m[1][2] - m[1][0]*m[0][2];
	FLOAT s2 = m[0][0]*m[1][3] - m[1][0]*m[0][3];
	FLOAT s3 = m[0][1]*m[1][2] - m[1][1]*m[0][2];
	FLOAT s4 = m[0][1]*m[1][3] - m[1][1]*m[0][3];
	FLOAT s5 = m[0][2]*m[1][3] - m[1][2]*m[0][3];
	FLOAT c5 = m[2][2]*m[3][3] - m[3][2]*m[2][3];
	FLOAT c4 = m[2][1]*m[3][3] - m[3][1]*m[2][3];
	FLOAT c3 = m[2][1]*m[3][2] - m[3][1]*m[2][2];
	FLOAT c2 = m[2][0]*m[3][3] - m[3][0]*m[2][3];
	FLOAT c1 = m[2][0]*m[3][2] - m[3][0]*m[2][2];
	FLOAT c0 = m[2][0]*m[3][1] - m[3][0]*m[2][1];
	FLOAT Det = s0*c5 - s1*c4 + s2*c3 + s3*c2 - s4*c1 + s5*c0;
	if( Determinant )
		*Determinant = Det;
	if( Det==0.f )
		return NULL;
	FLOAT Inv = 1.f / Det;
	D3DXMATRIX R;
	R.m[0][0] = ( m[1][1]*c5 - m[1][2]*c4 + m[1][3]*c3) * Inv;
	R.m[0][1] = (-m[0][1]*c5 + m[0][2]*c4 - m[0][3]*c3) * Inv;
	R.m[0][2] = ( m[3][1]*s5 - m[3][2]*s4 + m[3][3]*s3) * Inv;
	R.m[0][3] = (-m[2][1]*s5 + m[2][2]*s4 - m[2][3]*s3) * Inv;
	R.m[1][0] = (-m[1][0]*c5 + m[1][2]*c2 - m[1][3]*c1) * Inv;
	R.m[1][1] = ( m[0][0]*c5 - m[0][2]*c2 + m[0][3]*c1) * Inv;
	R.m[1][2] = (-m[3][0]*s5 + m[3][2]*s2 - m[3][3]*s1) * Inv;
	R.m[1][3] = ( m[2][0]*s5 - m[2][2]*s2 + m[2][3]*s1) * Inv;
	R.m[2][0] = ( m[1][0]*c4 - m[1][1]*c2 + m[1][3]*c0) * Inv;
	R.m[2][1] = (-m[0][0]*c4 + m[0][1]*c2 - m[0][3]*c0) * Inv;
	R.m[2][2] = ( m[3][0]*s4 - m[3][1]*s2 + m[3][3]*s0) * Inv;
	R.m[2][3] = (-m[2][0]*s4 + m[2][1]*s2 - m[2][3]*s0) * Inv;
	R.m[3][0] = (-m[1][0]*c3 + m[1][1]*c1 - m[1][2]*c0) * Inv;
	R.m[3][1] = ( m[0][0]*c3 - m[0][1]*c1 + m[0][2]*c0) * Inv;
	R.m[3][2] = (-m[3][0]*s3 + m[3][1]*s1 - m[3][2]*s0) * Inv;
	R.m[3][3] = ( m[2][0]*s3 - m[2][1]*s1 + m[2][2]*s0) * Inv;
	*Out = R;
	return Out;
}

// d3dx9's D3DXAssembleShader: (source, length, macros, include handler, flags, shader, errors). ID3DXBuffer
// has the same three methods after IUnknown in both versions, so the buffers pass straight through.
typedef HRESULT (WINAPI *D3DX9AssembleShaderFunc)( LPCSTR, UINT, const void*, void*, DWORD, LPD3DXBUFFER*, LPD3DXBUFFER* );

HRESULT WINAPI D3DXAssembleShader( LPCVOID SrcData, UINT SrcDataLen, DWORD Flags, LPD3DXBUFFER* Constants, LPD3DXBUFFER* CompiledShader, LPD3DXBUFFER* CompilationErrors )
{
	static D3DX9AssembleShaderFunc Assemble = NULL;
	static UBOOL Looked = 0;
	if( !Looked )
	{
		Looked = 1;
		HMODULE Module = LoadLibraryA( "d3dx9_36.dll" );
		if( Module )
			Assemble = (D3DX9AssembleShaderFunc)GetProcAddress( Module, "D3DXAssembleShader" );
		debugf( NAME_Init, TEXT("D3DX shader assembler: %s"), Assemble ? TEXT("d3dx9_36.dll") : TEXT("none (hardware shaders cannot be assembled)") );
	}
	if( Constants )
		*Constants = NULL;
	if( CompilationErrors )
		*CompilationErrors = NULL;
	if( !Assemble )
		return E_FAIL;
	return Assemble( (LPCSTR)SrcData, SrcDataLen, NULL, NULL, 0, CompiledShader, CompilationErrors );
}

#endif
