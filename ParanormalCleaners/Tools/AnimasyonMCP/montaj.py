import sys, glob, os
from PIL import Image, ImageDraw
files = sorted(glob.glob(sys.argv[1] + "/*.png"))
crop = (0.28, 0.05, 0.78, 0.98)   # sol, ust, sag, alt (oran)
ims = []
for f in files:
    im = Image.open(f).convert("RGB")
    w, h = im.size
    im = im.crop((int(w*crop[0]), int(h*crop[1]), int(w*crop[2]), int(h*crop[3])))
    im = im.resize((240, int(240 * im.size[1] / im.size[0])))
    d = ImageDraw.Draw(im)
    d.rectangle([0, 0, 60, 16], fill=(0, 0, 0))
    d.text((4, 3), os.path.basename(f).replace("img_", "").replace(".png", ""), fill=(255, 255, 0))
    ims.append(im)
cols = 4
rows = (len(ims) + cols - 1) // cols
W, H = ims[0].size
sheet = Image.new("RGB", (cols*W, rows*H), (20, 20, 20))
for i, im in enumerate(ims):
    sheet.paste(im, ((i % cols)*W, (i//cols)*H))
sheet.save(sys.argv[2])
print(sys.argv[2], sheet.size)
