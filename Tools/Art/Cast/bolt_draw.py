"""번개(철가방 배달부) 그리기: 인물 조각(Parts/Bolt_*.png, bolt_parts.py) + 관절 다리 + 철가방·그릇·젓가락·쫄병은 쫄병 펜. 1픽셀 = 쫄병 그림 단위 1"""
from hongdo_draw import *
from bolt_parts import K as KD,PAD as PD,INK as LINEINK
GOLD,GOLDD,PALE=(252,206,60),(214,152,30),(255,238,160); BOX,BOXD,BOXL=(222,226,232),(170,176,188),(248,250,252); WOOD,WOODD=(196,140,84),(160,106,58); SOUP,NOODLE=(74,44,36),(150,98,64); SKIND=(206,206,210)
HIP,NECK,SHR,SHL=(np.array(v,float) for v in ((930,1130),(1050,690),(1196,770),(806,815)))      # 조각 눈금 (1800)
GRIP=np.array((1478,520.)); BW,BH=262.,84.      # 철가방 반 너비·반 높이
def Tr(x,y): return np.array([[1,0,x],[0,1,y],[0,0,1.]])
def Ro(a): c,q=cos(a),sin(a); return np.array([[c,-q,0],[q,c,0],[0,0,1.]])
def Sc(a,b): return np.diag([a,b,1.])
@lru_cache(None)
def part(n): return np.asarray(Image.open(os.path.join(HERE,'Parts','Bolt_%s.png'%n))).astype(np.float32)
def torso(s): return Tr(*s['hip'])@Ro(s['lean'])@Sc(s['sy']**-.6*KD,s['sy']*KD)@Tr(*-HIP)
def turn(M,at,a): return M@Tr(*at)@Ro(a)@Tr(*-np.array(at))
def at(M,P): P=np.atleast_2d(np.array(P,float)); return (np.c_[P,np.ones(len(P))]@M.T)[:,:2]
TEX=Sc(1/KD,1/KD)@Tr(-PD,-PD)      # 조각 픽셀 → 눈금
CAM=Tr(OX,OY)
@lru_cache(None)
def spot(n): ys,xs=np.where(part(n)[...,3]>0); return np.array([(x,y) for x in (xs.min()-2,xs.max()+2) for y in (ys.min()-2,ys.max()+2)],float)
def room(n,M,more=0):
    """조각이 놓이는 둘레만 계산한다"""
    q=at(CAM@M@TEX,spot(n)); a=np.clip(np.floor(q.min(0))-2-more,0,W).astype(int); b=np.clip(np.ceil(q.max(0))+3+more,0,W).astype(int); return a[0],a[1],b[0],b[1]
def put(cv,n,M):
    x0,y0,x1,y1=room(n,M)
    if x1>x0 and y1>y0: A=(Tr(-x0,-y0)@CAM@M@TEX)[:2]; cv[y0:y1,x0:x1]=over(cv[y0:y1,x0:x1],cv2.warpAffine(part(n),A.astype(np.float32),(int(x1-x0),int(y1-y0)),flags=cv2.INTER_LINEAR,borderMode=cv2.BORDER_CONSTANT))
    return cv
def warp(cv,n,M,f):
    """f(X,Y) → 되돌린 눈금 자리: 머리카락과 자락의 물결"""
    x0,y0,x1,y1=room(n,M,150)
    if x1<=x0 or y1<=y0: return cv
    I=np.linalg.inv(CAM@M); yy,xx=np.mgrid[y0:y1,x0:x1].astype(np.float32); X=I[0,0]*xx+I[0,1]*yy+I[0,2]; Y=I[1,0]*xx+I[1,1]*yy+I[1,2]; X,Y=f(X,Y)
    cv[y0:y1,x0:x1]=over(cv[y0:y1,x0:x1],cv2.remap(part(n),(X*KD+PD).astype(np.float32),(Y*KD+PD).astype(np.float32),cv2.INTER_LINEAR,borderMode=cv2.BORDER_CONSTANT)); return cv
