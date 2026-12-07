"""Compare the same offline bundle with and without its packaged font."""

import sys

from PIL import Image, ImageChops

MARKER = (219, 29, 163)


def read_frame(path):
    with Image.open(path) as frame:
        rgb = frame.convert("RGB")
    colors = rgb.getcolors(rgb.width * rgb.height)
    if not any(color == MARKER and count >= 100 for count, color in colors):
        raise ValueError(f"{path}: the bundled marker image did not paint")
    # Detect the green glyphs independently of host scaling and window insets.
    red, green, blue = rgb.split()
    ink = green.point(lambda value: 255 if value > 120 else 0)
    for channel in (red, blue):
        ink = ImageChops.multiply(ink, channel.point(lambda value: 255 if value < 30 else 0))
    box = ink.getbbox()
    if box is None:
        raise ValueError(f"{path}: the text did not paint")
    return box[2] - box[0]


if __name__ == "__main__":
    if sys.argv[1] == "--make-marker":
        Image.new("RGB", (36, 36), MARKER).save(sys.argv[2])
    else:
        bundled = read_frame(sys.argv[1])
        fallback = read_frame(sys.argv[2])
        # The bundled monospaced i is substantially wider than the fallback's i.
        if bundled < fallback * 1.25:
            raise ValueError(f"custom font did not change the glyphs: {bundled=} {fallback=}")
        print(f"offline image painted in both frames; text widths: packaged={bundled}, fallback={fallback}")
