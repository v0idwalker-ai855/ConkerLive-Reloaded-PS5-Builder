#!/usr/bin/env python3
"""Draws the title's icon, its background and the builder's icon: a horse chestnut (a conker) on an autumn hill. Original art, nothing of the game's."""
import io, math, random, struct, sys
import cairocffi as c

def nut(g, x, y, r):
    def ball(cx, cy, q, stops, fx=-.35, fy=-.4):
        p = c.RadialGradient(cx + fx * q, cy + fy * q, q * .05, cx, cy, q)
        for at, col in stops: p.add_color_stop_rgba(at, *col)
        g.arc(cx, cy, q, 0, 2 * math.pi); g.set_source(p); g.fill()
    ball(x, y, r, [(0, (.82, .42, .18, 1)), (.45, (.50, .20, .07, 1)), (1, (.20, .06, .02, 1))])
    g.save(); g.arc(x, y, r, 0, 2 * math.pi); g.clip()
    g.set_line_width(r * .025)
    for i in range(1, 9):
        g.arc(x - r * .25, y + r * 1.0, r * (.5 + i * .19), 3.5, 6.0); g.set_source_rgba(.12, .03, .01, .16); g.stroke()
    g.save(); g.translate(x + r * .22, y + r * .72); g.rotate(-.25); g.scale(1, .62); ball(0, 0, r * .58, [(0, (.98, .92, .78, 1)), (.8, (.85, .70, .48, 1)), (1, (.55, .34, .16, 1))]); g.restore()
    g.restore()
    ball(x - r * .38, y - r * .46, r * .26, [(0, (1, 1, 1, .85)), (1, (1, .9, .8, 0))], 0, 0)

def draw(w, h, icon):
    s = c.ImageSurface(c.FORMAT_ARGB32, w, h); g = c.Context(s); u = h / 1000
    p = c.LinearGradient(0, 0, 0, h)
    for at, col in ((0, (.16, .09, .16)), (.45, (.62, .25, .12)), (.72, (1, .62, .22)), (1, (.35, .14, .05))): p.add_color_stop_rgb(at, *col)
    g.set_source(p); g.paint()
    rnd = random.Random(4)
    for k, (base, col) in enumerate(((.70, (.42, .17, .08)), (.78, (.26, .10, .05)), (.88, (.12, .05, .03)))):
        g.move_to(0, h)
        for i in range(61): g.line_to(w * i / 60, h * (base + .035 * math.sin(i * .21 + k * 2) + .02 * math.sin(i * .5 + k)))
        g.line_to(w, h); g.set_source_rgb(*col); g.fill()
    for _ in range(60 if icon else 150):  # leaves in the wind
        x, y, q, a = rnd.uniform(0, w), rnd.uniform(0, h), rnd.uniform(7, 19) * u, rnd.uniform(0, 6.28)
        g.save(); g.translate(x, y); g.rotate(a); g.move_to(-q, 0); g.curve_to(-q * .3, -q * .7, q * .5, -q * .6, q, 0); g.curve_to(q * .5, q * .6, -q * .3, q * .7, -q, 0)
        g.set_source_rgba(*rnd.choice(((.95, .55, .15), (.85, .30, .10), (.98, .75, .25))), rnd.uniform(.35, .85)); g.fill(); g.restore()
    nut(g, w * (.5 if icon else .72), h * (.40 if icon else .52), (255 if icon else 300) * u)
    g.select_font_face('Poppins', c.FONT_SLANT_NORMAL, c.FONT_WEIGHT_BOLD)
    for text, size, y in (('CONKER', 170, .84), ('LIVE & RELOADED', 74, .935)) if icon else (('CONKER', 170, .50), ('LIVE & RELOADED', 74, .60)):
        g.set_font_size(size * u); e = g.text_extents(text); x = (w - e[2]) / 2 - e[0] if icon else w * .07
        g.move_to(x + 5 * u, h * y + 5 * u); g.set_source_rgba(0, 0, 0, .65); g.show_text(text); g.move_to(x, h * y); g.set_source_rgb(1, .90, .70); g.show_text(text)
    return s

out = sys.argv[1]
draw(512, 512, True).write_to_png(out + '/ps5/sce_sys/icon0.png')
draw(1920, 1080, False).write_to_png(out + '/builder/background.png')
pngs = []
for size in (256, 48, 32, 16):
    s = c.ImageSurface(c.FORMAT_ARGB32, size, size); nut(c.Context(s), size / 2, size / 2, size * .48); b = io.BytesIO(); s.write_to_png(b); pngs.append((size, b.getvalue()))
at, head, body = 6 + 16 * len(pngs), struct.pack('<HHH', 0, 1, len(pngs)), b''
for size, data in pngs: head += struct.pack('<BBBBHHII', size % 256, size % 256, 0, 0, 1, 32, len(data), at + len(body)); body += data
open(out + '/builder/icon.ico', 'wb').write(head + body)
