"""베테랑·장군 뼈대: 몸·투구·무기·발은 행렬로, 목도리·깃털·술·콩나물은 마디마다 늦게 따라오는 용수철로 움직인다. 1 = ink.py 그림 단위"""
import math, numpy as np, cv2, ink
from ink import *
from kong_anim import key
def fist(p,x,y,r=19):
    p.shape(ell(x,y,r,r*.92),w=8); p.line([(x-r*.1,y-r*.5),(x+r*.45,y-r*.35)],5); p.line([(x,y+r*.05),(x+r*.5,y+r*.12)],5)
def egg(p,x,y,k=1,shade=True):
    P=[(x-92*k,y+6*k),(x-80*k,y-62*k),(x-34*k,y-108*k),(x+24*k,y-110*k),(x+74*k,y-66*k),(x+93*k,y+4*k),(x+78*k,y+74*k),(x+20*k,y+108*k),(x-42*k,y+104*k),(x-82*k,y+62*k)]
    p.shape(P,WHITE,w=10,shade=[[(x-140*k,y-90*k),(x-74*k,y-30*k),(x-58*k,y+40*k),(x-10*k,y+86*k),(x+80*k,y+92*k),(x+60*k,y+150*k),(x-120*k,y+150*k)]] if shade else None)
pi=math.pi; sin,cos=math.sin,math.cos
S=2; X0,Y0,VW,VH=-330,-330,1640,1150; GY=652; FPS=30; DUST=(238,226,198)
def Tr(x,y): return np.array([[1,0,x],[0,1,y],[0,0,1.]])
def Ro(a): c,q=cos(a),sin(a); return np.array([[c,-q,0],[q,c,0],[0,0,1.]])
def Sc(a,b): return np.diag([a,b,1.])
rad=math.radians
class Pen2(Ink):
    def __init__(s): s.c=np.zeros((VH*S,VW*S,4),np.uint8); s.w=9; s.cam=Tr(-X0,-Y0); s.M=s.cam; ink.S=S
    def to(s,M): s.M=s.cam@M; return s
    def shape(s,P,fill=WHITE,w=None,shade=None,sc=GR,hl=None,hc=WHITE,raw=False):
        p=np.asarray(P,float) if raw or isinstance(P,np.ndarray) else path(P); s.poly(p,fill); q=np.round(s.tf(p)*S).astype(np.int32)
        x0,y0=np.maximum(q.min(0)-2,0); x1,y1=q.max(0)+3
        for L,c in ((shade,sc),(hl,hc)):
            for h in L or []:
                h=h if isinstance(h,np.ndarray) else path(h); roi=s.c[y0:y1,x0:x1]
                if roi.size==0: continue
                a=np.zeros(roi.shape[:2],np.uint8); b=a.copy(); o=np.array([x0,y0],np.int32)
                cv2.fillPoly(a,[q-o],255); cv2.fillPoly(b,[np.round(s.tf(h)*S).astype(np.int32)-o],255); roi[(a&b)>0]=c+(255,)
        if w!=0: s.edge(p,w or s.w)
        return p
    def hole(s,x,y,r): cv2.fillPoly(s.c,[np.round(s.tf(ell(x,y,r))*S).astype(np.int32)],(0,0,0,0))
REST=dict(x=0.,bob=0.,lean=0.,sy=1.,sx=None,pang=0.,plift=0.,seat=0.,hand=None,a=None,bl=1.,world=False,two=False,front=False,eye='dot',lid=1.,look=(0.,0.),mouth='flat',f1=None,f2=None,loose=None,fx=(),smear=None,floor=690,wind=0.,fly=False,shake=0.,potoff=None,bare=0)
def body(s):
    sy=s['sy']; sx=s['sx'] or sy**-.7
    return Tr(400+s['x']+s['shake'],610-s['bob'])@Ro(s['lean'])@Sc(sx,sy)@Tr(-400,-610)
def headm(s,py):
    if s['potoff'] is not None: x,y,a=s['potoff']; return Tr(x,y)@Ro(a)@Tr(-392,-py)
    A=body(s)@[392,py,1]; f=.5+.5*s['sy']
    return Tr(A[0],A[1]-s['plift']+s['seat'])@Ro(s['lean']+s['pang'])@Sc(f**-.5,f)@Tr(-392,-py)
def weapon(s):
    if s['loose'] is not None: x,y,a=s['loose']; return Tr(x,y)@Ro(a)@Tr(0,-18)
    h=np.array([*s['hand'],1.]); h=h if s['world'] else body(s)@h
    return Tr(h[0],h[1])@Ro(s['a'])@Sc(1,s['bl'])@Tr(0,-18)
