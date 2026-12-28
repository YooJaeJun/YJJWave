# 새 쫄병 시안: 생성기 없이 선으로 직접 그린다 (굵기 일정한 검은 선, 단색, 명암 없음)
import numpy as np, cv2, math
S=4; N=300
INK=(18,18,18); WHITE=(255,255,255)
def spline(P,closed,n=26):
    P=np.array(P,float); m=len(P); out=[]
    rng=range(m) if closed else range(m-1)
    for i in rng:
        if closed: a,b,c,d=P[(i-1)%m],P[i],P[(i+1)%m],P[(i+2)%m]
        else: a,b,c,d=P[max(i-1,0)],P[i],P[i+1],P[min(i+2,m-1)]
        for t in np.linspace(0,1,n,endpoint=False):
            out.append(.5*((2*b)+(-a+c)*t+(2*a-5*b+4*c-d)*t*t+(-a+3*b-3*c+d)*t**3))
    if not closed: out.append(P[-1])
    return np.array(out)
def straight(P,closed):
    P=np.array(P,float); out=[]
    m=len(P)
    for i in range(m if closed else m-1):
        a,b=P[i],P[(i+1)%m]; k=max(2,int(np.hypot(*(b-a))/2))
        out+= [a+(b-a)*t for t in np.linspace(0,1,k,endpoint=False)]
    if not closed: out.append(P[-1])
    return np.array(out)
class Pen:
    def __init__(s,seed=1,w=8.5,size=N):
        s.c=np.zeros((size*S,size*S,4),np.uint8); s.r=np.random.RandomState(seed); s.w=w; s.M=np.eye(3)
    def tf(s,p):
        p=np.asarray(p,float); q=np.c_[p,np.ones(len(p))]@s.M.T; return q[:,:2]
    def wob(s,p,closed,amt=1.0):
        # 손떨림: 느린 물결만
        L=np.abs(np.diff(p,axis=0)).sum(); amt*=min(1,L/260)**1.5
        n=len(p); t=np.linspace(0,2*np.pi,n,endpoint=not closed); o=np.zeros((n,2))
        for k in (2,3,5):
            for a in (0,1): o[:,a]+=s.r.normal()*np.sin(k*t+s.r.rand()*6.28)*amt/k**.5
        return p+o
    def line(s,P,w=None,color=INK,closed=False,curve=True,wob=.6):
        p=spline(P,closed) if curve else straight(P,closed); p=s.tf(s.wob(p,closed,wob)); s.stroke(p,w or s.w,color,closed); return p
    def stroke(s,p,w,color,closed):
        if closed: p=np.r_[p,p[:1]]
        ph=s.r.rand()*6
        for i in range(len(p)-1):
            a,b=p[i],p[i+1]; k=max(1,int(np.hypot(*(b-a))*S/2))
            for t in np.linspace(0,1,k,endpoint=False):
                q=a+(b-a)*t; rr=w/2*(1+.07*math.sin(i*.09+ph))
                cv2.circle(s.c,(int(q[0]*S),int(q[1]*S)),int(rr*S),color+(255,),-1)
        cv2.circle(s.c,(int(p[-1][0]*S),int(p[-1][1]*S)),int(w/2*S),color+(255,),-1)
    def shape(s,P,fill=WHITE,w=None,curve=True,wob=.8,ink=INK):
        p=spline(P,True) if curve else straight(P,True); p=s.tf(s.wob(p,True,wob))
        cv2.fillPoly(s.c,[(p*S).astype(np.int32)],fill+(255,)); 
        if w!=0: s.stroke(p,w or s.w,ink,True)
        return p
    def dot(s,x,y,r,color=INK,ry=None):
        t=np.linspace(0,2*np.pi,40); p=s.tf(np.c_[x+r*np.cos(t),y+(ry or r)*np.sin(t)])
        cv2.fillPoly(s.c,[(p*S).astype(np.int32)],color+(255,))
    def push(s,ang=0,cx=0,cy=0,dx=0,dy=0,sx=1,sy=1):
        old=s.M; c,q=math.cos(ang),math.sin(ang)
        T=np.array([[1,0,cx+dx],[0,1,cy+dy],[0,0,1.]]); R=np.array([[c*sx,-q*sy,0],[q*sx,c*sy,0],[0,0,1]]); B=np.array([[1,0,-cx],[0,1,-cy],[0,0,1.]])
        s.M=old@T@R@B; return old
    def out(s):
        a=s.c.astype(np.float32); al=a[...,3:]/255; h=a.shape[0]//S
        pm=cv2.resize(a[...,:3]*al,(h,h),interpolation=cv2.INTER_AREA); A=cv2.resize(al,(h,h),interpolation=cv2.INTER_AREA)
        rgb=pm/np.maximum(A[...,None],1e-4); return np.dstack([np.clip(rgb,0,255),A*255]).astype(np.uint8)
