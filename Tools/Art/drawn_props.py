"""전장 건물·소품을 손그림 붓으로 그린다 (사용자 승인 시안 2026-12-31 의 성·병영·사과나무와 같은 그림체).

  python drawn_props.py preview        # Saved/PixelTest/Props.png 에 모두 늘어놓아 본다
  python drawn_props.py                # Decor_*.png (+.dds) 를 다시 만든다. 건물은 generate_art.py Buildings.png Big_*.png 가 불러 쓴다

좌표는 발밑 가운데가 (0,0), 위가 음수. 모두 정면에서 본 모습 (성·병영과 같은 눈높이).
시안이 있는 것 (사과나무·바위·수레·우물·병영·병기고·대장간·망대) 은 AI/Approved 그림을 그대로 쓴다.
"""
import math
import os
import sys

import cv2
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
APPROVED = os.path.join(HERE, "AI", "Approved")
OUT_DIR = os.path.join(ROOT, "Content", "YJJWave", "Art")
S, W, H = 3, 900, 900
INK, WHITE, GR = (20, 18, 20), (255, 255, 255), (206, 208, 214)
CREAM, CREAMD, SLATE, SLATED = (236, 229, 210), (200, 191, 170), (88, 88, 91), (60, 60, 64)
WOOD, WOODD, DARK, RED, REDD = (128, 86, 56), (92, 60, 40), (38, 33, 32), (206, 44, 36), (150, 26, 26)
GREEN, GREEND, GREENL = (86, 132, 60), (54, 94, 48), (124, 166, 82)
ROCK, ROCKD, ROCKL = (158, 157, 150), (112, 112, 110), (192, 191, 182)
STRAW, STRAWD, GOLD, FIRE, FIREL = (222, 182, 98), (178, 134, 62), (244, 200, 64), (240, 110, 30), (255, 214, 90)
BONE, BONED = (240, 234, 216), (202, 192, 168)


def cat(P,n=18):
    P=np.array(P,float); m=len(P); out=[]
    for i in range(m-1):
        a,b,c,d=P[max(i-1,0)],P[i],P[i+1],P[min(i+2,m-1)]; t=np.linspace(0,1,n,endpoint=False)[:,None]
        out.append(.5*(2*b+(c-a)*t+(2*a-5*b+4*c-d)*t*t+(3*b-a-3*c+d)*t**3))
    return np.r_[np.concatenate(out),P[-1:]]
def path(P,closed=True):
    K=[i for i,p in enumerate(P) if len(p)>2 and p[2]]; X=[p[:2] for p in P]
    if closed:
        if not K:
            n=len(X); q=cat([X[i%n] for i in range(-2,n+3)]); return q[36:36+18*n]
        P=P[K[0]:]+P[:K[0]]+[P[K[0]]]; X=[p[:2] for p in P]; K=[i for i,p in enumerate(P) if len(p)>2 and p[2]]
    else: K=sorted(set([0]+K+[len(P)-1]))
    return np.concatenate([cat(X[a:b+1]) for a,b in zip(K,K[1:])])
def ell(x,y,rx,ry=None,a=0,n=60,t0=0,t1=2*math.pi):
    t=np.linspace(t0,t1,n,endpoint=t1-t0<6.28); c,s=math.cos(a),math.sin(a); u,v=rx*np.cos(t),(ry or rx)*np.sin(t)
    return np.c_[x+u*c-v*s,y+u*s+v*c]
def lock(C,w,tip=0,root=.5,bulge=.35,e=1.5):
    """머리카락·불꽃·찢어진 천 한 가닥: 가운데 줄 C 를 따라 w 만큼 부풀었다가 끝에서 뾰족"""
    q=cat(C,24); t=np.linspace(0,1,len(q)); d=np.gradient(q,axis=0); d/=np.maximum(np.hypot(*d.T),1e-6)[:,None]; nn=np.c_[-d[:,1],d[:,0]]
    k=np.where(t<bulge,root+(1-root)*np.sin(t/bulge*math.pi/2),tip+(1-tip)*(1-np.clip((t-bulge)/(1-bulge),0,1)**e)); r=(w/2*k)[:,None]
    return np.r_[q+nn*r,(q-nn*r)[::-1]]
class Ink:
    def __init__(s,seed=1,w=9): s.c=np.zeros((H*S,W*S,4),np.uint8); s.w=w; s.M=np.array([[1, 0, 450], [0, 1, 850], [0, 0, 1.]]); s.r=np.random.RandomState(seed)
    def tf(s,p): p=np.asarray(p,float); return np.c_[p,np.ones(len(p))]@s.M.T[:,:2]
    def at(s,x,y,deg=0,k=1,kx=1):
        o=s.M; a=math.radians(deg); c,q=math.cos(a),math.sin(a); s.M=o@np.array([[c*k*kx,-q*k,x],[q*k*kx,c*k,y],[0,0,1.]]); return o
    def poly(s,p,col): cv2.fillPoly(s.c,[np.round(s.tf(p)*S).astype(np.int32)],col+(255,))
    def edge(s,p,w,col=INK,closed=True,light=True):
        q=s.tf(p); q=np.r_[q,q[:1]] if closed else q; d=np.gradient(q,axis=0); L=np.maximum(np.hypot(*d.T),1e-6); d/=L[:,None]
        # 아래·오른쪽은 굵게, 위·왼쪽은 가늘게
        k=np.ones(len(q))
        if light:
            area=np.sum(q[:-1,0]*q[1:,1]-q[1:,0]*q[:-1,1]); sg=1 if area>0 else -1; n=np.c_[d[:,1],-d[:,0]]*sg; k=1+.28*(n@np.array([.35,.94]))
        for i in range(len(q)-1):
            m=max(1,int(np.hypot(*(q[i+1]-q[i]))*S/4))
            for t in np.linspace(0,1,m,endpoint=False):
                c=(q[i]+(q[i+1]-q[i])*t)*S; cv2.circle(s.c,(int(c[0]),int(c[1])),max(1,int(w*k[i]/2*S)),col+(255,),-1)
    def shape(s,P,fill=WHITE,w=None,shade=None,sc=GR,hl=None,hc=WHITE,raw=False):
        """shade/hl: 안에만 칠해지는 그림자·빛 덩어리들"""
        p=np.asarray(P,float) if raw or isinstance(P,np.ndarray) else path(P); s.poly(p,fill)
        for L,c in ((shade,sc),(hl,hc)):
            for h in L or []:
                h=h if isinstance(h,np.ndarray) else path(h); a=np.zeros(s.c.shape[:2],np.uint8); b=a.copy()
                cv2.fillPoly(a,[np.round(s.tf(p)*S).astype(np.int32)],255); cv2.fillPoly(b,[np.round(s.tf(h)*S).astype(np.int32)],255); s.c[(a&b)>0]=c+(255,)
        if w!=0: s.edge(p,w or s.w)
        return p
    def group(s,L,fill,w=None):
        """겹친 가닥들을 한 덩어리로: 테두리는 바깥에만"""
        for p in L: s.edge(p,(w or s.w)*2)
        for p in L: s.poly(p,fill)
    def line(s,P,w=None,col=INK,a=.35,b=.35):
        """양끝이 가늘어지는 붓질"""
        q=s.tf(path(P,False) if not isinstance(P,np.ndarray) else P); n=len(q); t=np.linspace(0,1,n); k=np.minimum(1,np.minimum(a+(1-a)*t/.25,b+(1-b)*(1-t)/.25))
        for i in range(n-1):
            m=max(1,int(np.hypot(*(q[i+1]-q[i]))*S/3))
            for u in np.linspace(0,1,m,endpoint=False): c=(q[i]+(q[i+1]-q[i])*u)*S; cv2.circle(s.c,(int(c[0]),int(c[1])),max(1,int((w or s.w)*k[i]/2*S)),col+(255,),-1)
    def dot(s,x,y,r,ry=None,col=INK,a=0): s.poly(ell(x,y,r,ry,a),col)
    def hole(s,x,y,r): cv2.fillPoly(s.c,[np.round(s.tf(ell(x,y,r))*S).astype(np.int32)],(0,0,0,0))
    def out(s,k=2):
        a=s.c.astype(np.float32); al=a[...,3:]/255; z=(W*k,H*k); pm=cv2.resize(a[...,:3]*al,z,interpolation=cv2.INTER_AREA); A=cv2.resize(al,z,interpolation=cv2.INTER_AREA)
        im=Image.fromarray(np.dstack([np.clip(pm/np.maximum(A[...,None],1e-4),0,255),A*255]).astype(np.uint8)); return im.crop(im.getbbox())


# ------------------------------------------------------------------------------------------------
# 재료: 돌벽, 들보, 기와, 잎 덩어리, 바위, 풀, 뼈, 불

def rect(x0, y0, x1, y1):
    return np.array([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], float)


def brick(s, x0, y0, x1, y1, fill, w=4.5):
    c, j = min(x1 - x0, y1 - y0) * .2, lambda: s.r.uniform(-1.6, 1.6)
    p = np.array([(x0 + c + j(), y0 + j()), (x1 - c + j(), y0 + j()), (x1 + j(), y0 + c), (x1 + j(), y1 - c), (x1 - c, y1 + j()), (x0 + c, y1 + j()), (x0 + j(), y1 - c), (x0 + j(), y0 + c)])
    dark = tuple(int(v * .84) for v in fill)
    s.shape(p, fill, w, [rect(x0 - 9, y1 - (y1 - y0) * .22, x1 + 9, y1 + 9), rect(x1 - (x1 - x0) * .07, y0 - 9, x1 + 9, y1 + 9)], dark)


def wall(s, x0, x1, y0, y1, rows, size=78, slate=.15, line=8):
    """돌벽: 미색 돌에 먹회색 돌이 드문드문"""
    s.shape(rect(x0, y0, x1, y1), CREAMD, line)
    h = (y1 - y0) / rows
    for r in range(rows):
        x = x0
        first = size * (.55 if r % 2 else 1) * s.r.uniform(.85, 1.1)
        while x < x1 - 1:
            w = first if x == x0 else size * s.r.uniform(.8, 1.25)
            nx = x1 if x + w > x1 - size * .4 else x + w
            brick(s, x + 1.5, y0 + r * h + 1.5, nx - 1.5, y0 + (r + 1) * h - 1.5, SLATE if s.r.rand() < slate else CREAM)
            x = nx
    s.edge(rect(x0, y0, x1, y1), line)


def beam(s, x0, y0, x1, y1, w, col=WOOD, dark=WOODD, line=6.5):
    """나무 기둥·들보: 한쪽 그늘과 나뭇결"""
    d = np.array([x1 - x0, y1 - y0], float)
    L = np.hypot(*d)
    d /= L
    n = np.array([-d[1], d[0]])
    a, b = np.array([x0, y0], float), np.array([x1, y1], float)
    s.shape(np.array([a + n * w / 2, b + n * w / 2, b - n * w / 2, a - n * w / 2]), col, line, [np.array([a + n * w / 2, b + n * w / 2, b + n * w * .18, a + n * w * .18])], dark)
    for k in range(max(int(L / 70), 1)):
        t, o = s.r.uniform(.1, .7), s.r.uniform(-.3, .25) * w
        s.line(np.array([a + d * L * t + n * o, a + d * L * min(t + s.r.uniform(.12, .3), .95) + n * (o + s.r.uniform(-2, 2))]).repeat(4, 0), 2.6, INK)


