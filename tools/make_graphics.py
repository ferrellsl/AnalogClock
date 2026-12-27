"""Make the clock's .bmp graphics from the unpacked watch face.

    python tools/make_graphics.py <unpacked face folder> <output folder> [more output folders]

A .watch file is a zip archive: unpack a copy of it first. The pictures keep
their original pixels. They are only trimmed to the part that is not empty,
always evenly about the center, so that the center of every .bmp is still the
point the hand turns on. The size of each one on the dial is printed, for the
table of layers in main.cpp.

Needs Python 3 and Pillow.
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFont

# name, picture in the face, size of the whole picture on the dial (units)
LAYERS = [
    ("dial_shadow",        ".img2458.png", 530, 522),
    ("moon_disc",          ".img2476.png", 151, 151),
    ("moon_shadow",        ".img2459.png", 448, 441),
    ("dial",               ".img2470.png", 530, 522),
    ("second_hand_shadow", ".img2467.png", 370, 370),
    ("second_hand",        ".img2466.png", 370, 370),
    ("date_hand_shadow",   ".img2469.png", 360, 360),
    ("date_hand",          ".img2468.png", 360, 360),
    ("hour_hand_shadow",   ".img2461.png", 515, 515),
    ("hour_hand",          ".img2460.png", 515, 515),
    ("minute_hand_shadow", ".img2463.png", 500, 500),
    ("minute_hand",        ".img2462.png", 500, 500),
    ("bezel",              ".img1723.png", 586, 586),
]

DAYS = ["SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"]
MONTHS = ["JAN", "FEB", "MAR", "APR", "MAY", "JUN",
          "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"]

# The words in the two windows: the face's own font, size, width and color
TEXT_SIZE, TEXT_WIDTH, TEXT_COLOR = 17, 0.89, (8, 0, 0)
CELL_W, CELL_H, DETAIL = 56, 22, 8          # one word's space; pixels per unit


def trimmed(image):
    """The image cut down to what can be seen, evenly about its center."""
    w, h = image.size
    left, top, right, bottom = image.getchannel("A").getbbox()
    dx = max(0, min(left, w - right) - 2)
    dy = max(0, min(top, h - bottom) - 2)
    return image.crop((dx, dy, w - dx, h - dy))


def round_edge(image):
    """The bezel's picture has white corners (a round watch hides them)."""
    many = 8
    w, h = image.size
    mask = Image.new("L", (w * many, h * many), 0)
    ImageDraw.Draw(mask).ellipse((many, many, (w - 1) * many - 1, (h - 1) * many - 1), fill=255)
    mask = mask.resize((w, h), Image.BOX)
    alpha = Image.composite(image.getchannel("A"), Image.new("L", (w, h), 0), mask)
    image.putalpha(alpha)
    return image


def words(font_file, names):
    """The words one above the other, the first at the top."""
    many = 4                                # drawn larger, then reduced
    font = ImageFont.truetype(font_file, TEXT_SIZE * DETAIL * many)
    sheet = Image.new("RGBA", (CELL_W * DETAIL, CELL_H * DETAIL * len(names)), TEXT_COLOR + (0,))
    cap = font.getbbox("E", anchor="ls")    # capitals stand on y = 0
    for i, name in enumerate(names):
        cell = Image.new("L", (round(CELL_W * DETAIL * many / TEXT_WIDTH), CELL_H * DETAIL * many), 0)
        x, y = cell.width / 2, cell.height / 2 - (cap[1] + cap[3]) / 2
        ImageDraw.Draw(cell).text((x, y), name, fill=255, font=font, anchor="ms")
        cell = cell.resize((CELL_W * DETAIL, CELL_H * DETAIL), Image.LANCZOS)
        word = Image.new("RGBA", cell.size, TEXT_COLOR + (0,))
        word.putalpha(cell)
        sheet.paste(word, (0, i * CELL_H * DETAIL))
    return sheet


def main():
    face, folders = sys.argv[1], sys.argv[2:]
    made = []
    for name, picture, w, h in LAYERS:
        image = Image.open(os.path.join(face, "images", picture)).convert("RGBA")
        full = image.size
        if name == "bezel":
            image = round_edge(image)
        image = trimmed(image)
        made.append((name, image, w * image.width / full[0], h * image.height / full[1]))
    font_file = os.path.join(face, "fonts", "DUTCH.ttf")
    made.append(("days", words(font_file, DAYS), CELL_W, CELL_H))
    made.append(("months", words(font_file, MONTHS), CELL_W, CELL_H))
    for name, image, w, h in made:
        print("%-20s %4d x %4d pixels, %8.3f x %8.3f on the dial" % (name, image.width, image.height, w, h))
        for folder in folders:
            image.save(os.path.join(folder, name + ".bmp"))


main()
