# 냄비콩 애니메이션: 뼈대(몸 눌림·휨·기울기, 발, 손, 무기) + 냄비 투구는 물리로 따로 논다
import sys, math, numpy as np
from draw import *
FPS=30; SIZE=560; OX,OY=130,230; GROUND=268.; BX,BY=146.,250.
pi=math.pi; sin,cos=math.sin,math.cos
def ease(k,u):
    if k=='l': return u
    if k=='i': return u*u*u
    if k=='o': return 1-(1-u)**3
    if k=='b': return 1+2.7*(u-1)**3+1.7*(u-1)**2      # 지나쳤다 돌아옴
    if k=='e': return 1 if u>=1 else 1-2**(-9*u)*cos(u*pi*4.2)  # 출렁이며 멎음
    return u*u*(3-2*u)
def key(t,*ks):
    # ks = (때, 값, 그 값으로 들어가는 방식)
    if t<=ks[0][0]: return np.array(ks[0][1],float)
    for a,b in zip(ks,ks[1:]):
        if t<=b[0]:
            u=ease(b[2] if len(b)>2 else 's',(t-a[0])/(b[0]-a[0])); return np.array(a[1],float)+(np.array(b[1],float)-np.array(a[1],float))*u
    return np.array(ks[-1][1],float)
def base():
    return dict(x=0.,bob=0.,lean=0.,sy=1.,sx=None,bend=0.,hand=(76.,206.),ba=-.45,elbow=6.,eye='dot',lid=1.,look=(0.,0.),mouth='flat',
        f1=(118.,268.,0.),f2=(168.,268.,0.),flocal=False,seat=0.,seata=0.,pot=None,bat=None,two=False,fx=[],pang=0.,plift=0.,shw=1.)
def B(s,P):
    P=np.atleast_2d(np.array(P,float)); sy=s['sy']; sx=s['sx'] or 1/sy**.8
    h=(BY-P[:,1])/150.
    x=(P[:,0]-BX)*sx+s['bend']*np.sign(h)*h*h*46; y=-(BY-P[:,1])*sy
    c,q=cos(s['lean']),sin(s['lean']); return np.c_[BX+s['x']+c*x-q*y, BY-s['bob']+q*x+c*y]
def rot(P,a,cx,cy,dx=0,dy=0):
    P=np.atleast_2d(np.array(P,float))-[cx,cy]; c,q=cos(a),sin(a); return np.c_[c*P[:,0]-q*P[:,1]+cx+dx,q*P[:,0]+c*P[:,1]+cy+dy]
POTP=[(72,140),(80,84),(112,56),(152,52),(188,74),(202,112),(206,138),(140,146)]; RIM=[(56,143),(140,149),(222,140)]; KNOB=[(126,53),(128,38),(150,37),(153,52)]
BATP=np.array([(-7,16),(-15,-52),(-12,-78),(4,-84),(17,-74),(16,-50),(7,16)],float)
def seed(p,n): p.r=np.random.RandomState(n)      # 부위마다 같은 손떨림 → 선이 장마다 바뀌지 않는다
def draw_pot(p,T):
    seed(p,5); p.shape(T(POTP),POT); seed(p,6); p.line(T(RIM),w=11); seed(p,7); p.line(T(KNOB),w=8)
def draw_bat(p,hx,hy,a):
    seed(p,8); p.shape(rot(BATP,a,0,0,hx,hy),WOOD)
def draw_foot(p,s,hip,f,knee):
    x,y,a=f; c,q=cos(a),sin(a); h=B(s,[hip])[0]
    if s['flocal']: x,y=B(s,[(x,y)])[0]; c,q=cos(a+s['lean']),sin(a+s['lean'])
    L=math.hypot(x-h[0],y-h[1]); sl=max(0,34-L)*.45*knee; m=((h[0]+x)/2+sl,(h[1]+y)/2)
    p.line([h,m,(x,y)],wob=0); p.line([(x,y),(x+10*c,y+10*q)],curve=False,wob=0)
