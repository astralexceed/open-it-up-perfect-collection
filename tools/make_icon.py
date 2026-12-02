# The icon of Open It UP Perfect Collection: "PC" in blocks (P white, C yellow) with a thin red border, on
# purple (108, 45, 143) fading down to black; that purple is the launchers' "It UP". Own artwork.
# Run from assets/icons: python3 ../../tools/make_icon.py
import struct, io
from PIL import Image, ImageDraw
PURPLE = (108, 45, 143)
BLACK = (0, 0, 0)
WHITE = (255, 255, 255)
YELLOW = (255, 214, 0)
RED = (220, 20, 30)
BORDER = 14   # in the 1000 x 1000 drawing
# "P" de 280 x 480 (hueco de 100 x 100) y "C" de 250 x 480, con trazo de 100.
P = [(190,260,100,480),(190,260,280,80),(390,260,80,260),(190,440,280,80)]
C = [(560,260,250,100),(560,260,100,480),(560,640,250,100)]
LETTERS = P + C
FILLS = ((P, WHITE), (C, YELLOW))
def hexc(c): return '#%02x%02x%02x' % c
def svg():
    rects = lambda letters, grow, fill: ''.join('<rect x="%d" y="%d" width="%d" height="%d" fill="%s"/>' % (x-grow, y-grow, w+2*grow, h+2*grow, fill)
                                                for x,y,w,h in letters)
    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1000 1000"><defs><linearGradient id="g" x1="0" y1="0" x2="0" y2="1">'
            '<stop offset="0" stop-color="%s"/><stop offset="1" stop-color="%s"/></linearGradient></defs>'
            '<rect width="1000" height="1000" rx="140" fill="url(#g)"/>' % (hexc(PURPLE), hexc(BLACK))
            + rects(LETTERS, BORDER, hexc(RED)) + ''.join(rects(l, 0, hexc(c)) for l, c in FILLS) + '</svg>')
def render(size):
    s = 4; big = size * s; k = big / 1000
    mask = Image.new('L', (big, big), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0,0,big-1,big-1), radius=int(140*k), fill=255)
    grad = Image.new('RGBA', (big, big))
    gd = ImageDraw.Draw(grad)
    for y in range(big):
        t = y / max(1, big - 1)
        gd.line((0, y, big, y), fill=tuple(round(a + (b - a) * t) for a, b in zip(PURPLE, BLACK)) + (255,))
    im = Image.new('RGBA', (big, big), (0,0,0,0)); im.paste(grad, (0,0), mask)
    d = ImageDraw.Draw(im)
    for letters, grow, color in ((LETTERS, BORDER, RED),) + tuple((l, 0, c) for l, c in FILLS):
        for x,y,w,h in letters:
            d.rectangle(((x-grow)*k, (y-grow)*k, (x+w+grow)*k-1, (y+h+grow)*k-1), fill=color)
    return im.resize((size,size), Image.LANCZOS)
def png(size):
    b = io.BytesIO(); render(size).save(b, 'PNG'); return b.getvalue()
open('icon.svg','w').write(svg())
render(1024).save('icon.png')
# .ico con PNG dentro, 6 tamanos
sizes = [16,32,48,64,128,256]; data = [png(z) for z in sizes]
out = struct.pack('<HHH',0,1,len(sizes)); off = 6 + 16*len(sizes)
for z,b in zip(sizes,data):
    out += struct.pack('<BBBBHHII', z%256, z%256, 0, 0, 1, 32, len(b), off); off += len(b)
open('icon.ico','wb').write(out + b''.join(data))
# .icns con PNG dentro
ents = [(b'icp4',16),(b'icp5',32),(b'icp6',64),(b'ic07',128),(b'ic08',256),(b'ic09',512),(b'ic10',1024),
        (b'ic11',32),(b'ic12',64),(b'ic13',256),(b'ic14',512)]
body = b''.join(t + struct.pack('>I', 8+len(p)) + p for t,p in ((t,png(z)) for t,z in ents))
open('icon.icns','wb').write(b'icns' + struct.pack('>I', 8+len(body)) + body)
print(svg())
