"""홍도(붉은 대장) 그리기: 인물 그림(머리카락·망토는 물결 변형) + 관절 다리 + 식칼·고리·쫄병은 쫄병 펜. 1픽셀 = 쫄병 그림 단위 1

인물 세 장(눈 뜸·눈 감음·앞옷)은 Parts/Hongdo_*.png: 그림 AI 인물을 납작하게 누르고 다리를 지운 것, 알파를 곱한 채 저장.
draw.S 를 1 로 바꾸므로 bake.py 와 한 프로세스에서 같이 쓰지 않는다 (bake_hero.py 가 따로 돈다)."""
import math, os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import numpy as np, cv2
from functools import lru_cache
from PIL import Image
import draw; draw.S=1
import draw as D, kong_anim as K
from draw import INK,WHITE,POT
from kong_anim import key
LINE=8.5; RED=(222,24,30); GREY=(206,208,212); DARK=(58,58,64)
sin,cos,pi=math.sin,math.cos,math.pi
FPS=30; W,OX,OY,GY=1640,130,440,1090; U=.75; HIP0=np.array((632,590))*U; REST=np.array((992.,784.)); A0=-.178; FOOT=-480.
def arc(cx,cy,r,a,b): return [(cx+r*cos(math.radians(t)),cy+r*sin(math.radians(t))) for t in np.linspace(a,b,max(4,int(abs(b-a)/6)))]
def band(p,P,w,c,curve=True):
    q=p.tf(D.spline(P,False) if curve and len(P)>2 else np.array(P,float))
    for wide,col in ((w+2*LINE,INK),(w,c)):
        cv2.polylines(p.c,[np.round(q*16).astype(np.int32)],False,tuple(col)+(255,),int(round(wide)),cv2.LINE_8,4)
        for e in (q[0],q[-1]): cv2.circle(p.c,(int(e[0]),int(e[1])),int(round(wide/2)),tuple(col)+(255,),-1)
@lru_cache(None)
def layer(kind): return np.asarray(Image.open(os.path.join(HERE,'Parts','Hongdo_%s.png'%kind)))
PAD=80*U/2
def smooth(x,a,b): u=np.clip((x-a)/(b-a),0,1); return u*u*(3-2*u)
def body(s,P):
    P=(np.atleast_2d(np.array(P,float))*U-HIP0)*[s['sy']**-.6,s['sy']]; c,q=cos(s['lean']),sin(s['lean']); return np.c_[c*P[:,0]-q*P[:,1],q*P[:,0]+c*P[:,1]]+s['hip']
def cloth(s,im):
    # 되짚어 읽기: 화면 자리 → 몸 좌표 → 물결·들림·접힘을 되돌린 원본 자리
    yy,xx=np.mgrid[0:W,0:W].astype(np.float32); x=xx-OX-s['hip'][0]; y=yy-OY-s['hip'][1]; c,q=cos(s['lean']),sin(s['lean'])
    X=(c*x+q*y)/s['sy']**-.6+HIP0[0]; Y=(-q*x+c*y)/s['sy']+HIP0[1]
    lim=560*U; f=s['fold']; X=np.where(X<lim,lim-(lim-X)/f,X)
    d=np.clip((lim-X)/(500*U),0,1.3); ph=s['wind']
    Y=Y-(s['amp']*d**1.25*np.sin(2*pi*(1.15*d-ph)+Y*.0065)+s['lift']*d**1.35)
    X=X-s['amp']*.35*d*np.cos(2*pi*(1.15*d-ph)+Y*.0065)
    e=np.clip((Y-600*U)/(240*U),0,1.2)*smooth(X,540*U,620*U); X=X-(s['amp']*.55*np.sin(2*pi*(.7*e-ph)+1.)+s['hem'])*e**1.3
    n=s['nod']; edge=335*U+np.clip(lim-X,0,None)*.32; w=1-smooth(Y,edge-22,edge+14); cx,cy=645*U,322*U; a=-n*w; dx,dy=X-cx,Y-cy
    X,Y=cx+dx*np.cos(a)-dy*np.sin(a),cy+dx*np.sin(a)+dy*np.cos(a)
    return cv2.remap(im,(X+PAD).astype(np.float32),(Y+PAD).astype(np.float32),cv2.INTER_LINEAR,borderMode=cv2.BORDER_CONSTANT)