def star(p,x,y,r,a=0,fill=(244,196,72),w=4.5,n=5,inner=.45):
    P=[(x+(r if i%2==0 else r*inner)*sin(a+i*pi/n),y-(r if i%2==0 else r*inner)*cos(a+i*pi/n)) for i in range(2*n)]; p.shape(P,fill,w=w,curve=False,wob=0)
def grip(s):
    # 어깨는 손을 따라 몸 둘레를 돈다 → 팔이 얼굴을 가로지르지 않는다. 두 번째 손은 첫 손 바로 위
    v=min(1,max(0,(s['hand'][0]-90)/120)); H=B(s,[s['hand']])[0]; return (100+84*v,194+20*v),rot([(0,-14)],s['ba'],0,0,*H)[0]
def arm2(p,s):
    SH,g=grip(s); v=(SH[0]-100)/84; C=B(s,[(SH[0]+4-8*v,SH[1]+14)])[0]; p.line([C,((C[0]+g[0])/2+8,(C[1]+g[1])/2+10),g],wob=0)
def frame(s):
    p=Pen(1,size=SIZE); p.M=np.array([[1,0,OX],[0,1,OY],[0,0,1.]])
    sh=62*s['shw']*max(.45,1-max(0,s['bob'])/170); 
    if sh>0: p.dot(BX-6+s['x']+s.get('shx',0),272,sh,INK,4.5)
    if s.get('potsh'): p.dot(s['pot'][0],272,s['potsh'],INK,4.5)
    for f in s['fx']:
        if f[0]=='starb': star(p,*f[1:])
    hp=s.get('hips',(122,164)); draw_foot(p,s,(hp[1],236),s['f2'],1); draw_foot(p,s,(hp[0],236),s['f1'],1)
    seed(p,3); p.shape(B(s,[(92,150),(110,108),(152,98),(190,122),(202,172),(188,226),(146,250),(104,240),(86,202)]))
    lx,ly=s['look']; E=[(180+lx,168+ly),(136+lx,150+ly)]
    for i,(ex,ey) in enumerate(E):
        if i==1 and s['pot'] is None and s['plift']<4: continue
        if s['eye']=='dot':
            q=np.linspace(0,2*pi,24)[:-1]; r=7.5; P=B(s,np.c_[ex+r*np.cos(q)*(1+.25*(1-s['lid'])),ey+max(.28,s['lid'])*r*np.sin(q)]); cv2.fillPoly(p.c,[(p.tf(P)*S).astype(np.int32)],INK+(255,))
        elif s['eye']=='pinch': d=1 if i==0 else -1; p.line(B(s,[(ex+8*d,ey-8),(ex-6*d,ey),(ex+8*d,ey+8)]),w=6.5,curve=False,wob=0)
        elif s['eye']=='dead': p.line(B(s,[(ex-7,ey-7),(ex+7,ey+7)]),w=6.5,curve=False,wob=0); p.line(B(s,[(ex-7,ey+7),(ex+7,ey-7)]),w=6.5,curve=False,wob=0)
        elif s['eye']=='spin':
            a0=s.get('spin',0); P=[(ex+(1.2+r*1.15)*cos(a0+r*1.0),ey+(1.2+r*1.15)*sin(a0+r*1.0)) for r in np.linspace(0,9.5,16)]; p.line(B(s,P),w=4,wob=0)
    m=s['mouth']; mx,my=162+lx*.7,198+ly*.7
    if m=='flat': p.line(B(s,[(mx-12,my+1),(mx,my-1),(mx+13,my+2)]),w=7,wob=0)
    elif m=='grit': p.line(B(s,[(mx-14,my+3),(mx-7,my-3),(mx,my+3),(mx+7,my-3),(mx+14,my+3)]),w=6.5,curve=False,wob=0)
    elif m=='open': p.shape(B(s,[(mx-9,my-6),(mx+12,my-7),(mx+15,my+10),(mx+2,my+17),(mx-10,my+9)]),INK,w=4,wob=0)
    elif m=='wave': p.line(B(s,[(mx-15,my),(mx-7,my-4),(mx,my+1),(mx+7,my+5),(mx+15,my)]),w=6.5,wob=0)
    if s['two'] and s['hand'][0]<150: arm2(p,s)      # 뒤로 젖힌 동안 앞팔은 냄비 뒤로
    # 냄비 투구
    if s['pot'] is None:
        A=B(s,[(140,146)])[0]; sl=s['lean']+s['bend']*.5
        def T(P):
            P=rot(P,-.12,140,120); P=np.array(P,float); f=.5+.5*s['sy']; P[:,1]=146+(P[:,1]-146)*f; P[:,0]=140+(P[:,0]-140)/f**.6
            return rot(P,sl+s['pang']+s['seata'],140,146,A[0]-140,A[1]-146-s['plift']+s['seat'])
        draw_pot(p,T)
    else:
        x,y,a=s['pot']; draw_pot(p,lambda P:rot(P,a,140,120,x-140,y-120))
    # 무기와 팔
    if s['bat'] is None:
        H=B(s,[s['hand']])[0]; sm=s.get('smear')
        if sm is not None and len(sm)>2:
            o=[q[0] for q in sm]; i=[q[1] for q in sm][::-1]; p.shape(np.array(o+i[1:]),(238,206,160),w=5,curve=False,wob=0)
        SH,g=grip(s)
        if s['two'] and s['hand'][0]>=150: arm2(p,s)
        draw_bat(p,H[0],H[1],s['ba']); C=B(s,[SH])[0]
        d=np.array(H)-C; n=np.array([-d[1],d[0]])/(np.hypot(*d)+1e-6); M=(C+H)/2+n*s['elbow']; seed(p,9); p.line([C,M,H],wob=0); fist(p,*H)
        if s['two']: fist(p,*g)
    else: draw_bat(p,*s['bat'])
    for f in s['fx']:
        if f[0]=='star': star(p,*f[1:])
        elif f[0]=='puff': p.dot(f[1],f[2],f[3],INK); p.dot(f[1],f[2],max(0,f[3]-4),(240,232,214)) 
        elif f[0]=='line': p.line([f[1],f[2]],w=f[3],curve=False,wob=0)
        elif f[0]=='burst': star(p,f[1],f[2],f[3],f[4],WHITE,6,8,.5)
    return p.out()
