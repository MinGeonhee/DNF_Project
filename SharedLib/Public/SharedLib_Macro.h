#pragma once

// [SharedLib] 엔진을 모른다. 엔진 Engine_Macro.h와 같은 이름·같은 모양의 매크로를 둔다.
// Tool·Client는 엔진 매크로가 먼저 들어와 있을 수 있으므로, 이미 정의되어 있으면 다시 정의하지 않는다.

#ifndef NS_BEGIN
#define			NS_BEGIN(NAMESPACE)			namespace NAMESPACE {
#endif

#ifndef NS_END
#define			NS_END						}
#endif

#ifndef USING
#define			USING(NAMESPACE)			using namespace NAMESPACE;
#endif

#ifndef FD
#define			FD		class
#endif