def fist(p,x,y,r=9): 
    q=np.linspace(0,2*np.pi,9)[:-1]; p.shape(np.c_[x+r*np.cos(q),y+r*.9*np.sin(q)],w=7,wob=0)
def arm(p,a,b,c): p.line([a,b,c],wob=0); fist(p,*c)
def lidshield(p,x,y,rx=30,ry=46):
    q=np.linspace(0,2*np.pi,13)[:-1]; p.shape(np.c_[x+rx*np.cos(q),y+ry*np.sin(q)],POT); p.dot(x+4,y,8)
def bow(p,x,y):
    p.line([(x-6,y-58),(x+20,y-30),(x+26,y),(x+20,y+30),(x-6,y+58)],w=15,wob=.3); p.line([(x-6,y-58),(x+20,y-30),(x+26,y),(x+20,y+30),(x-6,y+58)],w=5,color=WOOD,wob=0); p.line([(x-6,y-58),(x-6,y+58)],w=4,curve=False,wob=0)
def mallet(p,x,y):
    p.line([(x,y+66),(x,y-60)],w=17,curve=False,wob=.2); p.line([(x,y+66),(x,y-60)],w=6,color=WOOD,curve=False,wob=0); p.shape([(x-34,y-96),(x+34,y-98),(x+36,y-52),(x-33,y-50)],WOOD,curve=False)
def shadow(p,x,w,y=272): p.dot(x,y,w,INK,4.5)
def leg(p,x,y0,x1,y1=268,toe=9): p.line([(x,y0),(x1,y1),(x1+toe,y1)],curve=False,wob=.3)
def legs(p,a,b,y0,st): 
    d=st
    leg(p,a,y0,a-d); leg(p,b,y0,b+d)
# --- 얼굴: 우리 쫄병의 서명 = 멀리 벌어진 점 눈(높이 짝짝이) + 앙다문 짧은 입
def face(p,x,y,gap=44,r=6.5,mood='idle',color=INK):
    if mood=='dead':
        for ex,ey in ((x-gap/2,y),(x+gap/2,y+3)):
            p.line([(ex-7,ey-7),(ex+7,ey+7)],w=6,curve=False,wob=.2); p.line([(ex-7,ey+7),(ex+7,ey-7)],w=6,curve=False,wob=.2)
        p.line([(x-8,y+25),(x,y+21),(x+9,y+25)],w=6.5); return
    p.dot(x-gap/2,y,r,color); p.dot(x+gap/2,y+3,r,color)
    if mood=='hit': p.shape([(x-3,y+16),(x+13,y+16),(x+15,y+33),(x-4,y+34)],fill=INK,w=4)
    else: p.line([(x-7,y+21),(x+3,y+20),(x+12,y+22)],w=6.5,color=color)
POT=(150,156,163); WOOD=(196,140,84); GREEN=(96,170,84)
def rgb(c): return c
