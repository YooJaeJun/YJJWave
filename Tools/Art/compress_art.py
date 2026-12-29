"""Content/YJJWave/Art/*.png → 같은 이름의 .dds (BC7 sRGB, 밉맵 포함). 그래픽 메모리가 4분의 1 (한 픽셀 4바이트 → 1바이트).

게임(Render/YJJTextureLoader)은 .dds 가 있고 .png 보다 새것이면 .dds 를 그대로 올리고, 아니면 .png 를 풀어 쓴다.
generate_art.py 가 그림을 쓸 때마다 이걸 부른다. 따로 돌릴 때:
  python Tools/Art/compress_art.py                 # Art 폴더 PNG 전부
  python Tools/Art/compress_art.py Units.png ...   # 그 파일만
압축기: 언리얼 엔진에 들어 있는 Intel ISPC Texture Compressor (MIT, ispc_texcomp.dll). 새로 내려받는 것 없음.
밉맵은 게임과 같은 방식(알파를 곱한 채로 2x2 평균)으로 여기서 만든다.
"""
import ctypes
import os
import struct
import sys
import time
from concurrent.futures import ThreadPoolExecutor

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ART_DIR = os.path.join(HERE, "..", "..", "Content", "YJJWave", "Art")
ENGINE_DIR = os.environ.get("YJJ_ENGINE_DIR", r"D:\source\repos\UnrealEngine\Engine")
TEXCOMP_DLL = os.path.join(ENGINE_DIR, "Binaries", "ThirdParty", "Intel", "ISPCTexComp", "Win64-Release", "ispc_texcomp.dll")

BLOCK = 4                 # BC 블록 한 변 (픽셀)
STRIP = 256               # 한 번에 압축하는 줄 수: 띠로 잘라 코어마다 나눠 돌린다 (블록끼리 따로라 결과는 같다)
BLOCK_BYTES = 16          # BC7 블록 하나 바이트
DXGI_BC7_SRGB = 99        # DXGI_FORMAT_BC7_UNORM_SRGB
DDS_MAGIC = b"DDS "
DDS_HEADER_SIZE = 124
DDS_PIXELFORMAT_SIZE = 32
DDSD_FLAGS = 0x1 | 0x2 | 0x4 | 0x1000 | 0x20000 | 0x80000      # CAPS·HEIGHT·WIDTH·PIXELFORMAT·MIPMAPCOUNT·LINEARSIZE
DDPF_FOURCC = 0x4
DDSCAPS = 0x8 | 0x1000 | 0x400000                              # COMPLEX·TEXTURE·MIPMAP
D3D10_TEXTURE2D = 3


class RgbaSurface(ctypes.Structure):
    _fields_ = [("ptr", ctypes.c_void_p), ("width", ctypes.c_int32), ("height", ctypes.c_int32), ("stride", ctypes.c_int32)]


class Bc7Settings(ctypes.Structure):
    _fields_ = [("mode_selection", ctypes.c_bool * 4), ("refineIterations", ctypes.c_int * 8), ("skip_mode2", ctypes.c_bool),
                ("fastSkipTreshold_mode1", ctypes.c_int), ("fastSkipTreshold_mode3", ctypes.c_int), ("fastSkipTreshold_mode7", ctypes.c_int),
                ("mode45_channel0", ctypes.c_int), ("refineIterations_channel", ctypes.c_int), ("channels", ctypes.c_int)]


_lib = None
_settings = None


def encoder():
    global _lib, _settings
    if _lib is None:
        if not os.path.exists(TEXCOMP_DLL):
            raise SystemExit("압축기를 찾지 못했다: %s (YJJ_ENGINE_DIR 로 엔진 폴더를 알려 준다)" % TEXCOMP_DLL)
        _lib = ctypes.CDLL(TEXCOMP_DLL)
        _settings = Bc7Settings()
        _lib.GetProfile_alpha_basic(ctypes.byref(_settings))
    return _lib, _settings


