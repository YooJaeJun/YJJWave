"""홍도(붉은 대장) 동작: 걷기 28 · 공격 46 · 맞기 14 · 기절 30 · 숨쉬기 60 · 쓰러짐 66장 (30장/초)"""
from hongdo_draw import *

HIT=22; N=46; M=800.; SLAM=np.array((M-481.,784.))
def rest(n=14,t0=0):
    out=[]
    for i in range(n):
        s=base(); s['t']=t0+i; s['hip']=np.array((507.,511.+2*sin(2*pi*i/n))); s['H'][1]+=2*sin(2*pi*i/n); s['a']=lay(s['H']); s['ssy']=1-.012*sin(2*pi*i/n); out.append(s)
    return out
def attack():
    st=[]
    for t in range(N):
        s=base(); sl=float(key(t,(31,0),(43,-289)))
        # 식칼
        if t<30:
            H=key(t,(0,REST),(3,REST+(6,34),'o'),(12,(735.,985.),'s'),(17,(752.,992.)),(HIT-1,SLAM+(30,6),'i'),(HIT,SLAM),(HIT+2,SLAM+(4,-74),'o'),(HIT+5,SLAM+(0,10),'i'),(29,SLAM))
            s['H']=np.array(H); f=float(key(t,(6,1),(11,-1))); s['fy']=math.copysign(max(.38,abs(f)),f if f else -1)
            if t<=3: s['a']=lay(s['H'])
            elif t<HIT: s['a']=float(key(t,(3,lay(REST+(6,34))),(12,1.44,'s'),(17,1.24),(18.2,1.36),(HIT,pi-A0,'i')))
            else: s['a']=pi-lay(s['H'])
            if 13<=t<17: s['a']+=.012*(1 if t%2 else -1)
        else:
            f=float(key(t,(30,1),(31,1),(40,-1))); lift=float(key(t,(30,0),(33,-34),(38,-34),(41,0),(42,12),(45,0)))
            s['H']=SLAM+(sl,lift); s['fy']=-1; s['a']=pi-lay(SLAM+(0,lift)); s['turn']=(M+sl,f)
        # 대장
        fs=spine(s)+(0,3); s['b1']=float(key(t,(0,0),(5,0),(9,.75),(17,.6),(19,-.1),(HIT,0),(32,0),(35,.6),(39,.2),(41,0)))
        crouch=float(key(t,(0,320),(3,262,'o'),(5,318),(19,300),(21,296),(HIT+1.5,205,'o'),(27,322),(29,316),(31,268),(33,316),(41,300),(42.5,268,'o'),(45,318)))
        s['lean']=float(key(t,(0,0),(3,.10),(7,-.10),(13,-.24),(17,-.30),(20,.42,'i'),(HIT,.24),(HIT+2,.16),(28,-.04),(31,.05),(36,-.08),(41,.05),(45,0)))
        on=lambda:fs+np.array((sin(s['lean']*.6)*crouch*.8-4,-crouch))
        air=key(t,(5,(500.,512.)),(9,(462.,270.),'o'),(14,(452.,172.),'o'),(17,(446.,184.)),(19,(560.,190.),'i'))
        if t<=4 or 20<=t<=32 or t>=41: s['hip']=on(); s['foot']=fs
        elif t<20:
            u=float(key(t,(17,0),(20,1))); a=np.array(air); s['hip']=a*(1-u)+on()*u; ff=a+np.array((float(key(t,(5,8),(12,-46),(17,-60))),float(key(t,(5,318),(9,300),(14,236),(17,226))))); s['foot']=ff*(1-u)+fs*u
        else:
            u=(t-32)/9; h=135*sin(pi*u); s['hip']=on()+(0,-h); s['foot']=fs+(-20*sin(pi*u),-h-0*u)
        s['sy']=float(key(t,(0,1),(3,.95),(6,1.05),(14,1.),(17,1.),(20,1.06),(HIT+1,.9,'o'),(27,1.02),(31,.97),(35,1.02),(42,.96),(45,1)))
        s['nod']=float(key(t,(0,0),(3,.12),(8,-.10),(16,-.12),(20,.16),(HIT+1,.20),(28,-.05),(33,0)))
        s['t2']=float(key(t,(0,.31),(3,.42),(8,-.28),(16,-.38),(20,.05),(HIT+1,.5,'o'),(28,.28),(35,-.1),(42,.4),(45,.31)))
        s['k2']=float(key(t,(0,2.55),(3,2.5),(9,1.95),(16,2.1),(20,2.75),(HIT+1,2.35),(29,2.55),(35,2.2),(42,2.6),(45,2.55))); s['b2']=s['k2']-1.93
        s['shut']=12<=t<16
        # 쫄병
        if t<30:
            s['sx']=float(key(t,(0,880),(3,884),(11,800),(17,806),(HIT,431,'i'),(29,431)))
            s['sg']=GY-4+float(key(t,(18,0),(20,-60),(HIT,-20),(HIT+2,-128,'o'),(HIT+5.5,0,'i')))
            s['ssy']=float(key(t,(0,1),(3,.80,'o'),(8,1.12),(12,.94),(17,.86),(20,1.14),(HIT,.9),(HIT+2,1.16),(HIT+5.5,1.05),(HIT+6.5,.74,'o'),(29,1)))
            s['sle']=float(key(t,(0,0),(3,.08),(10,-.18),(17,-.24),(20,.34),(HIT+2,-.22),(28,0)))
            s['grip']=(-190,-40) if t<5 or t>=HIT-1 else (-150,-62); 
            if 18<=t<HIT: h=np.mean([cleaver(s,[X],[30])[0] for X in s['grip']],0); s['sx']=h[0]+18; s['sg']=min(GY-4,h[1]+225)
            if 13<=t<18: s['sx']+=3*(1 if t%2 else -1)
        else:
            f=s['turn'][1]; s['sx']=M+sl+(431-M)*f; s['ssy']=1+.05*sin(t*2.1); s['sle']=.16*sin(pi*(t-30)/12) if t<42 else 0.
        air_=s['sg']<GY-12
        if air_: s['feet']=[(s['sx']-30+8*sin(t*2.2),s['sg']+10,.5),(s['sx']+26-8*sin(t*2.2),s['sg']+14,.9)]
        elif 31<=t<42: q=t*1.5; s['feet']=[(s['sx']-20+26*sin(q),s['sg']+4-16*max(0,cos(q)),0),(s['sx']+20-26*sin(q),s['sg']+4-16*max(0,-cos(q)),0)]
        elif 6<=t<18: s['feet']=[(s['sx']-42,s['sg']+4,0),(s['sx']+40,s['sg']+4,0)]
        s['eye']='pinch' if 5<=t<18 or HIT<=t<HIT+6 else 'dot'; s['mouth']='grit' if 4<=t<18 else 'open' if 18<=t<HIT+6 else 'flat'
        s['look']=(0,-5) if 28<=t<32 else (0,0)
        s['plift']=float(key(t,(0,0),(5,0),(9,14,'o'),(12,0,'i'),(18,0),(HIT,20),(HIT+3,52,'o'),(HIT+7,0,'i'),(HIT+8.5,8,'o'),(HIT+10,0,'i'))); s['prot']=float(key(t,(HIT,0),(HIT+3,-.3),(HIT+7,.1),(HIT+9,0)))
        # 고리
        s['ha']=float(key(t,(0,0),(17,-46),(HIT+1,60,'i'),(38,360,'o'))); s['hr']=float(key(t,(0,372),(3,360),(16,300),(18,292),(HIT+2,452,'o'),(32,372))); s['sun']=float(key(t,(0,1),(16,1.22),(HIT-1,1.),(HIT+2,1.45,'o'),(32,1)))
        s['gleam']=(t-13)/4 if 13<=t<=17 else None
        s['shade']=(float(key(t,(0,500),(12,640),(17,650),(HIT,820),(31,820),(43,500))),float(key(t,(0,410),(12,190),(18,200),(HIT,420),(33,390),(36,300),(40,390),(43,410))))
        s['shake']=(0,0) if not HIT<=t<HIT+6 else ((-1)**t*(HIT+6-t)*2.2,(HIT+6-t)*2.6*(1 if t%2==0 else -1))
        settle(s); fx=s['fx']
        if t==17 or t==16: 
            x,y=cleaver(s,[-800],[60])[0]; fx.append(('star',x,y,34 if t==17 else 22,.3,(255,240,200)))
        g=t-HIT; bx,by=1165,GY-8
        if 0<=g<4: fx.append(('boom',bx,by-165,[175,210,185,120][g],.25*g))
        if 0<=g<7:
            for k,z in enumerate((-2.85,-2.35,-1.9,-1.45,-1.,-.55,-.2)):
                r0=190+44*g; r1=min(r0+[70,84,66,46,30,18,8][g],300/max(.01,cos(z)))
                if r1<=r0: continue
                fx.append(('line',(bx+r0*cos(z)*1.05,by-20+r0*sin(z)*.92),(bx+r1*cos(z)*1.05,by-20+r1*sin(z)*.92),[13,13,12,10,8,7,6][g],RED if k%2 else INK))
        if 0<=g<16:
            for k,(vx,vy) in enumerate(((-420,-900),(-190,-1220),(90,-1060),(320,-1240),(520,-820),(-600,-620))):
                q=g/FPS; y=by-20+vy*q+1500*q*q
                if y<GY+6: fx.append(('chip',bx+vx*q*.55,y,k+q*9))
        if 0<=g<15:
            e=1-(1-g/15)**2.4
            for d,r in ((-1,46),(1,46),(-.55,34),(.6,34),(-1.35,28),(1.2,26)): fx.append(('puff',bx+d*(110+150*e)*.8,GY-10-30*e*abs(1.4-abs(d)),r*(1-g/15)**.8+2))
        if 5<=t<11:
            e=(t-5)/6
            for d in (-1,1): fx.append(('puff',250+d*(40+50*e),GY-4-10*e,20*(1-e)+2))
        g=t-41
        if 0<=g<5:
            for d in (-1,1): fx.append(('puff',300+d*(110+18*g),GY-4,15*(1-g/5)+2))
        s['t']=t; st.append(s)
    def tip(q,X):
        i=min(int(q),N-2); u=q-i; A,B=st[i],st[i+1]; a=A['a']+(B['a']-A['a'])*u+pi; H=A['H']+(B['H']-A['H'])*u; return H+X*np.array((cos(a),sin(a)))
    for k in range(19,27):
        e=min(k,HIT); b=float(key(k,(19,17.6),(HIT,18.8),(26,21.7))); n=np.linspace(0,1,28); 
        if e-b<.2: continue
        q=[tip(b+(e-b)*u,900) for u in n]+[tip(b+(e-b)*u,900-300*u**1.3*(1 if k<=HIT else 1-(k-HIT)/5)) for u in n[::-1]]; st[k]['fx'].append(('trail',q))
    return st