def over(dst,src):      # 둘 다 알파 곱한 float
    a=src[...,3:]/255; return dst*(1-a)+src
def pm(p): a=p.c.astype(np.float32); a[...,:3]*=a[...,3:]/255; return a
def pen(seed=1): p=D.Pen(seed,size=W); p.M=np.array([[1,0,OX],[0,1,OY],[0,0,1.]]); return p
def limb(p,A,B,ra,rb,c=INK):
    A,B=p.tf([A,B]); n=max(2,int(np.hypot(*(B-A))/2))
    for u in np.linspace(0,1,n): q=A+(B-A)*u; cv2.circle(p.c,(int(round(q[0])),int(round(q[1]))),int(round(ra+(rb-ra)*u)),c+(255,),-1)
def ik(A,B,l1,l2,side):
    d=B-A; L=np.hypot(*d); L=min(max(L,abs(l1-l2)+1),l1+l2-.5); u=d/(np.hypot(*d)+1e-6); a=(l1*l1-l2*l2+L*L)/(2*L); h=math.sqrt(max(0,l1*l1-a*a)); return A+u*a+side*h*np.array((u[1],-u[0]))
BOOT=(np.array([(601,893),(598,918),(599,944),(602,976),(614,980),(617,962),(622,984),(640,993),(668,998),(673,986),(656,962),(645,932),(640,893)],float)-(620,905))*U
def boot(p,ank,a):
    q=cv2.convexHull(BOOT.astype(np.float32)); P=D.rot if False else None; c,s_=cos(a),sin(a); T=lambda Q:np.array(Q)@np.array([[c,s_],[-s_,c]])+ank
    cv2.fillPoly(p.c,[np.round(p.tf(T(D.spline(BOOT,True,6)))).astype(np.int32)],INK+(255,)); p.line(T([(-4,4),(-16,10),(4,20)]),w=2.4,color=GREY,wob=0)
SOLE=np.array((22.,69.))
def legs(p,s):
    h1,h2=body(s,[(630,592),(706,566)])
    k=h2+88*np.array((cos(s['t2']),sin(s['t2']))); an=k+108*np.array((cos(s['k2']),sin(s['k2'])))
    limb(p,h2,k,26,22); limb(p,k,an,21,12); boot(p,an,s['b2'])
    c,q=cos(s['b1']),sin(s['b1']); an=np.array(s['foot'])-(SOLE[0]*c-SOLE[1]*q,SOLE[0]*q+SOLE[1]*c); 
    k=ik(h1,an,124,124,s.get('side',1)); limb(p,h1,k,28,20); limb(p,k,an,20,13); boot(p,an,s['b1'])
def cleaver(s,X,Y):
    c,q=cos(s['a']),sin(s['a']); X,Y=np.array(X,float),np.array(Y,float)*s['fy']; P=np.c_[c*X-q*Y,q*X+c*Y]+s['H']
    if s['turn'] is not None: m=s['turn'][0]; P[:,0]=m+(P[:,0]-m)*s['turn'][1]
    return P