def tiles(s, top, bottom, y0, y1, rows, col, dark, n=9, line=7):
    """기와 지붕 정면: 아래 줄부터 겹쳐 올린다. top/bottom = (왼쪽 x, 오른쪽 x)"""
    h = (y1 - y0) / rows
    s.shape(np.array([(top[0], y0), (top[1], y0), (bottom[1], y1), (bottom[0], y1)], float), dark, line)
    for r in range(rows - 1, -1, -1):
        t = (r + 1) / rows
        a, b = top[0] + (bottom[0] - top[0]) * t, top[1] + (bottom[1] - top[1]) * t
        ta, tb = top[0] + (bottom[0] - top[0]) * (t - 1 / rows), top[1] + (bottom[1] - top[1]) * (t - 1 / rows)
        m = n + r % 2
        for i in range(m):
            x0, x1 = a + (b - a) * i / m, a + (b - a) * (i + 1) / m
            u0, u1 = ta + (tb - ta) * i / m, ta + (tb - ta) * (i + 1) / m
            yy = y0 + (r + 1) * h + s.r.uniform(-2, 2)
            p = np.r_[[(u0, y0 + r * h), (u1, y0 + r * h), (x1, yy - h * .22)], ell((x0 + x1) / 2, yy - h * .22, (x1 - x0) / 2, h * .3, n=10, t0=0, t1=math.pi), [(x0, yy - h * .22)]]
            fill = tuple(int(np.clip(v * s.r.uniform(.93, 1.07), 0, 255)) for v in col)
            s.shape(p, fill, 4, [rect(x0 - 3, yy - h * .3, x1 + 3, yy + h)], dark)
    s.edge(np.array([(top[0], y0), (top[1], y0), (bottom[1], y1 - h * .1), (bottom[0], y1 - h * .1)], float), line)


def door(s, x, w, h, col=DARK):
    s.shape(rect(x - w / 2, -h, x + w / 2, 0), col, 6)
    beam(s, x - w / 2, 0, x - w / 2, -h, 16)
    beam(s, x + w / 2, -h, x + w / 2, 0, 16)
    beam(s, x - w / 2 - 20, -h, x + w / 2 + 20, -h, 20)


def leafy(s, x, y, rx, ry, col=GREEN, dark=GREEND, light=GREENL, bumps=17, line=7.5, marks=26):
    """잎 덩어리: 뭉게뭉게한 둘레, 아래 그늘, 위 밝은 잎, 안쪽 잎 낙서"""
    def puff(cx, cy, ax, ay, n, k=.13):
        P = []
        for i in range(n):
            a = i / n * math.tau + s.r.uniform(-.06, .06)
            q = (i + .5) / n * math.tau
            P += [(cx + ax * math.cos(a) * (1 - k), cy + ay * math.sin(a) * (1 - k), 1), (cx + ax * math.cos(q) * s.r.uniform(1, 1 + k), cy + ay * math.sin(q) * s.r.uniform(1, 1 + k))]
        return path(P)
    s.shape(puff(x, y, rx, ry, bumps), dark, line)
    for i in range(4):
        a = -math.pi / 2 + (i - 1.5) * .8
        s.poly(puff(x - rx * .08 + math.cos(a) * rx * .36, y - ry * .06 + math.sin(a) * ry * .32, rx * .46, ry * .46, 11), col)
    for i in range(3):
        s.poly(puff(x - rx * .28 + i * rx * .3, y - ry * (.42 + .12 * (i == 1)), rx * .19, ry * .15, 8), light)
    for i in range(marks):
        a, q = s.r.uniform(0, math.tau), math.sqrt(s.r.uniform(0, .72))
        cx, cy, z = x + rx * q * math.cos(a), y + ry * q * math.sin(a), s.r.uniform(6, 11)
        s.line([(cx - z, cy + z * .3), (cx - z * .3, cy - z * .5), (cx + z * .2, cy + z * .2), (cx + z, cy - z * .2)], 3)


def grass(s, x, y, w, h, n, col=GREEN, dark=GREEND, line=5, lean=.25):
    blades = []
    for i in range(n):
        t = (i + .5) / n * 2 - 1
        bx, tip = x + t * w * .32, x + t * w * .5 + s.r.uniform(-.06, .06) * w + lean * 6
        hh = h * (1 - .45 * abs(t)) * s.r.uniform(.75, 1.05)
        blades.append(lock([(bx, y), (bx + (tip - bx) * .35, y - hh * .55), (tip, y - hh)], w / n * 1.5, root=.9, bulge=.1))
    s.group(blades, col, line)
    for i, b in enumerate(blades):
        if i % 2:
            s.poly(b, dark)


def rock(s, pts, col=ROCK, dark=ROCKD, light=ROCKL, line=7.5, moss=None):
    """바위: 윗면은 밝고 오른쪽 아래는 어둡다"""
    p = np.array(pts, float)
    q = []
    for a, b in zip(p, np.roll(p, -1, 0)):      # 모서리를 조금 깎는다
        q += [a + (b - a) * .14, a + (b - a) * .86]
    q = np.array(q)
    lo, hi = p.min(0), p.max(0)
    w, h = hi - lo
    shade = np.array([(lo[0] + w * .5, hi[1] + 9), (lo[0] + w * .58, lo[1] + h * .5), (lo[0] + w * .78, lo[1] + h * .34), (hi[0] + 9, lo[1] + h * .2), (hi[0] + 9, hi[1] + 9)])
    top = np.array([(lo[0] - 9, lo[1] - 9), (hi[0], lo[1] - 9), (lo[0] + w * .78, lo[1] + h * .34), (lo[0] + w * .4, lo[1] + h * .3), (lo[0] + w * .12, lo[1] + h * .48), (lo[0] - 9, lo[1] + h * .5)])
    s.shape(q, col, line, [shade], dark, [top], moss or light)
    s.line([(lo[0] + w * .58, lo[1] + h * .5), (lo[0] + w * .64, lo[1] + h * .43), (lo[0] + w * .78, lo[1] + h * .34)], 4)
    s.line([(lo[0] + w * .58, lo[1] + h * .5), (lo[0] + w * .56, lo[1] + h * .7), (lo[0] + w * .6, lo[1] + h * .84)], 4)
    for _ in range(3):
        x, y = lo[0] + w * s.r.uniform(.2, .5), lo[1] + h * s.r.uniform(.55, .85)
        s.line([(x, y), (x + w * .05, y + h * .03), (x + w * .09, y - h * .01)], 3)


def boulder(s, x, y, w, h, **k):
    j = lambda: s.r.uniform(-.05, .05)
    rock(s, [(x + w * a + w * j(), y - h * b - (h * abs(j()) if b else 0)) for a, b in ((-.5, 0), (-.46, .42), (-.24, .86), (.1, 1), (.36, .74), (.5, .3), (.46, 0))], **k)


def bone(s, x0, y0, x1, y1, w, line=6):
    d = np.array([x1 - x0, y1 - y0], float)
    L = np.hypot(*d)
    a = math.atan2(d[1], d[0])
    o = s.at(x0, y0, math.degrees(a))
    r = w * .62
    parts = [rect(0, -w * .38, L, w * .38)] + [ell(e, k * r * .72, r) for e in (0, L) for k in (-1, 1)]
    s.group(parts, BONE, line)
    s.poly(rect(r, w * .1, L - r, w * .36), BONED)
    for e in (0, L):
        s.poly(ell(e, r * .95, r * .62, r * .5), BONED)
    s.M = o


def skull(s, x, y, r, line=6):
    """해골: 둥근 머리, 검은 눈, 이빨 (소품이라 표정은 없다)"""
    s.shape(path([(x - r, y - r * .9), (x - r * .55, y - r * 1.75), (x + r * .55, y - r * 1.75), (x + r, y - r * .9), (x + r * .7, y - r * .3), (x + r * .5, y), (x - r * .5, y), (x - r * .7, y - r * .3)]), BONE, line, [ell(x + r * .9, y - r * .5, r * .6, r * 1.1)], BONED)
    for k in (-1, 1):
        s.dot(x + k * r * .42, y - r * .85, r * .27, r * .3)
    s.poly(np.array([(x, y - r * .62), (x - r * .1, y - r * .4), (x + r * .1, y - r * .4)]), INK)
    for k in (-.25, 0, .25):
        s.line([(x + k * r, y - r * .24), (x + k * r, y - r * .02)], 3)


def fire(s, x, y, w, h, line=6):
    s.shape([(x - w / 2, y - h * .18), (x - w * .42, y - h * .5), (x - w * .3, y - h * .72, 1), (x - w * .16, y - h * .55), (x, y - h, 1), (x + w * .2, y - h * .6), (x + w * .34, y - h * .78, 1), (x + w * .48, y - h * .4), (x + w * .4, y), (x - w * .38, y)], FIRE, line,
            [path([(x - w * .24, y - h * .16), (x - w * .1, y - h * .42), (x + w * .02, y - h * .62, 1), (x + w * .16, y - h * .38), (x + w * .26, y - h * .14), (x, y)])], FIREL)


def rag(s, x, y, w, h, col=RED, dark=REDD, line=6):
    s.shape([(x, y, 1), (x + w, y + h * .05, 1), (x + w * .95, y + h * .6), (x + w * 1.02, y + h * .95, 1), (x + w * .7, y + h * .82), (x + w * .45, y + h, 1), (x + w * .25, y + h * .8), (x, y + h * .9, 1), (x + w * .06, y + h * .4)], col, line, [rect(x + w * .62, y - 9, x + w * 1.2, y + h * 1.2)], dark)


def bowl(s, x, y, w, h, col=(52, 52, 56), dark=(34, 34, 38), light=(104, 106, 112), line=7, foot=True):
    """사발: y = 바닥"""
    if foot:
        s.shape(rect(x - w * .2, y - h * .16, x + w * .2, y), dark, line)
    p = path([(x - w / 2, y - h, 1), (x + w / 2, y - h, 1), (x + w * .44, y - h * .5), (x + w * .2, y - h * .12), (x - w * .2, y - h * .12), (x - w * .44, y - h * .5)])
    s.shape(p, col, line, [path([(x + w * .6, y - h), (x + w * .36, y - h * .6), (x, y - h * .2), (x, y + 9), (x + w * .6, y)])], dark, [ell(x - w * .26, y - h * .62, w * .05, h * .16, .5)], light)
    s.shape(ell(x, y - h, w * .53, h * .1), dark, line)


def pot(s, x, y, w, h, line=7):
    """가마솥: 배가 부르고 귀가 둘, 발 셋"""
    for k in (-.3, 0, .3):
        s.shape(rect(x + k * w - w * .05, y - h * .2, x + k * w + w * .05, y), (40, 40, 44), line)
    s.shape(path([(x - w * .42, y - h * .95), (x - w * .5, y - h * .55), (x - w * .3, y - h * .14), (x + w * .3, y - h * .14), (x + w * .5, y - h * .55), (x + w * .42, y - h * .95)]), (58, 58, 63), line, [ell(x + w * .42, y - h * .35, w * .3, h * .6)], (36, 36, 40), [ell(x - w * .3, y - h * .62, w * .06, h * .14, .4)], (120, 122, 128))
    s.shape(ell(x, y - h * .95, w * .47, h * .1), (36, 36, 40), line)
    for k in (-1, 1):
        s.edge(ell(x + k * w * .52, y - h * .72, w * .07, h * .1), line * 1.1)


# ------------------------------------------------------------------------------------------------
# 병영 쪽 건물