def secondary(st):
    # 머리카락·망토와 고리는 몸보다 늦게 따라온다 (용수철)
    n=len(st); hp=np.array([s['hip'] for s in st]); l=v=h=vh=0.; c=hp[0]+(-7,-61); cv=np.zeros(2)
    for i in range(n):
        d=hp[i]-hp[max(i-1,0)]; tl=float(np.clip(-d[1]*2.5,-190,120)); th=float(np.clip(d[0]*1.3,-60,60))
        for _ in range(4): v+=((tl-l)*230-v*15)/120; l+=v/120; vh+=((th-h)*200-vh*13)/120; h+=vh/120; cv+=((hp[i]+(-7,-61)-c)*260-cv*22)/120; c=c+cv/120
        s=st[i]; s['lift']=l; s['hem']=h-l*.12; s['wind']=i/22.; s['amp']=20+min(26,abs(l)*.16); s['halo']=(c[0],c[1],s.get('hr',372.),s.get('ha',0.))
    return st

# 걷기: 쫄병이 칼자루를 이고 끌고 간다. 28장에 두 바퀴(네 걸음), 땅 속도 = 디딘 발 속도
WALK=28; T=14; L=46.; V=2*L/(T/2)      # 한 장에 땅이 밀리는 거리
wave=lambda i,k=1,p=0.: sin(2*pi*(k*i/WALK-p))
def foot(ph):
    ph%=1
    if ph<.5: return L-4*L*ph,0.,0.
    u=(ph-.5)*2; e=u*u*(3-2*u); return -L+2*L*e,-44*sin(pi*u)**.9,.7*(1-u)**1.4-.45*u*u
