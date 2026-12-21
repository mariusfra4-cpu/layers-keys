import sys, subprocess, math, bisect
from PIL import Image, ImageDraw, ImageFont, ImageFilter
L = sys.argv[1]
V = '/tmp/claude-0/s/902265663120/scratchpad/video'
A = V + '/art'
D = f'{V}/{L}/x'
OUT = f'{V}/African-Loops-Pro-{L.upper()}-film.mp4'
FPS = 30
W, H = 1920, 1080

bg = Image.open(A + '/4k_bg.png').convert('RGB')
lap = Image.open(A + '/4k_laptop_only.png').convert('RGBA')
tpres = Image.open(A + '/4k_t_present.png').convert('RGBA')
ttitle = Image.open(A + f'/4k_t_title_{L}.png').convert('RGBA')
outro = Image.open(A + f'/4k_outro_{L}.png').convert('RGB').resize((W, H), Image.LANCZOS)
font = ImageFont.truetype(A + '/Jost-Medium.ttf', 46)

# film frames
ft, ff = [], []
t = 0.0
lines = open(D + '/frames.txt').read().split('\n')
cur = None
for l in lines:
    if l.startswith('file'):
        cur = l.split("'")[1]
    elif l.startswith('duration') and cur:
        ft.append(t); ff.append(cur); t += float(l.split()[1])
filmDur = t
caps = [l.split('\t') for l in open(D + '/captions.txt', encoding='utf-8').read().strip().split('\n')]
capT = [float(c[0]) for c in caps]

# timeline
T_PRES0, T_PRES1 = 0.0, 3.6
T_TIT0, T_TIT1 = 3.4, 7.6
T_DROP0, T_DROP1 = 7.4, 9.6
T_FILM = 11.0
T_END = T_FILM + filmDur
T_OUT = T_END - 0.3
TOTAL = T_END + 3.5

# scene coords (4K). screen rect
SX, SY, SW, SH = 680, 140, 2480, 1530
def app(x, y):  # app coords (1200x740) -> 4K scene
    return SX + x * SW / 1200, SY + y * SH / 740
LAPC = (1920, 2160 * 0.5)

def ease(u): u = min(1, max(0, u)); return u * u * (3 - 2 * u)

# camera keyframes: (time, cx, cy, zoom) in 4K scene, zoom 1 = full scene
cs = capT + [filmDur]
def seg(i, a, b): return T_FILM + cs[i] + a * (cs[i + 1] - cs[i]) if b is None else None
K = []
def k(t, c, z): K.append((t, c[0], c[1], z))
scr = app(600, 370)
k(0, LAPC, 1.0)
k(T_DROP1, LAPC, 1.0)
k(T_FILM, scr, 1.42)
def at(i, f): return T_FILM + cs[i] + f * (cs[i + 1] - cs[i])
k(at(0, 0.85), app(600, 360), 1.55)                       # vue d'ensemble
k(at(1, 0.15), app(300, 210), 2.15)                       # styles (gauche)
k(at(1, 0.95), app(470, 210), 2.15)                       # glisse vers la liste
k(at(2, 0.15), app(760, 200), 2.0)                        # tempo + niveaux
k(at(2, 0.95), app(930, 220), 2.0)
k(at(3, 0.2), app(720, 150), 2.3)                         # tempo
k(at(3, 0.95), app(760, 170), 2.3)
k(at(4, 0.15), app(260, 560), 2.0)                        # mixer gauche
k(at(4, 0.95), app(640, 560), 2.0)                        # -> droite
k(at(5, 0.15), app(430, 540), 1.75)                       # effets
k(at(5, 0.95), app(560, 540), 1.85)
k(at(6, 0.12), app(600, 370), 1.45)                       # set live
k(at(6, 0.95), app(560, 330), 1.75)
k(at(7, 0.3), app(600, 370), 1.42)
k(T_END - 0.6, LAPC, 1.0)
k(TOTAL, LAPC, 1.0)

def cam(t):
    for i in range(len(K) - 1):
        if K[i][0] <= t <= K[i + 1][0]:
            a, b = K[i], K[i + 1]
            u = ease((t - a[0]) / max(1e-6, b[0] - a[0]))
            # interpolate zoom in log space, centre linearly
            z = math.exp(math.log(a[3]) + (math.log(b[3]) - math.log(a[3])) * u)
            return a[1] + (b[1] - a[1]) * u, a[2] + (b[2] - a[2]) * u, z
    return K[-1][1], K[-1][2], K[-1][3]

cache = {}
def screen(idx):
    if idx not in cache:
        if len(cache) > 6: cache.pop(next(iter(cache)))
        cache[idx] = Image.open(ff[idx]).convert('RGB').resize((SW, SH), Image.LANCZOS)
    return cache[idx]
