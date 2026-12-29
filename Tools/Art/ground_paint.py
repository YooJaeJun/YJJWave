"""붓으로 칠한 전장 바닥 (먹선 없음): 1280x720 원화 한 장으로 전장과 둘레를 채운다.

흙길은 전장의 길 자리에 맞추고, 길 밖은 원화의 깨끗한 띠만 골라 자리를 바꿔 가며 겹쳐 잇는다 (바위·덤불이 거꾸로 서거나 잘리지 않게).
확대로 흐려진 만큼 같은 원화의 잔 붓결을 거의 원래 크기로 한 번 더 얹는다. generate_art.py 의 Ground*.png 가 부른다.
"""
import os

import cv2
import numpy as np
from PIL import Image

APPROVED = os.path.join(os.path.dirname(os.path.abspath(__file__)), "AI", "Approved")
S = 3.4      # 원화 1px = 바닥 그림 몇 px (기본 확대에서 화면 약 1.5배)
# 원화 높이 비율. road: 흙길 위·아래 끝, near: 길에 붙여 그대로 쓰는 자리, far: 그 바깥을 이어 채우는 깨끗한 띠
BANDS = {"PaintForest.png": dict(road=(.425, .565), near=(.10, .80), far=(.06, .40)),
         "PaintMountain.png": dict(road=(.43, .59), near=(.24, .73), far=(.24, .41)),
         "PaintGraveyard.png": dict(road=(.49, .65), near=(.22, .725), far=(.20, .47))}

# 되풀이되면 눈에 띄는 것(그루터기·비석)을 같은 높이의 깨끗한 풀밭으로 덮는다: 지울 자리 (x0, y0, x1, y1) 와 덮을 풀밭의 시작 x
PATCHES = {"PaintForest.png": [(966, 290, 1026, 330, 1036)],
           "PaintGraveyard.png": [(50, 150, 110, 236, 560), (134, 214, 224, 300, 600), (250, 216, 294, 252, 700), (306, 236, 414, 288, 520), (764, 222, 836, 258, 660), (964, 174, 1036, 272, 580),
                                  (970, 286, 1020, 316, 700), (1046, 140, 1116, 200, 640), (1126, 180, 1280, 252, 580), (404, 110, 542, 170, 620), (924, 312, 960, 334, 760), (1100, 466, 1166, 506, 900)]}