def b_vet(s):
    """베테랑 병영: 뒤집은 큰 프라이팬이 지붕, 문 위에 엇갈린 식칼"""
    beam(s, 250, -262, 410, -318, 34, RED, REDD, 7.5)
    s.shape(rect(228, -280, 262, -234), SLATE, 6)
    wall(s, -270, 270, -232, 0, 4, 92)
    for x in (-178, 178):
        s.shape(rect(x - 42, -150, x + 42, -78), DARK, 7)
        for k in (-14, 14):
            s.line(np.array([(x + k, -150), (x + k, -78)]).repeat(4, 0), 6, INK, 1, 1)
        beam(s, x - 54, -150, x + 54, -150, 16)
        beam(s, x - 50, -74, x + 50, -74, 14)
    door(s, 0, 112, 148)
    s.shape(path([(-318, -240, 1), (-262, -318), (-150, -352), (150, -352), (262, -318), (318, -240, 1), (150, -214), (-150, -214)]), (64, 64, 68), 9, [path([(-318, -236), (0, -250), (318, -262), (330, -190), (-330, -190)]), path([(150, -360), (230, -300), (262, -200), (340, -200), (340, -360)])], (42, 42, 46),
            [path([(-232, -300), (-150, -332), (-60, -338), (-160, -316), (-214, -286)])], (126, 128, 134))
    s.line([(-300, -250), (-150, -228), (150, -228), (300, -250)], 5)
    s.line([(-140, -338), (0, -344), (120, -340)], 4)
    for k in (-1, 1):
        o = s.at(0, -262, 42 * k, 1.45, k)
        s.shape(rect(-9, 10, 9, 66), RED, 5)
        s.shape(path([(-22, 12, 1), (-24, -66, 1), (22, -76), (24, 12, 1)]), (214, 218, 222), 5.5, [rect(8, -99, 40, 20)], (160, 166, 174))
        s.hole(12, -58, 4)
        s.M = o

def b_gen(s):
    """장군 막사: 기와지붕 위에 쌓은 검은 사발 셋, 붉은 휘장"""
    for i, w in enumerate((168, 150, 132)):
        bowl(s, 0, -372 - i * 62, w, 74)
    wall(s, -236, 236, -86, 0, 2, 84)
    s.shape(rect(-236, -240, 236, -84), CREAM, 8, [rect(-240, -240, 240, -206)], CREAMD)
    for x in (-236, -128, 128, 236):
        beam(s, x, -240, x, -4, 26)
    beam(s, -236, -92, -128, -92, 18)
    beam(s, 128, -92, 236, -92, 18)
    door(s, 0, 128, 152)
    for k in (0, 1):
        s.shape(rect(-96 - k * 22, -24 + k * 12, 96 + k * 22, k * 12), ROCKL, 6, [rect(-130, -8 + k * 12, 130, 20)], ROCK)
    tiles(s, (-190, 190), (-314, 314), -362, -226, 3, SLATE, SLATED, 11)
    beam(s, -206, -364, 206, -364, 26, SLATE, SLATED)
    s.shape([(-150, -214, 1), (150, -214, 1), (146, -160), (154, -116, 1), (100, -128), (50, -110), (0, -126), (-50, -108), (-100, -128), (-154, -114, 1), (-146, -160)], RED, 7, [path([(-160, -140), (-70, -132), (0, -146), (70, -130), (160, -142), (170, -90), (-170, -90)]), rect(112, -230, 160, -90)], REDD)
    for x in (-132, 132):
        s.dot(x, -206, 7, col=GOLD)
        s.edge(ell(x, -206, 7), 4)


def b_depot(s):
    """보급 창고: 무쇠 금고문이 달린 큰 장독, 양옆 돌담, 흘린 금화"""
    for a, b in ((-292, -120), (120, 292)):
        wall(s, a, b, -208, 0, 4, 80)
        for x in np.linspace(a + 24, b - 24, 3):
            brick(s, x - 24, -242, x + 24, -208, CREAM, 6)
    jar, jard, jarl = (160, 84, 54), (118, 56, 38), (206, 138, 102)
    s.shape(path([(-96, -404), (-116, -366), (-186, -300), (-200, -190), (-166, -70), (-108, 0, 1), (108, 0, 1), (166, -70), (200, -190), (186, -300), (116, -366), (96, -404)]), jar, 9, [path([(110, -380), (150, -260), (130, -110), (40, 10), (230, 10), (240, -380)])], jard, [path([(-150, -280), (-166, -210), (-152, -140), (-136, -210)]), ell(-122, -312, 12, 20, .5)], jarl)
    for k in (-1, 1):
        s.line([(k * 128, -352), (k * 168, -360), (k * 176, -318), (k * 160, -300)], 26, INK, 1, 1)
        s.line([(k * 130, -350), (k * 164, -354), (k * 168, -318), (k * 158, -304)], 12, jar, 1, 1)
    s.shape(ell(0, -410, 118, 24), jar, 8)
    s.shape(ell(0, -412, 92, 15), (60, 30, 24), 6)
    s.shape(ell(0, -166, 112), SLATE, 9, [ell(26, -140, 116)], SLATED)
    s.edge(ell(0, -166, 90), 5)
    for i in range(10):
        a = i / 10 * math.tau
        s.dot(101 * math.cos(a), -166 + 101 * math.sin(a), 5)
    s.edge(ell(0, -166, 40), 20)
    s.edge(ell(0, -166, 40), 9, ROCK, light=False)
    for a in (0, 60, 120):
        c, q = math.cos(math.radians(a)), math.sin(math.radians(a))
        s.line(np.array([(-58 * c, -166 - 58 * q), (58 * c, -166 + 58 * q)]).repeat(4, 0), 17, INK, 1, 1)
        s.line(np.array([(-54 * c, -166 - 54 * q), (54 * c, -166 + 54 * q)]).repeat(4, 0), 8, ROCK, 1, 1)
    s.shape(ell(0, -166, 14), ROCKL, 5)
    for x, y in ((176, -8), (214, -10), (250, -7), (196, -24), (232, -26), (-210, -8)):
        s.shape(ell(x, y, 23, 11), GOLD, 5, [ell(x + 5, y + 7, 24, 9)], (206, 150, 34))


def b_bone(s):
    """사골 가마: 기와 헛간 아래 끓는 솥과 뼈 무더기"""
    s.shape(rect(-236, -300, 236, 0), (112, 92, 78), 8, [rect(-240, -300, 240, -236)], (78, 62, 54))
    for x in (-150, -60, 60, 150):
        s.line(np.array([(x, -300), (x, -4)]).repeat(4, 0), 4, INK, 1, 1)
    for x in (-118, -74, -30, 14, 48):
        boulder(s, x - 16, 0, 60, 44, line=6)
    fire(s, -34, -30, 150, 70)
    pot(s, -34, -52, 210, 150)
    for x, r in ((-84, 13), (-36, 17), (12, 12)):
        s.shape(ell(x, -200, r, r * .7), (246, 240, 222), 4)
    for a in ((90, -18, 214, -26), (104, -52, 206, -14), (96, -70, 220, -62), (120, -98, 200, -78)):
        bone(s, *a, 24)
    for x in (-236, 236):
        beam(s, x, -330, x, 0, 34)
    for k in (-1, 1):
        beam(s, k * 224, -210, k * 150, -292, 20)
    tiles(s, (-212, 212), (-324, 324), -430, -282, 3, SLATE, SLATED, 11)
    beam(s, -228, -432, 228, -432, 26, SLATE, SLATED)
    bone(s, -70, -462, 70, -462, 36, 7)


def b_drum(s):
    """북 망루: 돌 받침 위 난간과 큰 붉은 북, 기와지붕"""
    s.shape(np.array([(-150, -210), (150, -210), (186, 0), (-186, 0)], float), CREAMD, 8)
    for r in range(4):
        y0, y1 = -210 + r * 52.5, -210 + (r + 1) * 52.5
        half = 150 + 36 * (r + .5) / 4
        xs = np.linspace(-half, half, 5 + r % 2)
        for a, b in zip(xs, xs[1:]):
            brick(s, a + 2, y0 + 2, b - 2, y1 - 2, SLATE if s.r.rand() < .16 else CREAM)
    s.edge(np.array([(-150, -210), (150, -210), (186, 0), (-186, 0)], float), 8)
    s.shape(np.r_[[(-52, 0), (-52, -84)], ell(0, -84, 52, 48, n=16, t0=math.pi, t1=math.tau), [(52, 0)]], DARK, 8)
    for x in (-148, 148):
        beam(s, x, -470, x, -236, 24)
    s.shape(ell(0, -346, 92, 88), RED, 9, [ell(40, -310, 92, 92)], REDD)
    s.shape(ell(0, -350, 66, 64), (244, 236, 214), 7, [ell(20, -326, 66, 66)], CREAMD)
    s.line([(-22, -352), (0, -374), (22, -352), (0, -330), (-22, -352)], 7, REDD, 1, 1)
    for i in range(12):
        a = i / 12 * math.tau
        s.dot(79 * math.cos(a), -348 + 76 * math.sin(a), 5, col=GOLD)
    for k in (-1, 1):
        beam(s, k * 60, -256, k * 96, -226, 20)
    beam(s, -196, -222, 196, -222, 34)
    for x in np.linspace(-184, 184, 7):
        if abs(x) > 70:
            beam(s, x, -290, x, -236, 15, line=5)
    for k in (-1, 1):
        beam(s, k * 196, -292, k * 66, -292, 18)
    tiles(s, (-116, 116), (-222, 222), -566, -452, 3, SLATE, SLATED, 9)
    beam(s, -130, -568, 130, -568, 24, SLATE, SLATED)


def b_cata(s):
    """투석대: 돌바닥 위 나무 틀, 국자에 담긴 불덩이"""
    for x, w in ((-214, 130), (-88, 124), (40, 132), (168, 130)):
        brick(s, x - w / 2, -46, x + w / 2, 0, CREAM, 7)
    for x in (-226, 226):
        brick(s, x - 40, -30, x + 40, 2, SLATE, 7)
    beam(s, 46, -150, 236, -420, 32)
    o = s.at(236, -420, 20)
    s.shape(path([(-84, -18, 1), (84, -18, 1), (66, 34), (0, 58), (-66, 34)]), SLATE, 8, [path([(20, 70), (40, 10), (90, -24), (100, 70)])], SLATED)
    s.M = o
    fire(s, 232, -430, 160, 120, 7)
    for x, y, r in ((188, -438, 32), (236, -452, 38), (276, -424, 30)):
        boulder(s, x, y + r * .8, r * 2, r * 1.7, col=(66, 60, 60), dark=(42, 38, 40), light=(104, 92, 88), line=6)
    for k in (-1, 1):
        beam(s, k * 196, -52, k * 70, -236, 34)
        beam(s, k * 54, -52, k * 54, -240, 30)
    beam(s, -210, -62, 210, -62, 34)
    beam(s, -112, -236, 112, -236, 34)
    for x in (-54, 54):
        for k in range(3):
            s.line([(x - 24, -252 + k * 12), (x, -246 + k * 12), (x + 24, -254 + k * 12)], 11, INK, 1, 1)
            s.line([(x - 22, -252 + k * 12), (x, -246 + k * 12), (x + 22, -254 + k * 12)], 5.5, STRAW, 1, 1)
    s.shape(ell(46, -150, 42), WOOD, 8, [ell(58, -138, 42)], WOODD)
    s.shape(ell(46, -150, 14), SLATE, 6)


def chili(s, x, y, k=1, a=0):
    """매달린 고추 하나"""
    o = s.at(x, y, a, k)
    s.shape(path([(-11, 0, 1), (12, 0, 1), (14, 34), (4, 84), (-6, 96, 1), (-10, 50)]), RED, 6, [path([(6, -4), (22, 30), (4, 96), (2, 40)])], REDD)
    s.shape(path([(-14, 2), (-6, -16), (2, -30), (8, -14), (15, 2)]), GREEN, 5)
    s.M = o


