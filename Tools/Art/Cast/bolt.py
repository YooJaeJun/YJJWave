"""번개(철가방 배달부) 동작: 걷기 28 · 공격 46 · 맞기 14 · 기절 30 · 숨쉬기 60 · 쓰러짐 66장 (30장/초)"""
from bolt_draw import *
from hongdo import foot,wave,WALK,T,L,V

HIT=22; N=46; FAR=1000.; LAND=GY-BH-6; DASH=290.
def hand(s): return at(turn(torso(s),SHR,s['ar']),GRIP)[0]+(6,-28)
def springs(st,loop):
    """머리카락·자락·젓가락·면·그릇은 몸보다 늦게 따라온다"""
    n=len(st); hp=np.array([s['hip'] for s in st]); hd=np.array([hand(s) for s in st]); X=np.zeros(5); Vv=np.zeros(5); K_=np.array((230,190,260,300,420.)); C=np.array((15,13,12,10,17.))
    for lap in range(3 if loop else 1):
        for i in range(n):
            j=(i-1)%n if loop else max(i-1,0); d=hp[i]-hp[j]; h=hd[i]-hd[j]
            G=np.array((np.clip(-d[1]*2.3,-150,105),np.clip(-d[1]*1.7,-110,70),np.clip(-d[1]*.006-d[0]*.004,-.22,.22),np.clip(-h[0]*.05,-1.4,1.4),np.clip(h[0]*.016,-.4,.4)))
            for _ in range(4): Vv+=((G-X)*K_-Vv*C)/120; X=X+Vv/120
            s=st[i]; s['_']=X.copy()
    for s in st: l,f,a,z,b=s.pop('_'); s['lift']+=l; s['flap']+=f; s['hem']+=-f*.5; s['sa']+=a; s['slosh']+=z; s['ban']+=b
    return st
def rest(n,t0=0):
    out=[]
    for i in range(n): s=settle(base()); s['wind']=(t0+i)/22.; out.append(s)
    return out

# 걷기: 쫄병 둘이 엇박자로 종종걸음, 철가방이 앞뒤로 까딱인다. 번개는 파도타기하듯 무릎으로 받는다
def stride(i):
    s=base(); i%=WALK; beans=[]; Y=[]
    for o in (0,3.5): Y.append(-26*abs(sin(2*pi*(i+o)/T))**.8)
    s['box']=np.array((X0+3*wave(i,2,.1),BY-2+np.mean(Y))); s['ba']=-.03+(Y[1]-Y[0])/308*.8
    f0=np.array((X0+STANDX,BY-BH-15.)); s['foot']=ontop(s,STANDX)+(0,6); s['b1']=s['ba']*.7
    s['lean']=-.03+.022*wave(i,2,.1); s['hip']=np.array((f0[0]+8+5*wave(i,2,.2),f0[1]-216+(s['foot'][1]-f0[1])*.3+3*wave(i,4,.3))); s['sy']=1+.007*wave(i,4,.4)
    s['nod']=.02*wave(i,2,.28)+.02; s['ar']=.05*wave(i,2,.25); s['al']=-.06+.10*wave(i,2,.35); s['ban']=.03*wave(i,2,.45); s['slosh']=.45*wave(i,4,.2)
    s['t2']=-.44+.07*wave(i,2,.2); s['k2']=1.12+.12*wave(i,2,.35); s['b2']=.05*wave(i,2,.5)
    s['wind']=2*i/WALK; s['amp']=23.; s['lift']=-16+7*wave(i,2,.5); s['flap']=-8+6*wave(i,2,.45); s['hem']=-8+6*wave(i,2,.4); s['sa']=.018*wave(i,2,.4)
    for q,(u,o) in enumerate(((-150,0),(158,3.5))):
        b=beanat(s,u,q); b['sg']-=10+12*abs(sin(2*pi*(i+o)/T))**.8; b['ssy']=(b['sg']+8-at(boxm(s),(u,BH))[0][1])/214; b['sle']=.11+.06*wave(i,2,.1+.5*q); ph=(i+o)/T; F=[]
        for k,z in ((-12,0.),(12,.5)): x,y,a=foot(ph+z); F.append((b['sx']-6+k*.5+x*.86,GY+y,a))
        b['feet']=F; b['eye']='pinch' if q==0 else 'dot'; b['mouth']='grit'; b['look']=(4,-1); beans.append(b)
    s['beans']=beans; s['shade']=(500,350); fx=s['fx']
    for q,x in ((0,340),(1,650)):
        for e in range(0,WALK,7):
            g=(i-e-3*q)%WALK
            if g<9: u=g/9; r=np.random.RandomState(e+9*q); fx.append(('puff',x-30-V*g*.55,GY-6-(12+16*r.rand())*u**.7,(7+8*r.rand())*(1-u)**.6+2))
    for e,b in ((3,-1),(17,1)):
        g=(i-e)%WALK
        if g<9: x=beans[0]['sx']-62-5*g; y=beans[0]['sg']-120-14*g+1.7*g*g; fx.append(('line',(x,y),(x-4,y+11),8))
    return settle(s)