def springs(Ms,loop,L=7,k0=1500,k1=150,z=.36,lim=150,ref=(0,0),g=0):
    """마디 0 은 몸에 붙고 끝 마디로 갈수록 느리고 크게 따라온다"""
    Ms=np.array(Ms); n=len(Ms); out=np.zeros((n,L,3,3)); out[:,0]=Ms; sub=8; dt=1/FPS/sub; r=np.array([*ref,1.])
    for j in range(1,L):
        k=k0*(k1/k0)**((j-1)/(L-2)); c=2*z*math.sqrt(k); M=Ms[0].copy(); V=np.zeros((3,3))
        for rep in range(3 if loop else 1):
            for i in range(n):
                i1=(i+1)%n if loop else min(i+1,n-1); out[i,j]=M
                for q in range(sub):
                    T=Ms[i]+(Ms[i1]-Ms[i])*q/sub; V+=(k*(T-M)-c*V)*dt; M=M+V*dt
        for i in range(n):
            d=(out[i,j]-Ms[i])@r; m=math.hypot(d[0],d[1])
            if m>lim: out[i,j]=Ms[i]+(out[i,j]-Ms[i])*lim/m
    return out
def bend(C,Q,t,amp,ph,cyc=1.,n=1,fl=None):
    """가닥 C 의 가운데 줄을 마디 행렬과 바람으로 옮긴다 (결과는 화면 좌표)"""
    m=len(C); L=len(Q); o=[]
    for i,(x,y) in enumerate(C):
        u=i/(m-1); f=u*(L-1); a=int(min(f,L-2)); M=Q[a]+(Q[a+1]-Q[a])*(f-a); w=M@[x,y,1]
        d=np.array(C[min(i+1,m-1)],float)-C[max(i-1,0)]; d/=max(np.hypot(*d),1e-6); e=amp*u**1.3*sin(2*pi*(cyc*t-.8*u)+ph); X,Y=w[0]-d[1]*e,w[1]+d[0]*e; o.append((X,Y if fl is None or Y<fl-40 else fl-40*math.exp(-(Y-fl+40)/40)))
    return o
def potphys(st,loop,py,k=430.,c=13.,g=7600.,turn=.0062,cap=1000.,v0=0.):
    """투구: 얹혀 있을 뿐. 머리가 빨리 내려가면 뜨고 다시 만나면 통 튄다. 기울기는 용수철"""
    n=len(st); H=np.array([(body(s)@[392,py,1])[:2] for s in st]); sub=12; dt=1/FPS/sub; y=H[0,1]; vy=-v0; a=va=0.
    for r in range(4 if loop else 1):
        out=[]
        for i in range(n):
            j=(i+1)%n if loop else min(i+1,n-1); h=(i-1)%n if loop else max(i-1,0); V=(H[j]-H[i])*FPS; A=(V-(H[i]-H[h])*FPS)*FPS
            out.append((max(0,H[i,1]-y),float(np.clip(a,-.30,.30))))
            for q in range(sub):
                hy=H[i,1]+(H[j,1]-H[i,1])*q/sub; vy=max(vy+g*dt,-cap); y+=vy*dt
                if y>=hy:
                    rel=vy-V[1]; y=hy; vy=V[1]-(.32*rel if rel>110 else 0)
                    if rel>140: va+=rel*.0024
                va+=(-k*a-c*va-turn*np.clip(A[0],-9000,9000))*dt; a+=va*dt
    for i,(s,(l,a)) in enumerate(zip(st,out)):
        f=1 if loop else min(1,(n-1-i)/6); s['plift']+=min(l,95)*f; s['pang']+=a*f
    return st
def foot(p,s,hip,f,boot):
    B=body(s); h=(B@[*hip,1])[:2]; x,y,a=f
    if s['fly']: q=B@[x,y,1]; x,y=q[:2]; a+=s['lean']
    L=math.hypot(x-h[0],y-h[1]); sl=max(0,46-L)*.55; c,q=cos(a),sin(a); m=((h[0]+x)/2+sl+2,(h[1]+y)/2); p.to(np.eye(3))
    p.line([h,m,(x,y-4)],15,a=1,b=1)
    if boot: p.to(Tr(x,y)@Ro(a)); p.shape([(-16,-26,1),(14,-28,1),(34,-4),(30,5,1),(-17,5,1)],IRON,w=7)
    else: p.line([(x-3*c,y-3*q,1),(x+22*c,y+22*q,1)],14,a=1,b=.8)