def b_chili(s):
    """고추 사냥소: 통나무 오두막 처마에 고추를 줄줄이 말린다"""
    s.shape(rect(-220, -232, 220, 0), WOOD, 8)
    for y in range(-194, 0, 40):
        s.line([(-220, y), (-60, y + 3), (90, y - 2), (220, y)], 6, WOODD)
    for x in (-220, 220):
        beam(s, x, -240, x, 0, 30)
    door(s, 0, 108, 150)
    s.shape(np.array([(-300, -222), (0, -420), (300, -222), (268, -196), (-268, -196)], float), STRAW, 9, [np.array([(0, -420), (320, -210), (60, -200)], float)], STRAWD)
    for x in range(-240, 241, 48):
        s.line([(x, -204), (x * .8, -250)], 5, STRAWD)
    for i, x in enumerate((-196, -152, -108, 108, 152, 196)):
        chili(s, x, -184, 1.05 if i % 2 else .9, (i % 3 - 1) * 7)
    chili(s, 0, -478, 1.7, 180)


def b_garlic(s):
    """마늘 퇴마소: 통마늘 지붕을 얹은 돌 사당"""
    wall(s, -190, 190, -214, 0, 4, 84)
    door(s, 0, 116, 150)
    for x in (-132, 132):
        s.shape(rect(x - 20, -150, x + 20, -60), (244, 220, 120), 6)
        s.line([(x - 8, -134), (x + 8, -112), (x - 8, -92), (x + 6, -74)], 5, REDD)
    s.shape(path([(-246, -206, 1), (-262, -290), (-190, -380), (-70, -430), (-24, -520, 1), (24, -520, 1), (70, -430), (190, -380), (262, -290), (246, -206, 1), (0, -188)]), (248, 244, 234), 9,
            [path([(120, -440), (196, -330), (176, -200), (290, -190), (300, -400)])], (214, 206, 204))
    for k in (-1, 1):
        s.line([(k * 14, -500), (k * 92, -380), (k * 124, -290), (k * 112, -206)], 6, (186, 160, 176))
    s.line([(0, -470), (4, -340), (0, -196)], 6, (186, 160, 176))
    for x in (-210, 210):
        s.shape(path([(x - 34, -14), (x - 30, -52), (x, -88), (x + 30, -52), (x + 34, -14), (x, 0)]), (248, 244, 234), 6)


def b_bean(s):
    """팥죽집: 기와지붕 아래 커다란 팥죽 솥, 새알심이 떠 있다"""
    s.shape(rect(-226, -290, 226, 0), (126, 84, 70), 8, [rect(-230, -290, 230, -230)], (84, 54, 48))
    for x in (-214, 214):
        beam(s, x, -296, x, 0, 32)
    pot(s, 0, 0, 300, 176)
    s.shape(ell(0, -167, 132, 18), (136, 44, 40), 6)
    for x, y in ((-62, -170), (4, -162), (66, -172)):
        s.shape(ell(x, y, 18, 13), WHITE, 5)
    tiles(s, (-170, 170), (-292, 292), -400, -268, 3, (150, 58, 50), (112, 40, 38), 11)
    beam(s, -184, -404, 184, -404, 26, (112, 40, 38), (84, 30, 30))
    for x in (-60, 0, 60):
        s.shape(ell(x, -438 - (14 if x == 0 else 0), 34, 28), (150, 44, 42), 7, [ell(x + 14, -426, 30, 24)], (112, 30, 32), [ell(x - 12, -450, 7, 4)], (230, 150, 140))


def b_onion(s):
    """양파 농장: 양파 지붕 창고와 앞마당 양파 밭"""
    wall(s, -176, 176, -196, 0, 4, 80)
    door(s, 0, 112, 142, WOODD)
    s.line([(0, -132), (0, -4)], 6)
    s.shape(path([(-232, -190, 1), (-262, -272), (-206, -366), (-96, -424), (-22, -470, 1), (22, -470, 1), (96, -424), (206, -366), (262, -272), (232, -190, 1), (0, -172)]), (222, 160, 84), 9,
            [path([(110, -440), (200, -330), (176, -180), (290, -170), (300, -400)])], (184, 116, 56), [path([(-196, -330), (-150, -376), (-100, -396), (-150, -350), (-186, -290)])], (248, 212, 150))
    for k in (-1, 1):
        s.line([(k * 12, -462), (k * 104, -360), (k * 140, -270), (k * 124, -182)], 6, (150, 90, 44))
    s.line([(0, -460), (6, -320), (0, -180)], 6, (150, 90, 44))
    for dx, y in ((-56, -590), (4, -620), (62, -580)):
        s.shape(path([(-14, -462, 1), (dx - 10, y + 60), (dx, y, 1), (dx + 14, y + 66), (16, -462, 1)]), GREEN, 7)
    for x in (-246, -204, 204, 246):
        s.shape(ell(x, -24, 26, 24), (232, 180, 110), 6)
        s.line([(x, -46), (x - 6, -74)], 8, GREEND)


def b_ladle_pot(s):
    """하늘에서 기울여 붓는 솥 (장작불 없이)"""
    pot(s, 0, 0, 620, 560, 15)


# 상태 표시 (Fx.png 작은 칸): 매움 · 기절 · 끈적임 · 눈물
def m_hot(s):
    fire(s, 0, -60, 420, 560, 26)


def m_stun(s):
    for x, y, r in ((-210, -260, 120), (40, -430, 150), (240, -220, 110)):
        q = [(x + (r if i % 2 == 0 else r * .44) * math.cos(i * math.pi / 5 - 1.57), y + (r if i % 2 == 0 else r * .44) * math.sin(i * math.pi / 5 - 1.57)) for i in range(10)]
        s.shape(np.array(q), GOLD, 24)


def m_sticky(s):
    s.shape(path([(-300, -420), (-120, -520), (120, -510), (300, -410), (270, -250), (210, -120), (150, -260), (70, -300), (20, -60), (-50, -290), (-140, -280), (-190, -150), (-250, -290)]), (140, 44, 42), 26, None, GR, [ell(-150, -420, 60, 26, -.4)], (226, 150, 140))


def m_tear(s):
    for x, y, k in ((-150, -120, 1.), (150, -260, 1.25)):
        s.shape(path([(x, y - 300 * k, 1), (x + 110 * k, y - 90 * k), (x, y + 10 * k), (x - 110 * k, y - 90 * k)]), (120, 190, 236), 24, None, GR, [ell(x - 40 * k, y - 90 * k, 18 * k, 40 * k)], WHITE)


MARKS = {38: m_hot, 39: m_stun, 46: m_sticky, 47: m_tear}      # Fx.png 칸 → 그림 (Races.csv Icon)


# ------------------------------------------------------------------------------------------------
# 적 진지

def c_den(s):
    """짐승 굴: 검은 나뭇가지를 엮은 둔덕, 나무껍질 입구, 붉은 천"""
    s.shape(path([(-316, 0, 1), (-290, -120), (-196, -232), (0, -288), (196, -232), (290, -120), (316, 0, 1)]), (46, 40, 42), 9)
    for i in range(46):
        a = math.pi * (1 - (i * .618 % 1))
        q = .5 + .5 * ((i * 7) % 11) / 10
        x, y = 290 * q * math.cos(a), -262 * q * math.sin(a)
        t = a + math.pi / 2 + s.r.uniform(-.5, .5)
        L = s.r.uniform(50, 86)
        beam(s, x - L * math.cos(t), y + L * math.sin(t) * .8 - 8, x + L * math.cos(t), y - L * math.sin(t) * .8 - 8, s.r.uniform(15, 24), (88, 74, 72), (58, 48, 50), 5.5)
    for x, y, x1, y1 in ((-170, -196, -214, -282), (150, -212, 196, -318), (-40, -268, -66, -338), (232, -128, 298, -196)):
        beam(s, x, y, x1, y1, 20, WOOD, WOODD)
    arch = np.r_[[(-116, 0), (-116, -84)], ell(0, -84, 116, 104, n=24, t0=math.pi, t1=math.tau), [(116, 0)]]
    s.shape(arch, WOOD, 9, [rect(60, -200, 130, 9)], WOODD)
    inner = np.r_[[(-82, 0), (-82, -80)], ell(0, -80, 82, 74, n=24, t0=math.pi, t1=math.tau), [(82, 0)]]
    s.shape(inner, (16, 14, 16), 8)
    for i in range(7):
        a = math.pi * (i + .5) / 7
        s.line([(86 * math.cos(a), -82 - 78 * math.sin(a)), (108 * math.cos(a), -84 - 98 * math.sin(a))], 4)
    rag(s, 168, -300, 62, 124)
    for x, r in ((-240, 24), (262, 20)):
        skull(s, x, 0, r)


def c_nest(s):
    """가시 둥지 탑: 통나무 세 다리 위 가시 둥지, 붉은 천"""
    log, logd = (92, 74, 72), (62, 50, 52)
    beam(s, 0, -330, 0, -20, 40, logd, (44, 36, 38), 7)
    beam(s, 60, -360, -158, 0, 48, log, logd, 8)
    beam(s, -60, -360, 158, 0, 48, log, logd, 8)
    for y, h in ((-300, 34), (-264, 30), (-138, 92)):
        s.line([(-h - 14, y + 4), (0, y + 14), (h + 14, y + 2)], 15, INK, 1, 1)
        s.line([(-h - 11, y + 4), (0, y + 14), (h + 11, y + 2)], 8, STRAW, 1, 1)
    for i in range(22):
        a = math.pi * 2 * i / 22 + s.r.uniform(-.1, .1)
        x, y = 176 * math.cos(a), -430 + 78 * math.sin(a)
        s.poly(lock([(x * .8, -430 + (y + 430) * .7), (x * 1.1, -430 + (y + 430) * 1.3), (x * s.r.uniform(1.25, 1.42), -430 + (y + 430) * s.r.uniform(1.6, 2.1))], 17, root=.9, bulge=.1), INK)
    s.shape(path([(-196, -470), (-178, -400), (-90, -340), (90, -340), (178, -400), (196, -470), (100, -500), (-100, -500)]), (56, 46, 50), 9)
    for i in range(34):
        t = s.r.uniform(-1, 1)
        x, y = 168 * t, -420 + s.r.uniform(-44, 52) * (1 - .5 * t * t)
        L = s.r.uniform(36, 66)
        q = s.r.uniform(-.45, .45) + t * .5
        s.line([(x - L, y - L * q), (x, y + 7), (x + L, y + L * q)], 15, INK, .6, .6)
        s.line([(x - L * .9, y - L * q * .9), (x, y + 6), (x + L * .9, y + L * q * .9)], 7, (112, 92, 92), .4, .4)
    s.shape(ell(0, -478, 172, 34), (30, 25, 28), 7)
    s.shape(path([(-120, -470), (-84, -516), (0, -530), (96, -512), (126, -468), (40, -452), (-60, -452)]), RED, 7, [path([(10, -540), (40, -500), (20, -440), (140, -440), (140, -540)])], REDD)
    rag(s, 108, -470, 58, 210)