def walk(): return [stride(i) for i in range(WALK)]

def attack():
    """웅크림 → 던져 올림 → 공중에서 철가방 한 바퀴(스케이트보드 킥플립) → 밟고 내리찍기 → 철가방째 튀어 돌아옴"""
    st=[]
    for t in range(N):
        s=base(); air=6<t<20; g=t-HIT
        s['box']=np.array((float(key(t,(0,X0),(6,X0),(14,X0+190),(17,X0+230),(HIT,FAR),(31,FAR),(41,X0))),
            float(key(t,(0,BY),(4,BY+46,'o'),(6,BY-20,'i'),(13,500,'o'),(16.5,500),(HIT,LAND,'i'),(HIT+2.5,LAND-26,'o'),(HIT+5,LAND,'i'),(31,LAND),(36,560,'o'),(41,BY+4,'i'),(42.5,BY+44,'o'),(45,BY)))))
        s['ba']=float(key(t,(0,-.03),(4,.0),(6,-.16),(18,2*pi+.02,'s'),(20,2*pi+.20),(HIT,2*pi),(31,2*pi),(34,2*pi-.24),(39,2*pi+.08),(41,2*pi-.03),(45,2*pi-.03)))-(2*pi if t>=19 else 0)
        s['bs']=(1,1) if t<HIT else (float(key(t,(HIT,1.07),(HIT+3,.98),(HIT+6,1))),float(key(t,(HIT,.84),(HIT+3,1.05),(HIT+6,1))))
        s['lid']=float(key(t,(HIT,0),(HIT+2,.42,'o'),(HIT+6,.08),(HIT+8,0)))
        s['lean']=float(key(t,(0,0),(4,.10),(8,-.10),(13,-.22),(17,-.26),(HIT-1,.20,'i'),(HIT+1,.24),(28,-.03),(31,.10),(35,-.14),(41,.06),(45,0)))
        cr=float(key(t,(0,226),(4,158,'o'),(6,228,'i'),(20,206),(HIT+1,138,'o'),(27,232),(29,222),(31,160),(34,226),(40,214),(42.5,160,'o'),(45,226)))
        on=ontop(s,STANDX)+(0,6); hipon=on+(6+sin(s['lean'])*120,-cr); s['b1']=s['ba'] if not air else float(key(t,(6,0),(10,.5),(16,.35),(20,.1)))
        if air:
            a=np.array(key(t,(6,tuple(hipon) if t==6 else (X0+2,BY-BH-235.)),(13,(X0+120,62.),'o'),(16.5,(X0+165,58.)),(20,(FAR-90,520.),'i'))); u=float(key(t,(16.5,0),(20,1,'i')))
            s['hip']=a*(1-u)+hipon*u; tuck=float(key(t,(6,222),(10,178),(16,160),(20,206))); s['foot']=(s['hip']+(-6-26*sin(pi*min(1,(t-6)/12)),tuck))*(1-u)+on*u
        else: s['hip'],s['foot']=hipon,on
        s['sy']=float(key(t,(0,1),(4,.95),(7,1.07),(12,1.),(17,1.),(20,1.07),(HIT+1,.90,'o'),(27,1.02),(31,.96),(34,1.04),(42,.95),(45,1)))
        s['nod']=float(key(t,(0,0),(4,.12),(8,-.10),(14,-.14),(17,-.10),(HIT,.16),(HIT+2,.20),(28,-.05),(31,.08),(36,-.08),(42,.10),(45,0)))
        s['ar']=float(key(t,(0,0),(4,.42),(9,-.22,'o'),(17,-.30),(HIT,.36,'i'),(HIT+2,.44),(HIT+7,-.26,'o'),(35,-.26),(40,.18),(45,0)))
        s['al']=float(key(t,(0,0),(4,-.45),(9,.55,'o'),(17,.70),(HIT,-.45,'i'),(28,.10),(31,-.40),(35,.5),(41,-.2),(45,0)))
        s['t2']=float(key(t,(0,-.47),(4,-.30),(9,-.95),(16,-1.05),(HIT,-.12,'i'),(HIT+2,-.05),(28,-.60),(31,-.30),(35,-.85),(41,-.35),(45,-.47)))
        s['k2']=float(key(t,(0,1.15),(4,1.45),(9,1.35),(16,1.05),(HIT,.55,'i'),(28,1.15),(31,1.4),(35,.9),(41,1.3),(45,1.15)))
        s['eye']='pinch' if 3<=t<6 or HIT<=t<HIT+5 else 'shut' if 41<=t<44 else 'star'
        # 쫄병: 던지고, 올려다보고, 쿵에 튀어 오르고, 손 벌려 받는다
        beans=[]
        for q,u0 in enumerate((-150,158)):
            held=t<=6 or t>=41; b=beanat(s,u0,q) if held else beanat(base(),u0,q)
            if held: b['eye']='pinch'; b['mouth']='grit'
            else:
                x0=b['sx']; b['sx']=x0+float(key(t,(6,0),(12,-14-50*q),(31,-14-50*q),(38,0))); hop=float(key(t,(6,0),(8,22,'o'),(10.5,0,'i'),(HIT+q,0),(HIT+3+q,62-16*q,'o'),(HIT+7+q,0,'i'))); b['sg']=GY-4-hop
                b['ssy']=float(key(t,(6,1.14),(9,.95),(12,1.),(HIT,1.),(HIT+1+q,.9),(HIT+4+q,1.10),(HIT+8+q,.84),(31,1),(41,1.02)))
                up=float(key(t,(7,1),(13,.35),(HIT,.5),(HIT+3,1),(29,.3),(35,1))); y=b['sg']-130; b['hands']=[(b['sx']-88+10*up,y+40-150*up),(b['sx']+88-10*up,y+40-150*up)]; b['feet']=[(b['sx']-26,b['sg']+4+(6 if hop>4 else 0),0),(b['sx']+26,b['sg']+4+(6 if hop>4 else 0),0)]
                b['look']=(5,-9) if t<HIT or t>30 else (9,0); b['mouth']='open' if t<12 or HIT<=t<HIT+8 or t>33 else 'flat'; b['plift']=float(key(t,(HIT+q,0),(HIT+4+q,34,'o'),(HIT+9+q,0,'i'),(HIT+10.5+q,6,'o'),(HIT+12+q,0,'i'))); b['prot']=float(key(t,(HIT,0),(HIT+4,-.18),(HIT+9,0)))
            beans.append(b)
        s['beans']=beans; s['shade']=(float(key(t,(0,500),(14,600),(HIT,780),(31,780),(41,500))),float(key(t,(0,330),(13,250),(HIT,520),(31,520),(36,380),(41,330)))); fx=s['fx']
        bx=FAR+30
        if 18<=t<HIT: k=(t-17)/4; fx.append(('under','streak',s['box'][0]+60,s['box'][1]-BH+30,.8+.45*k,.8+.45*k,.62)); fx.append(('under','streak',s['box'][0]-190,s['box'][1]-BH+40,.6+.4*k,.6+.4*k,.70))      # 붓이 지나간 자국
        # 쿵: 번쩍 → 먹 기둥이 솟고 → 부서져 흩어지고 → 금빛 부스러기만 남는다 (Z-Image 그림, 크기와 기울기는 코드가)
        if 0<=g<16:
            F=bx+262; B=bx-262; y=GY+4
            if g==0: fx+=[('art','flash',F,y,1.5,1.9,.25),('under','burst',F-40,y-95,1.05)]
            elif g<4: k=(.86,1.06,1.12)[g-1]; fx+=[('under','burst',F-50,y-108,1.12+.05*g),('art','crown',F,y,k*.92,k,.24),('under','crown',B+30,y,-k*.62,k*.62,-.34)]
            elif g<9: q=(g-4)/4; fx+=[('art','shred',F+14*q,y,1.02+.12*q,1.05-.42*q*q,.22),('under','shred',B+20-20*q,y,-(.66+.1*q),.68-.34*q*q,-.3)]
            else: q=(g-9)/6; fx+=[('art','wisp',F+24*q,y,1.15-.2*q,(1.2-.1*q)*(1-q)**.6+.05,.15),('under','wisp',B-16*q,y,-.8,.85*(1-q)**.6+.05,-.2)]
            if g<8: q=g/7; L=.35+.45*(1-(1-q)**2); fx+=[('art','needle',bx+300+150*q,y+6,-L*.62,1.25*(1-q)+.1),('art','needle',bx-300-260*q,y+6,L*.8,1.25*(1-q)+.1)]      # 땅을 훑는 바늘
        if 0<=g<18:
            for k,(vx,vy) in enumerate(((-620,-760),(-330,-1150),(-80,-1330),(210,-1260),(470,-1080),(330,-820))):
                q=g/FPS; y=GY-70+vy*q+1700*q*q
                if y<GY: x=bx+(-1 if vx<0 else 1)*230+vx*q; fx.append(('chip',x,y,k+q*9))
        g=t-41
        if 0<=g<5:
            for x,d in ((320,-1),(680,1)): fx.append(('under','shred',x+12*d*g,GY+4,.34*d,.3*(1-g/5)+.03,.45*d))
        s['t']=t; st.append(settle(s))
    # 짜장면: 쿵에 손에서 튀어 올라 돌다가 돌아오는 길에 받는다
    a,b=HIT+1,39; A,B=hand(st[a]),hand(st[b])
    for t in range(a,b): u=(t-a)/(b-a); st[t]['bowl']=(*(A+(B-A)*u+(0,-560*u*(1-u))),.06+2*pi*u*u*(3-2*u))
    return st