def ink(cv,p):
    """펜으로 그린 층을 얹는다"""
    ys,xs=np.where(p.c[...,3].any(1))[0],np.where(p.c[...,3].any(0))[0]
    if len(ys): a,b,c,d=ys[0],ys[-1]+1,xs[0],xs[-1]+1; r=p.c[a:b,c:d].astype(np.float32); r[...,:3]*=r[...,3:]/255; cv[a:b,c:d]=over(cv[a:b,c:d],r)
    return cv
def hairwave(s):
    def f(X,Y):
        d=np.clip((790-X)/620,0,1.25); z=2*pi*(1.05*d-s['wind']); return X-s['amp']*.5*d*np.cos(z+Y*.004),Y-(s['amp']*1.6*d**1.2*np.sin(z+(Y-560)*.0045)+s['lift']*2.2*d**1.3)
    return f
def coatwave(s):
    def f(X,Y):
        d=np.clip((800-X)/520,0,1.2); z=2*pi*(.8*d-s['wind']); e=np.clip((Y-1120)/260,0,1.2)*smooth(X,900,1000)
        return X-s['amp']*.5*d*np.cos(z)-(s['amp']*.7*np.sin(2*pi*(.5*e-s['wind'])+1)+s['hem'])*e**1.2,Y-(s['amp']*1.1*d**1.2*np.sin(z+1.)+s['flap']*2.*d**1.25)
    return f
# 다리: 조각 눈금 길이. 장화는 발목 구멍 자리(눈금)와 정강이 방향
THIGH,SHIN=163*KD,160*KD; BOOTS=dict(boots=(np.array((900.,1462.)),pi/2),bootk=(np.array((1250.,1100.)),1.15)); SOLED=np.array((915.,1716.))
def leg(p,a,k,b):
    for o,c in ((LINE*.75,INK),(0,WHITE)): limb(p,a,k,25+o,24+o,c); limb(p,k,b,24+o,22+o,c)
    q=a+(k-a)*.45; limb(p,a,q,25,24,SKIND)
def leglen(h,an,l1=THIGH,l2=SHIN):
    d=np.hypot(*(an-h)); z=max(1,d/(l1+l2-1)); return l1*z,l2*z      # 튀어 오를 때 조금 늘어난다
def stand(s,M):
    """디딘 다리: 발바닥이 s['foot'] 에 붙는다 (b1 = 장화 기울기)"""
    h=at(M,(912,1150))[0]; B=Ro(s['b1'])@Sc(KD,KD); an=np.array(s['foot'])-(B@[*(SOLED-BOOTS['boots'][0]),0])[:2]; l=leglen(h,an); k=ik(h,an,*l,s.get('knee',1)); return h,k,an,Tr(*an)@B@Tr(*-BOOTS['boots'][0])
def kick(s,M):
    h=at(M,(1050,1085))[0]; a=s['t2']+s['lean']; k=h+THIGH*1.2*np.array((cos(a),sin(a))); a=s['k2']+s['lean']; an=k+SHIN*.86*np.array((cos(a),sin(a))); n=s.get('boot','bootk'); return h,k,an,Tr(*an)@Ro(a-BOOTS[n][1]+s['b2'])@Sc(KD,KD)@Tr(*-BOOTS[n][0]),n
