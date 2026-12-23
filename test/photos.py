# two test photos without a camera: photos.py outdir
import sys, os, numpy as np, skimage.data as d
os.makedirs(sys.argv[1], exist_ok=True)
for n, a in (("a", d.coffee()), ("b", d.astronaut())):
    h, w = a.shape[:2]; hh = min(h, w * 3 // 4); ww = hh * 4 // 3; a = a[(h - hh) // 2:, (w - ww) // 2:, :3]
    a[np.arange(720) * hh // 720][:, np.arange(960) * ww // 960].astype("u1").tofile(os.path.join(sys.argv[1], n + ".raw"))