def downsample(level):
    """게임 YJJTextureLoader::Downsample 과 같다: 알파를 곱한 채로 2x2 평균 (홀수 끝은 마지막 줄·칸 되풀이)"""
    h, w = level.shape[:2]
    oh, ow = max(h // 2, 1), max(w // 2, 1)
    ys = np.minimum(np.arange(oh)[:, None] * 2 + np.array([0, 0, 1, 1])[None, :], h - 1)
    xs = np.minimum(np.arange(ow)[:, None] * 2 + np.array([0, 1, 0, 1])[None, :], w - 1)
    f = level.astype(np.float32)
    samples = f[ys[:, None, :], xs[None, :, :]]                       # (oh, ow, 4표본, 4채널)
    alpha = samples[..., 3:4] / 255.0
    color = (samples[..., :3] * alpha).sum(2)
    asum = alpha.sum(2)
    out = np.zeros((oh, ow, 4), np.float32)
    out[..., :3] = np.where(asum > 0, color / np.maximum(asum, 1e-6), 0)
    out[..., 3] = asum[..., 0] / 4 * 255
    return np.clip(np.round(out), 0, 255).astype(np.uint8)


def pad4(level):
    h, w = level.shape[:2]
    ph, pw = (-h) % BLOCK, (-w) % BLOCK
    return np.pad(level, ((0, ph), (0, pw), (0, 0)), mode="edge") if ph or pw else level


def compress_level(level):
    lib, settings = encoder()
    src = np.ascontiguousarray(pad4(level))
    h, w = src.shape[:2]

    def strip(top):
        part = src[top:top + STRIP]
        dst = np.zeros((part.shape[0] // BLOCK) * (w // BLOCK) * BLOCK_BYTES, np.uint8)
        surface = RgbaSurface(part.ctypes.data, w, part.shape[0], w * 4)
        lib.CompressBlocksBC7(ctypes.byref(surface), dst.ctypes.data_as(ctypes.c_void_p), ctypes.byref(settings))
        return dst.tobytes()

    with ThreadPoolExecutor(max(2, (os.cpu_count() or 4) - 4)) as pool:
        return b"".join(pool.map(strip, range(0, h, STRIP)))


def dds_header(width, height, mips, top_bytes):
    pixel_format = struct.pack("<II4s5I", DDS_PIXELFORMAT_SIZE, DDPF_FOURCC, b"DX10", 0, 0, 0, 0, 0)
    header = struct.pack("<7I11I", DDS_HEADER_SIZE, DDSD_FLAGS, height, width, top_bytes, 0, mips, *([0] * 11))
    header += pixel_format + struct.pack("<5I", DDSCAPS, 0, 0, 0, 0)
    dx10 = struct.pack("<5I", DXGI_BC7_SRGB, D3D10_TEXTURE2D, 0, 1, 0)
    return DDS_MAGIC + header + dx10


def compress_file(png_path):
    """PNG 한 장 → 옆에 .dds (가로·세로는 4의 배수로 가장자리를 되풀이해 늘린다)"""
    img = np.array(Image.open(png_path).convert("RGBA"))
    top = pad4(img)
    height, width = top.shape[:2]
    levels = [top]
    while levels[-1].shape[0] > 1 or levels[-1].shape[1] > 1:
        levels.append(downsample(levels[-1]))
    blocks = [compress_level(level) for level in levels]
    out = os.path.splitext(png_path)[0] + ".dds"
    with open(out, "wb") as f:
        f.write(dds_header(width, height, len(levels), len(blocks[0])))
        for data in blocks:
            f.write(data)
    return out, width, height, len(levels)


def decode_check(png_path):
    """압축 화질 검사용: 원본과 BC7 를 푼 그림의 PSNR (보이는 픽셀만). 푸는 데는 Pillow 의 DDS 읽기를 쓴다"""
    a = np.array(Image.open(png_path).convert("RGBA")).astype(np.float32)
    b = np.array(Image.open(os.path.splitext(png_path)[0] + ".dds").convert("RGBA")).astype(np.float32)[: a.shape[0], : a.shape[1]]
    visible = a[..., 3] > 16
    mse = ((a[..., :3] - b[..., :3]) ** 2)[visible].mean()
    return 10 * np.log10(255 ** 2 / max(mse, 1e-9))


def main():
    names = [a for a in sys.argv[1:] if a.lower().endswith(".png")]
    files = [os.path.join(ART_DIR, n) for n in names] if names else sorted(
        os.path.join(ART_DIR, n) for n in os.listdir(ART_DIR) if n.lower().endswith(".png"))
    for path in files:
        start = time.time()
        out, w, h, mips = compress_file(path)
        print("wrote %s %dx%d 밉 %d장 %.1fs" % (os.path.basename(out), w, h, mips, time.time() - start), flush=True)


if __name__ == "__main__":
    main()
