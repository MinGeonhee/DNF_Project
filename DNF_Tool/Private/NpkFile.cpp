#include "pch.h"
// 외부(NpkViewer_v4)에서 가져온 코드, 이름 규칙 예외 (Docs/Work/tool-npk.md). 프로젝트 규칙으로 고쳐 쓰지 않는다
#include "NpkFile.h"

#include <array>
#include <cstring>

namespace {

constexpr char   kMagic[16]   = "NeoplePack_Bill";  // 15글자 + '\0'
constexpr size_t kNameSize    = 256;
constexpr size_t kEntrySize   = 4 + 4 + kNameSize;
constexpr size_t kHeaderSize  = 16 + 4;

// 파일 이름 복호화 키 (256바이트)
// "puchikon@neople dungeon and fighter " 뒤를 "DNF"로 반복해서 채운 값.
// 이름 바이트와 같은 위치의 키 바이트를 XOR하면 원래 이름이 나온다.
const std::array<uint8_t, kNameSize>& NameKey() {
    static const std::array<uint8_t, kNameSize> key = [] {
        std::array<uint8_t, kNameSize> k{};
        const char* head = "puchikon@neople dungeon and fighter ";
        const char* tail = "DNF";
        const size_t headLen = std::strlen(head);
        for (size_t i = 0; i < kNameSize; ++i)
            k[i] = static_cast<uint8_t>(i < headLen ? head[i] : tail[(i - headLen) % 3]);
        return k;
    }();
    return key;
}

uint32_t ReadU32(const uint8_t* p) {
    return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

} // namespace

bool NpkFile::Open(const std::filesystem::path& path, std::string& error) {
    Close();

    m_file.open(path, std::ios::binary);
    if (!m_file) { error = "파일을 열 수 없습니다."; return false; }

    m_file.seekg(0, std::ios::end);
    m_fileSize = static_cast<uint64_t>(m_file.tellg());
    m_file.seekg(0);

    uint8_t header[kHeaderSize];
    if (!m_file.read(reinterpret_cast<char*>(header), kHeaderSize)) {
        error = "파일이 너무 작습니다.";
        Close();
        return false;
    }
    if (std::memcmp(header, kMagic, 16) != 0) {
        error = "NPK 파일이 아닙니다. (매직 문자열 NeoplePack_Bill 없음)";
        Close();
        return false;
    }

    const uint32_t count = ReadU32(header + 16);
    if (kHeaderSize + static_cast<uint64_t>(count) * kEntrySize > m_fileSize) {
        error = "엔트리 개수가 파일 크기와 맞지 않습니다.";
        Close();
        return false;
    }

    // 엔트리 테이블을 한 번에 읽고 나서 하나씩 해석
    std::vector<uint8_t> table(static_cast<size_t>(count) * kEntrySize);
    if (count && !m_file.read(reinterpret_cast<char*>(table.data()), table.size())) {
        error = "엔트리 테이블을 읽지 못했습니다.";
        Close();
        return false;
    }

    const auto& key = NameKey();
    m_entries.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t* p = table.data() + i * kEntrySize;

        NpkEntry e;
        e.offset = ReadU32(p);
        e.size   = ReadU32(p + 4);

        char name[kNameSize + 1] = {};
        for (size_t j = 0; j < kNameSize; ++j) {
            name[j] = static_cast<char>(p[8 + j] ^ key[j]);
            if (name[j] == '\0') break;
        }
        e.name = name;
        m_entries.push_back(std::move(e));
    }
    return true;
}

void NpkFile::Close() {
    if (m_file.is_open()) m_file.close();
    m_file.clear();
    m_entries.clear();
    m_fileSize = 0;
}

bool NpkFile::ReadEntry(size_t index, std::vector<uint8_t>& out, std::string& error) {
    if (index >= m_entries.size()) { error = "잘못된 엔트리 번호입니다."; return false; }

    const NpkEntry& e = m_entries[index];
    if (static_cast<uint64_t>(e.offset) + e.size > m_fileSize) {
        error = "엔트리 데이터가 파일 범위를 벗어납니다.";
        return false;
    }

    out.resize(e.size);
    m_file.clear();                     // 이전 읽기에서 eof 플래그가 남아있을 수 있음
    m_file.seekg(e.offset);
    if (e.size && !m_file.read(reinterpret_cast<char*>(out.data()), e.size)) {
        error = "엔트리 데이터를 읽지 못했습니다.";
        return false;
    }
    return true;
}