def stride(i,shut=False):
    s=base(); i=i%WALK; s['shut']=shut
    dip=abs(sin(2*pi*i/T))**.8                     # 발이 엇갈릴 때 몸이 가장 높다
    up=-30*dip-14
    s['H']=REST+(13*wave(i,4,.05),up); s['a']=lay(s['H'])
    # 쫄병: 앞으로 숙이고 종종걸음, 디딜 때마다 눌린다
    s['sx']=886.+13*wave(i,4,.05); s['sg']=GY-26-20*dip; s['ssy']=.90+.13*dip; s['sle']=.17+.075*wave(i,2,.1)
    ph=i/T; F=[]
    for k,o in ((-14,0.),(14,.5)): x,y,a=foot(ph+o); F.append((886+k*.5+x-4,GY+y,a))
    s['feet']=F; s['eye']='dot'; s['mouth']='grit'; s['look']=(4,-1); s['plift']=float(9*max(0,wave(i,4,.3))); s['prot']=.07*wave(i,2,.2)
    # 홍도: 발은 칼등에 붙고 몸이 반 박자 늦게 출렁인다. 든 다리와 몸이 반대로 흔들려 균형
    s['lean']=-.04+.018*wave(i,2,.14); fs=spine(s)+(0,3); s['b1']=-.02; s['foot']=fs
    # 몸은 거의 제자리, 칼의 덜컹거림은 무릎이 받는다
    m=dict(base()); m['H']=REST+(0,-33.); m['a']=lay(m['H']); f0=spine(m)+(0,3); f1=f0+(fs-f0)*(.3,.22)
    crouch=300+2.5*wave(i,4,.36); s['hip']=f1+np.array((sin(s['lean']*.6)*crouch*.8-4,-crouch)); s['sy']=1+.006*wave(i,4,.42)
    s['nod']=.016*wave(i,2,.32)+.02; s['t2']=.27-.05*wave(i,2,.14); s['k2']=2.5+.07*wave(i,2,.27); s['b2']=s['k2']-1.93
    # 망토와 머리카락: 앞으로 가니 뒤로 길게 물결
    s['wind']=i/WALK; s['amp']=27.; s['lift']=10+4*wave(i,2,.52); s['hem']=-12+7*wave(i,2,.4)
    s['halo']=(500+2*wave(i,2,.35),436+3*wave(i,2,.55),372.,3*wave(i,1)); s['sun']=1+.02*wave(i,2,.6)
    s['shade']=(520,420); settle(s)
    # 끌리는 칼끝: 흙먼지와 불똥
    c=cleaver(s,[176-1034,300-1034],[1058-911,1080-911]); tx,ty=c[c[:,1].argmax()]; fx=s['fx']
    for e in range(0,WALK,4):
        g=(i-e)%WALK
        if g<13: u=g/13; r=np.random.RandomState(e); fx.append(('puff',tx-20-V*g*.75-8*r.rand(),GY-6-(16+18*r.rand())*u**.7,(9+13*r.rand())*sin(pi*min(1,.25+u*.75))+3))
    for e in range(2,WALK,7):
        g=(i-e)%WALK
        if g<5:
            r=np.random.RandomState(50+e); a=2.75+.5*r.rand(); d=24+26*g; fx.append(('line',(tx-d*cos(a-pi)*1.,ty-6-d*abs(sin(a))*.9),(tx-(d+22-3*g)*cos(a-pi),ty-6-(d+22-3*g)*abs(sin(a))*.9),7-g,RED))
    # 땀 두 방울
    for e,b in ((3,-1),(17,1)):
        g=(i-e)%WALK
        if g<9: x=s['sx']+b*86+b*5*g; y=s['sg']-196-15*g+1.7*g*g; fx.append(('line',(x,y),(x+b*4,y+11),8))
    s['i']=i; return s