def swing():
    st=rest(16)+attack()+rest(16)
    for i,s in enumerate(st): s['wind']=i/20.; s['amp']=20.
    return springs(st,False)[16:16+N]

def still(i,n):
    s=base(); w=lambda k=1,p=0.: sin(2*pi*(k*i/n-p))
    s['box']=np.array((X0,BY+3*w(2))); s['ba']=-.03+.006*w(1,.2); s['foot']=ontop(s,STANDX)+(0,6); s['lean']=.012*w(1,.1); s['hip']=np.array((X0+2+4*w(1,.1),s['foot'][1]-224+3*w(2,.12))); s['sy']=1+.008*w(2,.2)
    s['nod']=.018*w(1,.2); s['ar']=.03*w(1,.25); s['al']=.07*w(1,.3); s['ban']=.06+.02*w(1,.4); s['slosh']=.15*w(2,.3); s['t2']=-.47+.05*w(1,.15); s['k2']=1.15+.10*w(1,.25); s['wind']=i/n; s['amp']=17.; s['lift']=4*w(1,.3); s['flap']=4*w(1,.35); s['hem']=4*w(1,.4)
    return s
def idle(n=60):
    st=[]
    for i in range(n):
        s=still(i,n); s['eye']='shut' if 40<=i<46 else 'star'; s['beans']=[beanat(s,-150,0),beanat(s,158,1)]; a,b=s['beans']
        a['look']=b['look']=(0,-6) if 16<=i<34 else (0,0); b['mouth']='grit' if i>=34 else 'flat'; a['sle']=.03*sin(2*pi*i/n)
        # 그릇을 손끝에서 한 바퀴 튕겨 올린다
        if 18<=i<32: u=(i-18)/14; h=hand(s); s['bowl']=(h[0],h[1]-300*u*(1-u),s['ban']+2*pi*u*u*(3-2*u)); s['ar']+=.10*sin(pi*u)
        st.append(settle(s))
    return st