def c_tent(s):
    """해골 막사: 먹빛 천막, 뼈 기둥, 이빨 난 처마"""
    cloth, clothd, clothl = (70, 68, 74), (46, 44, 50), (100, 98, 106)
    s.shape(path([(-262, -214, 1), (262, -214, 1), (276, 0, 1), (-276, 0, 1)]), cloth, 9, [rect(-290, -214, 290, -168), path([(150, -220), (176, 9), (290, 9), (290, -220)])], clothd)
    s.shape(np.array([(-16, -206), (22, -206), (88, 0), (-74, 0)], float), (14, 12, 16), 7)
    s.shape(path([(22, -206, 1), (60, -110), (88, 0, 1), (128, 0, 1), (98, -100), (60, -206, 1)]), clothl, 6)
    for x in (-200, -120, 160, 214):
        s.line([(x, -196), (x * 1.03, -110), (x * 1.05, -14)], 4.5)
    s.shape(path([(0, -470, 1), (54, -374), (150, -286), (318, -208, 1), (160, -184), (0, -176), (-160, -184), (-318, -208, 1), (-150, -286), (-54, -374)]), cloth, 9, [path([(0, -480), (70, -330), (120, -170), (330, -170), (330, -240), (100, -360)])], clothd, [path([(-20, -430), (-60, -350), (-150, -270), (-100, -280), (-40, -350)])], clothl)
    for x in (-110, 20, 130):
        s.line([(x * .1, -430), (x * .5, -320), (x, -196)], 4.5)
    for i in range(13):
        x = -288 + i * 48
        y = -200 + 20 * (1 - (x / 300) ** 2)
        s.shape(np.array([(x - 15, y - 3), (x + 15, y - 3), (x, y + 28)], float), BONE, 5)
    for x in (-262, 262):
        bone(s, x, -6, x, -226, 38, 7)
    bone(s, 0, -462, 0, -534, 26)
    skull(s, 0, -530, 32, 7)
    rag(s, -196, -184, 54, 110)


def c_spire(s):
    """뼈 탑: 큰 뼈 넷을 엮은 망루, 꼭대기 불사발"""
    for x0, x1 in ((-96, -58), (96, 58)):
        bone(s, x0 * .5, -20, x1 * .5, -400, 32, 6)
    for y, h in ((-60, 100), (-170, 88), (-280, 76)):
        for k in (-1, 1):
            s.line([(-h * k, y), (0, y - 52), (h * k * .9, y - 104)], 15, INK, 1, 1)
            s.line([(-h * k, y), (0, y - 52), (h * k * .9, y - 104)], 7, (92, 80, 78), 1, 1)
    for k in (-1, 1):
        bone(s, k * 118, -14, k * 98, -206, 40, 7)
        bone(s, k * 96, -214, k * 72, -412, 38, 7)
    for i in range(6):
        x = -110 + i * 44
        s.shape(np.array([(x - 14, -452), (x + 14, -452), (x, -490)], float), BONE, 5.5)
    s.shape(rect(-136, -456, 136, -414), BONE, 8, [rect(-140, -430, 140, -410)], BONED)
    rag(s, 92, -424, 50, 130)
    fire(s, 0, -520, 124, 168, 7)
    bowl(s, 0, -452, 168, 86, (70, 68, 74), (44, 42, 48), (120, 118, 126))
    skull(s, 0, -250, 36, 7)


# ------------------------------------------------------------------------------------------------
# 소품: 풀밭

def approved(name, box=None):
    im = Image.open(os.path.join(APPROVED, name)).convert("RGBA")
    im = im.crop(box) if box else im
    return im.crop(im.getbbox())


def p_bush_big(s):
    leafy(s, 96, -92, 118, 88)
    leafy(s, -104, -84, 112, 80)
    leafy(s, -4, -118, 142, 112, marks=34)
    for x in (-130, 20, 150):
        grass(s, x, 4, 70, 46, 7)


def p_bush_small(s):
    leafy(s, 44, -58, 82, 58, marks=14)
    leafy(s, -38, -68, 96, 68, marks=18)
    grass(s, 70, 4, 60, 40, 6)


def p_hay(s):
    s.shape(path([(-170, 0, 1), (-158, -90), (-96, -190), (0, -236), (96, -190), (158, -90), (170, 0, 1)]), STRAW, 8, [path([(30, 20), (70, -90), (60, -250), (200, -200), (200, 20)])], STRAWD)
    for i in range(64):
        y = -s.r.uniform(8, 210)
        half = 158 * math.sqrt(max(1 - (y / 240) ** 2, 0))
        x = s.r.uniform(-1, 1) * half * .92
        L = s.r.uniform(16, 34)
        q = x / 170 * 12
        s.line([(x, y - L / 2), (x + q * .5, y), (x + q, y + L / 2)], 3.4, INK if i % 3 else STRAWD)
    for k in (-1, 1):
        for i in range(5):
            x, y = k * (60 + i * 26), -214 + i * 42
            s.line([(x, y), (x + k * 16, y - 8), (x + k * 30, y - 4)], 4)
    beam(s, 66, -150, 196, -300, 15)
    for k in (-1, 0, 1):
        s.line([(68, -152), (54 + k * 22, -128 + k * 16), (34 + k * 22, -100 + k * 20)], 7)


def p_scarecrow(s):
    """허수아비: 밀짚모자에 헌 자루 머리"""
    beam(s, 0, 0, 0, -250, 20)
    beam(s, -150, -226, 150, -226, 18)
    for k in (-1, 1):
        grass(s, k * 150, -214, 54, 34, 6, STRAW, STRAWD)
    coat, coatd = (126, 104, 82), (92, 74, 60)
    s.shape(path([(-128, -246, 1), (128, -246, 1), (132, -200, 1), (62, -196), (74, -96, 1), (40, -108), (0, -92, 1), (-38, -108), (-74, -96, 1), (-62, -196), (-132, -200, 1)]), coat, 7, [path([(20, -250), (34, -90), (140, -80), (150, -260)])], coatd)
    s.shape(rect(-44, -168, -8, -132), RED, 5)
    for x in (-44, -26, -8):
        s.line([(x, -174), (x, -162)], 3.5)
    s.line([(-64, -190), (0, -184), (64, -190)], 9, STRAWD, 1, 1)
    s.shape(ell(0, -296, 52, 50), (214, 186, 134), 7, [ell(34, -276, 52, 54)], (176, 146, 98))
    for k in (-1, 1):
        s.line([(k * 20 - 8, -306), (k * 20 + 8, -292)], 5)
        s.line([(k * 20 + 8, -306), (k * 20 - 8, -292)], 5)
    s.line([(-20, -272), (0, -268), (20, -272)], 4.5)
    s.shape(path([(-104, -326), (-40, -340), (-34, -398), (0, -412), (36, -396), (40, -340), (106, -322), (60, -312), (-60, -314)]), STRAW, 7, [path([(8, -420), (20, -330), (110, -300), (110, -420)])], STRAWD)
    s.line([(-38, -342), (0, -334), (40, -342)], 12, RED, 1, 1)


def fence(s, n, gap):
    w = (n - 1) * gap
    for y in (-100, -52):
        beam(s, -w / 2 - 34, y + s.r.uniform(-5, 5), w / 2 + 34, y + s.r.uniform(-5, 5), 22)
    for i in range(n):
        x = -w / 2 + i * gap
        beam(s, x, 2, x + s.r.uniform(-5, 5), -140, 30)
        grass(s, x + 8, 6, 50, 26, 5)


def p_fence_long(s):
    fence(s, 5, 120)


def p_fence_short(s):
    fence(s, 3, 120)


def sheep(s, graze):
    leg = (52, 46, 48)
    for x in (-74, -40, 42, 74):
        s.shape(rect(x - 10, -56, x + 10, 0), leg, 6)
    wool = (246, 242, 232)
    P = []
    for i in range(14):
        a, q = i / 14 * math.tau, (i + .5) / 14 * math.tau
        P += [(116 * math.cos(a) * .9, -114 + 74 * math.sin(a) * .88, 1), (124 * math.cos(q), -114 + 82 * math.sin(q))]
    s.shape(path(P), wool, 7.5, [path([(-130, -70), (0, -62), (90, -84), (130, -160), (150, -20), (-130, -20)])], (206, 200, 188))
    for x, y in ((-60, -140), (-10, -110), (-50, -94), (30, -150), (20, -84), (-86, -116)):
        s.line([(x - 12, y), (x, y - 9), (x + 11, y - 1), (x + 5, y + 6)], 4)
    hx, hy = (134, -52) if graze else (122, -158)
    s.shape(path([(hx - 34, hy - 22), (hx, hy - 34), (hx + 34, hy - 12), (hx + 46, hy + 20), (hx + 20, hy + 34), (hx - 20, hy + 24)]), leg, 7)
    s.shape(ell(hx - 38, hy - 8, 20, 10, .5), leg, 6)
    s.shape(path([(hx - 30, hy - 30), (hx - 12, hy - 50), (hx + 10, hy - 48), (hx + 22, hy - 30), (hx, hy - 22)]), wool, 6)
    s.dot(hx + 12, hy - 6, 8, col=WHITE)
    s.dot(hx + 14, hy - 5, 4)
    if graze:
        grass(s, hx + 26, 4, 70, 36, 7)


def p_sheep(s):
    sheep(s, False)


def p_sheep_graze(s):
    sheep(s, True)


def p_chicken(s):
    for x in (-8, 18):
        s.line([(x, -50), (x, -4)], 7, INK, 1, 1)
        s.line([(x - 10, 0), (x, -5), (x + 20, 0)], 7, INK, 1, 1)
    s.shape(path([(-96, -150, 1), (-70, -100), (-10, -106), (22, -150), (34, -184), (66, -190), (82, -162), (72, -96), (30, -42), (-40, -44), (-84, -86)]), (246, 242, 232), 7.5, [path([(-80, -70), (0, -62), (60, -110), (100, -110), (60, 0), (-80, 0)])], (206, 200, 188))
    s.line([(-50, -92), (-20, -66), (22, -84), (6, -76)], 5)
    s.line([(-96, -150), (-82, -120), (-64, -104)], 5)
    s.shape(path([(34, -186, 1), (32, -214), (48, -202, 1), (56, -222), (68, -202, 1), (82, -212), (76, -184, 1)]), RED, 6)
    s.shape(path([(80, -168, 1), (110, -154, 1), (78, -148, 1)]), GOLD, 6)
    s.shape(ell(78, -136, 8, 14), RED, 5)
    s.dot(62, -166, 5)


def p_flowers(s):
    for x in (-130, -66, 0, 66, 130):
        grass(s, x, s.r.uniform(-8, 4), 96, 60, 9)
    for i, (x, y) in enumerate(((-150, -50), (-104, -84), (-58, -52), (-14, -96), (30, -58), (74, -88), (118, -48), (156, -70))):
        s.line([(x, y), (x + 4, y / 2), (x, -4)], 5, GREEND, 1, 1)
        col = (RED, WHITE, GOLD, WHITE)[i % 4]
        s.group([ell(x + 13 * math.cos(a), y + 13 * math.sin(a), 11) for a in np.arange(5) * math.tau / 5 - 1.57], col, 5)
        s.shape(ell(x, y, 7), GOLD if col != GOLD else WOOD, 4)


def stump(s, ring=(214, 176, 124)):
    s.shape(path([(-96, -96, 1), (-88, -40), (-140, -2, 1), (-60, -12), (-30, 6), (20, -8), (70, 6), (140, -2, 1), (92, -44), (96, -96, 1)]), WOOD, 8, [path([(30, -100), (40, 10), (150, 10), (150, -100)])], WOODD)
    for x in (-60, -24, 30, 64):
        s.line([(x, -76), (x - 3, -48), (x + 4, -20)], 4)
    s.shape(ell(0, -98, 97, 32), ring, 7)
    for r in (.68, .38):
        s.edge(ell(-4, -98, 97 * r, 32 * r), 3.5)
    s.line([(-4, -98), (40, -90), (78, -84)], 3.5)


