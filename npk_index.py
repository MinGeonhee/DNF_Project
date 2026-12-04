"""NPK 안의 IMG별 프레임 인덱스 덤프 (읽기 전용).

  python npk_index.py <NPK 경로 또는 와일드카드> [img 이름 필터]
  python npk_index.py "C:\\Program Files (x86)\\DNF\\ImagePacks2\\sprite_character_thief_effect_covertaction.NPK"
  python npk_index.py "...\\ImagePacks2\\sprite_character_swordman_*.NPK" body --summary

--summary: 프레임 줄 없이 img 이름과 프레임 수만 출력
"""
import glob
import struct
import sys

KEY = (b"puchikon@neople dungeon and fighter " + b"DNF" * 100)[:255] + b"\0"
LINK, DDS = 0x11, 7


def npk_entries(d):
    assert d[:16] == b"NeoplePack_Bill\0", "NPK 아님"
    (n,) = struct.unpack_from("<I", d, 16)
    for i in range(n):
        p = 20 + i * 264
        off, size = struct.unpack_from("<II", d, p)
        name = bytes(a ^ b for a, b in zip(d[p + 8:p + 264], KEY)).split(b"\0")[0]
        yield name.decode("cp949", "replace"), off, size


def img_frames(d, o):
    """(version, [frame dict]) 반환. 지원: v2, v4, v5, v6."""
    if d[o:o + 16] != b"Neople Img File\0":
        return None, []
    _idx_size, _, ver, count = struct.unpack_from("<4I", d, o + 16)
    p = o + 32
    if ver == 5:
        dds_count, _img_size, pal = struct.unpack_from("<3I", d, p)
        p += 12 + pal * 4 + dds_count * 28
    elif ver == 4:
        p += 4 + struct.unpack_from("<I", d, p)[0] * 4
    elif ver == 6:
        (groups,) = struct.unpack_from("<I", d, p)
        p += 4
        for _ in range(groups):
            p += 4 + struct.unpack_from("<I", d, p)[0] * 4
    elif ver != 2:
        return ver, []
    frames = []
    for i in range(count):
        (typ,) = struct.unpack_from("<I", d, p)
        if typ == LINK:
            frames.append({"i": i, "link": struct.unpack_from("<I", d, p + 4)[0]})
            p += 8
            continue
        _, comp, w, h, _size, x, y, fw, fh = struct.unpack_from("<9I", d, p)
        x, y = struct.unpack_from("<2i", d, p + 20)  # 좌표는 음수 가능
        p += 36
        if ver == 5 and comp == DDS:
            p += 28  # 텍스처 아틀라스 참조 (ddsIndex, 사각형)
        frames.append({"i": i, "type": typ, "w": w, "h": h, "x": x, "y": y, "fw": fw, "fh": fh})
    return ver, frames


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    summary = "--summary" in sys.argv
    if not args:
        sys.exit(__doc__)
    flt = args[1].lower() if len(args) > 1 else ""
    for path in sorted(glob.glob(args[0])):
        d = open(path, "rb").read()
        for name, off, _size in npk_entries(d):
            if flt not in name.lower():
                continue
            ver, frames = img_frames(d, off)
            print(f"{name}\tv{ver}\tframes={len(frames)}")
            if summary:
                continue
            for f in frames:
                if "link" in f:
                    print(f"  {f['i']:4d}  -> link {f['link']}")
                else:
                    print(f"  {f['i']:4d}  size={f['w']}x{f['h']}  pos=({f['x']},{f['y']})  "
                          f"canvas={f['fw']}x{f['fh']}  type=0x{f['type']:x}")


if __name__ == "__main__":
    main()
