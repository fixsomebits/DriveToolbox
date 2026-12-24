# SPDX-License-Identifier: GPL-3.0-or-later
# DriveToolbox - drive information and S.M.A.R.T. status
# Copyright (c) 2026 Markus Debus
#
# Icon designs drawn with cairo (pip install cairocffi). Design "B" (SSD with
# heartbeat) is the program icon; A, C and D were the other proposals.
# Run directly to write PNG previews of all designs to the current folder.
import cairocffi as cairo, math, sys
def rr(c,x,y,w,h,r):
    c.new_sub_path(); c.arc(x+w-r,y+r,r,-math.pi/2,0); c.arc(x+w-r,y+h-r,r,0,math.pi/2)
    c.arc(x+r,y+h-r,r,math.pi/2,math.pi); c.arc(x+r,y+r,r,math.pi,1.5*math.pi); c.close_path()
def hexc(h,a=1): h=h.lstrip('#'); return tuple(int(h[i:i+2],16)/255 for i in (0,2,4))+(a,)
def grad_bg(c,S,c1,c2):
    g=cairo.LinearGradient(0,0,0,S); g.add_color_stop_rgba(0,*hexc(c1)); g.add_color_stop_rgba(1,*hexc(c2))
    rr(c,0,0,S,S,S*0.22); c.set_source(g); c.fill()

def icon_a(c,S):  # Health ring around platter
    grad_bg(c,S,'#1E293B','#0F172A')
    cx=cy=S/2; R=S*0.33
    c.set_line_width(S*0.085); c.set_line_cap(cairo.LINE_CAP_ROUND)
    c.set_source_rgba(*hexc('#334155')); c.arc(cx,cy,R,0,2*math.pi); c.stroke()
    c.set_source_rgba(*hexc('#22C55E')); c.arc(cx,cy,R,-math.pi/2,-math.pi/2+2*math.pi*0.78); c.stroke()
    c.set_source_rgba(*hexc('#38BDF8')); c.arc(cx,cy,R*0.52,0,2*math.pi); c.fill()
    c.set_source_rgba(*hexc('#0F172A')); c.arc(cx,cy,R*0.16,0,2*math.pi); c.fill()

def icon_b(c,S):  # SSD with heartbeat
    grad_bg(c,S,'#0EA5E9','#0369A1')
    x,y,w,h=S*0.16,S*0.24,S*0.68,S*0.52
    rr(c,x,y,w,h,S*0.07); c.set_source_rgba(1,1,1,1); c.fill()
    for i in range(5):  # contacts
        c.rectangle(x+w*0.12+i*w*0.16,y+h-S*0.06,w*0.09,S*0.035); c.set_source_rgba(*hexc('#F59E0B')); c.fill()
    c.set_line_width(S*0.055); c.set_line_join(cairo.LINE_JOIN_ROUND); c.set_line_cap(cairo.LINE_CAP_ROUND)
    c.set_source_rgba(*hexc('#16A34A'))
    my=y+h*0.42; pts=[(x+w*0.08,my),(x+w*0.32,my),(x+w*0.42,my-h*0.28),(x+w*0.54,my+h*0.26),(x+w*0.64,my),(x+w*0.92,my)]
    c.move_to(*pts[0]); [c.line_to(*p) for p in pts[1:]]; c.stroke()

def icon_c(c,S):  # HDD platter + wrench
    grad_bg(c,S,'#334155','#1E293B')
    cx,cy=S*0.46,S*0.5; R=S*0.30
    g=cairo.RadialGradient(cx-R*0.3,cy-R*0.3,R*0.1,cx,cy,R); g.add_color_stop_rgba(0,*hexc('#E2E8F0')); g.add_color_stop_rgba(1,*hexc('#94A3B8'))
    c.arc(cx,cy,R,0,2*math.pi); c.set_source(g); c.fill()
    c.set_source_rgba(*hexc('#64748B')); c.arc(cx,cy,R*0.18,0,2*math.pi); c.fill()
    # wrench
    c.save(); c.translate(S*0.64,S*0.62); c.rotate(-math.pi/4)
    c.set_source_rgba(*hexc('#F59E0B'))
    rr(c,-S*0.05,-S*0.02,S*0.10,S*0.34,S*0.05); c.fill()
    c.arc(0,-S*0.04,S*0.11,0,2*math.pi); c.fill()
    c.set_operator(cairo.OPERATOR_CLEAR); c.rectangle(-S*0.04,-S*0.17,S*0.08,S*0.11); c.fill()
    c.restore()

def icon_d(c,S):  # stacked drives + check badge
    grad_bg(c,S,'#1D4ED8','#1E3A8A')
    for i,(yy,col) in enumerate([(0.22,'#93C5FD'),(0.42,'#BFDBFE'),(0.62,'#FFFFFF')]):
        rr(c,S*0.14,S*yy,S*0.58,S*0.16,S*0.04); c.set_source_rgba(*hexc(col)); c.fill()
        c.set_source_rgba(*hexc('#1E3A8A')); c.arc(S*0.62,S*(yy+0.08),S*0.025,0,2*math.pi); c.fill()
    bx,by,br=S*0.74,S*0.74,S*0.19
    c.set_source_rgba(*hexc('#1E3A8A')); c.arc(bx,by,br+S*0.03,0,2*math.pi); c.fill()
    c.set_source_rgba(*hexc('#22C55E')); c.arc(bx,by,br,0,2*math.pi); c.fill()
    c.set_source_rgba(1,1,1,1); c.set_line_width(S*0.05); c.set_line_cap(cairo.LINE_CAP_ROUND); c.set_line_join(cairo.LINE_JOIN_ROUND)
    c.move_to(bx-br*0.45,by+br*0.02); c.line_to(bx-br*0.1,by+br*0.38); c.line_to(bx+br*0.48,by-br*0.35); c.stroke()

ICONS={'A':icon_a,'B':icon_b,'C':icon_c,'D':icon_d}
def render(fn,S):
    surf=cairo.ImageSurface(cairo.FORMAT_ARGB32,S,S); c=cairo.Context(surf); fn(c,S); return surf
if __name__ == '__main__':
    for k,fn in ICONS.items():
        for S in (256,64,48,32,24,16):
            render(fn,S).write_to_png(f'{k}_{S}.png')