def p_stump(s):
    stump(s)
    grass(s, -120, 6, 60, 40, 7)
    grass(s, 126, 6, 50, 30, 6)


def p_rocks_small(s):
    boulder(s, 46, -6, 110, 84)
    boulder(s, -48, 0, 130, 112, moss=(128, 150, 84))
    for x, w in ((-136, 42), (126, 50), (20, 34)):
        boulder(s, x, 8, w, w * .7, line=6)


def p_grass(s):
    grass(s, 0, 4, 190, 130, 15)


def bird(s, x, y, k, body, wing, belly, beak=GOLD, peck=False, flip=1):
    o = s.at(x, y, 0, k, flip)
    for q in (-6, 12):
        s.line([(q, -24), (q + 2, 0)], 5, INK, 1, 1)
    o2 = s.at(0, -40, 34 if peck else 0)
    s.shape(path([(-96, 2, 1), (-44, -22), (0, -38), (30, -66), (60, -58), (66, -34), (44, 6), (4, 22), (-40, 12)]), body, 7, [path([(-30, 14), (20, 0), (70, -44), (90, 30), (-30, 40)])], belly)
    s.shape(path([(-70, 2, 1), (-30, -18), (14, -20), (20, 2), (-16, 12)]), wing, 5.5)
    s.shape(np.array([(62, -52), (88, -40), (62, -34)], float), beak, 5)
    s.dot(50, -46, 8, col=WHITE)
    s.dot(52, -46, 4)
    s.M = o2
    s.M = o


def flock(s, *c, **k):
    for x, y, z, p, f in ((-150, -84, .8, 0, 1), (10, -96, .8, 1, -1), (150, -78, .82, 0, -1), (-90, 0, 1, 1, 1), (88, 0, 1, 0, -1)):
        bird(s, x, y, z, *c, peck=p, flip=f, **k)


def p_birds(s):
    flock(s, (146, 98, 62), (98, 62, 42), (236, 224, 200))


# ------------------------------------------------------------------------------------------------
# 소품: 산

def pine(s, w, h, n, trunk=40, snow=False):
    beam(s, 0, 2, 0, -h * .3, trunk, line=7.5)
    for i in range(n):
        t = i / max(n - 1, 1)
        y1, half = -h * (.14 + .6 * t), w / 2 * (1 - .64 * t)
        y0 = y1 - h * (.34 - .08 * t)
        m = 7 - int(t * 3)
        P = [(0, y0, 1)] + [(half * .55, (y0 + y1) / 2 + 8)]
        for k in range(m, -m - 1, -1):
            x = half * k / m
            P.append((x, y1 - (k / m) ** 2 * 14 + (20 if (k + m) % 2 == 0 else -6), 1))
        P += [(-half * .55, (y0 + y1) / 2 + 8)]
        p = path(P)
        s.shape(p, (66, 108, 64), 7.5, [path([(10, y0), (half * .3, y1 - 26), (-half * .5, y1 + 2), (half, y1 + 40), (half * 1.3, y0)])], (42, 74, 50))
        for _ in range(7 - int(t * 3)):
            x = s.r.uniform(-.6, .5) * half
            y = y1 - s.r.uniform(.15, .5) * (y1 - y0) * (1 - abs(x) / half)
            s.line([(x - 9, y - 9), (x, y + 2), (x + 8, y - 8)], 4)
        if snow:
            s.shape(path([(0, y0 - 3, 1), (half * .34, y0 + (y1 - y0) * .5), (half * .1, y0 + (y1 - y0) * .42), (-half * .1, y0 + (y1 - y0) * .56), (-half * .36, y0 + (y1 - y0) * .5)]), (240, 244, 248), 5)


def p_m_pine_big(s):
    pine(s, 330, 560, 4, 54)


def p_m_pine_small(s):
    pine(s, 220, 340, 3, 36, True)


def p_m_rocks_small(s):
    boulder(s, 92, -4, 120, 92)
    boulder(s, -40, 0, 160, 130)
    for x, w in ((-150, 54), (40, 60), (176, 40)):
        boulder(s, x, 10, w, w * .7, line=6)


def p_m_cave(s):
    """동굴 입구: 바위를 둘러 쌓은 검은 굴"""
    for x, y, w, h in ((-130, -130, 170, 150), (130, -120, 170, 150), (0, -190, 220, 140), (-190, 0, 170, 180), (190, 0, 170, 170)):
        boulder(s, x, y, w, h)
    s.shape(np.r_[[(-112, 0), (-112, -100)], ell(0, -100, 112, 104, n=24, t0=math.pi, t1=math.tau), [(112, 0)]], (16, 14, 18), 9)
    for x, y, w, h in ((-118, -84, 80, 84), (120, -80, 82, 86), (-76, -168, 90, 66), (4, -186, 100, 70), (86, -164, 92, 66), (-126, 4, 96, 90), (128, 4, 92, 86)):
        boulder(s, x, y, w, h, line=6.5)
    for x, w in ((-40, 44), (52, 36)):
        boulder(s, x, 8, w, w * .6, line=5.5)


def p_m_flag(s):
    """찢긴 깃발"""
    boulder(s, 30, 4, 70, 46, line=6)
    beam(s, 0, 0, -14, -330, 20)
    s.shape(path([(-4, -318, 1), (70, -300), (140, -322), (206, -304, 1), (184, -262), (214, -222, 1), (168, -230), (150, -196, 1), (112, -218), (60, -206), (0, -222, 1)]), RED, 7, [path([(70, -310), (96, -210), (60, -190), (230, -190), (230, -250), (130, -290)])], REDD)
    s.shape(ell(86, -262, 14, 12), (16, 14, 18), 4)
    s.hole(86, -262, 10)
    for y in (-304, -236):
        s.line([(-22, y), (-6, y + 5), (8, y)], 8, STRAW, 1, 1)
    boulder(s, -34, 8, 84, 54, line=6)


def goat(s, graze):
    fur, furd, hoof = (232, 226, 212), (190, 180, 160), (60, 52, 50)
    for x in (-82, -52, 46, 74):
        s.shape(rect(x - 10, -74, x + 10, 0), fur, 6, [rect(x - 12, -14, x + 12, 4)], hoof)
    s.shape(path([(-112, -140, 1), (-132, -172), (-96, -158), (-30, -152), (60, -160), (104, -150), (98, -88), (40, -58), (-60, -62), (-104, -84)]), fur, 7.5, [path([(-110, -80), (0, -72), (110, -110), (120, -30), (-110, -30)])], furd)
    hx, hy = (140, -58) if graze else (126, -206)
    if not graze:
        s.shape(path([(66, -150), (92, -210), (134, -206), (106, -110)]), fur, 7)
    else:
        s.shape(path([(70, -150), (104, -142), (150, -70), (114, -56), (80, -100)]), fur, 7)
    for k in (0, 16):
        s.shape(lock([(hx - 6 - k, hy - 22), (hx - 20 - k, hy - 66), (hx - 58 - k, hy - 82), (hx - 86 - k, hy - 54)], 24, root=.9, bulge=.1), (134, 118, 98), 6)
    s.shape(path([(hx - 30, hy - 24), (hx + 8, hy - 30), (hx + 50, hy + 4), (hx + 48, hy + 24), (hx + 8, hy + 22), (hx - 24, hy + 12)]), fur, 7)
    s.shape(lock([(hx + 18, hy + 20), (hx + 22, hy + 42), (hx + 12, hy + 62)], 24, root=.9, bulge=.2), fur, 5)
    s.shape(ell(hx - 32, hy - 4, 20, 9, .5), furd, 5.5)
    s.dot(hx + 10, hy - 6, 9, col=WHITE)
    s.dot(hx + 12, hy - 5, 4.5)
    if graze:
        grass(s, hx + 40, 4, 64, 34, 6, STRAW, STRAWD)


def p_m_goat(s):
    goat(s, False)


def p_m_goat_graze(s):
    goat(s, True)


def p_m_cairn(s):
    y = 4
    for w, h, x in ((170, 62, 0), (132, 52, -8), (112, 46, 10), (82, 38, -4), (54, 36, 4)):
        boulder(s, x, y, w, h)
        y -= h * .84


def twigs(s, w, h, n, col=(120, 88, 62), leaf=None):
    for i in range(n):
        t = (i + .5) / n * 2 - 1
        x1, y1 = t * w / 2, -h * (1 - .4 * t * t) * s.r.uniform(.8, 1)
        mx, my = x1 * .45, y1 * .5
        for cw, c in ((13, INK), (6, col)):
            r0 = s.r.get_state()
            s.line([(t * 20, 2), (mx, my), (x1, y1)], cw, c, 1, .3)
            for k in range(3):
                f = s.r.uniform(.45, .85)
                bx, by = x1 * f, y1 * f
                d = s.r.choice([-1, 1])
                ex, ey = bx + d * s.r.uniform(24, 46), by - s.r.uniform(26, 50)
                s.line([(bx, by), ((bx + ex) / 2 + d * 6, (by + ey) / 2 + 6), (ex, ey)], cw * .8, c, 1, .3)
                if leaf and cw < 10:
                    s.shape(ell(ex, ey, 11, 6, d * -.7), leaf, 4)
            if cw > 10:
                s.r.set_state(r0)


def p_m_dry_bush(s):
    twigs(s, 240, 170, 9, leaf=(196, 124, 60))


def p_m_signpost(s):
    beam(s, 0, 2, 4, -280, 26)
    for y, d in ((-236, 1), (-160, -1)):
        p = np.array([(-84 * d, y - 30), (84 * d, y - 34), (126 * d, y), (84 * d, y + 32), (-84 * d, y + 28)], float)
        s.shape(p, WOOD, 7, [rect(-140, y + 10, 140, y + 50)], WOODD)
        for k in (-10, 10):
            s.line([(-60 * d, y + k), (0, y + k + 3), (70 * d, y + k)], 4)
        s.dot(0, y - 18, 5)
        s.dot(2, y + 18, 5)
    grass(s, -22, 6, 60, 34, 6, STRAW, STRAWD)
    boulder(s, 34, 6, 56, 36, line=6)


def p_m_mine_cart(s):
    for x in np.linspace(-170, 170, 6):
        beam(s, x - 16, 6, x + 16, 6, 16)
    s.line([(-196, -6), (0, -6), (196, -6)], 15, INK, 1, 1)
    s.line([(-192, -6), (0, -6), (192, -6)], 6, ROCK, 1, 1)
    for x, y, w, h in ((-80, -196, 90, 62), (78, -196, 96, 66), (-4, -208, 110, 84)):
        boulder(s, x, y, w, h)
    s.shape(np.array([(-148, -212), (148, -212), (116, -56), (-116, -56)], float), WOOD, 8, [np.array([(70, -220), (40, -40), (170, -40), (170, -220)], float)], WOODD)
    for k in (1, 2):
        y = -212 + k * 52
        s.line(np.array([(-148 + k * 11, y), (148 - k * 11, y)]).repeat(4, 0), 5, INK, 1, 1)
    beam(s, -156, -212, 156, -212, 26, SLATE, SLATED)
    for k in (-1, 1):
        beam(s, k * 104, -206, k * 84, -58, 22, SLATE, SLATED)
        for y in (-180, -130, -84):
            s.dot(k * (104 - (-206 - y) / -148 * 20), y, 5, col=ROCKL)
        s.shape(ell(k * 78, -40, 36), SLATE, 8, [ell(k * 78 + 12, -28, 36)], SLATED)
        s.shape(ell(k * 78, -40, 11), ROCKL, 5)