def hit(n=14):
    st=[]
    for i in range(n):
        s=still(0,60); k=float(key(i,(0,.7),(2,1,'o'),(8,-.14),(13,0))); m=max(0,k)
        s['box']=s['box']+(-16*k,24*m); s['ba']=-.03-.07*k; s['foot']=ontop(s,STANDX)+(0,6); s['lean']=-.17*k; s['hip']=s['foot']+(2-26*k,-224+20*m); s['nod']=.14*k; s['eye']='pinch' if i<9 else 'star'; s['b1']=s['ba']
        s['ar']=-.45*k; s['al']=.5*k; s['t2']=-.47-.35*k; s['k2']=1.15-.3*k; s['ban']=.06-.45*k; s['slosh']=1.3*k; s['lift']=55*k; s['flap']=34*k; s['hem']=-16*k; s['sa']=-.10*k
        s['beans']=[beanat(s,-150,0),beanat(s,158,1)]
        for b in s['beans']: b['eye']='pinch' if i<9 else 'dot'; b['mouth']='grit' if i<9 else 'flat'; b['sle']=-.06*k
        st.append(settle(s))
    return st
def dazed(n=30):
    st=[]
    for i in range(n):
        s=still(i,n); w=lambda k=1,p=0.: sin(2*pi*(k*i/n-p))
        s['box']=s['box']+(10*w(),12+6*w(2)); s['ba']=-.03+.045*w(1,.1); s['foot']=ontop(s,STANDX)+(0,6); s['lean']=-.03+.12*w(1,.2); s['hip']=s['foot']+(2+14*w(1,.2),-212); s['nod']=.15*w(1,.33); s['eye']='spin'; s['spin']=2*pi*i/n*2; s['b1']=s['ba']
        s['ar']=.35+.16*w(1,.3); s['al']=-.35+.2*w(1,.4); s['t2']=-.05+.12*w(1,.3); s['k2']=1.55+.12*w(1,.4); s['ban']=.28*w(1,.35); s['slosh']=.9*w(1,.5)
        s['beans']=[beanat(s,-150,0),beanat(s,158,1)]
        for q,b in enumerate(s['beans']): b['eye']='spin'; b['spin']=2*pi*i/n*2+q; b['mouth']='open'; b['sle']=.08*w(1,.1+.2*q)
        top=at(turn(torso(s),NECK,s['nod']),(1010,40))[0]
        for q in range(3): a=2*pi*(i/n+q/3); s['fx'].append(('star',top[0]+120*cos(a),top[1]-14+20*sin(a),17+4*sin(a),.4*sin(a)))
        st.append(settle(s))
    return st