def physics(st,loop,k=520.,c=17.,g=6200.,turn=.011,pre=4,v0=0.,cap=700.):
    # 냄비: 머리 위에 얹혀 있을 뿐이다. 머리가 빨리 내려가면 뜨고, 다시 만나면 통 튀고 앉는다. 기울기는 용수철
    n=len(st); H=np.array([B(s,[(140,120)])[0] for s in st]); sub=12; dt=1/FPS/sub
    y=H[0,1]; vy=0.; a=va=0.; b=vb=0.
    out=None
    for r in range(pre if loop else 1):
        out=[]
        for i in range(n):
            j=(i+1)%n if loop else min(i+1,n-1); h=(i-1)%n if loop else max(i-1,0)
            V=(H[j]-H[i])*FPS; V0=(H[i]-H[h])*FPS; A=(V-V0)*FPS
            if not loop and i==0 and v0: vy=-v0
            for q in range(sub):
                hy=H[i,1]+(H[j,1]-H[i,1])*q/sub; vy=max(vy+g*dt,-cap); y+=vy*dt
                if y>=hy: 
                    rel=vy-V[1]; y=hy; vy=V[1]-(.34*rel if rel>70 else 0)
                    if rel>90: va+=rel*.004*(1 if q%2 else -1)
                va+=(-k*a-c*va-turn*A[0]*3.2)*dt; a+=va*dt
                vb+=(-430*b-13*vb-.012*A[0]*3)*dt; b+=vb*dt
            s=st[i]; out.append((max(0,H[i,1]-y),float(np.clip(a,-.30,.30)),float(np.clip(b,-.5,.5))))
    for i,(s,(l,a,b)) in enumerate(zip(st,out)):
        f=1 if loop else min(1,(n-1-i)/5); s['plift']+=l*f; s['pang']+=a*f; s['bend']+=b*f; s['x']+=s.get('shake',0)
    return st
