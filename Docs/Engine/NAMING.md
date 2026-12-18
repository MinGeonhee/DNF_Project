# Desc 구조체 네이밍 규칙

> 이 문서는 코드를 근거로 쓴다. 코드로 확인하지 못한 내용은 `(확인 필요)` 로 표시한다.
> 적용 범위: `DNF_Engine`, `DNF_Client`의 클래스 안에 선언된 Desc 구조체
> 적용 커밋: `545377b` (feat : State 패턴 추가 및 Desc 네이밍 통일)
> 마지막 검수: 2026-12-18 (1, 3, 6절을 헤더와 대조)

## 1. 규칙

클래스 안에 선언하는 Desc는 **누가 받는지**에 따라 아래 세 이름만 쓴다. 클래스 이름을 구조체 이름에 다시 넣지 않는다.

| 이름 (태그 / 별칭) | 받는 함수 | 쓰는 경우 |
|---|---|---|
| `Proto_Desc` / `PROTO_DESC` | `Proto_Initialize` | 프로토타입을 만들 때 넘기는 정보. 같은 프로토타입에서 나온 클론이 전부 같은 값 |
| `Clone_Desc` / `CLONE_DESC` | `Clone_Initialize` | Clone할 때 넘기는 정보. 객체마다 다른 값 |
| `Make_Desc` / `MAKE_DESC` | `Create`, `Initialize` | 프로토타입 없이 바로 만드는 클래스가 받는 정보 |

선언 형태는 `typedef struct`로 통일해서 두 이름이 모두 쓰이게 한다.

```cpp
class ENGINE_DLL CCharacter : public CGameObject
{
	using Super = CGameObject;
public:
	typedef struct Clone_Desc : public GAMEOBJECT_DESC
	{
		CHARACTER_TYPE		eCharacterType{ CHARACTER_TYPE::END };
		wstring				wstrStateMachineProtoTag{};
		uint32				iStartState{ 0 };
	}CLONE_DESC;
};
```

## 2. 바꾼 이유

- **기존 문제**: 구조체 이름에 클래스 이름이 들어 있어서, 클래스 밖에서 쓸 때 같은 정보가 두 번 나왔다 (`CSpriteAnimation::SPRITE_ANIM_CLONE_DESC`). 이름 짓는 방식도 클래스마다 달랐다 (`BOUDING_DESC`, `UICAM_DESC`, `Canvas_DESC`, `DefaultCameraObject_Dest` 등).
- **바꾼 방식**: C++은 클래스 안의 타입을 `CClass::이름`으로 구분하므로, 구조체 이름은 역할만 나타내게 했다.
- **개선되는 점**: 사용처가 짧아지고(`CSpriteAnimation::CLONE_DESC`), 어느 클래스든 클래스 안에서는 `static_cast<CLONE_DESC*>(pArg)` 한 가지 모양으로 쓴다. 이름만 보고 그 Desc가 프로토타입용인지 클론용인지 알 수 있다.

## 3. 쓰는 법

| 위치 | 쓰는 형태 | 예 |
|---|---|---|
| 자기 클래스의 `.h` / `.cpp` 안 | 이름만 | `CLONE_DESC* pDesc = static_cast<CLONE_DESC*>(pArg);` |
| 다른 클래스나 파일 | 클래스를 붙임 | `CCharacter::CLONE_DESC tCharacterDesc{};` |
| 부모 Desc를 상속할 때 | 부모 클래스를 반드시 붙임 | `typedef struct Make_Desc : public CState::MAKE_DESC` |

## 4. 주의

- **상속할 때 부모 클래스 이름을 빼면 안 된다.** `struct Clone_Desc : public Clone_Desc`라고 쓰면 부모가 아니라 지금 선언 중인 자기 자신을 가리켜서 컴파일 에러가 난다. `Super::CLONE_DESC` 또는 `CPartObject::CLONE_DESC`처럼 쓴다.
- **자식이 자기 Desc를 선언하지 않으면 부모 것이 쓰인다.** `CChild`에 `Clone_Desc`가 없으면 `CChild::CLONE_DESC`는 부모의 구조체다. 추가할 필드가 없을 때는 그대로 두면 된다.
- **나중에 자식에 Desc를 새로 선언하면** 그 클래스 안의 `CLONE_DESC`는 전부 새 타입을 가리킨다. Desc는 `void*`로 전달되므로, 넘기는 쪽이 예전 타입(부모 것)을 그대로 넘겨도 컴파일러가 잡지 못한다. Desc를 새로 선언할 때는 그 클래스를 Clone하는 코드도 같이 확인한다.
- Desc의 종류는 **실제로 받는 함수**로 정한다. 이름에 "Clone"이 없던 기존 Desc도 `Clone_Initialize`가 받으면 `Clone_Desc`다 (예: `CNavigation`, `CUITransform`).

