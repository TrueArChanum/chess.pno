# png_to_atlas.py

# sudo pacman -S python-pillow

# python3 png_to_atlas.py Atlas_Chess.png Atlas_Chess

from PIL import Image
import sys

WIDTH = 216
HEIGHT = 216

MAX_COLORS = 111

TRANSPARENT_INDEX = 0

MAX_LINE_LENGTH = 240

def rgb_distance(a, b):
    dr = int(a[0]) - int(b[0])
    dg = int(a[1]) - int(b[1])
    db = int(a[2]) - int(b[2])

    return (dr * dr + dg * dg + db * db)


def convert(filename, symbol, guard, palette_base):
    image = Image.open(filename).convert("RGBA")
    image = image.resize(
        (WIDTH, HEIGHT),
        Image.Resampling.LANCZOS
    )

    pixels = list(image.getdata())

    colors = []

    for pixel in pixels:
        r, g, b, a = pixel

        if a == 0:
            continue

        rgb = (r, g, b)

        if rgb not in colors:
            colors.append(rgb)

    if len(colors) > MAX_COLORS:
        image_rgb = Image.new(
            "RGB",
            (WIDTH, HEIGHT)
        )

        rgb_pixels = []

        for pixel in pixels:
            r, g, b, a = pixel

            if a == 0:
                rgb_pixels.append((0, 0, 0))
            else:
                rgb_pixels.append((r, g, b))

        image_rgb.putdata(rgb_pixels)

        image_rgb = image_rgb.quantize(
            colors=MAX_COLORS,
            method=Image.Quantize.MEDIANCUT
        ).convert("RGB")

        quantized = list(image_rgb.getdata())

        colors = []

        for rgb in quantized:
            if rgb not in colors:
                colors.append(rgb)

    colors = colors[:MAX_COLORS]

    data = []

    for pixel in pixels:
        r, g, b, a = pixel


        # NOTE:
        # 1       Preserves every nonzero-alpha pixel, but makes even nearly invisible pixels opaque
        # 16      Keeps very faint edge pixels
        # 32      A reasonable quick experiment
        # 64      Drops more of the soft edge
        # 128     Aggressive cutoff; likely to lose subtle shadow edges
        # 255     Only fully opaque pixels survive
        if a < 32:
            data.append(TRANSPARENT_INDEX)
            continue

        rgb = (r, g, b)

        best = 0
        best_distance = None

        for index, color in enumerate(colors):
            distance = rgb_distance(rgb, color)

            if best_distance is None or distance < best_distance:
                best_distance = distance
                best = index

        data.append(best + 1)

    header_name = symbol + ".h"
    source_name = symbol + ".c"

    with open(header_name, "w") as header:
        header.write(
            "#ifndef " + guard + "\n"
            "#define " + guard + "\n"
            "\n"
            "#include <stdint.h>\n"
            "\n"
            "#define " + symbol.upper() + "_WIDTH  216u\n"
            "#define " + symbol.upper() + "_HEIGHT 216u\n"
            "\n"
            "extern const uint8_t " + symbol +
            "_216x216[216u * 216u];\n"
            "\n"
            "#endif\n"
        )

    with open(source_name, "w") as source:
        source.write(
            '#include "' + header_name + '"\n'
            "\n"
            "const uint8_t " + symbol +
            "_216x216[216u * 216u] =\n"
            "{\n"
        )


        line = "    "

        for value in data:
            text = str(value) + ", "

            if len(line) + len(text) > MAX_LINE_LENGTH:
                source.write(line.rstrip() + "\n")
                line = "    "

            line += text

        if line.strip():
            source.write(line.rstrip(", ") + "\n")

        source.write("};\n")

    palette_name = symbol + "_palette.h"

    with open(palette_name, "w") as palette:
        palette.write(
            "#ifndef " + guard + "_PALETTE_H\n"
            "#define " + guard + "_PALETTE_H\n"
            "\n"
            "#include <stdint.h>\n"
            "\n"
            "extern const uint8_t " + symbol +
            "_palette_rgb[216u * 3u];\n"
            "\n"
            "#endif\n"
        )

    palette_source = symbol + "_palette.c"

    with open(palette_source, "w") as palette:
        palette.write(
            '#include "' + palette_name + '"\n'
            "\n"
            "const uint8_t " + symbol +
            "_palette_rgb[216u * 3u] =\n"
            "{\n"
        )

        for index, color in enumerate(colors):
            palette.write(
                "    %u, %u, %u" %
                color
            )

            if index != len(colors) - 1:
                palette.write(",")

            palette.write("\n")

        palette.write("};\n")


if len(sys.argv) != 3:
    print(
        "usage: python3 png_to_atlas.py "
        "Atlas_Chess.png output_symbol"
    )
    sys.exit(1)

filename = sys.argv[1]
symbol = sys.argv[2]

if symbol == "Atlas_Chess":
    guard = "ATLAS_CHESS_H"
    palette_base = 0

else:
    print("unknown atlas")
    sys.exit(1)

convert(
    filename,
    symbol,
    guard,
    palette_base
)