def death(n=66):
    """쫄병 둘이 뻗고 철가방이 쿵. 번개는 붕 떴다가 엉덩방아, 눈에서 별이 빠지고 짜장면을 뒤집어쓴다"""
    st=[]; SEAT=(70.,-BH-7-30.)
    for i in range(n):
        s=still(0,60); u=float(key(i,(0,0),(5,-.06,'o'),(12,1,'i'),(15,.93,'o'),(18,1,'i'))); y0=float(s['box'][1]); s['box']=np.array((X0,y0+(LAND-y0)*u)); s['ba']=-.03+float(key(i,(0,-.05),(7,.06),(12,-.02),(15,-.02),(18,0),(30,.03),(32,-.02),(35,0)))
        s['lid']=float(key(i,(12,0),(14,.5,'o'),(18,.06),(21,0)))
        seat=at(boxm(s),SEAT)[0]; v=float(key(i,(8,0),(28,1))); f0=ontop(s,STANDX)+(0,6); up=np.array((X0+2.,min(f0[1]-218,y0-BH-15-218+30*i)))
        a=np.array(key(i,(8,tuple((X0+2,y0-BH-240.))),(17,(X0+50,300.),'o'),(28,tuple(seat),'i'))); s['hip']=up if i<8 else a if i<28 else seat+(0,float(key(i,(28,8),(31,-20,'o'),(34,6,'i'),(37,0))))
        s['foot']=f0 if i<7 else s['hip']+np.array(key(i,(7,(0,222)),(14,(-40,176)),(28,(128,104)),(31,(150,78)),(35,(138,112)))); s['b1']=float(key(i,(7,0),(14,.5),(28,-.35),(31,-.6),(36,-.28)))
        s['lean']=float(key(i,(0,-.10),(7,.08),(17,-.34),(28,-.12),(31,.10),(38,-.04))); s['nod']=float(key(i,(0,.1),(14,-.15),(28,.0),(31,.24,'o'),(37,.04),(40,.18,'o'),(46,.10)))
        s['t2']=float(key(i,(7,-.47),(15,-.8),(28,-.25),(31,-.5),(36,-.08))); s['k2']=float(key(i,(7,1.15),(15,.7),(28,.3),(31,-.1),(36,.62))); s['knee']=1
        s['ar']=float(key(i,(0,-.2),(14,-.7),(28,-.2),(31,.5),(40,.95))); s['al']=float(key(i,(0,.3),(14,.9),(28,.2),(32,-.5),(40,-.75)))
        s['eye']='pinch' if i<30 else 'blank'; s['wind']=min(i,44)/30; s['amp']=17-10*min(1,i/40); s['lift']=float(key(i,(0,0),(10,-10),(16,40),(27,-95),(31,70),(38,24),(50,30))); s['flap']=float(key(i,(8,0),(16,30),(27,-70),(31,30),(40,12))); s['hem']=float(key(i,(16,0),(27,24),(34,0))); s['sa']=float(key(i,(14,0),(28,-.1),(31,.12),(38,0)))
        # 그릇: 높이 떴다가 뒤집혀 투구에 얹힌다
        top=at(turn(torso(s),NECK,s['nod']),(1000,52))[0]; h0=np.array((700.,160.))
        if i>=6: z=float(key(i,(6,0),(40,1))); s['bowl']=(*((h0*(1-z)+(top+(0,-10))*z)+(0,-1500*z*(1-z)*.9)),.06+3*pi*min(1,z*1.02)) if i<40 else (top[0],top[1]-10+float(key(i,(40,8),(42,-12,'o'),(44,0,'i'))),pi+.10+s['nod'])
        s['slosh']=float(key(i,(6,0),(40,0),(42,1,'o'),(48,0))); B=[]
        for q,(x1,ux) in enumerate(((100.,-150),(905.,158))):
            b=beanat(still(0,60),ux,q); k=float(key(i,(3,0),(12,1,'i'))); out=float(key(i,(8,0),(20,1,'o'))); b['sx']+=(x1-b['sx'])*out; hop=float(key(i,(9,0),(14,70,'o'),(20,0,'i'))); b['sg']=GY-4-hop; b['ssy']=1-.42*k+.0*out; b['sle']=(.22 if q else -.22)*sin(pi*out); b['eye']='pinch' if i<14 else 'dead'; b['mouth']='open' if i<22 else 'flat'
            b['feet']=[(b['sx']-48,b['sg']+4,2.9),(b['sx']+48,b['sg']+4,.1)]; b['hands']=[(b['sx']-100,b['sg']-16),(b['sx']+96,b['sg']-22-(float(key(i,(44,0),(51,86,'o'))) if q else 0))]; b['plift']=float(key(i,(8,0),(15,70,'o'),(22,0,'i'),(24,10,'o'),(26,0,'i'))); b['prot']=.18*k; B.append(b)
        s['beans']=B; s['shade']=(500,float(key(i,(0,330),(20,520))))
        for g0,far,r in ((12,300,26),(28,200,17)):
            g=i-g0
            if 0<=g<12: e=1-(1-g/12)**2; [s['fx'].append(('under','shred',X0+d*(far+60*e),GY+4,d*r*.017,r*.017*(1-g/12)**.7+.02,.3*d)) for d in (-1,1)]
        if 30<=i<50:      # 눈에서 빠져나온 별 둘
            g=(i-30)/FPS; E=at(turn(torso(st[30] if len(st)>30 else s),NECK,(st[30] if len(st)>30 else s)['nod']),[(1008,500),(1219,497)])
            for (x,y),vx,r in zip(E,(70,190),(20,16)):
                Y=y-330*g+1500*g*g; s['fx'].append(('star',x+vx*g,min(Y,LAND-BH-20 if x+vx*g<X0+BW else GY-14),r*(1 if i<44 else (50-i)/6),8*g,WHITE))
        if i>=46: s['fx'].append(('flag',B[1]['sx']+96,B[1]['hands'][1][1],.12*sin(i*.55)))
        st.append(settle(s))
    return st
