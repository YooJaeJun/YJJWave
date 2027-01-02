"""번개 인물 조각내기: Approved/HeroBolt_raw.png (Z-Image 시드 5) → Parts/Bolt_이름.png (알파를 곱한 채). 눈금 = 원본을 1800 으로 키운 자리

  python Tools/Art/Cast/bolt_parts.py     # 조각과 Saved/PixelTest/Bolt_parts.png (눈으로 확인)
머리카락·목도리 꼬리 / 몸통 / 뒷자락 / 머리(눈 네 가지) / 두 팔 / 장화 둘. 다리는 지우고 bolt_draw.py 가 관절로 그린다."""
import os, numpy as np, cv2
HERE=os.path.dirname(os.path.abspath(__file__)); ROOT=os.path.join(HERE,'..','..','..')
K,PAD=.387,60; N=1800; INK=(20,18,20)
EL=lambda r:cv2.getStructuringElement(cv2.MORPH_ELLIPSE,(2*r+1,2*r+1))
def raw():
    """배경을 지우고 노랑을 단무지색으로"""
    a=cv2.cvtColor(cv2.imread(os.path.join(ROOT,'Tools','Art','AI','Approved','HeroBolt_raw.png')),cv2.COLOR_BGR2RGB); a=cv2.resize(a,(3072,3072),interpolation=cv2.INTER_CUBIC); lo=(a.min(2)>225).astype(np.uint8); hair=np.zeros(lo.shape,np.uint8); cv2.rectangle(hair,(200,480),(1420,1400),1,-1)
    def flood(r):
        b=cv2.erode(lo,EL(r)) if r else lo.copy(); cv2.floodFill(b,np.zeros((3074,3074),np.uint8),(8,8),2); f=(b==2).astype(np.uint8); return cv2.dilate(f,EL(r))&lo if r else f
    al=1-np.where(hair==1,flood(17),flood(0)).astype(np.uint8); al[2770:,:1368]=0; al[2770:,1800:]=0
    n,l,s,_=cv2.connectedComponentsWithStats(al); al=(l==1+s[1:,4].argmax()).astype(np.uint8); al=cv2.erode(al,EL(5)); f=a.astype(np.float32); k=np.clip((f.max(2)-f.min(2))/255*2,0,1)[...,None]; f=f*(1-k)+f*np.array([1,.915,1.])*k; f[...,2]+=k[...,0]*38*(f[...,0]/255)
    f=np.clip(f,0,255)*al[...,None]; return cv2.resize(np.dstack([f,al*255.]).astype(np.float32),(N,N),interpolation=cv2.INTER_AREA)
def mask(*P,soft=1.2):
    m=np.zeros((N,N),np.float32)
    for p in P: cv2.fillPoly(m,[np.round(np.array(p)*16).astype(np.int32)],1.,cv2.LINE_AA,4)
    return cv2.GaussianBlur(m,(0,0),soft)[...,None] if soft else m[...,None]
def paint(im,m,c): return im*(1-m)+np.array((*c,255),np.float32)*m       # m 자리에 불투명하게
ARM_R=[(1158,862),(1180,790),(1205,700),(1236,645),(1290,615),(1340,590),(1400,545),(1430,490),(1500,460),(1590,500),(1590,580),(1500,650),(1510,700),(1470,720),(1330,800)]
ARM_L=[(840,770),(852,830),(812,895),(700,970),(650,985),(600,975),(560,995),(460,935),(462,870),(505,838),(570,842),(600,812),(762,752),(800,740)]
LEG_S=[(832,1246),(920,1226),(992,1204),(988,1320),(985,1440),(1100,1460),(1100,1760),(760,1760),(780,1420),(838,1420)]
LEG_K=[(1066,1158),(1052,1100),(1054,1040),(1070,1000),(1090,985),(1150,952),(1210,945),(1290,1000),(1310,1055),(1360,1050),(1560,1060),(1560,1420),(1280,1420),(1170,1230),(1185,1160),(1164,1108),(1110,1150),(1078,1156)]
HEAD=[(668,300),(688,440),(704,500),(728,556),(772,614),(806,640),(850,650),(880,640),(905,612),(912,640),(950,652),(1000,670),(1070,684),(1140,682),(1205,662),(1258,634),(1292,612),(1318,560),(1338,470),(1362,380),(1356,250),(1285,140),(1130,66),(1010,56),(850,84),(730,190)]
LOCKS=[[(868,640),(912,596),(950,640),(960,672),(955,712),(940,742),(920,738),(905,756),(884,764),(872,748),(888,716),(890,680)],[(1236,640),(1296,604),(1322,655),(1322,705),(1308,735),(1290,725),(1262,766),(1244,762),(1262,715),(1262,680)]]
HAIR=[(90,290),(600,290),(660,440),(704,500),(726,560),(772,628),(830,655),(830,680),(800,690),(790,730),(762,758),(600,815),(570,842),(480,836),(300,740),(200,870),(90,800)]
BOOT_S=[(800,1446),(822,1462),(860,1472),(900,1474),(950,1468),(992,1444),(1000,1600),(1075,1640),(1075,1740),(780,1740),(790,1500)]
BOOT_K=[(1176,1168),(1196,1142),(1226,1100),(1266,1072),(1304,1060),(1340,1050),(1400,1100),(1560,1060),(1560,1420),(1280,1420),(1160,1230)]
def eyes(head,kind):
    """뜬 눈(별) 말고: 감은 눈, 꼭 감은 눈, 별 없는 검은 눈(어질할 때 별은 코드가 돌린다)"""
    S=16; im=head.copy()
    def ell(x,y,rx,ry): q=np.linspace(0,2*np.pi,60); return list(zip(x+rx*np.cos(q),y+ry*np.sin(q)))
    if kind=='blank':
        for x,y,rx,ry in ((1008,500,46,47),(1219,497,32,47)): im=paint(im,mask(ell(x,y,rx,ry)),(0,0,2))
        return im
    skin=im[600,1040,:3]; im=paint(im,mask([(945,425),(1000,412),(1066,428),(1086,470),(1086,530),(1060,566),(1000,572),(945,556),(932,500)],[(1172,440),(1215,430),(1262,440),(1284,470),(1282,540),(1255,566),(1200,564),(1168,540),(1162,490)],soft=3),skin)
    def stroke(P,w): 
        nonlocal im; m=np.zeros((N,N),np.float32); cv2.polylines(m,[np.round(np.array(P)*S).astype(np.int32)],False,1.,w,cv2.LINE_AA,4); im=paint(im,np.minimum(m,1)[...,None],INK)
    for x,y,r,d in ((1008,505,56,1),(1222,500,44,-1)):
        if kind=='shut': q=np.linspace(np.pi*1.04,np.pi*1.96,30); stroke(list(zip(x+r*np.cos(q),y+18+r*.8*np.sin(q))),15); stroke([(x-d*r,y+12),(x-d*(r+16),y+2)],9)
        else: stroke([(x-d*r*.8,y-34),(x+d*r*.7,y),(x-d*r*.8,y+34)],15)
    return im
