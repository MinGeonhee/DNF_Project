#include "pch.h"
// 외부(NpkViewer_v4)에서 가져온 코드, 이름 규칙 예외 (Docs/Work/tool-npk.md). 프로젝트 규칙으로 고쳐 쓰지 않는다
#include "Inflate.h"

#include <cstring>

// Deflate(RFC 1951) 디코더.
// 구조: [블록 헤더 3비트] -> 블록 종류에 따라
//   0: 압축 안 된 블록 (그대로 복사)
//   1: 고정 허프만 코드
//   2: 동적 허프만 코드 (코드 길이 테이블이 블록 앞에 들어있음)
// 마지막 블록(BFINAL=1)까지 반복한다.

namespace {

// 비트 단위로 읽는 리더. Deflate는 LSB부터 비트를 채운다.
struct BitReader {
    const uint8_t* src;
    size_t size;
    size_t pos = 0;
    uint32_t bitBuf = 0;
    int bitCount = 0;
    bool overflow = false;

    int Bit() {
        if (bitCount == 0) {
            if (pos >= size) { overflow = true; return 0; }
            bitBuf = src[pos++];
            bitCount = 8;
        }
        int b = bitBuf & 1;
        bitBuf >>= 1;
        --bitCount;
        return b;
    }

    uint32_t Bits(int n) {
        uint32_t v = 0;
        for (int i = 0; i < n; ++i)
            v |= static_cast<uint32_t>(Bit()) << i;
        return v;
    }

    // 남은 비트 버리고 바이트 경계로 맞춘다 (stored 블록용)
    void AlignToByte() { bitBuf = 0; bitCount = 0; }
};

constexpr int kMaxBits = 15;

// 정규 허프만 테이블: 길이별 코드 개수 + 길이순으로 정렬된 심볼
struct Huffman {
    uint16_t counts[kMaxBits + 1];
    uint16_t symbols[288];
};

bool BuildHuffman(Huffman& h, const uint8_t* lengths, int n) {
    std::memset(h.counts, 0, sizeof(h.counts));
    for (int i = 0; i < n; ++i) h.counts[lengths[i]]++;
    h.counts[0] = 0;

    // 코드 공간이 넘치면 잘못된 테이블
    int left = 1;
    for (int len = 1; len <= kMaxBits; ++len) {
        left <<= 1;
        left -= h.counts[len];
        if (left < 0) return false;
    }

    uint16_t offs[kMaxBits + 1];
    offs[1] = 0;
    for (int len = 1; len < kMaxBits; ++len) offs[len + 1] = offs[len] + h.counts[len];
    for (int i = 0; i < n; ++i)
        if (lengths[i]) h.symbols[offs[lengths[i]]++] = static_cast<uint16_t>(i);
    return true;
}

// 비트를 하나씩 읽으면서 길이 len의 코드 범위 안에 들어오는지 확인한다.
int DecodeSymbol(BitReader& br, const Huffman& h) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len <= kMaxBits; ++len) {
        code |= br.Bit();
        int count = h.counts[len];
        if (code - count < first) return h.symbols[index + (code - first)];
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
        if (br.overflow) return -1;
    }
    return -1;
}

