"""Renders the rack's materials and controls: every pixel is computed here, nothing is traced or sampled.
   python3 tools/art/render.py   -> App/Shared.xcassets, art-preview.png"""
import json, os, sys, numpy as np, cv2
OUT = 'Art/Rack.xcassets'; os.makedirs(OUT, exist_ok=True); json.dump({"info": {"author": "xcode", "version": 1}}, open(f'{OUT}/Contents.json', 'w'))
R = np.random.default_rng(7)
def save(name, img, ext='png', scale='3x'):
    d = f'{OUT}/{name}.imageset'; os.makedirs(d, exist_ok=True); f = f'{name}.{ext}'
    a = np.clip(img * 255 + 0.5, 0, 255).astype(np.uint8); a = a[..., [2, 1, 0, 3]] if a.shape[2] == 4 else a[..., ::-1]
    cv2.imwrite(f'{d}/{f}', a, [cv2.IMWRITE_JPEG_QUALITY, 88] if ext == 'jpg' else [cv2.IMWRITE_PNG_COMPRESSION, 9])
    json.dump({"images": [{"filename": f, "idiom": "universal", "scale": scale}], "info": {"author": "xcode", "version": 1}}, open(f'{d}/Contents.json', 'w'))
def wrapblur(n, sx, sy):
    H, W = n.shape; fy = np.fft.fftfreq(H)[:, None]; fx = np.fft.rfftfreq(W)[None]; g = np.exp(-2 * np.pi**2 * ((fx * sx)**2 + (fy * sy)**2)); r = np.fft.irfft2(np.fft.rfft2(n) * g, s=n.shape); return r / r.std()
def metal(name, rgb, brush=0.05, cloud=0.05, scratch=26, vertical=False, speck=0.0, sheen=0.0):
    H, W = 768, 1536; b = wrapblur(R.standard_normal((H, W)), 0.6 if vertical else 130, 130 if vertical else 0.5); fine = wrapblur(R.standard_normal((H, W)), 0.5 if vertical else 24, 24 if vertical else 0.4); c = wrapblur(R.standard_normal((H, W)), 190, 120)
    v = 1 + brush * b + 0.5 * brush * fine + cloud * c
    s = np.zeros((H, W), np.float32)
    for _ in range(scratch):
        x, y = R.integers(80, W - 200), R.integers(20, H - 20); L = R.integers(20, 170); a = R.normal(0, 0.18) + (np.pi / 2 if vertical else 0); cv2.line(s, (int(x), int(y)), (int(np.clip(x + L * np.cos(a), 0, W - 1)), int(np.clip(y + L * np.sin(a), 0, H - 1))), float(R.uniform(0.04, 0.16)), 1, cv2.LINE_AA)
    v = v + s - 0.6 * np.roll(s, 1, 0); 
    if speck: v = v - speck * (wrapblur(R.standard_normal((H, W)), 1.2, 1.2) > 2.6)
    col = np.array(rgb)[None, None] * v[..., None] + 0.03 * np.maximum(b, 0)[..., None] * 0.6
    if sheen:   # bead-blasted, then lightly brushed: fine even grain and soft reflections, no long streaks that would read as timber
        x = np.arange(W) / W * 2 * np.pi; band = np.sin(x + .6) * np.cos(2 * x + 1.1); grain = .55 * wrapblur(R.standard_normal((H, W)), .55, .55) + .45 * wrapblur(R.standard_normal((H, W)), 5, .45)
        col = np.array(rgb)[None, None] * (1 + brush * grain + s - .6 * np.roll(s, 1, 0))[..., None] + (sheen * band[None] * np.ones((H, 1)))[..., None] * np.array([1.0, .92, .70])
    save(name, np.clip(col, 0, 1), 'jpg', '2x'); return np.clip(col, 0, 1)