def draw_cleaver(p,s):
    T=lambda P:cleaver(s,[x-1034 for x,_ in P],[y-911 for _,y in P])
    sh=lambda P,c,w=None:p.shape(T(P),c,w=w,curve=False,wob=0)
    sh([(150,846),(210,860),(700,860),(700,1070),(300,1080),(176,1058),(140,960)],WHITE); sh([(160,1006),(300,1034),(700,1024),(700,1070),(300,1080),(176,1058)],GREY,5)
    if s['gleam'] is not None:
        g=150+s['gleam']*560; sh([(g,866),(g+50,866),(g-10,1066),(g-60,1066)],(255,214,214),0) if 215<g<640 else None
    th=np.linspace(0,2*pi,24)[:-1]; p.shape(T(list(zip(222+22*np.cos(th),916+22*np.sin(th)))),RED,w=LINE,curve=False,wob=0)
    sh([(700,872),(1010,872),(1034,892),(1034,930),(1010,950),(700,950)],DARK)
    for x in (780,866,952):
        for r,c in ((13,INK),(6,WHITE)): cv2.fillPoly(p.c,[np.round(p.tf(T(list(zip(x+r*np.cos(th),911+r*np.sin(th)))))).astype(np.int32)],c+(255,))
def lay(H,x0=0.):      # 손잡이 높이가 정해졌을 때 칼 끝이 땅에 닿는 각도
    lo,hi=-.6,.3
    for _ in range(30):
        m=(lo+hi)/2; s=dict(a=m,fy=1,H=np.array(H),turn=None); y=cleaver(s,[176-1034,300-1034],[1058-911,1080-911])[:,1].max()
        if y>GY-4: lo=m
        else: hi=m
    return m
DEEP=(150,10,22); HOT=(255,92,66)
def sunspot(s):      # 해가 있는 자리 (고리 끝)
    cx,cy,r,a=s['halo']; b=math.radians(321+a); return np.array((cx+(r+78)*cos(b),cy+(r+78)*sin(b)+s.get('sundrop',0)))
def cloud(p,x,y,w,h):      # 옛 그림의 구름 띠: 둥근 끝이 층층이. 겉선을 한꺼번에 긋고 속을 채운다
    B=((.50,0,.40),(.20,-.45,.48),(-.14,-.25,.42),(-.46,.02,.34))
    for o,c in ((LINE,INK),(0,WHITE)):
        k=h*.31+o; p.shape([(x-w*.5,y-k),(x+w*.5,y-k),(x+w*.5,y+k),(x-w*.5,y+k)],c,w=0,curve=False,wob=0)
        for u in (-.5,.5): p.dot(x+u*w,y,k,c)
        for u,v,q in B: p.dot(x+u*w,y+v*h,h*q+o,c)
    for u,v,q in B[1:3]: p.line([(x+u*w-h*q*.55*cos(a),y+v*h+h*q*.55*sin(a)) for a in np.linspace(-2.7,.2,14)],w=4.5,wob=0)
def sun(p,s):
    """화투 해와 구름: 아래가 짙고 위가 밝은 붉은 해에 구름 띠 둘. 구름은 해를 늦게 따라온다 (drift, hongdo.py 가 채운다)"""
    k=s['sun']; x,y=sunspot(s); R=86*k
    if k<=.02: return
    p.dot(x,y,R); p.dot(x,y,R-LINE,DEEP)
    a=np.linspace(0,2*pi,72); v=np.c_[13*k+(R-9)*np.cos(a),-15*k+(R-9)*np.sin(a)]; v*=np.minimum(1,(R-LINE)/np.maximum(np.hypot(*v.T),1))[:,None]      # 밝은 쪽: 어긋난 원을 해 안으로 자른다
    p.shape(v+(x,y),RED,w=0,curve=False,wob=0)
    p.line([(x-60*k*cos(b),y+60*k*sin(b)) for b in np.linspace(3.5,4.9,20)],w=8*k,color=HOT,wob=0); p.dot(x-60*k*cos(5.15),y+60*k*sin(5.15),4.5*k,HOT)
    (ax,ay),(bx,by)=s.get('drift',((0,0),(0,0))); g=max(.5,min(k,1.15))
    cloud(p,x-38*k+ax,y+34*k+ay,118*g,40*g); cloud(p,x+56*k+bx,y-2*k+by,74*g,28*g)
