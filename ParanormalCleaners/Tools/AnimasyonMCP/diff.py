import sys, numpy as np
from PIL import Image
def load(p):
    im = Image.open(p).convert("RGB")
    return np.asarray(im, dtype=np.int16)
a, b = load(sys.argv[1]), load(sys.argv[2])
if a.shape != b.shape:
    print("FARKLI BOYUT", a.shape, b.shape); sys.exit()
d = np.abs(a-b).sum(axis=2)
print("ortalama fark: %.2f  |  degisen piksel orani (>%d): %.3f%%  |  max: %d" % (
    d.mean(), 30, (d > 30).mean()*100, d.max()))