def boxm(s): x,y=s['box']; return Tr(x,y)@Ro(s['ba'])@Sc(*s.get('bs',(1,1)))
def ontop(s,u=0.): return at(boxm(s),(u,-BH-7))[0]      # 철가방 윗면 한가운데 (발 디딜 자리)
def poly(p,M,P,c,w=None): p.shape(at(M,P),c,w=LINE if w is None else w,curve=False,wob=0)
def ellp(x,y,a,b=None,n=40): t=np.linspace(0,2*pi,n,endpoint=False); return np.c_[x+a*np.cos(t),y+(b or a)*np.sin(t)]
def draw_box(p,s):
    M=boxm(s); g=s['lid']
    for o,c in ((LINE,INK),(0,BOX)): cv2.polylines(p.c,[np.round(p.tf(at(M,[(-BW,-34),(-BW-56,-32),(-BW-56,38),(-BW,40)]))*16).astype(np.int32)],False,c+(255,),int(round(13+2*o)),cv2.LINE_8,4)
    if g>.01:      # 뚜껑이 들썩: 안에서 면이 비어져 나온다
        for i,x in enumerate((-170,-90,-10,80,160)): h=(46+22*sin(i*2.3))*g; p.shape(at(M,[(x-20,-BH+4),(x-15,-BH-h),(x+4,-BH-h-12),(x+20,-BH-h*.8),(x+26,-BH+4)]),NOODLE,wob=0)
    L=M@Tr(-BW,-BH)@Ro(-.36*g)@Tr(BW,BH); poly(p,L,[(-BW,-BH),(-BW+36,-BH-34),(BW+36,-BH-34),(BW,-BH)],BOXL); poly(p,M,[(BW,-BH),(BW+36,-BH-34),(BW+36,BH-38),(BW,BH)],BOXD)
    poly(p,M,[(-BW,-BH),(BW,-BH),(BW,BH),(-BW,BH)],BOX); poly(p,M,[(-BW+4,BH-38),(-BW*.3,BH-22),(BW-4,BH-42),(BW-4,BH-4),(-BW+4,BH-4)],BOXD,0)
    for x,w in ((60,54),(138,18)): poly(p,M,[(x+40,-BH+4),(x+40+w,-BH+4),(x-36+w,BH-4),(x-36,BH-4)],BOXL,0)
    q=at(M,[(-BW+22,-BH+22),(BW-22,-BH+22),(BW-22,BH-22),(-BW+22,BH-22),(-BW+22,-BH+22)]); p.line([tuple(v) for v in q],w=4.5,curve=False,wob=0)
    for x in (-BW+11,BW-11):
        for y in (-BH+11,BH-11): p.dot(*at(M,(x,y))[0],4.5)
    poly(p,M,ellp(-122,2,58),GOLD); poly(p,M,np.r_[[(-122+50*cos(t),2+50*sin(t)) for t in np.linspace(2.9,.1,20)],[(-90,-8),(-140,-22)]],GOLDD,0)
    poly(p,M,[(-164,8)]+[(-122+42*cos(t),8+38*sin(t)) for t in np.linspace(pi,0,18)],WHITE,7)
    for x in (-144,-122,-100): p.line([tuple(v) for v in at(M,[(x,-6),(x-7,-17),(x+5,-28),(x-3,-40)])],w=6,wob=0)
def bowl(p,s,M):
    """손끝의 짜장면: 그릇은 s['ban'] 만큼 기울고 면은 늦게 출렁인다 (slosh)"""
    if s['bowl'] is None: x,y=at(turn(M,SHR,s['ar']),GRIP)[0]; a=s['ban']; B=Tr(x+6,y-28)@Ro(a)
    else: x,y,a=s['bowl']; B=Tr(x,y)@Ro(a)
    z=s['slosh']; poly(p,B,ellp(0,-12,56,18),SOUP)
    for i,x in enumerate((-32,-12,10,32)):
        k=1+.5*abs(z); p.shape(at(B,[(x-14,-10),(x-7+z*10,-28*k),(x+9+z*12,-28*k),(x+17,-9)]),NOODLE,w=5,wob=0)
    for x in (-18,16): poly(p,B,ellp(x+z*9,-32-8*abs(z),8.5,7),(120,196,90),5)
    poly(p,B,[(-18,30),(18,30),(15,43),(-15,43)],WHITE); t=np.linspace(0,pi,24); poly(p,B,np.r_[np.c_[58*np.cos(t),-11+46*np.sin(t)],np.c_[-58*np.cos(t),-11+14*np.sin(t)][1:-1]],WHITE)
    p.line([tuple(v) for v in at(B,[(-45,10),(-24,19),(0,22),(24,19),(45,10)])],w=6,color=GOLD,wob=0)