# ---------------------------------------------------------------- 대기: 숨쉬다 냄비가 눈을 덮고, 콩 뛰어 다시 올린다
def idle(n=84):
    st=[]
    for t in range(n):
        s=base(); u=2*pi*t/42
        hop=key(t,(0,0),(50,0),(55,1,'s'),(56.5,1),(58,0,'i')); 
        s['sy']=1+.022*sin(u)*(1-hop)
        s['sy']*=float(key(t,(0,1),(50,1),(55,.86),(57,1.13,'o'),(61,1.03),(63,.87,'i'),(67,1.05,'o'),(72,.99),(78,1)))
        s['bob']=float(key(t,(0,0),(55.5,0),(59.5,30,'o'),(63,0,'i')))
        s['seat']=float(key(t,(0,0),(14,0),(44,17),(56,18),(59,0,'o'))); s['seata']=float(key(t,(0,0),(14,0),(44,.13),(56,.14),(59,0,'o')))
        s['look']=(float(key(t,(0,0),(22,0),(26,5),(38,5),(42,0))),float(key(t,(0,0),(40,0),(44,-5),(55,-5),(59,0),(63,3),(68,0))))
        s['lid']=float(key(t,(0,1),(8,1),(10,.1),(12,1),(66,1),(68,.1),(70,1),(72,.1),(74,1)))
        s['hand']=(76+1.5*sin(u-.7),206-2*sin(u-.7)-float(key(t,(0,0),(55,0),(58,-7),(61,9),(64,-5),(70,0)))); s['ba']=-.45+.05*sin(u-1.2)+float(key(t,(0,0),(52,0),(56,.16),(60,-.22),(64,.2),(69,-.07),(75,0)))
        if s['bob']>1: d=s['bob']; s['f1']=(120,268-d*.86,.35); s['f2']=(166,268-d*.86,.35)
        s['mouth']='flat'; 
        if 63<=t<70: g=(t-63)/7; s['fx']+= [('puff',96-16*g,266-4*g,7*(1-g)+1),('puff',192+16*g,266-4*g,7*(1-g)+1)]
        st.append(s)
    return physics(st,True)
# ---------------------------------------------------------------- 걷기: 뒤꿈치 딛기 → 눌림 → 지나가기 → 솟음, 좌우 뒤뚱
def step(ph,cx,L=23,H=19):
    ph%=1
    if ph<.5: u=ph*2; return (cx+L-2*L*u,268,float(key(u,(0,-.42),(.16,0,'o'),(.72,0),(1,.55,'i'))) if True else 0)
    u=(ph-.5)*2; return (cx-L+2*L*(u*u*(3-2*u)),268-H*sin(pi*min(1,u*1.04))**.85*(1-.25*u),.75*(1-u)**1.5-.42*u**2)
def walk(n=24):
    st=[]
    for t in range(n):
        ph=t/n; s=base(); w=4*pi*ph
        s['hips']=(136,152); s['f1']=step(ph,137,38,21); s['f2']=step(ph+.5,147,38,21)
        s['bob']=11+7*cos(w-4*pi*.30); s['sy']=1+.062*cos(w-4*pi*.27); s['lean']=.075+.062*sin(2*pi*ph+.5)
        s['x']=2.5*sin(2*pi*ph+.4)
        s['hand']=(77+13*sin(2*pi*ph-.35),204-5*cos(w-4*pi*.36)); s['ba']=-.4+.26*sin(2*pi*ph-1.1)+.06*cos(w-4*pi*.42); s['elbow']=6+4*sin(2*pi*ph)
        s['look']=(0,-2.2*cos(w-4*pi*.37)); st.append(s)
    return physics(st,True)