def still(i,n):         # 숨쉬기 자세 하나 (n 장에 한 바퀴)
    s=base(); w=lambda k=1,p=0.: sin(2*pi*(k*i/n-p))
    s['H']=REST+(0,2.5*w(2)); s['a']=lay(s['H']); s['ssy']=1-.016*w(2); s['sle']=.012*w()
    s['hip']=np.array((507.,511.+3*w(2,.1))); s['sy']=1+.006*w(2,.2); s['nod']=.012*w(1,.2); s['t2']=.31-.03*w(1,.1); s['b2']=s['k2']-1.93
    s['wind']=i/n; s['amp']=19.; s['lift']=5*w(1,.3); s['hem']=5*w(1,.4); s['halo']=(500,450+4*w(1,.35),372.,2.5*w(1,.2))
    return s
def idle(n=60):
    st=[]
    for i in range(n):
        s=still(i,n); s['shut']=39<=i<45
        s['look']=(0,-6) if 18<=i<36 else (0,0); s['plift']=float(key(i,(30,0),(33,9,'o'),(36,0,'i'),(59,0)))
        st.append(settle(s))
    return st
def walk(): return [stride(i,10<=i<14) for i in range(WALK)]
def hit(n=14):
    st=[]
    for i in range(n):
        s=still(0,60); k=float(key(i,(0,.7),(2,1,'o'),(8,-.12),(13,0)))
        s['H']=s['H']+(-8*k,26*max(0,k)); s['a']=lay(s['H']); s['lean']=-.11*k; s['hip']=s['hip']+(-16*k,14*max(0,k)); s['nod']=.10*k; s['shut']=i<6
        s['ssy']=1-.16*max(0,k); s['sle']=-.10*k; s['eye']='pinch' if i<9 else 'dot'; s['mouth']='grit' if i<9 else 'flat'; s['plift']=float(key(i,(0,6),(3,26,'o'),(8,0,'i'),(13,0))); s['prot']=-.12*k
        s['lift']=60*k; s['hem']=-22*k; s['halo']=(500-10*k,450+8*k,372.,-5*k); st.append(settle(s))
    return st
