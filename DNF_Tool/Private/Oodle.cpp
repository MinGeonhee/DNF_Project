// 외부(NpkViewer_v4)에서 가져온 코드, 이름 규칙 예외 (Docs/Work/tool-npk.md)
//
// 이 파일만 컴파일 설정이 다르다 (DNF_Tool.vcxproj의 Oodle.cpp 항목):
//   미리 컴파일된 헤더 사용 안 함 : ooz가 전역에 byte, uint32, uint64 등을 typedef 해서 엔진의 같은 이름, std::byte와 겹친다
//   준수 모드 끔, SDL 검사 끔      : kraken.cpp의 명령줄 도구 코드가 옛 문법(문자열 상수 -> char*)과 fopen을 쓴다
// Library/ 아래는 고치지 않는 규칙이라 ooz 소스 대신 이 파일의 설정을 바꿨다. 그래서 pch.h를 include하지 않는다
#include "Oodle.h"

// ooz 소스는 vcxproj에 등록하지 않는다. 폴더가 있을 때만 이 파일이 끌어와서, 레포만 받은 사람도 빌드된다
#if __has_include("../../Library/ooz/kraken.cpp")

// kraken.cpp에는 명령줄 도구용 main()이 들어 있어 이름만 바꿔서 넣는다
#pragma warning(push, 0)
#define main ooz_unused_main
#include "../../Library/ooz/kraken.cpp"
#include "../../Library/ooz/bitknit.cpp"
#include "../../Library/ooz/lzna.cpp"
#undef main
#pragma warning(pop)

bool OodleAvailable() { return true; }

bool OodleDecompress(const uint8_t* src, size_t srcSize, std::vector<uint8_t>& out, size_t rawSize) {
    // ooz는 출력 버퍼 끝을 최대 64바이트 넘어서 쓸 수 있다 (SAFE_SPACE)
    out.assign(rawSize + 64, 0);
    int n = Kraken_Decompress(src, srcSize, out.data(), rawSize);
    if (n != static_cast<int>(rawSize)) { out.clear(); return false; }
    out.resize(rawSize);
    return true;
}

#else

bool OodleAvailable() { return false; }

bool OodleDecompress(const uint8_t*, size_t, std::vector<uint8_t>& out, size_t) {
    out.clear();
    return false;
}

#endif
