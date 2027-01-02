"""번개 공격 효과 조각내기: Approved/BoltFx_raw.png·BoltHit_raw.png (Z-Image 시드 5) → Parts/BoltFx_이름.png (알파를 곱한 채, 아래 가운데가 땅에 닿는 자리)

  python Tools/Art/Cast/bolt_fx_parts.py     # 조각과 Saved/PixelTest/BoltFx_parts.png (눈으로 확인)"""
import os, numpy as np, cv2
HERE=os.path.dirname(os.path.abspath(__file__)); ROOT=os.path.join(HERE,'..','..','..'); UP=3
# 이름: (원본, 둘레 다각형, 바닥 가운데 x·y). 넷은 폭발 차례, needle 은 땅을 훑는 바늘, streak 은 붓이 지나간 자국
CUT={'flash':('BoltFx',[(40,470),(221,470),(221,830),(40,830)],(137,797)),
     'crown':('BoltFx',[(222,140),(500,140),(500,840),(222,840)],(374,797)),
     'shred':('BoltFx',[(500,230),(790,230),(822,770),(822,840),(500,840)],(655,797)),
     'wisp':('BoltFx',[(824,520),(980,520),(980,830),(824,830)],(880,797)),
     'burst':('BoltHit',[(690,640),(985,390),(1005,640),(985,1010),(545,1010),(530,930),(668,905),(655,862),(700,850),(716,800),(716,740)],(790,905)),
     'needle':('BoltHit',[(195,855),(470,852),(560,862),(620,871),(672,884),(610,892),(540,899),(450,896),(195,885)],(670,885)),
     'streak':('BoltHit',[(2,540),(180,612),(250,702),(330,740),(500,800),(512,846),(480,862),(2,790)],(505,840))}
def raw(n): a=cv2.imread(os.path.join(ROOT,'Tools','Art','AI','Approved',n+'_raw.png')); return cv2.cvtColor(a,cv2.COLOR_BGR2RGB)
def cut(name):
    src,poly,foot=CUT[name]; a=cv2.resize(raw(src),None,fx=UP,fy=UP,interpolation=cv2.INTER_CUBIC); h,w=a.shape[:2]; m=np.zeros((h,w),np.uint8); cv2.fillPoly(m,[np.array(poly)*UP],1)
    lo=(a.min(2)>(150 if name=='streak' else 215)).astype(np.uint8); b=np.maximum(lo,0); big=np.ones((h+2,w+2),np.uint8)*0; cv2.floodFill(b,big,(30,30),2); out=(b==2) if name not in ('streak','shred') else lo>0
    al=((1-out)*m).astype(np.uint8); al=cv2.erode(al,np.ones((2,2),np.uint8)); f=a.astype(np.float32); lum=f.mean(2,keepdims=True); sat=f.max(2,keepdims=True)-f.min(2,keepdims=True)
    gold=np.clip(sat/60,0,1); f=f*gold+np.where(lum<110,lum*.35+12,np.where(lum>200,255,lum))*(1-gold)      # 먹은 더 검게, 흰 속은 희게
    if name=='burst': x=np.arange(w)[None,:]; y=np.arange(h)[:,None]; al[(x<735*UP)&(y<862*UP)&(lum[...,0]>70)]=0      # 스케이트보드 앞머리
    g=al.astype(np.float32)
    if name=='streak': g*=np.clip(np.arange(w)[None,:]/UP/190,0,1)**.8
    n,l,s,_=cv2.connectedComponentsWithStats((g>0).astype(np.uint8)); small=np.isin(l,np.where(s[:,4]<60)[0]); g[small]=0
    o=np.dstack([np.clip(f,0,255)*g[...,None],g*255]); ys,xs=np.where(g>0); fx,fy=foot[0]*UP,foot[1]*UP; r=int(max(fx-xs.min(),xs.max()-fx))+6; t=int(ys.min())-6; d=int(max(ys.max()-fy,0))+6
    o=cv2.copyMakeBorder(o,UP*600,UP*600,UP*1100,UP*1100,cv2.BORDER_CONSTANT); fx+=UP*1100; fy+=UP*600; t+=UP*600; o=o[t:fy+d,fx-r:fx+r]; o=cv2.resize(o,None,fx=1/UP,fy=1/UP,interpolation=cv2.INTER_AREA); return o,d/UP
if __name__=='__main__':
    V=[]
    for n in CUT:
        o,d=cut(n); p=o.clip(0,255).round().astype(np.uint8); cv2.imwrite(os.path.join(HERE,'Parts','BoltFx_%s.png'%n),p[...,[2,1,0,3]]); print("'%s':%d,"%(n,round(d)),p.shape)
        c=np.zeros((700,max(p.shape[1],60)+20,3),np.float32)+(104,178,150); h,w=p.shape[:2]; c[690-h:690,10:10+w]=c[690-h:690,10:10+w]*(1-p[...,3:]/255.)+p[...,[2,1,0]]; V.append(c)
    cv2.imwrite(os.path.join(ROOT,'Saved','PixelTest','BoltFx_parts.png'),np.hstack(V))
