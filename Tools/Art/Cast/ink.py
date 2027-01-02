"""손으로 그리는 붓: 굵기가 살아 있는 선, 단색 덩어리, 그림자 한 단계. 좌표는 칸(760x720), 점 (x,y,1) 은 뾰족한 모서리"""
import numpy as np, cv2, math
S=4; W,H=900,860
INK=(20,18,20); WHITE=(255,255,255); GR=(206,208,214); POT=(150,156,163); POTD=(112,118,126); WOOD=(196,140,84); WOODD=(160,106,58)
RED=(222,44,40); REDD=(150,20,26); IRON=(58,60,68); IRONH=(104,108,118); STEEL=(232,236,240); YEL=(250,214,92); PUR=(138,70,232); PURD=(84,34,160); PURL=(196,150,255); GREEN=(96,170,84)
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
    def __init__(s,seed=1,w=9): s.c=np.zeros((H*S,W*S,4),np.uint8); s.w=w; s.M=np.array([[1,0,40],[0,1,110],[0,0,1.]]); s.r=np.random.RandomState(seed)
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
        from PIL import Image
        im=Image.fromarray(np.dstack([np.clip(pm/np.maximum(A[...,None],1e-4),0,255),A*255]).astype(np.uint8)); return im.crop(im.getbbox())
