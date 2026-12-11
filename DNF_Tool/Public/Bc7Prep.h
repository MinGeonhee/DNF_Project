#pragma once
// 외부(NpkViewer_v4)에서 가져온 코드, 이름 규칙 예외 (Docs/Work/tool-npk.md). 프로젝트 규칙으로 고쳐 쓰지 않는다
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Oodle Texture의 BC7Prep 변환을 되돌려서 표준 BC7 블록 배열로 만든다.
// (던파 Ver5 IMG의 0x18 타입 텍스처. 공식 문서가 없어서 실제 데이터를 보고 역분석한 규칙)
//
// [BC7Prep 데이터 구조]
//   uint32 magic          0x7BC
//   uint32 flags          bit 0~7 : 해당 모드 블록을 "엔드포인트 묶음 / 인덱스 묶음"으로 나눠 저장했는지
//                         bit 16  : 색을 (G, R-G, B-G)로 바꿔 저장했는지 (모든 모드 + 단색 블록에 적용)
//   uint32 count[10]      모드 0~9별 블록 개수 (모드 9 = Oodle 전용 단색 블록, RGBA 4바이트)
//   모드 0 블록들, 모드 1 블록들, ... 모드 9 블록들
//   블록 순서 맵           블록마다 4비트(하위 니블 먼저): 이 위치의 블록이 몇 번 모드인지
//
// width, height : 텍스처 픽셀 크기. 결과는 (ceil(w/4) * ceil(h/4)) * 16 바이트
bool Bc7PrepDecode(const uint8_t* src, size_t size, int width, int height,
                   std::vector<uint8_t>& outBlocks, std::string& error);

bool Bc7PrepIsPrepped(const uint8_t* src, size_t size);
