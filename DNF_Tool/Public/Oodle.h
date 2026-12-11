#pragma once
// 외부(NpkViewer_v4)에서 가져온 코드, 이름 규칙 예외 (Docs/Work/tool-npk.md)
#include <cstddef>
#include <cstdint>
#include <vector>

// Oodle(Kraken / Mermaid / Selkie / Leviathan) 압축 해제. 던파 Ver5 IMG의 BC7 텍스처가 Leviathan으로 압축돼 있다.
// 실제 해제는 ooz(Library/ooz, GPL v3) 소스가 한다. ooz는 저장소에 없고 팀 안에서 따로 받는다.
// ooz 없이 빌드했으면 항상 false를 돌려준다 (OodleAvailable로 미리 알 수 있다)
bool OodleDecompress(const uint8_t* src, size_t srcSize, std::vector<uint8_t>& out, size_t rawSize);
bool OodleAvailable();