first_screen = Image.open(ff[0]).convert('RGB').resize((SW, SH), Image.LANCZOS)

def scale_layer(layer, s, alpha):
    w, h = int(W * s), int(H * s)
    im = layer.resize((w, h), Image.LANCZOS)
    if alpha < 1:
        a = im.getchannel('A').point(lambda v: int(v * alpha)); im.putalpha(a)
    out = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    out.paste(im, ((W - w) // 2, (H - h) // 2), im)
    return out

bg1080 = bg.resize((W, H), Image.LANCZOS)
ff_proc = subprocess.Popen(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{W}x{H}', '-r', str(FPS), '-i', '-',
                            '-c:v', 'libx264', '-preset', 'medium', '-crf', '18', '-pix_fmt', 'yuv420p', '-movflags', '+faststart', OUT], stdin=subprocess.PIPE)
N = int(TOTAL * FPS)
for n in range(N):
    t = n / FPS
    if t < T_DROP0:
        frame = bg1080.copy().convert('RGBA')
        if t < T_PRES1:
            u = (t - T_PRES0) / (T_PRES1 - T_PRES0)
            al = min(1, u / 0.25) * min(1, (1 - u) / 0.22)
            frame = Image.alpha_composite(frame, scale_layer(tpres, 0.55 + 0.5 * ease(u) * 0.9, max(0, al)))
        if T_TIT0 <= t:
            u = (t - T_TIT0) / (T_TIT1 - T_TIT0)
            al = min(1, u / 0.2) * min(1, max(0, (1 - u)) / 0.15)
            frame = Image.alpha_composite(frame, scale_layer(ttitle, 1.25 - 0.25 * ease(min(1, u * 1.3)), max(0, min(1, al))))
        if t < 0.6:  # fondu depuis le noir
            frame = Image.blend(Image.new('RGBA', (W, H), (0, 0, 0, 255)), frame, t / 0.6)
        ff_proc.stdin.write(frame.convert('RGB').tobytes()); continue

    # scène : ordinateur qui descend, puis film
    scene = bg.copy()
    dy = 0
    if t < T_DROP1:
        u = (t - T_DROP0) / (T_DROP1 - T_DROP0)
        e = 1 - (1 - min(1, u)) ** 3
        dy = int(-2300 * (1 - e))
    if t >= T_FILM:
        idx = max(0, bisect.bisect_right(ft, t - T_FILM) - 1)
        scr_img = screen(idx)
    else:
        scr_img = first_screen
    scene.paste(lap, (0, dy), lap)
    scene.paste(scr_img, (SX, SY + dy))
    cx, cy, z = cam(t)
    cw, ch = 3840 / z, 2160 / z
    x0 = min(max(0, cx - cw / 2), 3840 - cw); y0 = min(max(0, cy - ch / 2), 2160 - ch)
    frame = scene.resize((W, H), Image.LANCZOS, box=(x0, y0, x0 + cw, y0 + ch))
    if T_DROP0 <= t < T_DROP0 + 0.5:  # fondu du titre vers la scène
        pass
    # légendes
    if T_FILM <= t < T_END - 0.8:
        ftime = t - T_FILM
        i = max(0, bisect.bisect_right(capT, ftime) - 1)
        a = capT[i] + 0.3; b = (capT[i + 1] if i + 1 < len(capT) else filmDur - 0.8) - 0.2
        if a <= ftime <= b:
            al = min(1, (ftime - a) / 0.4, (b - ftime) / 0.4)
            ov = Image.new('RGBA', (W, H), (0, 0, 0, 0))
            d = ImageDraw.Draw(ov)
            for yy in range(150):
                d.line([(0, H - 150 + yy), (W, H - 150 + yy)], fill=(8, 6, 4, int(170 * yy / 150 * al)))
            txt = caps[i][1]
            tw = d.textlength(txt, font=font)
            d.text(((W - tw) / 2, H - 98), txt, font=font, fill=(243, 231, 209, int(255 * al)))
            frame = Image.alpha_composite(frame.convert('RGBA'), ov).convert('RGB')
    if t >= T_OUT:
        frame = Image.blend(frame, outro, min(1, (t - T_OUT) / 0.8))
    if t > TOTAL - 0.6:
        frame = Image.blend(frame, Image.new('RGB', (W, H)), (t - (TOTAL - 0.6)) / 0.6)
    ff_proc.stdin.write(frame.tobytes())
ff_proc.stdin.close(); ff_proc.wait()
print(OUT, round(TOTAL, 1), 's')