# ---------------------------------------------------------------- 공격: 움츠림 → 부들부들 → 펄쩍 내려치기 → 멈칫 → 튕김 → 냄비 고쳐 앉기
HITAT=16
def attack(n=36):
    st=[]
    def hb(t):
        h=key(t,(0,(76,206)),(4,(80,212)),(9,(58,152),'s'),(13,(62,108),'o'),(14.2,(118,34),'i'),(15.2,(214,78),'l'),(16,(232,176),'l'),(17,(230,164),'o'),(18.5,(232,177),'i'),(21,(231,175)),(26,(168,216)),(31,(74,203),'s'),(36,(76,206)))
        a=float(key(t,(0,-.45),(4,-.30),(9,-1.2),(13,-1.5,'o'),(14.2,-.25,'i'),(15.2,.95,'l'),(16,1.92,'l'),(17,1.62,'o'),(18.5,1.9,'i'),(21,1.86),(26,.75),(30.5,-.68,'s'),(36,-.45)))
        return h,a
    for t in range(n):
        s=base(); tr=float(key(t,(0,0),(8,0),(10,1),(13,1),(13.6,0)))
        s['lean']=float(key(t,(0,0),(4,.05),(10,-.25),(13,-.30,'o'),(15,.16,'i'),(16,.36,'l'),(21,.33),(27,.03),(30.5,-.05),(36,0)))
        s['sy']=float(key(t,(0,1),(4,1.03),(10,.87),(13,.83,'o'),(14.6,1.24,'o'),(16,.78,'i'),(17.3,.86,'o'),(18.6,.80),(21,.84),(26,1.07),(31,.985),(36,1)))
        s['x']=float(key(t,(0,0),(4,2),(10,-9),(13,-12,'o'),(16,26,'i'),(21,26),(29,0),(36,0))); s['shake']=tr*2*(1 if t%2 else -1)
        s['bob']=float(key(t,(0,0),(13,0),(14.7,24,'o'),(16,0,'i'),(36,0)))
        s['hand'],s['ba']=hb(t); s['two']=8<=t<25; s['elbow']=float(key(t,(0,6),(9,-10),(13,-12),(16,8),(36,6)))
        s['f1']=tuple(key(t,(0,(118,268,0)),(13,(116,268,0)),(14.6,(122,254,.8)),(16,(124,265,.62)),(21,(124,265,.6)),(27,(118,268,0)),(36,(118,268,0))))
        s['f2']=tuple(key(t,(0,(168,268,0)),(8,(168,268,0)),(12,(176,248,-.5)),(14.6,(200,240,-.45)),(16,(208,268,0),'i'),(22,(208,268,0)),(25,(188,256,.3)),(28,(168,268,0)),(36,(168,268,0))))
        s['lid']=float(key(t,(0,1),(3,1),(6,.42),(13,.35),(14,1.25))) if t<16 else float(key(t,(23,1),(30,1),(31.5,.1),(33,1)))
        s['eye']='pinch' if 16<=t<21 else 'dot'; s['mouth']='grit' if 6<=t<14 else 'open' if 14<=t<21 else 'flat'
        if 14<=t<=16:  # 휘두른 자국: 장과 장 사이를 잇는다
            q=[]
            for tt in np.linspace(max(12.9,t-1.7),t,14):
                h,a=hb(tt); H=B(s,[h])[0]; u=(tt-max(12.9,t-1.7))/1.7; tip=rot([(0,-82)],a,0,0,*H)[0]; inn=rot([(0,-82+58*min(1,u*1.1))],a,0,0,*H)[0]; q.append((tip,inn))
            s['smear']=q
        if t>=HITAT:
            g=t-HITAT; X,Y=322,196
            if g<4: s['fx'].append(('burst',X-6,Y+6,[30,40,34,20][g],g*.35))
            if g<9:
                e=1-(1-min(1,g/8))**2
                for i,(dx,dy) in enumerate(((-26,-34),(22,-40),(34,-6),(-6,-52))): s['fx'].append(('star',X+dx*(.5+e*1.1),Y+dy*(.5+e*1.1)+e*e*22,9*(1-g/9)+1,g*.5+i))
                for dx,r in ((-30,11),(24,12),(44,8)): s['fx'].append(('puff',208+dx*(.5+e),266-9*e,r*(1-g/9)+1))
        st.append(s)
    return physics(st,False,k=430,c=15,cap=820.)