def grid(S): y, x = np.mgrid[0:S, 0:S].astype(np.float32); c = (S - 1) / 2; return (x - c) / (S / 2), (y - c) / (S / 2)
def sm(e0, e1, x): t = np.clip((x - e0) / (e1 - e0), 0, 1); return t * t * (3 - 2 * t)
def over(dst, rgb, a): a = np.clip(a, 0, 1); A = a + dst[..., 3] * (1 - a); out = np.zeros_like(dst); out[..., :3] = (rgb * a[..., None] + dst[..., :3] * (dst[..., 3] * (1 - a))[..., None]) / np.maximum(A, 1e-6)[..., None]; out[..., 3] = A; return out
def knob(name, S=330, skirt=(.10, .105, .115), cap=(.17, .175, .185), flutes=36, depth=.5, capr=.60, spun=.16, rim=(.55, .57, .6), rimw=.02, dish=.0, tint=None):
    Q = 2; x, y = grid(S * Q); r = np.hypot(x, y); t = np.arctan2(y, x); px = 2 / (S * Q); im = np.zeros((S * Q, S * Q, 4), np.float32); body = .80
    sh = cv2.GaussianBlur((np.hypot(x, y - .10) < body).astype(np.float32), (0, 0), S * Q * .035); im = over(im, np.zeros(3), sh * .75)
    sh = (np.hypot(x, y - .02) < body + .035).astype(np.float32); im = over(im, np.zeros(3), cv2.GaussianBlur(sh, (0, 0), 3) * .85)
    fl = np.cos(t * flutes); edge = body - (.022 * (fl > 0.25) * depth if flutes else 0); m = sm(px, -px, r - edge)
    up = -y / np.maximum(r, 1e-3); lit = .5 + .5 * up; side = np.clip((r - capr) / (body - capr), 0, 1)
    shade = .55 + 1.15 * lit * (.35 + .65 * side) + (depth * .5 * np.cos(t * flutes) * up * side if flutes else 0)
    c = np.array(skirt)[None, None] * shade[..., None] + (.16 * np.exp(-((r - body + .025) / .012)**2) * np.clip(up, 0, 1)**1.5)[..., None]; im = over(im, c, m)
    groove = np.exp(-((r - capr - .012) / .014)**2); im = over(im, np.zeros(3), groove * .8)
    a = np.exp(-((r - capr + rimw * .3) / rimw)**2); im = over(im, np.array(rim)[None, None] * (.35 + .9 * lit)[..., None], a * sm(px * 2, -px * 2, r - capr - .012))
    spin = spun * (np.abs(np.cos(t - 1.15))**9 + .8 * np.abs(np.cos(t - 1.95))**9 + .35 * np.abs(np.cos(t + .1))**14); rings = 1 + .035 * np.sin(r * 420) + .03 * np.interp(r, np.linspace(0, 1.5, 700), R.standard_normal(700))
    d = 1 + dish * (y / capr); base = np.array(cap)[None, None] * (rings * (1.02 - .28 * y) * d)[..., None] + (spin * sm(0, .12, r))[..., None] * (np.array(tint)[None, None] if tint else 1); im = over(im, base, sm(px * 1.5, -px * 1.5, r - capr + rimw * .9))
    im = np.clip(im, 0, 1); pm = im.copy(); pm[..., :3] *= pm[..., 3:]; pm = cv2.resize(pm, (S, S), interpolation=cv2.INTER_AREA); pm[..., :3] /= np.maximum(pm[..., 3:], 1e-4); save(name, pm); return pm
def screw(name, ang, S=66):
    Q = 4; x, y = grid(S * Q); r = np.hypot(x, y); im = np.zeros((S * Q, S * Q, 4), np.float32); im = over(im, np.zeros(3), sm(1.0, .8, np.hypot(x, y - .06)) * .8); up = -y / np.maximum(r, 1e-3); t = np.arctan2(y, x)
    c = np.array([.62, .61, .58])[None, None] * (.55 + .55 * (.5 + .5 * up) * sm(.3, .78, r) + .25 * np.abs(np.cos(t - 1.2))**6 + .18 * (1 - r))[..., None]; im = over(im, c, sm(.80, .77, r)); im = over(im, np.zeros(3), np.exp(-((r - .80) / .03)**2) * .8)
    u, v = x * np.cos(ang) + y * np.sin(ang), -x * np.sin(ang) + y * np.cos(ang); sl = np.minimum(np.maximum(np.abs(u) - .50, np.abs(v) - .085), np.maximum(np.abs(v) - .50, np.abs(u) - .085)); im = over(im, np.ones(3) * .9, sm(.02, -.02, np.minimum(np.maximum(np.abs(x * np.cos(ang) + (y - .035) * np.sin(ang)) - .5, np.abs(-x * np.sin(ang) + (y - .035) * np.cos(ang)) - .085), np.maximum(np.abs(-x * np.sin(ang) + (y - .035) * np.cos(ang)) - .5, np.abs(x * np.cos(ang) + (y - .035) * np.sin(ang)) - .085))) * .45); im = over(im, np.array([.05, .05, .05]), sm(.02, -.02, sl) * .95)
    pm = im.copy(); pm[..., :3] *= pm[..., 3:]; pm = cv2.resize(pm, (S, S), interpolation=cv2.INTER_AREA); pm[..., :3] /= np.maximum(pm[..., 3:], 1e-4); save(name, pm); return pm