def dazed(n=30):
    st=[]
    for i in range(n):
        s=still(i,n); w=lambda k=1,p=0.: sin(2*pi*(k*i/n-p))
        s['H']=REST+(9*w(),20+9*w(2)); s['a']=lay(s['H']); s['lean']=-.05+.07*w(1,.1); s['hip']=s['hip']+(7*w(1,.1),14); s['nod']=.10*w(1,.25); s['shut']=True
        s['sx']=880+9*w(); s['ssy']=.93+.03*w(2); s['sle']=.09*w(1,.1); s['eye']='spin'; s['spin']=2*pi*i/n*2; s['mouth']='open'; s['prot']=.10*w(1,.2); s['halo']=(500+6*w(1,.2),456,372.,6*w(1,.2))
        for q in range(3):
            a=2*pi*(i/n+q/3); s['fx'].append(('star',s['sx']+82*cos(a),s['sg']-232+15*sin(a),13+3*sin(a),.4*sin(a)))
        st.append(settle(s))
    return st
def death(n=66):
    """쫄병이 깔려 뻗고 칼이 떨어지면 홍도는 꼿꼿이 선 채 앞으로 넘어간다. 고리는 토막 나 떨어지고 쫄병이 흰 깃발을 든다"""
    st=[]; drop=((-70,.5),(20,-.4),(60,.35),(-95,1.5),(30,1.4))
    for i in range(n):
        s=still(0,60); s['H']=np.array((float(key(i,(0,992),(12,1000))),float(key(i,(0,784),(4,764,'o'),(12,1012,'i'),(15,996,'o'),(18,1012,'i'))))); s['a']=lay(s['H'])
        fs=spine(s)+(0,3); u=float(key(i,(12,0),(30,1,'i'),(33,.955,'o'),(37,1,'i'))); s['lean']=float(key(i,(0,-.08),(6,.03),(12,-.06),(20,-.02)))*(1-u)+1.50*u
        up=np.array((507.+(fs[0]-spine({**s,'H':REST,'a':A0})[0]),fs[1]-319)); s['hip']=up*(1-u)+np.array((742.,GY-92.))*u+(0,-46*sin(pi*u)); s['foot']=fs*(1-u)+np.array((490.,GY-40.))*u; s['b1']=1.25*u
        s['t2']=.31*(1-u)+2.75*u; s['k2']=2.55*(1-u)+3.35*u; s['b2']=s['k2']-1.93; s['shut']=i>=8; s['nod']=float(key(i,(12,0),(24,-.12),(34,.10),(40,0)))
        s['fold']=1-.70*u; s['lift']=float(key(i,(0,0),(9,-50),(16,40),(30,-30),(40,0))); s['amp']=20*(1-u)+7*u; s['wind']=min(i,44)/44
        s['sx']=880+float(key(i,(8,0),(14,40),(66,40))); s['sg']=GY-4; k=float(key(i,(0,0),(8,.18),(13,1,'i'))); s['ssy']=1-.46*k; s['sle']=.05*k; s['eye']='pinch' if i<13 else 'dead'; s['mouth']='open' if i<20 else 'flat'
        s['feet']=[(s['sx']-22-34*k,GY,2.9 if k>.5 else 0),(s['sx']+22+34*k,GY,.1)]
        if i>=13: s['hands']=[(s['sx']-104,GY-20),(s['sx']+96,GY-26-float(key(i,(38,0),(46,86,'o'),(65,86))))]
        s['prot']=.22*k; s['plift']=float(key(i,(10,0),(15,40,'o'),(21,0,'i')))
        f=max(0,i-10)/FPS; seg=[]
        for q,(dx,b) in enumerate(drop):
            y=min(1300.,1500*max(0,f-.04*q)**2); v=y/1300; seg.append((dx*v,y,b*v))
        s['segs']=seg; s['sundrop']=min(905.,1300*max(0,f-.1)**2); s['shade']=(560,430)
        for g0,r,x0,far in ((12,17,560,420),(30,24,900,240)):
            g=i-g0
            if 0<=g<12:
                e=1-(1-g/12)**2
                for d in (-1,1): s['fx'].append(('puff',x0+d*(far+70*e),GY-6-16*e,r*(1-g/12)+2))
        if i>=40: s['fx'].append(('flag',s['sx']+96,GY-112,.12*sin(i*.55)))
        st.append(settle(s))
    return st