def parts():
    a=raw(); out={}
    out['hair']=a*mask(HAIR)
    out['armr']=paint(a,mask(LOCKS[1],[(1140,640),(1250,600),(1262,700),(1236,800),(1140,870)]),(0,0,1))*mask(ARM_R); b=a.copy(); warm=b[...,0]>b[...,2]+40; b[warm]=(0,0,1,255); out['arml']=b*mask(ARM_L)*(1-mask([(500,830),(572,830),(572,857),(500,857)]))
    out['boots']=a*mask(BOOT_S); out['bootk']=a*mask(BOOT_K)
    h=a*mask(HEAD); warm=(h[...,0]>h[...,2]+40); warm[:655]=False; warm[:,:905]=False; h[warm]=(*INK,255); light=(a[...,:3].max(2)>95)&(a[...,2]>a[...,0]*.72); lk=mask(*LOCKS,soft=0)[...,0]*light; lk=cv2.morphologyEx(lk.astype(np.uint8),cv2.MORPH_OPEN,EL(1)); ring=cv2.dilate(lk,EL(4)); m=cv2.GaussianBlur(ring.astype(np.float32),(0,0),1.)[...,None]; core=cv2.GaussianBlur(lk.astype(np.float32),(0,0),.9)[...,None]
    lock=(a*core+np.array((*INK,255),np.float32)*(1-core))*m; out['head']=h+lock*(1-h[...,3:]/255)
    for k in ('shut','pinch','blank'): out['head_'+k]=eyes(out['head'],k)
    # 몸통: 팔·다리·머리를 빼고 가려져 있던 자리를 메운다
    t=a.copy(); t=t*(1-mask(ARM_L)); t=t*(1-mask(ARM_R)); t=paint(t,mask([(798,742),(850,745),(858,905),(812,896),(806,850)]),(0,0,1)); t=paint(t,mask([(1150,690),(1216,660),(1212,780),(1172,850),(1150,850)]),(0,0,1))
    y=(252,206,60); t=t*(1-mask(HAIR)); t=paint(t,mask([(818,690),(850,640),(1220,640),(1222,668),(1140,706),(1040,696),(960,676),(900,690),(880,690)]),y); t=paint(t,mask([(868,664),(960,660),(958,742),(925,748),(905,720),(880,742)],soft=2),y); t=paint(t,mask([(858,730),(905,735),(940,752),(900,775),(868,768)],soft=2),(0,0,1))
    t[:640]=0; rest=t*(1-mask(LEG_S))*(1-mask(LEG_K))
    back=paint(np.zeros_like(a),mask([(800,1000),(1060,1000),(1150,1110),(1154,1130),(1150,1180),(1130,1240),(1100,1310),(1038,1400),(1034,1380),(1010,1358),(980,1348),(930,1338),(846,1316),(780,1295),(670,1286)]),(0,0,1)); flap=a*mask([(240,1190),(250,1000),(680,990),(850,990),(800,1120),(770,1165),(670,1290),(600,1380),(380,1330)])
    out['coat']=back*(1-flap[...,3:]/255)+flap
    out['body']=rest*mask([(780,630),(1260,630),(1230,760),(1180,870),(1168,955),(1150,962),(1100,978),(1064,1010),(1050,1060),(1052,1120),(1070,1178),(1000,1206),(900,1240),(816,1246),(810,1190),(760,1100),(700,1000),(795,930),(800,740)])
    z=round(N*K); S={}
    for k,v in out.items(): S[k]=np.clip(np.round(np.pad(cv2.resize(v,(z,z),interpolation=cv2.INTER_AREA),((PAD,PAD),(PAD,PAD),(0,0)))),0,255).astype(np.uint8)
    return S
if __name__=='__main__':
    from PIL import Image
    P=parts(); n=next(iter(P.values())).shape[0]; sh=np.full((n*3,n*4,3),(120,190,150),np.float32)
    for i,(k,v) in enumerate(P.items()):
        Image.fromarray(v,'RGBA').save(os.path.join(HERE,'Parts','Bolt_%s.png'%k)); r=sh[i//4*n:i//4*n+n,i%4*n:i%4*n+n]; r*=1-v[...,3:]/255.; r+=v[...,:3]
    im=Image.fromarray(sh.astype(np.uint8)); im.resize((im.width*2//3,im.height*2//3),Image.LANCZOS).save(os.path.join(ROOT,'Saved','PixelTest','Bolt_parts.png'))