def noise(W, H, c, rs):
    n = cv2.resize(rs.rand(H//c+2,W//c+2).astype(np.float32),(W,H),interpolation=cv2.INTER_CUBIC); return n.clip(0,1)
def whole(file, FW, FH, MX, MY, PX, field_road, seed=3):
    """전장+둘레 한 장 (PIL RGBA). FW·FH 전장, MX·MY 둘레 (월드), PX 전장 너비 픽셀, field_road 전장에서 흙길 위·아래 끝 비율"""
    road,near,far=(BANDS[file][k] for k in ('road','near','far'))
    rs=np.random.RandomState(seed); t=PX/FW; W,H=round((FW+2*MX)*t),round((FH+2*MY)*t)
    src=cv2.imread(os.path.join(APPROVED, file))[...,:3].astype(np.float32); h,w=src.shape[:2]
    clean=src.copy()
    for x0,py0,x1,py1,sx in PATCHES.get(file,()):
        mk=np.zeros((h,w),np.float32); mk[py0+6:py1-6,x0+6:x1-6 if x1<w else w]=1; mk=cv2.GaussianBlur(mk,(0,0),4)[py0:py1,x0:x1,None]
        src[py0:py1,x0:x1]=src[py0:py1,x0:x1]*(1-mk)+clean[py0:py1,sx:sx+x1-x0]*mk
    # 가로로 이음매 없는 띠: 끝과 처음을 겹쳐 섞는다
    o=w//5; a=np.linspace(0,1,o)[None,:,None]; a=a*a*(3-2*a); tile=src[:,:w-o].copy(); tile[:,:o]=src[:,:o]*a+src[:,w-o:]*(1-a)
    TW=int(tile.shape[1]*S)
    def band(col,off):
        m=cv2.resize(tile,(TW,h),interpolation=cv2.INTER_CUBIC); m=np.roll(m,off,1); m=np.concatenate([m]*(W//TW+2),1)[:,:W]
        return cv2.remap(m,np.repeat(np.arange(W,dtype=np.float32)[None],len(col),0),np.repeat(col.astype(np.float32)[:,None],W,1),cv2.INTER_CUBIC)
    r0,r1=(MY+field_road[0]*FH)*t,(MY+field_road[1]*FH)*t; s0,s1=road[0]*h,road[1]*h
    y0,y1=int(r0-(road[0]-near[0])*h*S),int(r1+(near[1]-road[1])*h*S); y0,y1=max(y0,0),min(y1,H)
    ys=np.arange(y0,y1,dtype=np.float32)
    row=np.where(ys<r0,s0-(r0-ys)/S,np.where(ys>r1,s1+(ys-r1)/S,s0+(ys-r0)/(r1-r0)*(s1-s0))).astype(np.float32)
    row=cv2.GaussianBlur(row.reshape(-1,1),(1,95),0,borderType=cv2.BORDER_REPLICATE).ravel()
    out=np.zeros((H,W,3),np.float32); out[y0:y1]=band(row,0)
    n=noise(W,H,260,rs)*.6+noise(W,H,70,rs)*.4; bh=int((far[1]-far[0])*h*S); fo=int(min(bh*.45,420))
    while y1<H:       # 아래로
        b=band(np.linspace(far[0]*h,far[1]*h,bh),int(rs.randint(0,TW))); p=y1-fo; q=min(p+bh,H); b=b[:q-p]
        al=np.clip(((np.arange(q-p)[:,None]/fo)*1.7-n[p:q]*.7),0,1)[...,None]; al=al*al*(3-2*al); out[p:q]=out[p:q]*(1-al)+b*al; y1=q
    while y0>0:       # 위로
        b=band(np.linspace(far[0]*h,far[1]*h,bh),int(rs.randint(0,TW))); q=y0+fo; p=max(q-bh,0); b=b[bh-(q-p):]
        al=np.clip((((q-p-1-np.arange(q-p))[:,None]/fo)*1.7-n[p:q]*.7),0,1)[...,None]; al=al*al*(3-2*al); out[p:q]=out[p:q]*(1-al)+b*al; y0=p
    # 붓 자국: 같은 그림의 잔결을 거의 원래 크기로 한 번 더 (길은 길 결, 풀밭은 풀밭 결). 확대해서 흐려진 것을 또렷하게
    hp=src-cv2.GaussianBlur(src,(0,0),6)
    def grain(b0,b1,sc):
        b=hp[int(b0*h):int(b1*h)]; bb=len(b)//4; f=np.linspace(0,1,bb)[:,None,None]; c=b[:len(b)-bb].copy(); c[:bb]=c[:bb]*f+b[len(b)-bb:]*(1-f)
        g=np.zeros((H,W,3),np.float32); c=cv2.resize(c,None,fx=sc,fy=sc,interpolation=cv2.INTER_CUBIC); i=0
        for y in range(0,H,len(c)):
            r=np.roll(c,int(rs.randint(0,c.shape[1])),1); r=np.concatenate([r]*(W//c.shape[1]+1),1)[:,:W]; e=min(len(c),H-y); g[y:y+e]=r[:e]
        return g
    g=grain(far[0],far[1],1.5); d=grain(road[0]+.035,road[1]-.035,2.0)
    Y=np.arange(H); m=np.clip(np.minimum(Y-r0,r1-Y)/90,0,1)[:,None,None]
    out+=(g*(1-m)+d*m*.8)*(.25+.55*n[...,None])
    return Image.fromarray(cv2.cvtColor(out.clip(0,255).astype(np.uint8),cv2.COLOR_BGR2RGB)).convert('RGBA')