def swing():
    """공격 46장 (22번째에 때림). 앞뒤로 쉬는 장을 붙여 머리카락 용수철을 잇는다"""
    return secondary([settle(s) for s in rest(16)]+attack()+[settle(s) for s in rest(16)])[16:16+N]
def clouds(make,loop):
    """해에 걸린 구름 둘: 해가 움직이면 용수철로 늦게 따라오고, 가만히 있으면 서로 어긋나게 흐른다"""
    def made():
        st=make(); n=len(st); at=np.array([sunspot(s) for s in st]); out=[]
        for k,z,cap in ((150.,.42,46.),(95.,.36,58.)):
            x=at[0].copy(); v=np.zeros(2); c=2*z*math.sqrt(k); lag=np.zeros((n,2)); dt=1/FPS/8
            for lap in range(3 if loop else 1):
                for i in range(n):
                    j=(i+1)%n if loop else min(i+1,n-1); d=x-at[i]; lag[i]=d*min(1,cap/max(np.hypot(*d),1e-6))
                    for q in range(8): v+=(k*(at[i]+(at[j]-at[i])*q/8-x)-c*v)*dt; x=x+v*dt
            out.append(lag)
        for i,s in enumerate(st):
            u=2*pi*i/n if loop else 0; s['drift']=(out[0][i]+(9*sin(u),1.5*sin(u+1)),out[1][i]+(-11*sin(u+.5),1.5*cos(u)))
        return st
    return made
ANIMS={k:clouds(f,k in ('Walk','Dazed','Idle')) for k,f in dict(Walk=walk,Attack=swing,Hit=hit,Dazed=dazed,Idle=idle,Death=death).items()}