# ---------------------------------------------------------------- 맞기: 짓눌림 → 냄비 튀어오름 → 땡 하고 앉음
def hit(n=18):
    st=[]
    for t in range(n):
        s=base(); s['x']=float(key(t,(0,-6),(2.5,-22,'o'),(6,-20),(14,0),(18,0))); s['lean']=float(key(t,(0,-.12),(2.5,-.36,'o'),(9,.10),(13,-.03),(18,0)))
        s['sy']=float(key(t,(0,.72),(3,1.10,'o'),(6,1.0),(8.5,.86),(12,1.04),(18,1))); s['bend']=float(key(t,(0,.55),(3,-.35,'o'),(8,.18),(13,0)))
        s['eye']='pinch' if t<9 else 'dot'; s['lid']=float(key(t,(9,.1),(11,1))); s['mouth']='open' if t<9 else 'flat'
        s['hand']=key(t,(0,(80,200)),(3,(52,172),'o'),(9,(80,212)),(18,(76,206))); s['ba']=float(key(t,(0,-.6),(3,-1.25,'o'),(9,-.2),(14,-.52),(18,-.45)))
        s['f1']=tuple(key(t,(0,(116,268,0)),(3,(98,268,0),'o'),(9,(100,268,0)),(14,(118,268,0)))); s['f2']=tuple(key(t,(0,(166,266,-.3)),(3,(160,250,-.7),'o'),(8,(150,268,0),'i'),(11,(150,268,0)),(16,(168,268,0))))
        if t<5: s['fx'].append(('burst',214+t*3,176,[34,30,22,12,5][t],t*.4))
        st.append(s)
    return physics(st,False,v0=720.,k=360,c=12)
# ---------------------------------------------------------------- 기절: 휘청휘청, 별이 냄비 둘레를 돈다
def dazed(n=42):
    st=[]
    for t in range(n):
        ph=t/n; u=2*pi*ph; s=base(); s['lean']=.17*sin(u)+.03*sin(2*u+.6); s['x']=9*sin(u-.35); s['bend']=.26*sin(u-1.0); s['sy']=.965+.035*cos(2*u); s['bob']=0
        s['eye']='spin'; s['spin']=-2*u; s['mouth']='wave'; s['look']=(2*cos(u),2*sin(u))
        s['hand']=(84+5*sin(u-.6),222+2*cos(u)); s['ba']=-2.0+.10*sin(u-1.2); s['elbow']=4; s['pang']=.10*sin(u-1.4)
        L=max(0,sin(u))**2; R=max(0,-sin(u))**2; s['f1']=(114+6*sin(u),268-11*L,.35*L); s['f2']=(172+6*sin(u),268-11*R,-.35*R)
        A=B(s,[(142,30)])[0]
        for i in range(3):
            a=u*2/1+i*2*pi/3; d=sin(a); s['fx'].append(('star' if d>0 else 'starb',A[0]+74*cos(a),A[1]+16*d+18,11+3*d,.4*sin(a)))
        st.append(s)
    return physics(st,True)
