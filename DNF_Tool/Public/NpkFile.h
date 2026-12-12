#pragma once
// 외부(NpkViewer_v4)에서 가져온 코드, 이름 규칙 예외 (Docs/Work/tool-npk.md). 프로젝트 규칙으로 고쳐 쓰지 않는다
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

// NPK = 여러 파일(주로 .img, 가끔 .ogg)을 하나로 묶은 아카이브.
//
// [파일 구조]
//   char     magic[16]      "NeoplePack_Bill\0"
//   uint32   count          들어있는 파일 개수
//   count번 반복:
//     uint32 offset         NPK 시작 기준 데이터 위치
//     uint32 size           데이터 크기
//     char   name[256]      파일 경로 (XOR로 암호화돼 있음)
//   uint8    hash[32]       (헤더 검증용 SHA-256, 뷰어에서는 무시)
//   ... 각 파일 데이터 ...
struct NpkEntry {
    std::string name;   // 복호화된 경로. 예) sprite/character/swordman/.../sm_body0000.img
    uint32_t offset = 0;
    uint32_t size = 0;
};

class NpkFile {
public:
    bool Open(const std::filesystem::path& path, std::string& error);
    void Close();

    const std::vector<NpkEntry>& Entries() const { return m_entries; }

    // 엔트리 하나의 데이터만 읽는다. NPK가 수백 MB일 수 있어서 통째로 올리지 않는다.
    bool ReadEntry(size_t index, std::vector<uint8_t>& out, std::string& error);

private:
    std::ifstream m_file;
    uint64_t m_fileSize = 0;
    std::vector<NpkEntry> m_entries;
};
