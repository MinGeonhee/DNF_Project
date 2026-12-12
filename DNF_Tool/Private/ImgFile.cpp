#include "pch.h"
// 외부(NpkViewer_v4)에서 가져온 코드, 이름 규칙 예외 (Docs/Work/tool-npk.md). 프로젝트 규칙으로 고쳐 쓰지 않는다
// 원본과 다른 곳은 "[툴에서 추가]"로 표시했다 (DecodeV24의 Oodle 프레임)
#include "ImgFile.h"
#include "Bc7Prep.h"
#include "Inflate.h"
#include "Oodle.h"

#include <cstring>

namespace {

constexpr char kImgMagic[16]   = "Neople Img File";    // Ver2 이상
constexpr char kImgMagicV1[]   = "Neople Image File";  // 아주 옛날 Ver1
constexpr int  kMaxSide        = 8192;

// 범위 검사하면서 순서대로 읽는 리더
struct Reader {
    const std::vector<uint8_t>& d;
    size_t pos = 0;
    bool ok = true;

    uint32_t U32() {
        if (pos + 4 > d.size()) { ok = false; return 0; }
        uint32_t v = d[pos] | (d[pos + 1] << 8) | (d[pos + 2] << 16) | (static_cast<uint32_t>(d[pos + 3]) << 24);
        pos += 4;
        return v;
    }
    int32_t I32() { return static_cast<int32_t>(U32()); }
};

uint32_t ReadU32(const uint8_t* p) {
    return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

uint32_t PackBGRA(uint32_t r, uint32_t g, uint32_t b, uint32_t a) {
    // 메모리상 바이트 순서 B, G, R, A (리틀 엔디언 uint32 기준)
    return (a << 24) | (r << 16) | (g << 8) | b;
}

// 5비트 -> 8비트 확장. 31이 255가 되도록 상위 비트를 하위에 복사
uint32_t Expand5(uint32_t v) { return (v << 3) | (v >> 2); }

uint32_t BytesPerPixel(uint32_t color) { return color == kARGB8888 ? 4 : 2; }

bool IsDdsColor(uint32_t c) { return c == kDXT1 || c == kDXT3 || c == kDXT5 || c == kBC7; }

} // namespace

const char* ImgFile::ColorName(uint32_t color) {
    switch (color) {
        case kARGB1555: return "ARGB1555";
        case kARGB4444: return "ARGB4444";
        case kARGB8888: return "ARGB8888";
        case kLink:     return "LINK";
        case kDXT1:     return "DXT1";
        case kDXT3:     return "DXT3";
        case kDXT5:     return "DXT5";
        case kBC7:      return "BC7";
        default:        return "UNKNOWN";
    }
}

bool ImgFile::Parse(std::vector<uint8_t> data, std::string& error) {
    m_data = std::move(data);
    m_frames.clear();
    m_palettes.clear();
    m_paletteIndex = 0;
    m_dds.clear();
    m_ddsCache.clear();
    m_version = 0;
    static uint64_t s_serial = 0;   // 모든 ImgFile에서 겹치지 않는 번호 (텍스처 캐시 키)
    m_serial = ++s_serial;

    if (m_data.size() >= 17 && std::memcmp(m_data.data(), kImgMagicV1, 17) == 0) {
        error = "Ver1 IMG(Neople Image File)는 아직 지원하지 않습니다.";
        return false;
    }
    if (m_data.size() < 32 || std::memcmp(m_data.data(), kImgMagic, 16) != 0) {
        error = "IMG 파일이 아닙니다.";
        return false;
    }

    Reader r{m_data};
    r.pos = 16;
    const uint32_t indexSize = r.U32();
    r.U32();                                   // reserved
    m_version = static_cast<int>(r.U32());
    const uint32_t count = r.U32();
    if (count > 100000) { error = "프레임 개수가 비정상입니다."; return false; }

    if (m_version == 2 || m_version == 4 || m_version == 6) return ParseV24(error, r.pos, indexSize, count);
    if (m_version == 5) return ParseV5(error, r.pos, indexSize, count);

    error = "Ver" + std::to_string(m_version) + " IMG는 아직 지원하지 않습니다. (Ver2, Ver4, Ver5, Ver6 지원)";
    return false;
}

// ---------------------------------------------------------------- Ver2 / Ver4

bool ImgFile::ParseV24(std::string& error, size_t pos, uint32_t indexSize, uint32_t count) {
    Reader r{m_data};
    r.pos = pos;

    // Ver4: 헤더 뒤에 팔레트 하나 / Ver6: 팔레트 여러 벌. 색 하나당 R, G, B, A 4바이트
    if (m_version == 4 || m_version == 6) {
        const uint32_t paletteSets = (m_version == 6) ? r.U32() : 1;
        if (!r.ok || paletteSets > 1024) { error = "팔레트 정보가 잘못됐습니다."; return false; }
        for (uint32_t p = 0; p < paletteSets; ++p) {
            const uint32_t colorCount = r.U32();
            if (!r.ok || colorCount > 256 || r.pos + colorCount * 4 > m_data.size()) {
                error = "팔레트 정보가 잘못됐습니다.";
                return false;
            }
            std::vector<uint32_t> pal;
            for (uint32_t i = 0; i < colorCount; ++i) {
                const uint8_t* c = &m_data[r.pos];
                pal.push_back(PackBGRA(c[0], c[1], c[2], c[3]));
                r.pos += 4;
            }
            m_palettes.push_back(std::move(pal));
        }
    }

    const size_t indexStart = r.pos;
    m_frames.resize(count);
    for (uint32_t i = 0; i < count; ++i) {
        ImgFrame& f = m_frames[i];
        f.color = r.U32();
        if (f.color == kLink) {
            f.linkTo = r.I32();
        } else {
            f.compress = r.U32();
            f.width    = r.I32();
            f.height   = r.I32();
            f.length   = r.U32();
            f.x        = r.I32();
            f.y        = r.I32();
            f.canvasW  = r.I32();
            f.canvasH  = r.I32();
        }
        if (!r.ok) { error = "프레임 인덱스 테이블이 잘려 있습니다."; return false; }
    }

    // 픽셀 데이터는 인덱스 테이블 바로 뒤부터 순서대로 이어져 있다.
    size_t dataPos = indexStart + indexSize;
    if (dataPos > m_data.size()) dataPos = r.pos;

    for (ImgFrame& f : m_frames) {
        if (f.color == kLink) continue;
        // 압축 안 된 프레임은 length 값이 믿을 수 없는 경우가 있어서 크기로 계산한다
        if (f.compress == kCompressNone && f.width > 0 && f.height > 0)
            f.length = static_cast<uint32_t>(f.width) * f.height * BytesPerPixel(f.color);
        f.dataOffset = dataPos;
        dataPos += f.length;
    }
    return true;
}

bool ImgFile::DecodeV24(const ImgFrame& f, std::vector<uint32_t>& bgra, std::string& error) const {
    if (f.color != kARGB1555 && f.color != kARGB4444 && f.color != kARGB8888) {
        error = std::string(ColorName(f.color)) + " 포맷은 아직 지원하지 않습니다.";
        return false;
    }
    if (f.width <= 0 || f.height <= 0 || f.width > kMaxSide || f.height > kMaxSide) {
        error = "빈 프레임이거나 크기가 비정상입니다.";
        return false;
    }
    if (f.dataOffset + f.length > m_data.size()) {
        error = "프레임 데이터가 IMG 범위를 벗어납니다.";
        return false;
    }

    const size_t pixelCount = static_cast<size_t>(f.width) * f.height;

    // Ver4/6에서 ARGB1555 + zlib 프레임은 픽셀마다 팔레트 인덱스 1바이트
    bool paletted = ((m_version == 4 || m_version == 6) && f.color == kARGB1555 && f.compress == kCompressZlib);
    const std::vector<uint32_t>& palette = Palette();

    const uint8_t* src = m_data.data() + f.dataOffset;
    std::vector<uint8_t> inflated;
    const uint8_t* px = src;
    size_t pxSize = f.length;
    if (f.compress == kCompressZlib) {
        size_t expected = pixelCount * (paletted ? 1 : BytesPerPixel(f.color));
        // [툴에서 추가] 요즘 IMG는 압축 방식 값이 zlib(6)인 채로 내용만 Oodle로 바뀐 프레임이 있다 (뷰어 원본은 여기서 실패한다).
        // Oodle 블록은 첫 바이트의 아래 4비트가 0xC(0x8C, 0xCC), zlib은 0x78이라 첫 바이트로 구분한다.
        // Oodle은 풀린 크기를 미리 알아야 하고 크기가 다르면 실패하므로, 팔레트(1바이트)로 안 풀리면 원래 색 크기로 한 번 더 푼다
        if (f.length > 0 && (src[0] & 0x0F) == 0x0C) {
            if (!OodleAvailable()) { error = "Oodle 소스 없음 (Library/ooz)"; return false; }
            if (!OodleDecompress(src, f.length, inflated, expected) &&
                !(paletted && OodleDecompress(src, f.length, inflated, pixelCount * BytesPerPixel(f.color)))) {
                error = "Oodle 압축 해제에 실패했습니다.";
                return false;
            }
        } else if (!ZlibInflate(src, f.length, inflated, expected)) {
            error = "zlib 압축 해제에 실패했습니다.";
            return false;
        }
        px = inflated.data();
        pxSize = inflated.size();
        if (paletted && pxSize >= pixelCount * 2) paletted = false;
    } else if (f.compress != kCompressNone) {
        error = "알 수 없는 압축 방식입니다.";
        return false;
    }

    const size_t bpp = paletted ? 1 : BytesPerPixel(f.color);
    if (pxSize < pixelCount * bpp) { error = "픽셀 데이터가 부족합니다."; return false; }

    bgra.resize(pixelCount);
    for (size_t i = 0; i < pixelCount; ++i) {
        if (paletted) {
            uint8_t idx = px[i];
            bgra[i] = idx < palette.size() ? palette[idx] : 0;
            continue;
        }
        switch (f.color) {
            case kARGB8888: {
                const uint8_t* p = px + i * 4;
                bgra[i] = PackBGRA(p[2], p[1], p[0], p[3]);
                break;
            }
            case kARGB1555: {
                uint16_t v = static_cast<uint16_t>(px[i * 2] | (px[i * 2 + 1] << 8));
                bgra[i] = PackBGRA(Expand5((v >> 10) & 0x1F), Expand5((v >> 5) & 0x1F),
                                   Expand5(v & 0x1F), (v & 0x8000) ? 255 : 0);
                break;
            }
            case kARGB4444: {
                uint16_t v = static_cast<uint16_t>(px[i * 2] | (px[i * 2 + 1] << 8));
                bgra[i] = PackBGRA(((v >> 8) & 0xF) * 17, ((v >> 4) & 0xF) * 17,
                                   (v & 0xF) * 17, ((v >> 12) & 0xF) * 17);
                break;
            }
        }
    }
    return true;
}

// ---------------------------------------------------------------- Ver5

bool ImgFile::ParseV5(std::string& error, size_t pos, uint32_t indexSize, uint32_t count) {
    Reader r{m_data};
    r.pos = pos;
    const uint32_t ddsCount = r.U32();
    r.U32();                                   // IMG 전체 크기
    const uint32_t paletteCount = r.U32();
    if (!r.ok || ddsCount > 4096 || paletteCount > 256) { error = "Ver5 헤더가 잘못됐습니다."; return false; }
    std::vector<uint32_t> pal;
    for (uint32_t i = 0; i < paletteCount; ++i) {
        if (r.pos + 4 > m_data.size()) { error = "팔레트가 잘려 있습니다."; return false; }
        const uint8_t* c = &m_data[r.pos];
        pal.push_back(PackBGRA(c[0], c[1], c[2], c[3]));
        r.pos += 4;
    }
    if (!pal.empty()) m_palettes.push_back(std::move(pal));

    m_dds.resize(ddsCount);
    for (ImgDds& d : m_dds) {
        d.compress = r.U32(); d.format = r.U32(); d.index = r.U32();
        d.compSize = r.U32(); d.rawSize = r.U32();
        d.width = r.I32(); d.height = r.I32();
    }
    if (!r.ok) { error = "DDS 테이블이 잘려 있습니다."; return false; }

    const size_t indexStart = r.pos;
    m_frames.resize(count);
    for (uint32_t i = 0; i < count; ++i) {
        ImgFrame& f = m_frames[i];
        f.color = r.U32();
        if (f.color == kLink) {
            f.linkTo = r.I32();
        } else {
            f.compress = r.U32();
            f.width = r.I32(); f.height = r.I32(); f.length = r.U32();
            f.x = r.I32(); f.y = r.I32(); f.canvasW = r.I32(); f.canvasH = r.I32();
            if (IsDdsColor(f.color)) {
                r.U32();                       // 알 수 없음
                f.ddsIndex = r.I32();
                f.left = r.I32(); f.top = r.I32(); f.right = r.I32(); f.bottom = r.I32();
                r.U32();                       // 알 수 없음
            }
        }
        if (!r.ok) { error = "프레임 인덱스 테이블이 잘려 있습니다."; return false; }
    }

    // 인덱스 테이블 뒤에 DDS 압축 데이터가 순서대로 이어진다
    size_t dataPos = indexStart + indexSize;
    if (dataPos > m_data.size()) dataPos = r.pos;
    for (ImgDds& d : m_dds) { d.offset = dataPos; dataPos += d.compSize; }
    // (DDS가 아닌 일반 픽셀 프레임이 섞여 있으면 그 뒤에 있다고 가정. 실제 파일로는 확인 못 함)
    for (ImgFrame& f : m_frames) {
        if (f.color == kLink || IsDdsColor(f.color)) continue;
        if (f.compress == kCompressNone && f.width > 0 && f.height > 0)
            f.length = static_cast<uint32_t>(f.width) * f.height * BytesPerPixel(f.color);
        f.dataOffset = dataPos;
        dataPos += f.length;
    }
    m_ddsCache.resize(ddsCount);
    return true;
}

bool ImgFile::LoadDds(int ddsIndex, std::string& error) {
    if (ddsIndex < 0 || ddsIndex >= static_cast<int>(m_dds.size())) { error = "DDS 번호가 잘못됐습니다."; return false; }
    DdsCache& cache = m_ddsCache[ddsIndex];
    if (cache.loaded) return true;

    const ImgDds& d = m_dds[ddsIndex];
    if (d.offset + d.compSize > m_data.size()) { error = "DDS 데이터가 IMG 범위를 벗어납니다."; return false; }
    const uint8_t* src = m_data.data() + d.offset;

    // 1) 압축 해제 -> DDS 파일 한 개
    std::vector<uint8_t> dds;
    if (d.compress == 1) {
        if (!ZlibInflate(src, d.compSize, dds, d.rawSize)) { error = "DDS zlib 해제 실패"; return false; }
    } else if (d.compress == 2) {
        if (!OodleDecompress(src, d.compSize, dds, d.rawSize)) { error = "DDS Oodle 해제 실패"; return false; }
    } else {
        error = "알 수 없는 DDS 압축 방식: " + std::to_string(d.compress);
        return false;
    }
    if (dds.size() < 128 || std::memcmp(dds.data(), "DDS ", 4) != 0) { error = "DDS 헤더가 아닙니다."; return false; }

    const int height = static_cast<int>(ReadU32(&dds[12]));
    const int width  = static_cast<int>(ReadU32(&dds[16]));
    if (width <= 0 || height <= 0 || width > kMaxSide || height > kMaxSide) { error = "DDS 크기가 비정상입니다."; return false; }
    size_t headerSize = 128;
    if (std::memcmp(&dds[84], "DX10", 4) == 0) headerSize = 148;

    const size_t bw = (width + 3) / 4, bh = (height + 3) / 4;
    const uint8_t* payload = dds.data() + headerSize;
    const size_t payloadSize = dds.size() - headerSize;

    // 2) 포맷별로 BC 블록 준비
    size_t blockBytes = 16;
    switch (d.format) {
        case kDXT1: cache.format = TexFormat::BC1; blockBytes = 8; break;
        case kDXT3: cache.format = TexFormat::BC2; break;
        case kDXT5: cache.format = TexFormat::BC3; break;
        case kBC7:  cache.format = TexFormat::BC7; break;
        default: error = "알 수 없는 DDS 포맷: " + std::to_string(d.format); return false;
    }

    if (d.format == kBC7 && Bc7PrepIsPrepped(payload, payloadSize)) {
        if (!Bc7PrepDecode(payload, payloadSize, width, height, cache.data, error)) return false;
    } else {
        const size_t need = bw * bh * blockBytes;
        if (payloadSize < need) { error = "DDS 블록 데이터가 부족합니다."; return false; }
        cache.data.assign(payload, payload + need);
    }
    cache.width = static_cast<int>(bw * 4);
    cache.height = static_cast<int>(bh * 4);
    cache.loaded = true;
    return true;
}

// ---------------------------------------------------------------- 공통

int ImgFile::ResolveLink(int index) const {
    for (size_t step = 0; step <= m_frames.size(); ++step) {
        if (index < 0 || index >= static_cast<int>(m_frames.size())) return -1;
        if (m_frames[index].color != kLink) return index;
        index = m_frames[index].linkTo;
    }
    return -1;
}

bool ImgFile::GetFrameTexture(int index, TextureView& out, std::string& error) {
    const int real = ResolveLink(index);
    if (real < 0) { error = "링크 대상 프레임을 찾을 수 없습니다."; return false; }
    const ImgFrame& f = m_frames[real];

    if (IsDdsColor(f.color)) {
        if (!LoadDds(f.ddsIndex, error)) return false;
        const DdsCache& c = m_ddsCache[f.ddsIndex];
        if (f.right <= f.left || f.bottom <= f.top || f.right > c.width || f.bottom > c.height) {
            error = "프레임 영역이 텍스처 범위를 벗어납니다.";
            return false;
        }
        out.format = c.format;
        out.texWidth = c.width;
        out.texHeight = c.height;
        out.data = c.data.data();
        out.rowPitch = static_cast<uint32_t>((c.width / 4) * (c.format == TexFormat::BC1 ? 8 : 16));
        out.left = f.left; out.top = f.top; out.right = f.right; out.bottom = f.bottom;
        out.key = (m_serial << 16) | static_cast<uint64_t>(f.ddsIndex + 1);
        return true;
    }

    if (!DecodeV24(f, m_pixels, error)) return false;
    out.format = TexFormat::BGRA8;
    out.texWidth = f.width;
    out.texHeight = f.height;
    out.data = reinterpret_cast<const uint8_t*>(m_pixels.data());
    out.rowPitch = static_cast<uint32_t>(f.width * 4);
    out.left = 0; out.top = 0; out.right = f.width; out.bottom = f.height;
    out.key = 0;   // 매번 새로 올림
    return true;
}

// 헤더 inline 함수 안에 static을 두면 exe와 dll이 따로 복사본을 가진다 (CLAUDE.md 11절). 그래서 여기로 옮겼다
const std::vector<uint32_t>& ImgFile::Palette() const {
    static const std::vector<uint32_t> empty;
    return m_palettes.empty() ? empty : m_palettes[m_paletteIndex];
}