## 5. 규칙 밖에 있는 것

- **`Engine_Struct.h`의 전역 구조체** (`GAMEOBJECT_DESC`, `TRANSFORMCOM_DESC`, `COLLIDERCOM_DESC`, `Engine_Desc` 등): 클래스 밖에 있어서 구분해 줄 스코프가 없다. 기존 이름을 그대로 쓴다.
- **Proto, Clone, Make 어디에도 해당하지 않는 Desc**: 용도를 나타내는 이름을 쓴다 (예: `CStateMachine::CHANGE_DESC`, 상태 전환 요청 데이터).

## 6. 현재 적용된 클래스

| 종류 | 클래스 |
|---|---|
| `Proto_Desc` | `CSpriteAnimation`, `CStateMachine`, `CVIBuffer_Particle`, `CVIBuffer_Particle_Point`, `CVIBuffer_Particle_Rect`, `CCharacter`, `CAvatar`, `CSpriteSheet`(리소스라 `Initialize`가 받는다) |
| `Clone_Desc` | `CSpriteAnimation`, `CStateMachine`, `CContainerObject`, `CPartObject`, `CNavigation`, `CUIComponent`, `CUITransform`, `CUI_Animation`, `CUI_Image`, `CCharacter` |
| `Make_Desc` | `CState`, `CCharacterState`, `CLight`, `CCanvas`, `CBounding`, `CBounding_AABB`, `CBounding_OBB`, `CBounding_Sphere`, `CUIObject`, `CUI_Quad`, `CUI_Text`, `CCameraObjectBase`, `CDefaultCameraObject`, `CUICameraObject` |

Desc 상속 관계:

| 자식 | 부모 |
|---|---|
| `CBounding_AABB / _OBB / _Sphere::MAKE_DESC` | `CBounding::MAKE_DESC` (← 전역 `COLLIDERCOM_DESC`) |
| `CDefaultCameraObject / CUICameraObject::MAKE_DESC` | `CCameraObjectBase::MAKE_DESC` (← 전역 `GameObject_Desc`) |
| `CUI_Quad / CUI_Text::MAKE_DESC` | `CUIObject::MAKE_DESC` (← `CUITransform::CLONE_DESC`) |
| `CUI_Animation / CUI_Image::CLONE_DESC` | `CUIComponent::CLONE_DESC` |
| `CVIBuffer_Particle_Point / _Rect::PROTO_DESC` | `CVIBuffer_Particle::PROTO_DESC` |
| `CContainerObject / CPartObject / CCharacter::CLONE_DESC` | 전역 `GAMEOBJECT_DESC` |
| `CCharacterState::MAKE_DESC` | `CState::MAKE_DESC` |

## 7. 옛 이름으로 된 코드를 만났을 때

다른 브랜치를 머지한 뒤 옛 이름 때문에 컴파일 에러가 나면, 그 Desc를 받는 함수를 보고 1절의 이름으로 바꾼다.

| 옛 이름 (예) | 새 이름 |
|---|---|
| `CUI_Quad::UI_QUAD_DESC` | `CUI_Quad::MAKE_DESC` |
| `CUI_Image::UI_IMAGE_DESC` | `CUI_Image::CLONE_DESC` |
| `CLight::LIGHT_DESC`, `CLight::Light_Desc` | `CLight::MAKE_DESC`, `CLight::Make_Desc` |
| `CCanvas::Canvas_DESC` | `CCanvas::MAKE_DESC` |
| `CDefaultCameraObject::DefaultCameraObject_Dest` | `CDefaultCameraObject::Make_Desc` |
| `CSpriteAnimation::SPRITE_ANIM_PROTO_DESC` | `CSpriteAnimation::PROTO_DESC` |
| `CONTAINEROBJECT_CLONE_DESC` (자식 클래스에서 이름만 쓰던 것) | `CContainerObject::CLONE_DESC` |