def sticks(p,s,M):
    B=turn(M,(1000,900),0)@Tr(1000,900)@Sc(1/KD,1/KD)@Ro(-.86+s['sa'])
    for dx,a in ((-17,-.032),(17,.032)):
        q=B@Tr(dx,0)@Ro(a); poly(p,q,[(-10,350),(-16,-400),(16,-400),(10,350)],WOOD); poly(p,q,[(-7,346),(-12,-300),(-2,-300),(-2,346)],WOODD,0); poly(p,q,[(-16,-400),(16,-400),(15,-300),(-15,-300)],GOLD); poly(p,q,[(-12,-396),(-3,-396),(-3,-304),(-12,-304)],GOLDD,0)
def spark(p,x,y,r,a=0.,c=GOLD,w=7,k=.5): p.shape([(x+(r if i%2==0 else r*k)*sin(a+i*pi/5),y-(r if i%2==0 else r*k)*cos(a+i*pi/5)) for i in range(10)],c,w=w,curve=False,wob=0)
RIM=cv2.getStructuringElement(cv2.MORPH_ELLIPSE,(9,9))
def person(s):
    """인물 한 겹: 다 그린 뒤 둘레에 굵은 먹선"""
    M=torso(s); Hd=turn(M,NECK,s['nod']); cv=np.zeros((W,W,4),np.float32)
    cv=warp(cv,'hair',Hd,hairwave(s)); cv=put(cv,'armr',turn(M,SHR,s['ar'])); cv=warp(cv,'coat',M,coatwave(s))
    h,k,an,B=stand(s,M); p=pen(1); leg(p,h,k,an); cv=ink(cv,p); cv=put(cv,'boots',B)
    h,k,an,B,n=kick(s,M); p=pen(1); leg(p,h,k,an); cv=ink(cv,p); cv=put(cv,n,B)
    cv=put(cv,'body',M); cv=put(cv,'arml',turn(M,SHL,s['al'])); e=s['eye']; cv=put(cv,dict(star='head',shut='head_shut',pinch='head_pinch').get(e,'head_blank'),Hd)
    if e=='spin':      # 눈 속의 별이 돈다
        p=pen(1)
        for (x,y),r in zip(at(Hd,[(1008,500),(1219,497)]),(14,11)): spark(p,x,y,r,s['spin'],WHITE,0,.52)
        cv=ink(cv,p)
    o=cv2.dilate((cv[...,3]>128).astype(np.uint8),RIM).astype(np.float32); o=cv2.GaussianBlur(o,(0,0),.7)[...,None]; return over(o*np.array((*LINEINK,255),np.float32),cv)
def bean(p,s,b): soldier(p,{**s,**b})
FOOT_={'flash':17,'crown':35,'shred':35,'wisp':22,'burst':103,'needle':22,'streak':23}      # 그림 아래끝에서 땅까지 (bolt_fx_parts.py 가 알려 준다)
@lru_cache(None)
def fxart(n): return cv2.imread(os.path.join(HERE,'Parts','BoltFx_%s.png'%n),cv2.IMREAD_UNCHANGED)[...,[2,1,0,3]].astype(np.float32)
def stamp(cv,n,x,y,kx,ky=None,a=0.):
    """먹 폭발 그림 한 장: 바닥 가운데를 (x,y)에. kx 가 음수면 좌우로 뒤집는다"""
    im=fxart(n); h,w=im.shape[:2]; M=CAM@Tr(x,y)@Ro(a)@Sc(kx,abs(kx) if ky is None else ky)@Tr(-w/2,-(h-FOOT_[n])); q=at(M,[(0,0),(w,0),(0,h),(w,h)]); c=np.clip(np.floor(q.min(0)),0,W).astype(int); d=np.clip(np.ceil(q.max(0)),0,W).astype(int)
    if (d>c).all(): cv[c[1]:d[1],c[0]:d[0]]=over(cv[c[1]:d[1],c[0]:d[0]],cv2.warpAffine(im,(Tr(*-c)@M)[:2].astype(np.float32),(int(d[0]-c[0]),int(d[1]-c[1])),flags=cv2.INTER_LINEAR,borderMode=cv2.BORDER_CONSTANT))
    return cv