const uint16_t kLenBase[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
                               35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
const uint8_t kLenExtra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
                               3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
const uint16_t kDistBase[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129,
                                193, 257, 385, 513, 769, 1025, 1537, 2049, 3073,
                                4097, 6145, 8193, 12289, 16385, 24577};
const uint8_t kDistExtra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
                                7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

// 허프만 코드로 압축된 블록 본문 해제 (고정/동적 공통)
bool InflateCodes(BitReader& br, std::vector<uint8_t>& out, const Huffman& lit, const Huffman& dist) {
    for (;;) {
        int sym = DecodeSymbol(br, lit);
        if (sym < 0 || br.overflow) return false;
        if (sym < 256) {                      // 리터럴 바이트
            out.push_back(static_cast<uint8_t>(sym));
        } else if (sym == 256) {              // 블록 끝
            return true;
        } else {                              // (길이, 거리) 쌍: 앞에 나온 데이터 복사
            sym -= 257;
            if (sym >= 29) return false;
            size_t len = kLenBase[sym] + br.Bits(kLenExtra[sym]);

            int dsym = DecodeSymbol(br, dist);
            if (dsym < 0 || dsym >= 30) return false;
            size_t d = kDistBase[dsym] + br.Bits(kDistExtra[dsym]);
            if (br.overflow || d > out.size()) return false;

            // 겹치는 복사가 가능하므로 한 바이트씩 (예: 거리 1, 길이 10 = 같은 바이트 반복)
            size_t from = out.size() - d;
            for (size_t i = 0; i < len; ++i) out.push_back(out[from + i]);
        }
    }
}

bool InflateStored(BitReader& br, std::vector<uint8_t>& out) {
    br.AlignToByte();
    if (br.pos + 4 > br.size) return false;
    uint16_t len  = br.src[br.pos] | (br.src[br.pos + 1] << 8);
    uint16_t nlen = br.src[br.pos + 2] | (br.src[br.pos + 3] << 8);
    br.pos += 4;
    if (static_cast<uint16_t>(~nlen) != len) return false;
    if (br.pos + len > br.size) return false;
    out.insert(out.end(), br.src + br.pos, br.src + br.pos + len);
    br.pos += len;
    return true;
}

bool InflateFixed(BitReader& br, std::vector<uint8_t>& out) {
    static Huffman lit, dist;
    static bool built = false;
    if (!built) {
        uint8_t lengths[288];
        int i = 0;
        for (; i < 144; ++i) lengths[i] = 8;
        for (; i < 256; ++i) lengths[i] = 9;
        for (; i < 280; ++i) lengths[i] = 7;
        for (; i < 288; ++i) lengths[i] = 8;
        BuildHuffman(lit, lengths, 288);
        for (i = 0; i < 30; ++i) lengths[i] = 5;
        BuildHuffman(dist, lengths, 30);
        built = true;
    }
    return InflateCodes(br, out, lit, dist);
}

bool InflateDynamic(BitReader& br, std::vector<uint8_t>& out) {
    static const uint8_t kOrder[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};

    int nlen  = static_cast<int>(br.Bits(5)) + 257;
    int ndist = static_cast<int>(br.Bits(5)) + 1;
    int ncode = static_cast<int>(br.Bits(4)) + 4;
    if (nlen > 286 || ndist > 30) return false;

    // 1) 코드 길이를 압축하는 데 쓰인 허프만 테이블
    uint8_t lengths[320] = {};
    for (int i = 0; i < ncode; ++i) lengths[kOrder[i]] = static_cast<uint8_t>(br.Bits(3));
    Huffman lencode;
    if (!BuildHuffman(lencode, lengths, 19)) return false;

    // 2) 그걸로 리터럴/길이 + 거리 테이블의 코드 길이들을 읽는다
    int index = 0;
    while (index < nlen + ndist) {
        int sym = DecodeSymbol(br, lencode);
        if (sym < 0 || br.overflow) return false;
        if (sym < 16) {
            lengths[index++] = static_cast<uint8_t>(sym);
        } else {
            uint8_t value = 0;
            int repeat;
            if (sym == 16) {                  // 직전 길이를 3~6번 반복
                if (index == 0) return false;
                value = lengths[index - 1];
                repeat = 3 + static_cast<int>(br.Bits(2));
            } else if (sym == 17) {           // 0을 3~10번
                repeat = 3 + static_cast<int>(br.Bits(3));
            } else {                          // 0을 11~138번
                repeat = 11 + static_cast<int>(br.Bits(7));
            }
            if (index + repeat > nlen + ndist) return false;
            while (repeat--) lengths[index++] = value;
        }
    }
    if (lengths[256] == 0) return false;      // 블록 끝 코드가 없으면 잘못된 데이터

    Huffman lit, dist;
    if (!BuildHuffman(lit, lengths, nlen)) return false;
    if (!BuildHuffman(dist, lengths + nlen, ndist)) return false;
    return InflateCodes(br, out, lit, dist);
}

} // namespace

bool ZlibInflate(const uint8_t* src, size_t srcSize, std::vector<uint8_t>& out, size_t expectedSize) {
    out.clear();
    if (expectedSize) out.reserve(expectedSize);

    // zlib 헤더 2바이트: CMF(압축 방식 8 = deflate), FLG. (CMF*256 + FLG)는 31의 배수
    if (srcSize < 2) return false;
    uint8_t cmf = src[0], flg = src[1];
    if ((cmf & 0x0F) != 8 || ((cmf << 8) | flg) % 31 != 0) return false;
    if (flg & 0x20) return false;             // 프리셋 사전은 지원 안 함

    BitReader br{src + 2, srcSize - 2};
    int last;
    do {
        last = br.Bit();
        uint32_t type = br.Bits(2);
        bool ok;
        switch (type) {
            case 0:  ok = InflateStored(br, out); break;
            case 1:  ok = InflateFixed(br, out); break;
            case 2:  ok = InflateDynamic(br, out); break;
            default: ok = false; break;
        }
        if (!ok || br.overflow) return false;
    } while (!last);

    // 끝의 Adler-32 체크섬은 검사하지 않는다 (뷰어 용도라 생략)
    return true;
}
