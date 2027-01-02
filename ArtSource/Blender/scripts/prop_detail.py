"""가까이서만 보이는 실금과 손자국을 담은 타일 텍스처 (Blender 4.5 헤드리스).

    blender.exe -b --python ArtSource/Blender/scripts/prop_detail.py

산출물: ArtSource/Export/PropDetail/T_PropDetail_Mask.png
- R·G: 실금의 노멀 xy (DirectX 방향, 0.5가 평평함)
- B: 거칠기에 더할 값 (0.5가 0, 전체 평균도 0.5라 멀리서 밉이 섞이면 아무것도 더하지 않음)
구운 텍스처는 1 px이 약 1 mm라 실금이 점선처럼 끊겨, 재질에서 반복해 겹친다(M_DecorGlow의 UseDetail). 재료는 CC0 스캔
"""
import os, sys

import bpy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import furniture_mats as fm
from furniture_living import k

SIZE = 512                                                #한 장이 약 12 cm라 1 px이 0.23 mm. UV를 줄여 편 재질(record_machines의 weights)에서는 그만큼 크게 보임
LINE, SMEAR = 0.18, 0.12                                  #실금과 손자국이 거칠기에 더하는 세기


def pixels(asset, kind):
    """스캔을 SIZE로 줄인 값 (높이, 너비, 3). 정수 배로 평균"""
    img = fm.mk.load_scan(asset, kind)
    w, h = img.size
    a = np.empty(w * h * 4, np.float32)
    img.pixels.foreach_get(a)
    n = w // SIZE
    return a.reshape(h, w, 4)[..., :3].reshape(SIZE, n, SIZE, n, 3).mean(axis=(1, 3))


nrm, line = pixels("Scratches003", "normal"), pixels("Scratches003", "opacity")[..., 0]
smear = pixels("Fingerprints006", "height")[..., 0]
rough = line * LINE + smear * SMEAR
out = np.ones((SIZE, SIZE, 4), np.float32)
out[..., 0] = nrm[..., 0] - nrm[..., 0].mean() + 0.5
out[..., 1] = 0.5 - (nrm[..., 1] - nrm[..., 1].mean())
out[..., 2] = rough - rough.mean() + 0.5
im = bpy.data.images.new("T_PropDetail_Mask", SIZE, SIZE, alpha=False)
im.colorspace_settings.name = "Non-Color"
im.pixels.foreach_set(np.clip(out, 0.0, 1.0).ravel())
folder = f"{k.EXPORT_DIR}/PropDetail"
os.makedirs(folder, exist_ok=True)
im.filepath_raw, im.file_format = f"{folder}/T_PropDetail_Mask.png", "PNG"
im.save()
print("DETAIL", [(round(float(out[..., i].min()), 3), round(float(out[..., i].mean()), 3), round(float(out[..., i].max()), 3)) for i in range(3)])