def frame(s):
    p=pen(1); p.dot(s['shade'][0],GY+8,s['shade'][1],INK,9)
    for f in s['fx']:
        if f[0]=='back':      # 떨어지는 자국: 위로 갈수록 가늘다
            a,b=np.array(f[1]),np.array(f[2]); n=np.array((b-a)[::-1]*(1,-1))/np.hypot(*(b-a))*f[3]; p.shape([a-n,a+n,b],f[4],w=0 if f[4]==INK else 7,curve=False,wob=0)
    cv=pm(p)
    for f in s['fx']:
        if f[0]=='under': cv=stamp(cv,*f[1:])
    p=pen(4); sticks(p,s,torso(s)); cv=ink(cv,p); p=pen(2); draw_box(p,s); cv=ink(cv,p); cv=over(cv,person(s)); p=pen(3); bowl(p,s,torso(s))
    for b in s['beans']: bean(p,s,b)
    for f in s['fx']:
        if f[0]=='puff': p.dot(f[1],f[2],f[3]); p.dot(f[1],f[2],max(0,f[3]-LINE*.8),(240,232,214))
        elif f[0]=='line': p.line([f[1],f[2]],w=f[3],color=f[4] if len(f)>4 else INK,curve=False,wob=0)
        elif f[0]=='star': spark(p,f[1],f[2],f[3],f[4],*(f[5:] or (GOLD,)))
        elif f[0]=='boom': K.star(p,f[1],f[2],f[3],f[4],WHITE,LINE,11,.62); spark(p,f[1],f[2],f[3]*.66,f[4]*.5,GOLD,LINE*.9)
        elif f[0]=='chip': p.shape(D_rot([(-9,-8),(10,-4),(2,11)],f[3],f[1],f[2]),DARK,w=5,curve=False,wob=0)
        elif f[0]=='flag':
            x,y,a=f[1:]; p.line([(x,y),(x+10*sin(a),y-92)],w=8,curve=False,wob=0); X,Y=x+10*sin(a),y-92; p.shape([(X,Y),(X+34,Y+8+8*sin(a*3)),(X+66,Y-2+10*sin(a*3+1)),(X+64,Y+36+10*sin(a*3+1)),(X+32,Y+46+8*sin(a*3)),(X,Y+38)],WHITE,w=6.5,curve=False,wob=0); D.fist(p,x,y)
    cv=ink(cv,p)
    for f in s['fx']:
        if f[0]=='art': cv=stamp(cv,*f[1:])
    return cv
X0=500.; BY=GY-292.; STANDX=-6.
def base():
    return dict(box=np.array((X0,BY)),ba=-.03,lid=0.,hip=np.array((0.,0.)),lean=0.,sy=1.,nod=0.,ar=0.,al=0.,ban=.06,bowl=None,slosh=0.,sa=0.,t2=-.47,k2=1.15,b2=0.,b1=0.,foot=None,wind=0.,amp=20.,lift=0.,flap=0.,hem=0.,eye='star',spin=0.,
      crouch=226.,beans=None,shade=(500,330),fx=[])
def beanat(s,u,i):
    """철가방 밑 쫄병: 투구가 바닥에 닿게 눌리고 두 손으로 모서리를 받친다"""
    x,y=at(boxm(s),(u,BH))[0]; h=GY-4-y; return dict(sx=x-4,sg=GY-4.,ssy=max(.5,(h+6)/214),sle=0.,feet=None,hands=[tuple(at(boxm(s),(u+d,BH-8))[0]) for d in (-64,66)],eye='dot',look=(0,0),mouth='flat',prot=0.,plift=0.,spin=0.)
def settle(s):
    if s['foot'] is None: s['foot']=ontop(s,STANDX)+(0,6)
    if s['hip'][0]==0 and s['hip'][1]==0: s['hip']=np.array(s['foot'])+(6+sin(s['lean'])*120,-s['crouch'])
    if s['beans'] is None: s['beans']=[beanat(s,-150,0),beanat(s,158,1)]
    for b in s['beans']:
        if b['feet'] is None: b['feet']=[(b['sx']-22,b['sg']+4,0),(b['sx']+22,b['sg']+4,0)]
    return s