def halo(p,s):
    cx,cy,r,a=s['halo']; seg=s['segs']
    for i,(u,v) in enumerate(((192,262),(276,306),(332,538))):
        P=np.array(arc(cx,cy,r,u+a,v+a)); 
        if seg: m=P.mean(0); dx,dy,b=seg[i]; P=(P-m)@np.array([[cos(b),sin(b)],[-sin(b),cos(b)]])+m+(dx,dy)
        band(p,P,20,WHITE)
    for i,u in enumerate((185,269)):
        P=np.array([arc(cx,cy,r-22,u+a,u+a+1)[0],arc(cx,cy,r+60,u+a,u+a+1)[0]])
        if seg: P=P+seg[3+i][:2]
        band(p,P,12,WHITE,curve=False)
    sun(p,s)
def soldier(p,s):
    x,y,sy,le=s['sx'],s['sg'],s['ssy'],s['sle']; o=p.M.copy()
    p.push(le,146,262,x-146,y-262,sy**-.7,sy); M=p.M.copy(); inv=np.linalg.inv(o)
    wd=lambda P:(np.c_[np.atleast_2d(np.array(P,float)),np.ones(len(np.atleast_2d(P)))]@(inv@M).T)[:,:2]
    p.M=o; hips=wd([(126,238),(166,238)])
    for h,(fx,fy,fa) in zip(hips,s['feet']): p.line([h,((h[0]+fx)/2+5,(h[1]+fy)/2),(fx,fy)],wob=0,curve=True); p.line([(fx,fy),(fx+14*cos(fa),fy+14*sin(fa))],curve=False,wob=0)
    p.M=M; K.seed(p,3); p.shape([(92,150),(110,108),(152,98),(190,122),(202,172),(188,226),(146,250),(104,240),(86,202)]); e=s['eye']; lx,ly=s['look']
    for ex,ey in ((140+lx,166+ly),(184+lx,169+ly)):
        L=lambda *P:p.line(P,w=6,curve=False,wob=0)
        if e=='dot': p.dot(ex,ey,7)
        elif e=='pinch': d=1 if ex<162 else -1; L((ex-7*d,ey-7),(ex+5*d,ey),(ex-7*d,ey+7))
        elif e=='dead': L((ex-7,ey-7),(ex+7,ey+7)); L((ex-7,ey+7),(ex+7,ey-7))
        elif e=='spin': p.line([(ex+(1+r)*cos(s['spin']+r),ey+(1+r)*sin(s['spin']+r)) for r in np.linspace(0,8.5,16)],w=4,wob=0)
    mx,my=165+lx*.7,188+ly*.7; m=s['mouth']
    if m=='flat': p.line([(mx-8,my),(mx+2,my-1),(mx+11,my+1)],w=6.5,wob=0)
    elif m=='grit': p.line([(mx-13,my+3),(mx-6,my-3),(mx,my+3),(mx+6,my-3),(mx+13,my+3)],w=6,curve=False,wob=0)
    elif m=='open': p.shape([(mx-8,my-4),(mx+10,my-4),(mx+12,my+11),(mx+1,my+16),(mx-9,my+10)],INK,w=4,wob=0)
    p.push(-.12+s['prot'],140,120,0,-s['plift']); p.shape([(72,140),(80,84),(112,56),(152,52),(188,74),(202,112),(206,138),(140,146)],POT); p.line([(56,143),(140,149),(222,140)],w=11,wob=0); p.line([(126,53),(128,38),(150,37),(153,52)],w=8,wob=0)
    p.M=o
    for sh,h,b in zip(wd([(92,190),(200,186)]),s['hands'],(-1,1)):
        h=np.array(h,float); d=h-sh; n=np.array((-d[1],d[0]))/(np.hypot(*d)+1e-6); p.line([sh,(sh+h)/2-n*b*10,h],wob=0); D.fist(p,*h)