def p_m_pickaxe_rock(s):
    boulder(s, 0, 0, 210, 150)
    beam(s, 18, -120, 150, -268, 20)
    s.shape(lock([(-58, -52), (-40, -130), (26, -176), (100, -184)], 34, tip=.2, root=.1, bulge=.5), SLATE, 7)
    s.shape(rect(-16, -18, 16, 16) + [30, -150], SLATED, 6)
    boulder(s, 116, 8, 60, 42, line=6)
    for x, y in ((-50, -62), (-72, -70)):
        s.line([(x, y), (x - 12, y - 16), (x - 20, y - 20)], 4)


def p_m_eagle(s):
    boulder(s, 0, 0, 170, 100)
    body, dark = (104, 72, 50), (70, 48, 38)
    for x in (-16, 20):
        for k in (-10, 0, 10):
            s.line([(x, -112), (x + k, -96)], 8, GOLD, 1, 1)
    s.shape(path([(-50, -60, 1), (-64, -140), (-46, -230), (0, -262), (44, -226), (52, -150), (20, -106), (-16, -108), (-30, -70, 1)]), body, 8, [path([(-70, -50), (-30, -130), (-10, -250), (-80, -250)])], dark)
    for i in range(4):
        s.line([(-44 + i * 12, -196 + i * 8), (-46 + i * 11, -150), (-38 + i * 12, -112)], 5)
    for x, y in ((14, -200), (30, -180), (12, -164), (30, -148)):
        s.line([(x - 8, y), (x, y + 7), (x + 8, y)], 4)
    s.shape(path([(-36, -250), (-22, -304), (20, -316), (50, -290), (48, -252), (30, -226, 1), (14, -240), (0, -222, 1), (-14, -238), (-30, -222, 1)]), (246, 242, 232), 7.5, [path([(-40, -220), (0, -246), (52, -262), (60, -210)])], (206, 200, 188))
    s.shape(path([(44, -290, 1), (82, -280), (84, -254, 1), (70, -264), (46, -262, 1)]), GOLD, 6)
    s.line([(10, -294), (26, -290), (42, -284)], 7)
    s.dot(28, -280, 6)


def p_m_stump(s):
    stump(s, (202, 176, 138))
    s.shape(np.array([(54, -112), (66, -168), (78, -138), (92, -180), (98, -100)], float), WOOD, 7)
    boulder(s, -132, 8, 54, 36, line=6)


def p_m_dry_grass(s):
    grass(s, 0, 4, 190, 130, 15, STRAW, STRAWD)


def p_m_birds(s):
    flock(s, (176, 178, 184), (128, 130, 138), (226, 226, 226), beak=(216, 130, 96))


# ------------------------------------------------------------------------------------------------
# 소품: 무덤

GRAVE, GRAVED, GRAVEL = (146, 146, 150), (98, 98, 106), (184, 184, 186)


def plinth(s, w, h=36):
    s.shape(rect(-w / 2, -h, w / 2, 0), GRAVE, 7.5, [rect(-w, -h * .45, w, 9), rect(w * .3, -h, w, 9)], GRAVED, [rect(-w, -h - 5, w, -h * .8)], GRAVEL)


def p_g_grave_round(s):
    s.shape(np.r_[[(-82, -30), (-82, -170)], ell(0, -170, 82, 82, n=24, t0=math.pi, t1=math.tau), [(82, -30)]], GRAVE, 8, [path([(30, 0), (52, -120), (36, -270), (120, -260), (120, 0)])], GRAVED, [path([(-66, -60), (-70, -180), (-30, -236), (-46, -170), (-52, -60)])], GRAVEL)
    for y, w in ((-176, 34), (-148, 42), (-120, 28)):
        s.line([(-w, y), (-w * .2, y + 3), (w * .5, y - 2), (w, y + 1)], 6)
    s.line([(66, -214), (40, -190), (50, -164), (34, -146)], 5)
    plinth(s, 220)
    grass(s, -104, 6, 60, 36, 7, (120, 124, 96), (84, 88, 72))


def p_g_grave_cross(s):
    p = np.array([(-26, -30), (-26, -176), (-84, -176), (-84, -226), (-26, -226), (-26, -290), (26, -290), (26, -226), (84, -226), (84, -176), (26, -176), (26, -30)], float)
    s.shape(p, GRAVE, 8, [rect(8, -300, 40, 0), rect(-99, -192, 99, -170)], GRAVED, [rect(-26, -290, -12, -30), rect(-84, -226, 84, -214)], GRAVEL)
    s.line([(-70, -226), (-56, -204), (-64, -190)], 5)
    s.line([(26, -110), (6, -96), (14, -74)], 5)
    plinth(s, 150, 34)
    o = s.at(0, 0)
    s.M = o
    grass(s, 84, 6, 60, 36, 7, (120, 124, 96), (84, 88, 72))


def p_g_grave_broken(s):
    o = s.at(0, -22, -9)
    s.shape(np.array([(-78, 10), (-82, -150), (-52, -176), (-20, -150), (4, -186), (30, -138), (52, -150), (80, -100), (80, 10)], float), GRAVE, 8, [path([(30, 20), (48, -80), (30, -200), (120, -200), (120, 20)])], GRAVED, [path([(-66, 0), (-70, -140), (-50, -164), (-52, 0)])], GRAVEL)
    for y, w in ((-112, 40), (-84, 34)):
        s.line([(-w, y), (0, y + 3), (w * .8, y)], 6)
    s.line([(4, -184), (-8, -140), (14, -104), (2, -66), (16, -36)], 5)
    s.M = o
    plinth(s, 206, 32)
    boulder(s, 122, 8, 74, 54, col=GRAVE, dark=GRAVED, light=GRAVEL)
    boulder(s, -116, 8, 44, 30, col=GRAVE, dark=GRAVED, light=GRAVEL, line=6)


def dead_tree(s, h, w, seed):
    bark, barkd = (96, 80, 76), (62, 50, 52)
    L = [path([(-w * .5, 4, 1), (-w * .26, -h * .1), (-w * .2, -h * .42), (-w * .12, -h * .55), (w * .14, -h * .55), (w * .2, -h * .4), (w * .28, -h * .1), (w * .56, 4, 1), (w * .1, -h * .03), (-w * .1, 2)])]
    def grow(x, y, a, n, k, d):
        ex, ey = x + math.cos(a) * n, y - math.sin(a) * n
        b = s.r.uniform(-.22, .22) * n
        L.append(lock([(x, y), ((x + ex) / 2 - math.sin(a) * b, (y + ey) / 2 - math.cos(a) * b), (ex, ey)], k, tip=.35 if d else .05, root=1, bulge=.05))
        if d:
            for q in ((-1, 1) if d > 1 or s.r.rand() < .7 else (s.r.choice([-1, 1]),)):
                grow(ex, ey, a + q * s.r.uniform(.3, .62), n * s.r.uniform(.6, .78), k * .55, d - 1)
    for a, n in ((2.45, .34), (1.9, .36), (1.25, .38), (.62, .34)):
        grow(w * .02 + math.cos(a) * w * .1, -h * .5, a, h * n * .8, w * .2, 3)
    s.group(L, bark, 7)
    s.poly(path([(w * .04, -h * .5), (w * .12, -h * .5), (w * .18, -h * .36), (w * .24, -h * .1), (w * .5, 0), (w * .12, -h * .06), (w * .06, -h * .26)]), barkd)
    s.shape(ell(-w * .03, -h * .3, w * .07, h * .045), (24, 18, 22), 5)
    for x, y in ((-.1, -.16), (.02, -.12), (-.12, -.42), (.06, -.44)):
        s.line([(x * w, y * h), (x * w + 4, y * h - h * .05), (x * w - 1, y * h - h * .1)], 4)


def p_g_dead_tree(s):
    dead_tree(s, 480, 220, 1)


def p_g_dead_tree_small(s):
    dead_tree(s, 330, 130, 2)


CROW = ((46, 46, 58), (30, 30, 40), (62, 62, 78))


def p_g_crow(s):
    bird(s, 0, 0, 1.7, *CROW, beak=(70, 66, 70))


def p_g_crow_branch(s):
    for w, c in ((34, INK), (20, (96, 80, 76))):
        s.line([(-170, -8), (-60, -26), (60, -18), (176, -34)], w, c, 1, .4)
        s.line([(-60, -26), (-110, -62), (-140, -66)], w * .6, c, 1, .3)
        s.line([(70, -20), (120, -4), (158, 4)], w * .55, c, 1, .3)
    bird(s, 0, -30, 1.4, *CROW, beak=(70, 66, 70))


def p_g_coffin(s):
    """관: 뚜껑이 비스듬히 열려 속이 검다"""
    s.shape(np.array([(-190, -96), (190, -96), (206, -70), (176, 0), (-176, 0), (-206, -70)], float), WOOD, 8, [rect(-220, -36, 220, 9)], WOODD)
    for x in (-110, -20, 90):
        s.line([(x - 40, -52), (x, -49), (x + 44, -53)], 4)
    s.shape(np.array([(-186, -98), (186, -98), (166, -124), (-166, -124)], float), (20, 16, 20), 7)
    o = s.at(-186, -104, -13)
    s.shape(np.array([(-6, -34), (20, -58), (360, -58), (392, -30), (388, 2), (-4, 2)], float), WOOD, 8, [rect(-20, -18, 420, 9)], WOODD, [rect(-9, -62, 420, -46)], (160, 112, 76))
    s.line([(40, -28), (160, -25), (320, -29)], 4)
    s.line([(160, -42), (230, -42)], 10, STRAW, 1, 1)
    s.M = o
    for x in (-150, 150):
        s.shape(rect(x - 12, -78, x + 12, -24), SLATE, 6)


def p_g_lantern(s):
    beam(s, -40, 2, -46, -330, 26, (92, 78, 74), (62, 50, 52))
    beam(s, -66, -306, 84, -312, 20, (92, 78, 74), (62, 50, 52))
    beam(s, -42, -246, 14, -300, 14, (92, 78, 74), (62, 50, 52))
    s.edge(ell(66, -284, 8, 16), 6)
    glow = (150, 232, 176)
    s.shape(np.array([(38, -240), (94, -240), (86, -166), (46, -166)], float), glow, 7, [ell(66, -192, 12, 20)], (232, 255, 226))
    s.line(np.array([(66, -240), (66, -166)]).repeat(4, 0), 5, INK, 1, 1)
    s.shape(np.array([(66, -276), (106, -240), (26, -240)], float), SLATE, 7)
    s.shape(rect(36, -168, 96, -152), SLATE, 6)
    for x, w in ((-84, 60), (4, 66)):
        boulder(s, x, 6, w, 40, col=GRAVE, dark=GRAVED, light=GRAVEL, line=6)


def p_g_skull_pile(s):
    for y, xs in ((-96, (-44, 44)), (-50, (-88, 0, 88)), (0, (-130, -44, 44, 130))):
        for x in xs:
            o = s.at(x, y, s.r.uniform(-14, 14))
            skull(s, 0, 0, 42)
            s.M = o
    o = s.at(0, -150, 5)
    skull(s, 0, 0, 44)
    s.M = o
    bone(s, -176, -10, -120, 2, 18)