# ---------------------------------------------------------------- 쓰러짐: 뒤로 날아가 통 튀고, 늦게 떨어진 냄비가 달그락거리다 멎는다
def death(n=72):
    st=[]
    for t in range(n):
        s=base(); q=t
        s['lean']=float(key(q,(0,-.15),(2,-.35,'o'),(13,-1.62,'l'),(17,-1.50),(20,-1.60),(24,-pi/2))); s['x']=float(key(q,(0,-6),(13,-46,'l'),(20,-58,'l'),(27,-62,'o')))
        s['bob']=float(key(q,(0,0),(6,64,'o'),(13,38,'i'),(16.5,52,'o'),(20,36,'i'),(22,39,'o'),(24,37,'i')))
        s['sy']=float(key(q,(0,.74),(3,1.14,'o'),(10,1.04),(13,.98),(14,1.0))); s['sx']=float(key(q,(0,1.26),(3,.90,'o'),(12.4,.98),(13.6,.76,'o'),(17,1.08),(20,.86,'i'),(24,1.0),(72,1)))
        s['flocal']=True; k=float(key(q,(0,0),(4,.5),(9,-.5),(13,-.7),(16,.55,'o'),(20,-.35,'i'),(25,.12),(32,0)))
        s['f1']=(116-10*k,270+4*abs(k),-k*.8); s['f2']=(172-22*k,269,-k); 
        s['eye']='pinch' if t<13 else 'dead'; s['mouth']='open' if t<20 else 'wave'
        # 냄비: 위로 솟아 한 바퀴 돌고 발치에 떨어져 테두리로 달그락
        G=1500.; T=t/FPS; land=.86; vy=-(G*land/2-(236-118)/land)
        if T<land: s['pot']=(146+82*T/land,118+vy*T+.5*G*T*T,2*pi*T/land*1.0+.0)
        else:
            u=T-land; h=0.; b1=.30
            if u<b1: h=4*26*(u/b1)*(1-u/b1)
            r=max(0,u-b1); am=.26*math.exp(-2.9*r) if u>=b1 else .26*sin(pi*u/b1*.5); w=.0 if r<=0 else 9*r+13*r*r
            a=am*cos(w); s['pot']=(228+8*min(1,u/.5),244-h-78*abs(sin(a))*.55,a)
        s['potsh']=78*max(.3,1-max(0,244-s['pot'][1])/260); s['shx']=float(key(t,(0,0),(13,-58)))
        # 몽둥이: 높이 떠 돌다가 냄비를 땡 치고, 튕겨 앞에 눕는다
        lb=1.20; G2=1300.; tx,ty=236,150; vb=-(G2*lb/2-(ty-190)/lb)
        if T<lb: s['bat']=(70+(tx-70)*T/lb,190+vb*T+.5*G2*T*T,-.6+(4*pi+.6-1.9)*T/lb)
        else:
            u=min(1,(T-lb)/.42); w=max(0,T-lb-.42); s['bat']=(tx-26*u,ty+(262-ty)*u-4*62*u*(1-u),4*pi-1.9+(1.9-pi/2-2*pi)*u+.16*math.exp(-9*w)*sin(26*w))
            q=T-lb; k2=math.exp(-6*q); x0,y0,a0=s['pot']; s['pot']=(x0,y0+(6*(1-q/.1) if q<.1 else 0),a0+.13*k2*sin(24*q)); 
            if q<.16: s['fx']+=[('line',(tx+cos(z)*24,ty+4+sin(z)*24),(tx+cos(z)*46,ty+4+sin(z)*46),5) for z in (-2.7,-2.1,-1.5,-.9,-.3)]
        if t<4: s['fx'].append(('burst',206,176,[36,32,22,10][t],t*.4))
        for g0,xx in ((13,20),(20,14)):
            g=t-g0
            if 0<=g<8:
                e=1-(1-g/8)**2; R=(12 if g0==13 else 7)*(1-g/8)+1
                for d in (-1,1): s['fx'].append(('puff',42+d*(50+34*e),266-9*e,R))
        g=t-int(land*FPS)-1
        if 0<=g<6: 
            for d in (-1,1): s['fx'].append(('line',(228+d*(88+g*4),262-g*3),(228+d*(98+g*6),256-g*5),5))
        s['shw']=1.15; st.append(s)
    return st
ANIMS=[('대기',idle),('걷기',walk),('공격',attack),('맞기',hit),('기절',dazed),('쓰러짐',death)]
