#pragma once
#include "CGameObject.h"

/* 그려야하는게 좀생각보다 많은데...음 생각을좀해봐야할듯? */
/* 아니면 콜라이더에서 이 VI_Buffer를 들고 있고  */
/* 이 클래스가 생각보다 어려울듯? Sphere 를 그린다고 치면 어떻게그릴건데...CDebugLine 의도는좋 */



class CDebugLine : public CGameObject
{
public:
	explicit CDebugLine();
	virtual ~CDebugLine();
private:
	virtual HRESULT		Clone_Initialize(void* pArg) override;
	HRESULT				Proto_Initialize();


private:


private:
	static CDebugLine* Create();
	virtual void Free() override;
};

