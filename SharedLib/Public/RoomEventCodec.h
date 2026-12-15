#pragma once
#include <cstdint>
#include <vector>
#include "RoomEvent.h"

NS_BEGIN(Shared)

// 방 이벤트 ↔ 바이트 (네트워크용). 프로토콜·소켓을 모른다 (서버·클라가 패킷에 담는다)
//  - 묶음 한 개 = uint16 개수 + (uint32 틱, uint8 종류, 필드…) × 개수. 리틀 엔디언
//  - 문자열은 uint8 길이 + 바이트 (255자에서 자름)
//  - 종류 번호 = ROOM_EVENT_DATA의 index. 이벤트를 추가하면 Encode/Decode에 둘 다 넣는다 (visit이 빠진 것을 컴파일 오류로 알려 준다)

// 이벤트들을 maxBytes 이하 묶음 여러 개로 나눈다. 이벤트 하나가 maxBytes보다 크면 그 이벤트만 담긴 묶음이 된다
void Encode_RoomEvents(const std::vector<ROOM_EVENT>& vecEvents, size_t iMaxBytes, std::vector<std::vector<uint8_t>>& vecOutChunks);

// 묶음 하나를 푼다. 실패(잘림, 모르는 종류) = false, 그때까지 푼 것은 vecOut에 남는다
bool Decode_RoomEvents(const uint8_t* pData, size_t iSize, std::vector<ROOM_EVENT>& vecOut);

NS_END
