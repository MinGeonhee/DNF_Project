#pragma once
// 외부(NpkViewer_v4)에서 가져온 코드, 이름 규칙 예외 (Docs/Work/tool-npk.md). 프로젝트 규칙으로 고쳐 쓰지 않는다
#include <cstdint>
#include <string>
#include <vector>

// IMG = 스프라이트 프레임 묶음 (NPK 안에 들어있는 파일 하나).
//
// [Ver2 / Ver4]  프레임마다 자기 픽셀(zlib 압축 ARGB)을 가진다
//   char    magic[16]     "Neople Img File\0"
//   uint32  indexSize, reserved, version, count
//   (Ver4) uint32 paletteCount + RGBA * paletteCount
//   프레임 인덱스 테이블 -> 픽셀 데이터
//
// [Ver6]  Ver4와 같은데 팔레트가 여러 벌 (염색/색상 바리에이션용)
//   uint32  paletteCount
//   paletteCount번: uint32 colorCount + RGBA * colorCount
//
// [Ver5]  여러 프레임을 큰 DDS 텍스처(아틀라스) 몇 장에 모아 담는다
//   char    magic[16]
//   uint32  indexSize, reserved, version(5), count
//   uint32  ddsCount, totalLength
//   uint32  paletteCount + RGBA * paletteCount
//   DDS 테이블 * ddsCount     (7 * uint32: 압축방식, 포맷, 번호, 압축크기, 원래크기, 폭, 높이)
//   프레임 인덱스 테이블       (DDS 프레임은 16 * uint32: ..., DDS 번호, left, top, right, bottom, ...)
//   DDS 데이터 (압축된 채로 이어붙어 있음)
//     압축방식 1 = zlib, 2 = Oodle(Leviathan)
//     포맷 0x12 DXT1, 0x13 DXT3, 0x14 DXT5, 0x18 BC7 (Oodle BC7Prep 변환 적용)

enum ImgColor : uint32_t {
    kARGB1555 = 0x0E,
    kARGB4444 = 0x0F,
    kARGB8888 = 0x10,
    kLink     = 0x11,   // 다른 프레임 이미지를 그대로 재사용
    kDXT1     = 0x12,
    kDXT3     = 0x13,
    kDXT5     = 0x14,
    kBC7      = 0x18,
};

enum ImgCompress : uint32_t {
    kCompressNone = 0x05,
    kCompressZlib = 0x06,
};

struct ImgFrame {
    uint32_t color = 0;
    uint32_t compress = 0;
    int32_t  width = 0, height = 0;   // 실제 픽셀 크기
    uint32_t length = 0;              // 데이터 크기 (압축된 경우 압축 크기)
    int32_t  x = 0, y = 0;            // 캔버스 안에서 이 이미지가 놓이는 위치
    int32_t  canvasW = 0, canvasH = 0;
    int32_t  linkTo = -1;             // 링크 프레임일 때 원본 프레임 번호
    size_t   dataOffset = 0;          // (Ver2/4) IMG 데이터 안에서 픽셀 데이터 시작 위치
    // Ver5 DDS 프레임
    int32_t  ddsIndex = -1;
    int32_t  left = 0, top = 0, right = 0, bottom = 0;   // 아틀라스 안 영역
};

struct ImgDds {
    uint32_t compress = 0, format = 0, index = 0, compSize = 0, rawSize = 0;
    int32_t  width = 0, height = 0;
    size_t   offset = 0;   // IMG 데이터 안에서 압축 데이터 시작 위치
};

enum class TexFormat { BGRA8, BC1, BC2, BC3, BC7 };

// 렌더러에 넘길 텍스처 한 장 + 그 안에서 그릴 영역
struct TextureView {
    TexFormat format = TexFormat::BGRA8;
    int texWidth = 0, texHeight = 0;        // BC 포맷이면 4의 배수로 맞춘 크기
    const uint8_t* data = nullptr;
    uint32_t rowPitch = 0;                  // 한 줄(BC면 블록 한 줄) 바이트 수
    int left = 0, top = 0, right = 0, bottom = 0;
    uint64_t key = 0;                       // 같은 텍스처인지 구분용 (렌더러 캐시)
};

class ImgFile {
public:
    bool Parse(std::vector<uint8_t> data, std::string& error);

    int Version() const { return m_version; }
    const std::vector<ImgFrame>& Frames() const { return m_frames; }
    const std::vector<uint32_t>& Palette() const;   // 팔레트가 없으면 빈 목록
    int PaletteCount() const { return static_cast<int>(m_palettes.size()); }
    int PaletteIndex() const { return m_paletteIndex; }
    void SetPaletteIndex(int i) { if (i >= 0 && i < PaletteCount()) m_paletteIndex = i; }
    const std::vector<ImgDds>& Dds() const { return m_dds; }

    // 링크를 끝까지 따라가서 실제 이미지가 있는 프레임 번호를 돌려준다. 실패하면 -1
    int ResolveLink(int index) const;

    // 프레임을 그리는 데 필요한 텍스처를 준비한다.
    // Ver2/4는 BGRA로 풀고, Ver5는 DDS를 풀어서 (BC 블록 그대로) 영역과 함께 돌려준다.
    // 반환된 data 포인터는 다음 호출이나 Parse 전까지 유효하다.
    bool GetFrameTexture(int index, TextureView& out, std::string& error);

    static const char* ColorName(uint32_t color);

private:
    bool ParseV24(std::string& error, size_t pos, uint32_t indexSize, uint32_t count);
    bool ParseV5(std::string& error, size_t pos, uint32_t indexSize, uint32_t count);
    bool DecodeV24(const ImgFrame& f, std::vector<uint32_t>& bgra, std::string& error) const;
    bool LoadDds(int ddsIndex, std::string& error);

    struct DdsCache {
        bool loaded = false;
        TexFormat format = TexFormat::BC7;
        int width = 0, height = 0;
        std::vector<uint8_t> data;
    };

    std::vector<uint8_t>  m_data;
    std::vector<ImgFrame> m_frames;
    std::vector<std::vector<uint32_t>> m_palettes;   // BGRA로 변환해서 저장 (Ver6은 여러 벌)
    int m_paletteIndex = 0;
    std::vector<ImgDds>   m_dds;
    std::vector<DdsCache> m_ddsCache;
    std::vector<uint32_t> m_pixels;    // Ver2/4 프레임 디코딩 결과
    int m_version = 0;
    uint64_t m_serial = 0;             // Parse할 때마다 바뀌는 값 (텍스처 키에 사용)
};