def p_g_iron_fence(s):
    iron = (74, 74, 84)
    def bar(x0, y0, x1, y1, w):
        beam(s, x0, y0, x1, y1, w, iron, (46, 46, 54), 6)
    for k in (-1, 1):
        for y in (-128, -36):
            bar(k * 226, y, k * 26, y + (10 if y < -100 else 0), 13)
    for i, x in enumerate((-204, -150, -96, -42, 42, 96, 150, 204)):
        lean = {3: 22, 4: -14}.get(i, 0)
        h = 120 if i == 3 else 176
        bar(x, 2, x + lean, -h, 14)
        if i != 3:
            s.shape(np.array([(x + lean - 15, -h + 4), (x + lean, -h - 36), (x + lean + 15, -h + 4)], float), iron, 6)
    grass(s, -120, 6, 70, 36, 7, (120, 124, 96), (84, 88, 72))


def p_g_grave_mound(s):
    """무덤 봉분: 흙더미에 꽂힌 삽"""
    beam(s, 40, -70, 96, -240, 16)
    beam(s, 72, -246, 124, -230, 16)
    s.shape(path([(-176, 2, 1), (-130, -46), (-50, -88), (40, -90), (120, -48), (176, 2, 1)]), (112, 82, 64), 8, [path([(-10, 20), (40, -40), (60, -110), (190, -90), (190, 20)])], (80, 58, 48))
    s.shape(path([(6, -96, 1), (62, -76, 1), (46, -40), (14, -18), (-2, -52)]), ROCK, 7, [path([(30, -90), (26, -10), (80, -20), (80, -90)])], ROCKD)
    for x, y in ((-110, -22), (-70, -52), (-40, -24), (96, -26), (120, -10), (-8, -66)):
        s.line([(x - 10, y), (x, y - 6), (x + 10, y)], 4)
    for x in (-150, 156):
        boulder(s, x, 8, 40, 26, col=(112, 82, 64), dark=(80, 58, 48), light=(140, 106, 82), line=6)


def p_g_mushrooms(s):
    for x, h, w in ((54, 96, 86), (-62, 84, 80), (0, 150, 130), (98, 52, 50), (-108, 46, 46)):
        s.shape(path([(x - w * .13, -h * .7), (x - w * .17, -4), (x + w * .17, -4), (x + w * .13, -h * .7)]), BONE, 6.5, [rect(x + w * .02, -h, x + w, 9)], BONED)
        s.shape(path([(x - w / 2, -h * .62, 1), (x - w * .36, -h * .92), (x, -h * 1.06), (x + w * .36, -h * .92), (x + w / 2, -h * .62, 1), (x, -h * .54)]), (134, 72, 160), 7, [path([(x, -h * .5), (x + w * .2, -h * .8), (x + w * .3, -h * 1.1), (x + w, -h), (x + w, -h * .4)])], (92, 44, 116))
        for a, b, r in ((-.24, .78, .07), (.02, .92, .08), (.2, .74, .06)):
            s.dot(x + a * w, -h * b, r * w, r * w * .8, BONE)


def p_g_dead_bush(s):
    twigs(s, 230, 180, 9, (104, 86, 84))


def p_g_candles(s):
    s.shape(rect(-116, -60, 116, 0), GRAVE, 8, [rect(-130, -24, 130, 9), rect(70, -60, 130, 9)], GRAVED)
    s.shape(rect(-132, -84, 132, -56), GRAVEL, 7.5, [rect(-140, -66, 140, -50)], GRAVE)
    s.line([(-60, -56), (-48, -36), (-58, -14)], 5)
    for x, h in ((-66, 52), (0, 86), (64, 44)):
        s.shape(path([(x - 17, -84 - h, 1), (x + 17, -84 - h, 1), (x + 17, -84, 1), (x + 24, -80), (x - 24, -80), (x - 17, -84, 1)]), BONE, 6.5, [rect(x + 4, -200, x + 40, -70)], BONED)
        s.shape(path([(x - 17, -84 - h, 1), (x + 17, -84 - h, 1), (x + 12, -70 - h), (x + 3, -76 - h), (x - 6, -58 - h), (x - 14, -72 - h)]), WHITE, 4)
        fire(s, x, -84 - h, 26, 46, 5)


def p_g_pillar(s):
    s.shape(np.array([(-56, -40), (-56, -290), (-34, -270), (-12, -310), (16, -284), (34, -300), (56, -250), (56, -40)], float), GRAVE, 8, [rect(20, -320, 70, 0)], GRAVED, [rect(-50, -320, -34, 0)], GRAVEL)
    for x in (-30, -6, 20, 40):
        s.line([(x, -256), (x + 1, -150), (x, -52)], 5, INK, .6, .6)
    s.line([(-56, -190), (-30, -176), (-12, -196), (14, -180)], 5)
    s.shape(rect(-74, -62, 74, -34), GRAVEL, 7, [rect(-80, -44, 80, -30)], GRAVE)
    plinth(s, 180, 36)
    boulder(s, 108, 8, 66, 46, col=GRAVE, dark=GRAVED, light=GRAVEL, line=6)


def p_g_dead_grass(s):
    grass(s, 0, 4, 190, 130, 15, (150, 136, 118), (108, 96, 88))


def p_g_birds(s):
    flock(s, *CROW, beak=(70, 66, 70))


# ------------------------------------------------------------------------------------------------
# 날아가는 것 (오른쪽을 보고 난다, 가운데가 (0, -450))

def f_arrow(s, shaft=WOOD, shaftd=WOODD, tip=(196, 200, 206), tipd=(140, 146, 154), feather=RED, featherd=REDD):
    beam(s, -300, -450, 250, -450, 42, shaft, shaftd, 20)
    for k in (-1, 1):
        s.shape(np.array([(-350, -450 + k * 96), (-220, -450 + k * 90), (-150, -450 + k * 14), (-290, -450 + k * 14)], float), feather if k < 0 else featherd, 20)
    s.shape(np.array([(210, -546), (404, -450), (210, -354), (252, -450)], float), tip, 20, [rect(200, -450, 420, -340)], tipd)


def f_bone_arrow(s):
    """뼈 화살: 마디 진 뼈에 이빨 촉"""
    bone(s, -300, -450, 250, -450, 74, 20)
    s.shape(np.array([(226, -560), (410, -450), (226, -340), (278, -450)], float), BONE, 20, [rect(200, -446, 420, -330)], BONED)


def f_orb(s):
    """강령술사 혼불: 꼬리가 갈라진 보라 불덩이"""
    s.shape([(-380, -470, 1), (-200, -530), (-40, -610), (150, -640), (310, -540), (320, -380), (180, -270), (-20, -280), (-160, -340), (-330, -330, 1), (-210, -410), (-250, -450)], (138, 70, 232), 24, [path([(-120, -450), (40, -560), (210, -540), (240, -430), (130, -350), (-20, -370)])], (214, 176, 255))
    s.dot(130, -460, 52, 60, WHITE)


def f_pot(s):
    """투석대가 던지는 불솥"""
    fire(s, 0, -430, 560, 380, 20)
    bowl(s, 0, -120, 620, 360, line=22, foot=False)
    for x, y, w in ((-150, -450, 190), (140, -450, 200), (0, -470, 220)):
        boulder(s, x, y + 40, w, w * .8, col=(66, 60, 60), dark=(42, 38, 40), light=(104, 92, 88), line=18)


# ------------------------------------------------------------------------------------------------
# 그림 뽑기

CELL = 512            # Decor_*.png 한 칸 (UILayout.csv DecorCellPixels). 확대해도 도트가 뭉개지지 않게 크게 둔다
OUT_COLS = 6
FILL = 500            # 칸 안 그림의 긴 쪽 상한 (Decor.csv Size 는 이 칸이 전장에서 차지하는 크기)
# 칸 순서 = Decor.csv Cell. 글자면 AI/Approved 그림, 아니면 위의 그리기 함수
SHEETS = {
    "Decor_Forest.png": [p_bush_big, p_bush_small, p_hay, p_scarecrow, "Decor_Well.png", p_fence_long, p_fence_short, p_sheep, p_sheep_graze, p_chicken, p_flowers, p_stump,
                         "Decor_Cart.png", "Decor_Rock.png", p_rocks_small, "Decor_Tree.png", p_grass, p_birds],
    "Decor_Mountain.png": [p_m_pine_big, p_m_pine_small, "Decor_Rock.png:stone", p_m_rocks_small, "Decor_Rock.png:snow", p_m_cave, p_m_flag, p_m_goat, p_m_goat_graze, p_m_cairn, p_m_dry_bush, p_m_signpost,
                           p_m_mine_cart, p_m_pickaxe_rock, p_m_eagle, p_m_stump, p_m_dry_grass, p_m_birds],
    "Decor_Graveyard.png": [p_g_grave_round, p_g_grave_cross, p_g_grave_broken, p_g_dead_tree, p_g_dead_tree_small, p_g_crow_branch, p_g_crow, p_g_coffin, p_g_lantern, p_g_skull_pile, p_g_iron_fence, p_g_grave_mound,
                            p_g_mushrooms, p_g_dead_bush, p_g_candles, p_g_pillar, p_g_dead_grass, p_g_birds],
}
BUILDINGS = {"Vet": b_vet, "Gen": b_gen, "Depot": b_depot, "Bone": b_bone, "Drum": b_drum, "Cata": b_cata, "Chili": b_chili, "Garlic": b_garlic, "Bean": b_bean, "Onion": b_onion, "Pour": b_ladle_pot, "Den": c_den, "Nest": c_nest, "Tent": c_tent, "Spire": c_spire}


def drawn(draw, scale=1):
    s = Ink(sum(map(ord, draw.__name__)))
    draw(s)
    return s.out(scale)


def rock_tint(im, kind):
    """이끼 낀 바위 시안의 이끼를 맨돌(stone)이나 눈(snow)으로"""
    a = np.asarray(im).astype(float)
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    moss = np.clip((np.maximum(g - b, 0) - 18) / 22, 0, 1)[..., None] * (g[..., None] > 45)
    v = a[..., :3].mean(-1, keepdims=True)
    to = np.clip(v * 1.15 + 30, 0, 200) * np.ones(3) if kind == "stone" else np.clip(v * 1.1 + 128, 0, 250) * np.array([.96, .985, 1.0])
    a[..., :3] = a[..., :3] * (1 - moss) + to * moss
    return Image.fromarray(a.astype(np.uint8))


def prop(item):
    if not isinstance(item, str):
        return drawn(item)
    name, _, kind = item.partition(":")
    im = approved(name)
    return rock_tint(im, kind) if kind else im


def sheet(items):
    rows = -(-len(items) // OUT_COLS)
    out = Image.new("RGBA", (OUT_COLS * CELL, rows * CELL), (0, 0, 0, 0))
    for i, item in enumerate(items):
        im = prop(item)
        k = FILL / max(im.size)
        im = im.convert("RGBa").resize((max(1, round(im.width * k)), max(1, round(im.height * k))), Image.LANCZOS).convert("RGBA")
        out.alpha_composite(im, (i % OUT_COLS * CELL + (CELL - im.width) // 2, i // OUT_COLS * CELL + CELL - im.height))
    return out


def main():
    import compress_art
    if "preview" in sys.argv[1:]:
        big = Image.new("RGBA", (OUT_COLS * CELL, 3 * 3 * CELL), (170, 190, 140, 255))
        for i, items in enumerate(SHEETS.values()):
            big.alpha_composite(sheet(items), (0, i * 3 * CELL))
        path_ = os.path.join(ROOT, "Saved", "PixelTest", "Props.png")
        big.resize((big.width // 2, big.height // 2), Image.LANCZOS).convert("RGB").save(path_)
        print(path_)
        return
    for name, items in SHEETS.items():
        sheet(items).save(os.path.join(OUT_DIR, name))
        compress_art.compress_file(os.path.join(OUT_DIR, name))
        print("wrote", name, "(+ .dds)")


if __name__ == "__main__":
    main()
