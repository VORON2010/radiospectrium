# PPM из sim.exe -> PNG в родном размере и x3 (пиксели без сглаживания)
import sys, os
from PIL import Image

src = sys.argv[1]
dst = sys.argv[2] if len(sys.argv) > 2 else src
os.makedirs(dst, exist_ok=True)


def save(im, path):
    try:
        im.save(path)
    except OSError:
        # файл открыт в просмотрщике — кладём рядом
        alt = path[:-4] + "_new.png"
        im.save(alt)
        print("  занят, записан", os.path.basename(alt))


for name in sorted(os.listdir(src)):
    if not name.endswith(".ppm"):
        continue
    im = Image.open(os.path.join(src, name)).convert("RGB")
    base = name[:-4]
    save(im, os.path.join(dst, base + ".png"))
    save(im.resize((im.width * 3, im.height * 3), Image.NEAREST), os.path.join(dst, base + "_x3.png"))
    im.close()
    os.remove(os.path.join(src, name))
    print(base)
