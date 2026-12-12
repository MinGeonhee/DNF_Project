#include "pch.h"
// 외부(NpkViewer_v4)에서 가져온 코드, 이름 규칙 예외 (Docs/Work/tool-npk.md). 프로젝트 규칙으로 고쳐 쓰지 않는다
#include "Bc7Prep.h"

#include <cstring>

namespace {

constexpr uint32_t kMagic = 0x7BC;

// 모드별로 "엔드포인트 묶음"이 블록당 몇 바이트인지 (나눠 저장된 경우)
constexpr int kSplitBytes[8] = {8, 8, 12, 12, 6, 8, 8, 12};

// BC7 모드 4, 5의 rotation 값 -> 알파 자리와 바뀌는 채널 (3 = 바뀌지 않음)
constexpr int kRotSwap[4] = {3, 0, 1, 2};

// 16바이트 블록에서 비트 읽기 (LSB부터)
struct Bits {
    const uint8_t* p;
    uint64_t get(int pos, int n) const {
        uint64_t v = 0;
        for (int i = 0; i < n; ++i) {
            int b = pos + i;
            v |= static_cast<uint64_t>((p[b >> 3] >> (b & 7)) & 1) << i;
        }
        return v;
    }
    int g(int pos, int n) const { return static_cast<int>(get(pos, n)); }
};

// BC7 블록 쓰기 (LSB부터 순서대로)
struct Writer {
    uint8_t* p;
    int pos = 0;
    void put(uint64_t v, int n) {
        for (int i = 0; i < n; ++i, ++pos)
            if ((v >> i) & 1) p[pos >> 3] |= static_cast<uint8_t>(1u << (pos & 7));
    }
};

// 저장값 (a, b, c) = (G, R-G, B-G) 를 (R, G, B)로 되돌린다
inline void UndoDecor(int* c, int bits) {
    const int m = (1 << bits) - 1;
    int g = c[0], r = (c[0] + c[1]) & m, b = (c[0] + c[2]) & m;
    c[0] = r; c[1] = g; c[2] = b;
}

// ---------------- 모드별 변환 (out은 0으로 초기화된 16바이트) ----------------

void Mode0(const Bits& in, bool dc, uint8_t* out) {
    int v[6][3];
    for (int k = 0; k < 6; ++k) {
        for (int c = 0; c < 3; ++c) v[k][c] = in.g((c * 6 + k) * 4, 4);
        if (dc) UndoDecor(v[k], 4);
    }
    Writer w{out};
    w.put(1, 1); w.put(in.get(72, 4), 4);
    for (int c = 0; c < 3; ++c) for (int k = 0; k < 6; ++k) w.put(v[k][c], 4);
    w.put(in.get(77, 6), 6); w.put(in.get(83, 45), 45);
}

void Mode1(const Bits& in, bool dc, uint8_t* out) {
    int v[4][3];
    for (int k = 0; k < 4; ++k) {
        v[k][0] = in.g(k * 16, 6);
        v[k][1] = (in.g(k * 16 + 6, 5) << 1) | in.g(64 + 2 * k, 1);
        v[k][2] = (in.g(k * 16 + 11, 5) << 1) | in.g(65 + 2 * k, 1);
        if (dc) UndoDecor(v[k], 6);
    }
    Writer w{out};
    w.put(1 << 1, 2); w.put(in.get(72, 6), 6);
    for (int c = 0; c < 3; ++c) for (int k = 0; k < 4; ++k) w.put(v[k][c], 6);
    w.put(in.get(80, 2), 2); w.put(in.get(82, 46), 46);
}

void Mode2(const Bits& in, bool dc, uint8_t* out) {
    int v[6][3]; int part = 0;
    for (int k = 0; k < 6; ++k) {
        part |= in.g(k * 16, 1) << k;
        for (int c = 0; c < 3; ++c) v[k][c] = in.g(k * 16 + 1 + c * 5, 5);
        if (dc) UndoDecor(v[k], 5);
    }
    Writer w{out};
    w.put(1 << 2, 3); w.put(part, 6);
    for (int c = 0; c < 3; ++c) for (int k = 0; k < 6; ++k) w.put(v[k][c], 5);
    w.put(in.get(99, 29), 29);
}

void Mode3(const Bits& in, bool dc, uint8_t* out) {
    int v[4][3];
    for (int k = 0; k < 4; ++k) {
        for (int c = 0; c < 3; ++c) v[k][c] = in.g((3 * k + c) * 8, 7);
        if (dc) UndoDecor(v[k], 7);
    }
    int ex[10];
    for (int b = 0; b < 8; ++b) ex[b] = in.g(b * 8 + 7, 1);
    ex[8] = in.g(96, 1); ex[9] = in.g(97, 1);
    int part = 0;
    for (int i = 0; i < 6; ++i) part |= ex[i] << i;
    Writer w{out};
    w.put(1 << 3, 4); w.put(part, 6);
    for (int c = 0; c < 3; ++c) for (int k = 0; k < 4; ++k) w.put(v[k][c], 7);
    for (int k = 0; k < 4; ++k) w.put(ex[6 + k], 1);
    w.put(in.get(98, 30), 30);
}

void Mode4(const Bits& in, bool dc, uint8_t* out) {
    const int isb = in.g(42, 1), rot = in.g(48, 2), s = kRotSwap[rot];
    const int lsb[2] = {in.g(0, 1), in.g(1, 1)};
    int ch[2][4];   // 실제 채널 R G B A (5비트)
    for (int e = 0; e < 2; ++e) {
        int slot[4];
        for (int k = 0; k < 4; ++k) slot[k] = in.g(2 + 10 * k + 5 * e, 5);
        if (dc) {   // 슬롯 순서 G, R-G, B-G, A
            ch[e][1] = slot[0];
            ch[e][0] = (slot[0] + slot[1]) & 31;
            ch[e][2] = (slot[0] + slot[2]) & 31;
        } else {
            ch[e][0] = slot[0]; ch[e][1] = slot[1]; ch[e][2] = slot[2];
        }
        ch[e][3] = slot[3];
    }
    Writer w{out};
    w.put(1 << 4, 5); w.put(rot, 2); w.put(isb, 1);
    for (int c = 0; c < 3; ++c)
        for (int e = 0; e < 2; ++e) w.put(ch[e][c == s ? 3 : c], 5);
    for (int e = 0; e < 2; ++e) w.put((ch[e][s] << 1) | lsb[e], 6);
    w.put(in.get(50, 31), 31); w.put(in.get(81, 47), 47);
}

void Mode5(const Bits& in, bool dc, uint8_t* out) {
    int E[2][4];
    for (int e = 0; e < 2; ++e) {
        for (int c = 0; c < 4; ++c) E[e][c] = in.g((dc ? e * 4 + c : c * 2 + e) * 8, 8);
        if (dc) UndoDecor(E[e], 8);
    }
    const int rot = in.g(64, 2), s = kRotSwap[rot];
    Writer w{out};
    w.put(1 << 5, 6); w.put(rot, 2);
    for (int c = 0; c < 3; ++c)
        for (int e = 0; e < 2; ++e) w.put(E[e][c == s ? 3 : c] >> 1, 7);
    for (int e = 0; e < 2; ++e) w.put(E[e][s], 8);
    w.put(in.get(66, 31), 31); w.put(in.get(97, 31), 31);
}

void Mode6(const Bits& in, bool dc, uint8_t* out) {
    int E[2][4];
    for (int e = 0; e < 2; ++e) {
        for (int c = 0; c < 4; ++c) E[e][c] = in.g((dc ? e * 4 + c : c * 2 + e) * 8, 7);
        if (dc) UndoDecor(E[e], 7);
    }
    Writer w{out};
    w.put(1 << 6, 7);
    for (int c = 0; c < 4; ++c) for (int e = 0; e < 2; ++e) w.put(E[e][c], 7);
    w.put(in.get(63, 1), 1); w.put(in.get(64, 1), 1); w.put(in.get(65, 63), 63);
}

void Mode7(const Bits& in, bool dc, uint8_t* out) {
    int v[4][3], P[4], A[4];
    for (int k = 0; k < 4; ++k) {
        P[k] = in.g(k * 16, 1);
        for (int c = 0; c < 3; ++c) v[k][c] = in.g(k * 16 + 1 + c * 5, 5);
        if (dc) UndoDecor(v[k], 5);
        A[k] = in.g(72 + k * 5, 5);
    }
    Writer w{out};
    w.put(1 << 7, 8); w.put(in.get(92, 6), 6);
    for (int c = 0; c < 3; ++c) for (int k = 0; k < 4; ++k) w.put(v[k][c], 5);
    for (int k = 0; k < 4; ++k) w.put(A[k], 5);
    for (int k = 0; k < 4; ++k) w.put(P[k], 1);
    w.put(in.get(98, 30), 30);
}

// 단색 블록 -> BC7 모드 5 (rotation 0, 모든 인덱스 0)로 표현. 색 오차는 최대 1
void Solid(const uint8_t* rgba, bool dc, uint8_t* out) {
    int c[4] = {rgba[0], rgba[1], rgba[2], rgba[3]};
    if (dc) UndoDecor(c, 8);
    Writer w{out};
    w.put(1 << 5, 6); w.put(0, 2);
    for (int ch = 0; ch < 3; ++ch) for (int e = 0; e < 2; ++e) w.put(c[ch] >> 1, 7);
    for (int e = 0; e < 2; ++e) w.put(c[3], 8);
}

using ModeFn = void (*)(const Bits&, bool, uint8_t*);
constexpr ModeFn kModes[8] = {Mode0, Mode1, Mode2, Mode3, Mode4, Mode5, Mode6, Mode7};

uint32_t U32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24); }

} // namespace

