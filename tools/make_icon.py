"""Makes assets/icon.png, the program's picture in the Wii U's menu, from assets/icon-original.jpg. python tools/make_icon.py (needs Pillow)."""
import os

from PIL import Image

ASSETS = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'assets')
SIZE, ROOM = 128, 1.08  # Pixels of the Wii U's icons; the side of the square, for the picture's longest being 1.

if __name__ == '__main__':
    picture = Image.open(os.path.join(ASSETS, 'icon-original.jpg')).convert('RGB')
    side = int(max(picture.size) * ROOM)
    square = Image.new('RGB', (side, side), 'white')
    square.paste(picture, ((side - picture.width) // 2, (side - picture.height) // 2))
    square.resize((SIZE, SIZE), Image.LANCZOS).save(os.path.join(ASSETS, 'icon.png'))
