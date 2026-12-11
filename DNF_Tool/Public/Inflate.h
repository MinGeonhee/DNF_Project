#pragma once
// 외부(NpkViewer_v4)에서 가져온 코드, 이름 규칙 예외 (Docs/Work/tool-npk.md). 프로젝트 규칙으로 고쳐 쓰지 않는다
#include <cstddef>
#include <cstdint>
#include <vector>

// zlib(RFC 1950) 스트림을 풀어서 out에 넣는다.
// IMG 프레임 데이터가 zlib으로 압축돼 있어서 필요하다.
// 외부 라이브러리 없이 쓰려고 직접 구현했다 (puff.c와 같은 방식의 단순한 디코더).
// expectedSize는 결과 크기를 알고 있을 때 reserve용 힌트.
bool ZlibInflate(const uint8_t* src, size_t srcSize, std::vector<uint8_t>& out, size_t expectedSize = 0);