bool Bc7PrepIsPrepped(const uint8_t* src, size_t size) {
    return size >= 48 && U32(src) == kMagic;
}

bool Bc7PrepDecode(const uint8_t* src, size_t size, int width, int height,
                   std::vector<uint8_t>& out, std::string& error) {
    if (!Bc7PrepIsPrepped(src, size)) { error = "BC7Prep 헤더가 아닙니다."; return false; }

    const uint32_t flags = U32(src + 4);
    uint32_t count[10];
    uint64_t total = 0;
    for (int m = 0; m < 10; ++m) { count[m] = U32(src + 8 + 4 * m); total += count[m]; }

    const size_t bw = (width + 3) / 4, bh = (height + 3) / 4, nBlocks = bw * bh;
    if (total != nBlocks) { error = "BC7Prep 블록 개수가 텍스처 크기와 맞지 않습니다."; return false; }

    // 모드별 데이터 시작 위치
    size_t modeStart[10];
    size_t off = 48;
    for (int m = 0; m < 10; ++m) {
        modeStart[m] = off;
        off += static_cast<size_t>(count[m]) * (m == 9 ? 4 : 16);
    }
    const size_t mapStart = off;
    if (mapStart + (nBlocks + 1) / 2 > size) { error = "BC7Prep 데이터가 잘려 있습니다."; return false; }

    const bool decor = (flags >> 16) & 1;
    out.assign(nBlocks * 16, 0);
    uint32_t used[10] = {};
    uint8_t blk[16];

    for (size_t i = 0; i < nBlocks; ++i) {
        const uint8_t nib = src[mapStart + (i >> 1)];
        const int m = (i & 1) ? (nib >> 4) : (nib & 15);
        if (m > 9 || used[m] >= count[m]) { error = "BC7Prep 블록 순서 맵이 잘못됐습니다."; return false; }
        const uint32_t k = used[m]++;
        uint8_t* dst = &out[i * 16];

        if (m == 9) { Solid(src + modeStart[9] + 4 * k, decor, dst); continue; }

        const uint8_t* base = src + modeStart[m];
        if ((flags >> m) & 1) {            // 엔드포인트 묶음 + 인덱스 묶음으로 나뉜 경우
            const int E = kSplitBytes[m];
            std::memcpy(blk, base + static_cast<size_t>(k) * E, E);
            std::memcpy(blk + E, base + static_cast<size_t>(count[m]) * E + static_cast<size_t>(k) * (16 - E), 16 - E);
        } else {
            std::memcpy(blk, base + static_cast<size_t>(k) * 16, 16);
        }
        kModes[m](Bits{blk}, decor, dst);
    }
    return true;
}