def face(p,s,x,y):
    lx,ly=s['look']; x+=lx; y+=ly; e=s['eye']; mx,my=x-10+lx*-.3,y+45-ly*.3; m=s['mouth']
    if e=='dot': p.dot(x,y,11,max(2.6,12.5*s['lid']))
    elif e=='pinch': p.line([(x+12,y-12,1),(x-9,y,1),(x+12,y+12,1)],9,a=.8,b=.8)
    elif e=='dead': p.line([(x-11,y-11,1),(x+11,y+11,1)],9,a=.8,b=.8); p.line([(x-11,y+11,1),(x+11,y-11,1)],9,a=.8,b=.8)
    elif e=='spin': t0=s.get('spin',0); p.line([(x+(1.5+1.75*r)*cos(t0+r),y+(1.5+1.75*r)*sin(t0+r)) for r in np.linspace(0,9.5,14)],6,a=.9,b=.9)
    if m=='flat': p.line([(mx-19,my+4),(mx,my-5),(mx+20,my+2)],9)
    elif m=='grit': p.line([(mx-21,my+4,1),(mx-10,my-5,1),(mx,my+4,1),(mx+10,my-5,1),(mx+21,my+4,1)],8.5,a=.8,b=.8)
    elif m=='open': p.shape([(mx-14,my-10),(mx+17,my-12),(mx+22,my+12),(mx+3,my+24),(mx-15,my+12)],INK,w=5); p.poly(path([(mx-5,my+12),(mx+5,my+7),(mx+14,my+11),(mx+3,my+19)]),REDD)
    elif m=='wave': p.line([(mx-22,my),(mx-10,my-6),(mx,my+1),(mx+10,my+7),(mx+22,my)],8.5,a=.8,b=.8)
def arm(p,a,h,el=12):
    d=np.array(h)-a; n=np.array([-d[1],d[0]])/(np.hypot(*d)+1e-6); m=(np.array(a)+h)/2+n*el; p.to(np.eye(3)).line([tuple(a),tuple(m),tuple(h)],14,a=1,b=1)
def fx(p,s,back):
    p.to(np.eye(3))
    for f in s['fx']:
        if f[0]=='dust' and not back: p.dot(f[1],f[2],f[3],f[3]*.82,col=DUST)
        elif f[0]=='line' and not back: p.line([(*f[1],1),(*f[2],1)],f[3],a=.25,b=.25)
        elif f[0]=='lineb' and back: p.line([(*f[1],1),(*f[2],1)],f[3],a=.25,b=.25)
        elif f[0]=='star' and back==(f[5]<0):
            x,y,r,a=f[1:5]; p.shape([(x+(r if i%2==0 else r*.45)*sin(a+i*pi/5),y-(r if i%2==0 else r*.45)*cos(a+i*pi/5),1) for i in range(10)],YEL,w=6)
def dust(s,g,last,x,far,r,n=4):
    if 0<=g<last:
        e=1-(1-g/last)**2.2; L=[]
        for d in (-1,1):
            for i in range(n): z=1-i*.24; L.append(('dust',x+d*(20+far*e*z),GY-8-(26+14*(i%2))*e*z,r*z*(1-g/last)**.75+.5))
        s['fx']=tuple(s['fx'])+tuple(L)
def crack(s,g,x,last=12,k=1.):
    if 0<=g<last:
        w=13*(1-g/last)+2; u=min(1,(g+1)/2.5)*k; L=[]
        for P in (((0,2),(64,-7),(128,9)),((0,2),(-58,12),(-112,0)),((64,-7),(96,-34)),((-58,12),(-82,30))):
            Q=np.array(P,float)*u
            for a,b in zip(Q,Q[1:]): L.append(('line',(x+a[0],GY+4+a[1]),(x+b[0],GY+4+b[1]),w))
        s['fx']=tuple(s['fx'])+tuple(L)
def burst(s,g,x,y,R=90,n=9,last=5,a0=0.):
    """부딪힌 자리: 먹 금이 부챗살로 튄다"""
    if 0<=g<last:
        r0,r1=R*(.34+.30*g),R*(1.25+.30*g); L=[]
        for i in range(n): a=a0+2*pi*i/n+.13*(i%3); z=1 if i%2 else .66; L.append(('lineb',(x+r0*cos(a),y+r0*sin(a)),(x+r1*z*cos(a),y+r1*z*sin(a)),13*(1-g/last)+2))
        s['fx']=tuple(s['fx'])+tuple(L)
def finish(p): return p.c

def actor(U,stride,wide,frame):
    """bake.py 가 인형처럼 다루게: 그림 좌표 (땅 y 270, 가운데 x 146) 로 읽히는 자리와 배율. U = 그림 1 이 전장 얼마, stride = 걷기 한 바퀴에 가는 길이"""
    world=62/236
    class Actor:
        S=world/U*globals()['S']; ox=(400-X0)*U/world-146; oy=(656-Y0)*U/world-270; w=wide*U/world; m={}
        def spread(self): return stride*U/40
    def draw(s):
        # 부딪힌 금은 게임 효과가 따로 그린다
        s=dict(s); s['fx']=tuple(f for f in s['fx'] if f[0]!='lineb'); return frame(s)
    Actor.frame=staticmethod(draw); return Actor
