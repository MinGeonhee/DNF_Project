#include "CShader.h"
#include "CInputLayout.h"
#include "CRasterizerState.h"
#include "CBlendState.h"
#include "CSamplerState.h"
#include "CDepthStencilState.h"
#include "CTexture.h"
#include "CGameManager.h"

CShader::CShader(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CResource(pDevice,pContext),m_pErrorCodeCom(nullptr), m_pEffectCom(nullptr), m_strPath({}),m_pEffectCBCameraDataBuffer(nullptr)
	, m_pEffectMatrixVarialbeWorldMatrix(nullptr), m_pEffectSRVVariableTexture(nullptr), m_umapEffectVariable()
	, m_iTotalPassNum{ 0 }, m_umapEffectPass(), m_pEffectTehnique(nullptr), m_pEffectVectorVariableCamPosition(nullptr)
	, m_pEffectSRVVariableMixTextureArr(nullptr) , m_pEffectSRVVariableMaskTexture(nullptr) , m_pEffectCBLightGroupBuffer(nullptr)
	, m_pEffectSRVVariableMaterialTexture(nullptr) , m_pEffectSRVVariableTextureArray(nullptr) , m_pEffectScalarDT(nullptr) , m_pEffectScalarUIAlpha(nullptr)
	, m_pEffectMatrixVarialbeCanvasMatrix(nullptr), m_pEffectCBMouseDataBuffer{nullptr} , m_pEffectVectorVarialbeColor(nullptr)
	, m_pEffectScalarRatio(nullptr)
{
	m_eResourceType = RESOURCE_TYPE::SHADER;
}


HRESULT CShader::Shader_Initialize(const wstring& strPath, const D3D11_INPUT_ELEMENT_DESC* tInputElement_Desc, uint32 iInputElementNum)
{
	if (FAILED(__super::Proto_Initialize()))
		return E_FAIL;

	if (FAILED(LoadShaderFromFile(strPath)))
		return E_FAIL;

	WCHAR	szFileName[MAX_PATH]; // 파일명

	_wsplitpath_s(strPath.c_str(), NULLPTR, 0, NULLPTR, 0, szFileName, MAX_PATH , NULLPTR, 0);

	m_wstrFileName = szFileName;

	/* Shader 생성이 완료되었다면 */

	/* 추가로 Initialize */
	m_pEffectTehnique = m_pEffectCom->GetTechniqueByIndex(0);
	NULLPTR_RETURN_EFAIL(m_pEffectTehnique);
	
	D3DX11_TECHNIQUE_DESC tTechnique_Desc{};

	if ( FAILED(m_pEffectCom->GetTechniqueByIndex(0)->GetDesc(&tTechnique_Desc)))
		return E_FAIL;

	/* Pass 개수 저장후  */
	m_iTotalPassNum = tTechnique_Desc.Passes;

	for ( uint32 i = 0 ; i < m_iTotalPassNum ; ++i)
	{
		D3DX11_PASS_DESC tPass_Desc;
		EffectPass* pPassCom{nullptr};
		pPassCom = m_pEffectTehnique->GetPassByIndex(i);

		if (FAILED(pPassCom->GetDesc(&tPass_Desc)))
			return E_FAIL;

		wstring wstrPassName = String_To_WString(tPass_Desc.Name);


		CInputLayout* pInputLayout = CInputLayout::Create(tInputElement_Desc, iInputElementNum, tPass_Desc, m_pDevice, m_pDeviceContext);
		if (pInputLayout == nullptr)
		{
			wstring Error_MSG = wstrPassName + L"is Different VertexData ";
			MessageBox(nullptr, Error_MSG.c_str(), L"System Message", MB_OK);
			return E_FAIL;
		}
		
		string str = WString_To_String(wstrPassName);

		m_umapEffectPass.emplace(str, pPassCom);
		m_umapInputLayout.emplace(str, pInputLayout);
	}


	if (FAILED(Ready_EffectConstantBuffers()))
		return E_FAIL;

	if (FAILED(Ready_GlobalEffectVariable()))
		return E_FAIL;

	return S_OK;
}

HRESULT CShader::Copy_Initialize(void* pArg)
{
	return S_OK;
}

/* 셰이더 파일 안의 모든 cbuffer를 이름으로 등록한다 (Add_EffectConstantBuffer를 따로 부르지 않아도 된다) */
HRESULT CShader::Ready_EffectConstantBuffers()
{
	D3DX11_EFFECT_DESC tEffectDesc{};
	if (FAILED(m_pEffectCom->GetDesc(&tEffectDesc)))
		return E_FAIL;

	for (uint32 i = 0; i < tEffectDesc.ConstantBuffers; ++i)
	{
		ID3DX11EffectConstantBuffer* pCB = m_pEffectCom->GetConstantBufferByIndex(i);
		D3DX11_EFFECT_VARIABLE_DESC tDesc{};
		if (FAILED(pCB->GetDesc(&tDesc)))
			return E_FAIL;

		m_umapEffectConstantBuffer.emplace(tDesc.Name, pCB);
	}

	return S_OK;
}

HRESULT CShader::Ready_GlobalEffectVariable()
{	
	auto GameMgr = CGameManager::GetInstance();

#pragma region  Constanct & 단순 값

	/* World Matrix */
	m_pEffectMatrixVarialbeWorldMatrix = m_pEffectCom->GetVariableByName(GB_Shader_WorldMatrix)->AsMatrix();
	SHADER_GB_LINK_FAIL_CHECK(m_pEffectMatrixVarialbeWorldMatrix, m_wstrFileName.c_str(), GB_Shader_WorldMatrix);

	/* Canvas Matrix */
	m_pEffectMatrixVarialbeCanvasMatrix = m_pEffectCom->GetVariableByName(GB_Shader_CanvasMatrix)->AsMatrix();
	SHADER_GB_LINK_FAIL_CHECK(m_pEffectMatrixVarialbeCanvasMatrix, m_wstrFileName.c_str(), GB_Shader_CanvasMatrix);


	/* UIAlpha */
	m_pEffectScalarUIAlpha = m_pEffectCom->GetVariableByName(GB_Shader_UIAlpha)->AsScalar();
	SHADER_GB_LINK_FAIL_CHECK(m_pEffectScalarUIAlpha, m_wstrFileName.c_str(), GB_Shader_UIAlpha);

	/* DT */
	m_pEffectScalarDT = m_pEffectCom->GetVariableByName(GB_Shader_DT)->AsScalar();
	SHADER_GB_LINK_FAIL_CHECK(m_pEffectScalarDT, m_wstrFileName.c_str(), GB_Shader_DT);

	/* Ratio */
	m_pEffectScalarRatio = m_pEffectCom->GetVariableByName("g_Ratio")->AsScalar();
	SHADER_GB_LINK_FAIL_CHECK(m_pEffectScalarRatio, m_wstrFileName.c_str(), "g_Ratio");

	/* Color */
	m_pEffectVectorVarialbeColor = m_pEffectCom->GetVariableByName("g_Color")->AsVector();
	SHADER_GB_LINK_FAIL_CHECK(m_pEffectScalarDT, m_wstrFileName.c_str(), "g_Color");


	/* Camera 상수버퍼 Link */
	GameMgr->PipeLine_Link_EffectConstantBuffer(GLOBAL_CB_TYPE::CAMERA, this );
	m_pEffectCBCameraDataBuffer = m_pEffectCom->GetConstantBufferByName(GB_Shader_CameraBuffer)->AsConstantBuffer();
	SHADER_GB_LINK_FAIL_CHECK(m_pEffectCBCameraDataBuffer, m_wstrFileName.c_str(), GB_Shader_CameraBuffer);

	/* Light Group 상수버퍼 Link */
	GameMgr->PipeLine_Link_EffectConstantBuffer(GLOBAL_CB_TYPE::LIGHTGROUP, this);
	m_pEffectCBLightGroupBuffer = m_pEffectCom->GetConstantBufferByName(GB_Shader_LightGroupBuffer)->AsConstantBuffer();
	SHADER_GB_LINK_FAIL_CHECK(m_pEffectCBLightGroupBuffer, m_wstrFileName.c_str(), GB_Shader_LightGroupBuffer);

	/* Light Group 상수버퍼 Link */
	GameMgr->PipeLine_Link_EffectConstantBuffer(GLOBAL_CB_TYPE::MOUSE, this);
	m_pEffectCBMouseDataBuffer = m_pEffectCom->GetConstantBufferByName(GB_Shader_MouseBuffer)->AsConstantBuffer();
	SHADER_GB_LINK_FAIL_CHECK(m_pEffectCBMouseDataBuffer, m_wstrFileName.c_str(), GB_Shader_MouseBuffer);


#pragma endregion

#pragma region GB_Texture
	/* ShaderResourceView  */
	/* g_Texture */
	m_pEffectSRVVariableTexture = m_pEffectCom->GetVariableByName(GB_Shader_Texture)->AsShaderResource();
	SHADER_GB_LINK_FAIL_CHECK(m_pEffectSRVVariableTexture, m_wstrFileName.c_str(), GB_Shader_Texture);
	/* m_pEffectSRVVariableTextureArray */
	m_pEffectSRVVariableTextureArray = m_pEffectCom->GetVariableByName(GB_Shader_Textures)->AsShaderResource();
	SHADER_GB_LINK_FAIL_CHECK(m_pEffectSRVVariableTextureArray, m_wstrFileName.c_str(), GB_Shader_Textures);

	/* g_DiffuseTexture  */
	m_pEffectSRVVariableMixTextureArr = m_pEffectCom->GetVariableByName(GB_Shader_MixTextureArr)->AsShaderResource();
	SHADER_GB_LINK_FAIL_CHECK(m_pEffectSRVVariableMixTextureArr, m_wstrFileName.c_str(), GB_Shader_MixTextureArr);

	/* g_MaskTexture */
	m_pEffectSRVVariableMaskTexture = m_pEffectCom->GetVariableByName(GB_Shader_MaskTexture)->AsShaderResource();
	SHADER_GB_LINK_FAIL_CHECK(m_pEffectSRVVariableMaskTexture, m_wstrFileName.c_str(), GB_Shader_MaskTexture);

	/* g_MatrialTexture */
	m_pEffectSRVVariableMaterialTexture = m_pEffectCom->GetVariableByName(GB_Shader_MaterialTexture)->AsShaderResource();
	SHADER_GB_LINK_FAIL_CHECK(m_pEffectSRVVariableMaterialTexture, m_wstrFileName.c_str(), GB_Shader_MaterialTexture);

#pragma endregion
	return S_OK;
}

HRESULT CShader::LoadShaderFromFile(const wstring& strPath)
{
	uint32 compileFlag = 0;
	m_pEffectCom.Reset();
#ifdef _DEBUG
	compileFlag |= D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#else
	compileFlag |= D3DCOMPILE_OPTIMIZATION_LEVEL3;
#endif

	HRESULT hr{ E_FAIL };

	OutputDebugStringW((L"[FX Compile Test] Path = " + strPath + L"\n").c_str());

	if (GetFileAttributesW(strPath.c_str()) == INVALID_FILE_ATTRIBUTES)
		MessageBoxW(nullptr, (L"File not found:\n" + strPath).c_str(), L"FX Compile Error", MB_OK);

	hr = ::D3DX11CompileEffectFromFile(
		strPath.c_str(),
		nullptr,		// 나중에 내가 쉐이더에서 설정한 IFDef 매크로 분기문을 설정해줄수있다.
		D3D_COMPILE_STANDARD_FILE_INCLUDE,  //쉐이더파일에서 헤더파일 포함을 할수 있게만들어준다
		compileFlag,	// 디버깅은 디버그모드 치중 // 릴리즈의 경우 최적화
		0,				// Fx뭐어쩌고 인데 거의안쓴다.
		m_pDevice.Get(),
		m_pEffectCom.GetAddressOf(),
		m_pErrorCodeCom.GetAddressOf()
	);


	if (FAILED(hr)) {
		if (m_pErrorCodeCom) {
			OutputDebugStringA((char*)m_pErrorCodeCom->GetBufferPointer());
		}
	}

	m_strPath = strPath;

	return hr;
}


D3DX11_PASS_DESC CShader::Get_PassDesc(const string& strTechniqueKey, const string& strPassKey)
{
	/* 텍니꾸에 이름으로 접근해서 패스를 이름으로 접근한다음 둘다 값을 Pass를 채워주고 */
	ComPtr<EffectTechnique>	pTechnique = m_pEffectCom->GetTechniqueByName(strTechniqueKey.c_str());
	ComPtr<EffectPass>		pPass = pTechnique->GetPassByName(strPassKey.c_str());

	D3DX11_PASS_DESC tPassDesc{};
	if(FAILED(pPass->GetDesc(&tPassDesc)))
		return tPassDesc;

	/* 어떤 정점을 받고잇는지에 대한정보를 빠스 값이 들고있기 때문에 패스까지 입력을해줘야한다.*/
	/* 하나의 정점 구조체  */

	return tPassDesc;
}

vector<string> CShader::Get_ALlPassName()
{
	vector<string> vecPasName{};

	for (auto& Pass : m_umapEffectPass)
	{
		vecPasName.push_back(Pass.first);
	}
	return vecPasName;
}

#pragma region Defualt Texture Bind
HRESULT CShader::Set_GPU_Texture(const string& strValuealbeName, ShaderResourceView* pSRV)
{
	const auto& pFindVal = Find_EffectValriable(EFFECT_VAL_TYPE::TEXTURE, strValuealbeName);

	if (pFindVal == nullptr)
	{
		wstring wstrError = String_To_WString(strValuealbeName) + L" is Not Register in Shader Class , Register Before Use";
		return E_FAIL;
	}

	return pFindVal->AsShaderResource()->SetResource(pSRV);
}
HRESULT CShader::Set_GPU_Texture(ShaderResourceView* pShaderResourceView)
{
	return m_pEffectSRVVariableTexture->SetResource(pShaderResourceView);
}
HRESULT CShader::Set_GPU_Textures(uint32 iCountTex, ShaderResourceView** ppStartSRV, uint32 iOffset)
{
	return m_pEffectSRVVariableTextureArray->SetResourceArray(ppStartSRV,iOffset,iCountTex);
}
#pragma endregion

#pragma region Defualt Mix Textures Bind
HRESULT CShader::Set_GPU_MixTextureArr(uint32 iCountTex, ShaderResourceView** ppMixTexutres, uint32 iOffset)
{
	NULLPTR_RETURN_EFAIL(m_pEffectSRVVariableMixTextureArr);

	return m_pEffectSRVVariableMixTextureArr->SetResourceArray(ppMixTexutres, iOffset , iCountTex);
}
HRESULT CShader::Set_GPU_MaskTexture(ShaderResourceView* pShaderResourceView)
{
	NULLPTR_RETURN_EFAIL(m_pEffectSRVVariableMaskTexture);

	return m_pEffectSRVVariableMaskTexture->SetResource(pShaderResourceView);
}
#pragma endregion
#pragma region Material Texture Bind
HRESULT CShader::Set_GPU_MaterialTextures(ShaderResourceView** ppMaterialRSV)
{
	NULLPTR_RETURN_EFAIL(ppMaterialRSV);

	return m_pEffectSRVVariableMaterialTexture->SetResourceArray(ppMaterialRSV, 0 , Cast_Uint(MATERIAL_TYPE::END));
}
#pragma endregion


HRESULT CShader::Set_GPU_CameraBuffer(const CAM_BUF_DATA& tCamBuffer, uint32 iByteOffset)
{
	NULLPTR_RETURN_EFAIL(m_pEffectCBCameraDataBuffer);

	return m_pEffectCBCameraDataBuffer->SetRawValue(&tCamBuffer, iByteOffset , sizeof(CAM_BUF_DATA));
}

HRESULT CShader::Set_GPU_LightGroupBuffer(const LIGHT_GROUP_BUF* tLightBuffer, uint32 iByteOffset)
{
	NULLPTR_RETURN_EFAIL(m_pEffectCBLightGroupBuffer);


	return m_pEffectCBLightGroupBuffer->SetRawValue(tLightBuffer,iByteOffset,sizeof(LIGHT_GROUP_BUF));
}

HRESULT CShader::Set_GPU_UIAplha(float fAlpha)
{
	NULLPTR_RETURN_EFAIL(m_pEffectScalarUIAlpha);
	return m_pEffectScalarUIAlpha->SetRawValue(&fAlpha,0,sizeof(float));
}

HRESULT CShader::Set_GPU_DT(float fDT)
{
	NULLPTR_RETURN_EFAIL(m_pEffectScalarDT);
	return m_pEffectScalarDT->SetRawValue(&fDT, 0, sizeof(float));
}

HRESULT CShader::Set_GPU_Ratio(float fRatio)
{
	NULLPTR_RETURN_EFAIL(m_pEffectScalarRatio);

	if (fRatio <= 0) fRatio = 0.f;
	else if(fRatio >= 1.f) fRatio = 1.f;


	return m_pEffectScalarRatio->SetRawValue(&fRatio,0,sizeof(float));
}

HRESULT CShader::Set_GPU_Color(const Color& vColor)
{
	NULLPTR_RETURN_EFAIL(m_pEffectVectorVarialbeColor);

	return m_pEffectVectorVarialbeColor->AsVector()->SetFloatVector(&vColor.x);
}


HRESULT CShader::Set_GPU_Vector(const Float4& tVector, const string& strFindKey)
{
	const auto& pFindVal = Find_EffectValriable(EFFECT_VAL_TYPE::VECTOR, strFindKey);

	if (pFindVal == nullptr)
	{
		wstring wstrError = String_To_WString(strFindKey) + L" is Not Register in Shader Class , Register Before Use";
		return E_FAIL;
	}
	return pFindVal->AsVector()->SetFloatVector(&tVector.x);
}

HRESULT CShader::Set_GPU_Vector(const float* fStartX, const string& strFindKey)
{
	const auto& pFindVal = Find_EffectValriable(EFFECT_VAL_TYPE::VECTOR, strFindKey);

	if (pFindVal == nullptr)
	{
		wstring wstrError = String_To_WString(strFindKey) + L" is Not Register in Shader Class , Register Before Use";
		return E_FAIL;
	}
	return pFindVal->AsVector()->SetFloatVector(fStartX);
}


HRESULT CShader::Set_GPU_Transform(const Float4x4& matWorld)
{
	NULLPTR_RETURN_EFAIL(m_pEffectMatrixVarialbeWorldMatrix);
	return 	m_pEffectMatrixVarialbeWorldMatrix->SetMatrix(&matWorld._11);
}

HRESULT CShader::Set_GPU_Transform(const XMatrix_1& matWorld)
{
	NULLPTR_RETURN_EFAIL(m_pEffectMatrixVarialbeWorldMatrix);
	return 	m_pEffectMatrixVarialbeWorldMatrix->SetMatrix(reinterpret_cast<const float*>(&matWorld));
}

HRESULT CShader::Set_GPU_Canvas(const Float4x4& matCanvas)
{
	NULLPTR_RETURN_EFAIL(m_pEffectMatrixVarialbeCanvasMatrix);
	return 	m_pEffectMatrixVarialbeCanvasMatrix->SetMatrix(&matCanvas._11);
}

HRESULT CShader::Set_GPU_Matrix(const string& strFindKey, const Float4x4& Matrix)
{
	const auto& pFindVal = Find_EffectValriable(EFFECT_VAL_TYPE::MATRIX, strFindKey);

	if (pFindVal == nullptr)
	{
		wstring wstrError = String_To_WString(strFindKey) + L" is Not Register in Shader Class , Register Before Use";
		return E_FAIL;
	}
	return pFindVal->AsMatrix()->SetMatrix(&Matrix._11);
}

HRESULT CShader::Set_GPU_Matrices(const string& strFindKey, const Float4x4* pMatrix, uint32 iCountMatrix, uint32 iOffset)
{
	const auto& pFindVal = Find_EffectValriable(EFFECT_VAL_TYPE::MATRIX, strFindKey);

	if (pFindVal == nullptr)
	{
		wstring wstrError = String_To_WString(strFindKey) + L" is Not Register in Shader Class , Register Before Use";
		return E_FAIL;
	}
	return pFindVal->AsMatrix()->SetMatrixArray(reinterpret_cast<const float*>(pMatrix), iOffset, iCountMatrix);
}



#pragma region State 4총사
#pragma  endregion


HRESULT CShader::Apply_Pass(const string& strPassKey , int32 iIndex)
{
	/* InputLayout Seting */
	if( FAILED(m_umapInputLayout[strPassKey]->SetInputLayout()))
		return E_FAIL;

	/* Shader Apply */
	if ( FAILED(m_umapEffectPass[strPassKey]->Apply(0,m_pDeviceContext.Get())))
		return E_FAIL;

	return S_OK;
}

HRESULT CShader::Add_EffectConstantBuffer(const std::string& strKey)
{
	if (strKey.empty()) return E_FAIL;

	auto Find = m_umapEffectConstantBuffer.find(strKey);
	
	if (Find != m_umapEffectConstantBuffer.end())
		return E_FAIL;
	m_umapEffectConstantBuffer.emplace(strKey , m_pEffectCom->GetConstantBufferByName(strKey.c_str()));
	return S_OK;
}
HRESULT CShader::Add_EffectVariable(EFFECT_VAL_TYPE eValType, const std::string& strKey)
{
	auto* pEffectVal = m_pEffectCom->GetVariableByName(strKey.c_str());

   if (pEffectVal == nullptr)
   {
	   wstring wstrError = String_To_WString(strKey) + L" Variable Can't Found in ShaderFile ";
	   MessageBox(nullptr,wstrError.c_str(),L"System Message" ,MB_OK);
	   return E_FAIL;
   }

   m_umapEffectVariable[Cast_Uint(eValType)].emplace(strKey, pEffectVal);
   return S_OK;
}

ID3DX11EffectVariable* CShader::Get_EffectVariable(EFFECT_VAL_TYPE eValType, const std::string& strFindKey)
{
	return Find_EffectValriable(eValType,strFindKey);
}
ID3DX11EffectVariable* CShader::Find_EffectValriable(EFFECT_VAL_TYPE eValType, const std::string& strFindKey)
{
	unordered_map<string,ID3DX11EffectVariable*>::iterator iter  = m_umapEffectVariable[Cast_Uint(eValType)].find(strFindKey);

	if (iter == m_umapEffectVariable[Cast_Uint(eValType)].end())
		return nullptr;

	return iter->second;
}


CShader* CShader::Create(const wstring& strPath, const D3D11_INPUT_ELEMENT_DESC* pInputElement_Desc, uint32 iInputElementNum, ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
	CShader* pShader = new CShader(pDevice, pContext);

	if (FAILED(pShader->Shader_Initialize(strPath, pInputElement_Desc, iInputElementNum)))
	{
		Safe_Release(pShader);
		MSG_BOX("Shader is failed to Create");
		return nullptr;
	}

	return pShader;
}
CResource* CShader::Copy_Resource(void* pArg)
{
	CShader* pShader = new CShader(*this);

	if (FAILED(pShader->Copy_Initialize(pArg)))
	{
		Safe_Release(pShader);
		MSG_BOX("Copy Resource is failed to Shader");
		return nullptr;
	}
	
	return pShader;
}

void CShader::Free()
{
	__super::Free();
	/* CShader::Free()*/

	/* Com 객체는 그냥 패스 */

	for (auto InputLayout : m_umapInputLayout)
		Safe_Release(InputLayout.second);
	m_umapInputLayout.clear();


	for (auto& mapValue : m_umapEffectVariable)
	{
		for ( auto& Value : mapValue)
			Safe_Release(Value.second);
		mapValue.clear();
	}

	for (auto& Pass : m_umapEffectPass)
		Safe_Release(Pass.second);
	m_umapEffectPass.clear();


	Safe_Release(m_pEffectTehnique);
	Safe_Release(m_pEffectMatrixVarialbeWorldMatrix);
	Safe_Release(m_pEffectVectorVariableCamPosition);
	Safe_Release(m_pEffectCBLightGroupBuffer);

	Safe_Release(m_pEffectMatrixVarialbeCanvasMatrix);
	Safe_Release(m_pEffectScalarUIAlpha);
	Safe_Release(m_pEffectScalarDT);

	Safe_Release(m_pEffectSRVVariableTexture);

	Safe_Release(m_pEffectSRVVariableTextureArray);

	Safe_Release(m_pEffectSRVVariableMixTextureArr);

	Safe_Release(m_pEffectSRVVariableMaskTexture);

	Safe_Release(m_pEffectSRVVariableMaterialTexture);

	m_pEffectCom.Reset();
	m_pErrorCodeCom.Reset();
}