# 게임 효과 그림 (Fx.png): 하늘에서 떨어지는 곱빼기 그릇과 짜장 웅덩이. 좌표 0..300, 땅 = 높이 .84
def bigbowl(p):
    k=2.6; o=p.push(0,0,0,150,145,k,k); t=np.linspace(0,pi,24); LW=8.5
    el=lambda a,b,y:[(a*cos(v),y+b*sin(v)) for v in np.linspace(0,2*pi,40,endpoint=False)]
    p.shape(el(45,15,-10),SOUP,w=LW,wob=0)
    for i,(x,h) in enumerate(((-31,20),(-19,31),(-6,38),(8,39),(20,32),(31,21))): p.shape([(x-9,-7),(x-8,-h*.7),(x-1,-h),(x+6,-h*.72),(x+9,-7)],NOODLE,w=LW*.8,wob=0)
    for x,y in ((-14,-32),(6,-41),(19,-28)): p.shape([(x+6*cos(v),y+5*sin(v)) for v in np.linspace(0,2*pi,16,endpoint=False)],(120,196,90),w=LW*.7,wob=0)
    p.shape([(-15,29),(15,29),(13,41),(-13,41)],WHITE,w=LW,curve=False,wob=0); p.shape([(46*cos(v),-9+41*sin(v)) for v in t]+[(-46*cos(v),-9+12*sin(v)) for v in t[1:-1]],WHITE,w=LW,curve=False,wob=0)
    p.line([(-37,9),(-20,18),(0,21),(20,18),(37,9)],w=LW,color=GOLD,wob=0); p.M=o
def puddle(p):
    r=np.random.RandomState(5); A=np.linspace(0,2*pi,46,endpoint=False); R=118+10*np.sin(3*A+1)+8*np.sin(5*A+.4)+5*np.sin(8*A)
    for k,c in ((1.07,INK),(1.,SOUP),(.72,(92,58,46))): p.shape([(150+v*k*cos(a),150+v*k*sin(a)) for a,v in zip(A,R)],c,w=0,wob=0)
    for i in range(7):
        a=2*pi*i/7+r.uniform(-.3,.3); d=r.uniform(40,78); x,y=150+d*cos(a),150+d*sin(a); q=r.uniform(0,pi); P=[(x+(v-.5)*52*cos(q)+9*sin(v*9+i)*sin(q),y+(v-.5)*52*sin(q)-9*sin(v*9+i)*cos(q)) for v in np.linspace(0,1,9)]; p.line(P,w=15,wob=0); p.line(P,w=8,color=NOODLE,wob=0)
    for i in range(9): a=r.uniform(0,2*pi); d=r.uniform(128,143); p.dot(150+d*cos(a),150+d*sin(a),r.uniform(3,7),SOUP)
def blastcell(f,z):
    """Fx.png 한 칸: 번쩍 → 솟음 → 부서짐 → 부스러기"""
    im=np.zeros((1024,1024,4),np.float32); G=1024*.8
    for n,x,kx,ky,a in ((('flash',0,2.2,2.2,0),),(('shred',-120,-.7,.5,-.5),('shred',120,.7,.5,.5),('crown',0,1.25,.95,0)),(('crown',-190,-.75,.75,-.38),('crown',190,.75,.75,.38),('crown',0,1.3,1.16,0)),
                        (('shred',-210,-.85,.8,-.4),('shred',210,.85,.8,.4),('shred',0,1.25,1.25,0)),(('shred',-260,-.8,.45,-.5),('shred',260,.8,.45,.5),('shred',0,1.2,.75,0)),(('wisp',-240,-1.1,.8,-.3),('wisp',240,1.1,.8,.3),('wisp',0,1.4,1.2,0)))[f]:
        q=fxart(n); h,w=q.shape[:2]; im=over(im,cv2.warpAffine(q,(Tr(512+x,G)@Ro(a)@Sc(kx,ky)@Tr(-w/2,-(h-FOOT_[n])))[:2].astype(np.float32),(1024,1024),flags=cv2.INTER_LINEAR))
    im=cv2.resize(im,(z,z),interpolation=cv2.INTER_AREA); im[...,:3]/=np.maximum(im[...,3:],1)/255; return Image.fromarray(im.clip(0,255).round().astype(np.uint8),'RGBA')