def frame(s):
    p=pen(1); halo(p,s)
    if s['segs']: p.c[OY+GY+8:]=0          # 떨어진 고리 조각과 해는 땅 아래로 가라앉는다
    p.dot(s['shade'][0],GY+8,s['shade'][1],INK,9); draw_cleaver(p,s); 
    for f in s['fx']:
        if f[0]=='trail': p.shape(f[1],RED,curve=False,wob=0)
        if f[0]=='arc':
            _,cx,cy,r0,r1,a0,a1=f; n=np.linspace(0,1,30); q=[(cx+r1*cos(a0+(a1-a0)*u),cy+r1*sin(a0+(a1-a0)*u)) for u in n]+[(cx+(r1-(r1-r0)*sin(pi*u*.5)**.8)*cos(a0+(a1-a0)*u),cy+(r1-(r1-r0)*sin(pi*u*.5)**.8)*sin(a0+(a1-a0)*u)) for u in n[::-1]]; p.shape(q,RED,curve=False,wob=0)
    cv=pm(p); cv=over(cv,cloth(s,layer('shut' if s['shut'] else 'open').astype(np.float32)))
    p=pen(2); legs(p,s); cv=over(cv,pm(p)); cv=over(cv,cloth(s,layer('coat').astype(np.float32)))
    p=pen(3); soldier(p,s)
    for f in s['fx']:
        if f[0]=='puff': p.dot(f[1],f[2],f[3]); p.dot(f[1],f[2],max(0,f[3]-LINE*.8),(240,232,214))
        elif f[0]=='line': p.line([f[1],f[2]],w=f[3],color=f[4] if len(f)>4 else INK,curve=False,wob=0)
        elif f[0]=='star': K.star(p,*f[1:5],w=6)
        elif f[0]=='boom': K.star(p,f[1],f[2],f[3],f[4],WHITE,LINE,11,.62); K.star(p,f[1],f[2],f[3]*.55,f[4]+.2,RED,LINE*.8,9,.6)
        elif f[0]=='chip': p.shape(D_rot([(-9,-8),(10,-4),(2,11)],f[3],f[1],f[2]),DARK,w=5,curve=False,wob=0)
        elif f[0]=='flag':
            x,y,a=f[1:]; p.line([(x,y),(x+10*sin(a),y-92)],w=8,curve=False,wob=0); X,Y=x+10*sin(a),y-92; p.shape([(X,Y),(X+34,Y+8+8*sin(a*3)),(X+66,Y-2+10*sin(a*3+1)),(X+64,Y+36+10*sin(a*3+1)),(X+32,Y+46+8*sin(a*3)),(X,Y+38)],WHITE,w=6.5,curve=False,wob=0); D.fist(p,x,y)
    cv=over(cv,pm(p)); return cv
def D_rot(P,a,x,y): c,s=cos(a),sin(a); return [(x+c*u-s*v,y+s*u+c*v) for u,v in P]
def base():
    s=dict(hip=np.array((507.,511.)),lean=0.,sy=1.,wind=0.,amp=20.,lift=0.,hem=0.,nod=0.,fold=1.,shut=False,foot=None,b1=0.,t2=.31,k2=2.55,b2=.62,
      H=REST.copy(),a=A0,fy=1.,turn=None,gleam=None,halo=(500,450,372,0.),segs=None,sun=1.,shade=(500,410),
      sx=880.,sg=GY-4.,ssy=1.,sle=0.,feet=None,hands=None,eye='dot',look=(0,0),mouth='flat',prot=0.,plift=0.,spin=0.,fx=[])
    return s
def spine(s,X=FOOT): return cleaver(s,[X],[-51])[0]
def settle(s,ride=True):
    # 빈 칸 채우기: 대장 발은 칼등에, 쫄병 손은 자루에, 쫄병 발은 땅에
    if s['foot'] is None: s['foot']=spine(s)+(0,3)
    if s['hands'] is None: s['hands']=sorted(tuple(cleaver(s,[X],[30])[0]) for X in s.get('grip',(-190,-40)))
    if s['feet'] is None: s['feet']=[(s['sx']-22,s['sg']+4,0),(s['sx']+22,s['sg']+4,0)]
    return s