def cap(name, w, h, rgb, line, vertical=True):
    """Fader cap seen from above; the grip runs across the direction of travel."""
    Q = 3; W, H = w * Q, h * Q; pad = 12 * Q; y, x = np.mgrid[0:H + 2 * pad, 0:W + 2 * pad].astype(np.float32); u, v = (x - pad) / W * 2 - 1, (y - pad) / H * 2 - 1; q = np.maximum(np.abs(u) * W / 2 - W / 2 + 10 * Q / 2, 0), np.maximum(np.abs(v) * H / 2 - H / 2 + 10 * Q / 2, 0); sd = np.hypot(*q) - 10 * Q / 2
    im = np.zeros((*x.shape, 4), np.float32); m = (sd < 0).astype(np.float32); im = over(im, np.zeros(3), cv2.GaussianBlur(np.roll(m, 5 * Q, 0), (0, 0), 4 * Q) * .8); a = v if vertical else u
    prof = np.where(a < -.62, 1.15 + .5 * (-a - .62), np.where(a < -.1, .95 - .35 * (a + .62), np.where(a < .1, .80, np.where(a < .62, .72 - .1 * a, .42)))); rib = .06 * np.cos(a * 34) * (np.abs(a) < .6) * (np.abs(a) > .13); c = np.array(rgb)[None, None] * (prof + rib + .02 * R.standard_normal(x.shape) + (0 if vertical else -.18 * v))[..., None]; im = over(im, c, sm(Q * .5, -Q * .5, sd)); im = over(im, np.array(line), (np.abs(a) < .055) * (np.abs(u if vertical else v) < .9) * .95); im = over(im, np.ones(3), np.exp(-((sd + 1.6 * Q) / (0.8 * Q))**2) * np.clip(-v - .4, 0, 1) * .6)
    im = np.clip(im, 0, 1); pm = im.copy(); pm[..., :3] *= pm[..., 3:]; pm = cv2.resize(pm, (w + 24, h + 24), interpolation=cv2.INTER_AREA); pm[..., :3] /= np.maximum(pm[..., 3:], 1e-4); save(name, pm); return pm
M = {'MetalBlue': metal('MetalBlue', (.115, .275, .430)), 'MetalGreen': metal('MetalGreen', (.135, .285, .180), .045), 'MetalTeal': metal('MetalTeal', (.060, .270, .290), .045, vertical=True), 'MetalPurple': metal('MetalPurple', (.270, .185, .420), .04), 'MetalBronze': metal('MetalBronze', (.500, .375, .125), .055, scratch=14, sheen=.045), 'MetalSlate': metal('MetalSlate', (.150, .245, .240), .035), 'MetalGraphite': metal('MetalGraphite', (.125, .130, .140), .05, cloud=.03)}
K = {'KnobStudio': knob('KnobStudio'), 'KnobSilver': knob('KnobSilver', skirt=(.09, .10, .10), cap=(.52, .54, .54), flutes=0, capr=.63, spun=.34, rim=(.8, .82, .82)), 'KnobTeal': knob('KnobTeal', skirt=(.07, .13, .14), cap=(.10, .23, .25), flutes=12, depth=1.5, capr=.52, spun=.15, rim=(.35, .85, .85), tint=(.6, 1, 1)), 'KnobViolet': knob('KnobViolet', skirt=(.12, .10, .17), cap=(.19, .15, .28), flutes=60, depth=.35, capr=.66, spun=.20, rim=(.72, .6, .95), tint=(.85, .75, 1)), 'KnobBrass': knob('KnobBrass', skirt=(.10, .085, .07), cap=(.40, .29, .12), flutes=24, depth=1, capr=.55, spun=.33, rim=(.95, .78, .42), tint=(1, .85, .5))}
SC = [screw(f'Screw{i}', a) for i, a in enumerate((.3, 1.05, .72))]; CV = cap('FaderCap', 84, 57, (.74, .74, .72), (.08, .08, .08)); CB = cap('FaderCapBlack', 84, 57, (.22, .23, .25), (.9, .9, .9)); CH = cap('SlideCap', 45, 54, (.70, .71, .70), (.08, .08, .08), False)
if __name__ == '__main__':
    P = np.zeros((1010, 1500, 3), np.float32)
    def put(im, x, y): h, w = im.shape[:2]; a = im[..., 3:]; P[y:y + h, x:x + w] = P[y:y + h, x:x + w] * (1 - a) + im[..., :3] * a
    for i, (n, m) in enumerate(M.items()): P[i * 144:i * 144 + 140, :] = m[:140, :1500]
    for i, k in enumerate(K.values()):
        for j in range(2): put(cv2.resize(k, (270, 270), interpolation=cv2.INTER_AREA) if j else k, 10 + i * 290 + j * 20, [20, 420][j])
    for i, s in enumerate(SC): put(s, 40 + i * 90, 760)
    put(CV, 400, 750); put(CB, 540, 750); put(CH, 690, 750); cv2.imwrite('/tmp/art.png', (np.clip(P, 0, 1) * 255).astype(np.uint8)[..., ::-1])