def dash(n=12):
    """내달리기: 철가방이 땅을 긁으며 미끄러지고, 손잡이를 놓치지 않은 쫄병 둘이 빨래처럼 끌려간다"""
    st=[]
    for i in range(n):
        s=base(); w=lambda k=1,p=0.: sin(2*pi*(k*i/n-p))
        s['box']=np.array((X0+DASH,LAND-8-7*abs(w(1)))); s['ba']=-.07+.018*w(2,.1); s['foot']=ontop(s,STANDX-20)+(0,6); s['b1']=s['ba']; s['lean']=.30+.025*w(2,.2); s['hip']=s['foot']+(30,-168+5*w(2,.25)); s['sy']=.97+.012*w(2,.3)
        s['nod']=-.20+.025*w(2,.4); s['ar']=.12+.06*w(2,.3); s['al']=.55+.10*w(2,.4); s['ban']=-.10+.05*w(2,.4); s['slosh']=-.7+.25*w(2,.5); s['t2']=-.62+.05*w(2,.2); s['k2']=.72+.08*w(2,.3)
        s['wind']=2*i/n; s['amp']=17.; s['lift']=26+10*w(2,.5); s['flap']=34+10*w(2,.55); s['hem']=-34+6*w(2,.4); s['sa']=.05*w(2,.3)
        grip=at(boxm(s),(-BW-56,2))[0]; B=[]
        for q in range(2):
            # 머리가 앞: 앞 쫄병은 손잡이를, 뒤 쫄병은 앞 쫄병의 발을 붙잡고 누워 펄럭인다
            a=1.44+.13*w(1,.15+.3*q); b=beanat(base(),0,q); L0=190.; b['sle']=a; b['ssy']=.9; foot=grip+np.array((-34-L0*sin(a),L0*cos(a)*.9-4+13*w(1,.3+.3*q)-10*q)); b['sx'],b['sg']=foot
            b['hands']=[tuple(grip+(0,-9)),tuple(grip+(-2,11))]; tail=foot+(-34,-6+22*w(1,.45+.3*q)); b['feet']=[(tail[0],tail[1]-13,-1.9),(tail[0]+6,tail[1]+15,-1.9)]; b['eye']='pinch'; b['mouth']='open'; b['look']=(0,0); b['plift']=12+7*w(2,.1*q); b['prot']=-.14; B.append(b); grip=tail+(4,0)
        s['beans']=B[::-1]; s['shade']=(X0+DASH-90,470); fx=s['fx']
        for k in range(3):      # 지나간 자리에 먹이 튀어 뒤로 눕는다
            g=((i+k*n/3)%n)/n; fx.append(('under','shred',s['box'][0]-BW+70-430*g,GY+4,-(.48+.16*g),(.62-.48*g)*(.9+.2*(k%2)),-.42-.3*g))
        fx.append(('under','needle',s['box'][0]-BW-150-40*w(3),GY+2,.75+.1*w(3),1.3))
        for k,(x,y,z) in enumerate(((60,-BH-60,.62),(-40,-BH-300,.5))):      # 붓이 지나간 자국
            g=((i*2+k*6)%n)/n; fx.append(('under','streak',s['box'][0]+x-150*g,s['box'][1]+y,z*(.8+.4*g),z*(1.1-.5*g),-.27))
        h=i%4; fx.append(('art',('flash','burst','burst','shred')[h],s['box'][0]+BW-6-14*h,GY+4-(0,44,48,0)[h],(.85,.50,.56,.5)[h],(.85,.50,.56,.42)[h],(-.75,-.12,.1,-.5)[h]))      # 앞머리가 땅을 긁으며 튀는 불꽃
        st.append(settle(s))
    return st
ANIMS=dict(Walk=walk,Attack=swing,Hit=hit,Dazed=dazed,Idle=idle,Death=death,Dash=dash)
