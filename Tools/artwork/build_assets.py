import cv2, numpy as np, json, math
from PIL import Image, ImageDraw, ImageFont, ImageFilter
src=cv2.imread('base.png'); img=src.copy()
g=cv2.cvtColor(src,cv2.COLOR_BGR2GRAY).astype(np.float32)
H,W=g.shape; yy,xx=np.mgrid[0:H,0:W]
G=json.load(open('geom.json'))
G['trim']=dict(cx=2081.9,cy=1004.0,rcap=0,rskirt=62)
OUT='assets'; import os; os.makedirs(OUT,exist_ok=True)

# ---------- texture donor (blank panel) ----------
don=src[62:182, 842:1082].astype(np.float32)
don_hp=don-cv2.GaussianBlur(don,(0,0),5)
def texture_fill(img, mask, feather=3, amp=1.0):
    """inpaint low freq + add panel texture high-pass from donor"""
    m8=(mask>0).astype(np.uint8)*255
    valid=(mask==0).astype(np.float32)
    ys,xs=np.nonzero(mask); pad=60
    y0,y1=max(ys.min()-pad,0),min(ys.max()+pad,H); x0,x1=max(xs.min()-pad,0),min(xs.max()+pad,W)
    sub=img[y0:y1,x0:x1].astype(np.float32); v=valid[y0:y1,x0:x1]
    sig=10
    num=cv2.GaussianBlur(sub*v[...,None],(0,0),sig); den=cv2.GaussianBlur(v,(0,0),sig)[...,None]
    lowsub=num/np.maximum(den,1e-4)
    low=img.astype(np.float32).copy(); low[y0:y1,x0:x1]=lowsub
    th,tw=don_hp.shape[:2]
    reps=(H//th+2, W//tw+2,1)
    tile=np.tile(np.concatenate([np.concatenate([don_hp,don_hp[:,::-1]],1),np.concatenate([don_hp[::-1],don_hp[::-1,::-1]],1)],0),(H//(2*th)+2,W//(2*tw)+2,1))[:H,:W]
    res=low+tile*amp
    a=cv2.GaussianBlur((mask>0).astype(np.float32),(0,0),feather)
    a=np.maximum(a,(mask>0)*1.0)[...,None]
    return np.clip(img*(1-a)+res*a,0,255).astype(np.uint8)

# ---------- watermark ----------
wm=np.zeros((H,W),np.uint8)
x0,x1,y0,y1=2895,2990,1140,1245
sub=g[y0:y1,x0:x1]; wm[y0:y1,x0:x1]=(sub>175)
wm=cv2.dilate(wm,np.ones((9,9),np.uint8))
img=texture_fill(img,wm,amp=0.45)

# ---------- text replace ----------
def text_mask(x0,y0,x1,y1,th=110,dil=5):
    m=np.zeros((H,W),np.uint8); m[y0:y1,x0:x1]=(g[y0:y1,x0:x1]<th)
    return cv2.dilate(m,np.ones((dil,dil),np.uint8))
INTER='/usr/share/fonts/opentype/inter/Inter-Bold.otf'
TXT=(30,32,31)
def draw_text(img, text, capH, x=None, cx=None, top=0, hscale=1.0, blur=0.55):
    sz=10
    while True:
        f=ImageFont.truetype(INTER,sz); hb=f.getbbox('H')
        if hb[3]-hb[1]>=capH*4: break
        sz+=1
    # render at 4x for quality
    bb=f.getbbox(text); w=bb[2]-bb[0]; h=hb[3]-hb[1]
    pad=20
    canvas=Image.new('L',(w+2*pad,h+2*pad),0); d=ImageDraw.Draw(canvas)
    d.text((pad-bb[0],pad-hb[1]),text,font=f,fill=255)
    tw=int(round((w+2*pad)/4*hscale)); th=int(round((h+2*pad)/4))
    a=canvas.resize((tw,th),Image.LANCZOS).filter(ImageFilter.GaussianBlur(blur))
    a=np.array(a).astype(np.float32)/255.0
    wpx=w/4*hscale
    left = x if x is not None else cx-wpx/2
    ox=int(round(left-pad/4*hscale)); oy=int(round(top-pad/4))
    region=img[oy:oy+th, ox:ox+tw].astype(np.float32)
    col=np.array(TXT[::-1],np.float32)
    # multiply-ish ink: keep panel texture faint under ink
    out=region*(1-a[...,None]*0.93)+col*a[...,None]*0.93
    img[oy:oy+th, ox:ox+tw]=np.clip(out,0,255).astype(np.uint8)
    return wpx
# title REVERB ANALYZER bbox (338,72)-(812,108)
img=texture_fill(img,text_mask(330,62,822,116))
draw_text(img,'HITCHVERB',37,x=338,top=72,hscale=475/488)
# DRIVE (2011,77)-(2092,98) ; DOUBLING (2476,77)-(2620,98)
img=texture_fill(img,text_mask(2004,70,2100,105))
img=texture_fill(img,text_mask(2468,70,2628,105))
f=ImageFont.truetype(INTER,200); 
def natural_w(t,cap): 
    hb=f.getbbox('H'); bb=f.getbbox(t); return (bb[2]-bb[0])*cap/(hb[3]-hb[1])
hs=82/natural_w('DRIVE',22)
print('label hscale',hs)
draw_text(img,'H DRIVE',22,cx=(2011+2092)/2,top=77,hscale=hs)
draw_text(img,'H DOUBLER',22,cx=(2476+2620)/2,top=77,hscale=hs)

# ---------- indicators ----------
def ind_mask(d, ang, r0, r1, halfw=6, th=110):
    cx,cy=d['cx'],d['cy']; a=math.radians(ang)
    ux,uy=math.sin(a),-math.cos(a)
    px=xx-cx; py=yy-cy
    along=px*ux+py*uy; perp=np.abs(-px*uy+py*ux)
    m=(along>r0)&(along<r1)&(perp<halfw)&(g>th)
    return m
meta={}
ROUND=['early','late','diffusion','damping','doubling','predelay','lowcut','highcut','mix','decay','trim']
for k in ROUND:
    d=G[k]
    if k=='trim':
        # detect angle
        best=None
        for a10 in range(-1800,1800,5):
            a=math.radians(a10/10); rr=np.arange(36,58,1.0)
            xs=d['cx']+rr*math.sin(a); ys=d['cy']-rr*math.cos(a)
            v=cv2.remap(g,xs.astype(np.float32).reshape(1,-1),ys.astype(np.float32).reshape(1,-1),cv2.INTER_LINEAR)[0]
            if best is None or np.median(v)>best[0]: best=(np.median(v),a10/10)
        d['ang']=best[1]; print('trim ang',best)
        r0,r1=25,66
    elif k=='decay': r0,r1=150,252
    else: r0,r1=d['rcap']+2,d['rskirt']+1
    m=ind_mask(d,d['ang'],r0,r1,halfw=7,th=95)
    # keep largest component
    n,lab,st,_=cv2.connectedComponentsWithStats(m.astype(np.uint8))
    l=1+np.argmax(st[1:,4]); m=(lab==l)
    ys,xs=np.nonzero(m)
    rr=(xs-d['cx'])*math.sin(math.radians(d['ang']))-(ys-d['cy'])*math.cos(math.radians(d['ang']))
    # sprite: square crop centered on knob with alpha from brightness
    R=int(math.ceil(d['rskirt']+8)); cx,cy=d['cx'],d['cy']
    ix,iy=int(round(cx)),int(round(cy))
    md=cv2.dilate(m.astype(np.uint8),np.ones((5,5),np.uint8))
    crop=src[iy-R:iy+R, ix-R:ix+R].astype(np.float32)
    gc=g[iy-R:iy+R, ix-R:ix+R]
    mc=md[iy-R:iy+R, ix-R:ix+R].astype(np.float32)
    base=22.0
    alpha=np.clip((gc-base)/(np.percentile(gc[m[iy-R:iy+R, ix-R:ix+R]],90)-base),0,1)*mc
    alpha=cv2.GaussianBlur(alpha,(0,0),0.5)
    rgb=np.clip((crop-base*(1-alpha[...,None]))/np.maximum(alpha[...,None],1e-3),0,255)
    rgba=np.dstack([rgb,alpha*255]).astype(np.uint8)
    cv2.imwrite(f'{OUT}/ind_{k}.png',rgba)
    meta[k]=dict(cx=cx,cy=cy,R=R,ox=ix-R,oy=iy-R,ang0=d['ang'],rin=float(rr.min()),rout=float(rr.max()))
    # remove from background
    mi=cv2.dilate(m.astype(np.uint8),np.ones((7,7),np.uint8))*255
    img=cv2.inpaint(img,mi,6,cv2.INPAINT_TELEA)
    print(k,'ang',d['ang'],'rin',round(rr.min()),'rout',round(rr.max()),'px',m.sum())
meta['drive']=dict(cx=G['drive']['cx'],cy=G['drive']['cy'],ang0=None,useSprite='doubling')

# ---------- lobed knobs (function, size): full body sprite ----------
SECT={'function':(190,250),'size':(105,165)}
EXT={"function":26,"size":12}
THR={'function':80,'size':58}
RR=78.5
for k in ['function','size']:
    d=G[k]; cx,cy=d['cx'],d['cy']; R=int(RR+30)
    ix,iy=int(round(cx)),int(round(cy))
    r=np.hypot(xx-cx,yy-cy)
    th=(np.degrees(np.arctan2(xx-cx,-(yy-cy)))+360)%360
    s0,s1=SECT[k]; insec=(th>=s0)&(th<=s1)
    lobe=(g<THR[k])&(r<RR+24)&insec
    lobe=cv2.morphologyEx(lobe.astype(np.uint8),cv2.MORPH_OPEN,cv2.getStructuringElement(cv2.MORPH_ELLIPSE,(9,9)))
    disc=(r<=RR).astype(np.uint8)
    body=np.maximum(lobe,disc)
    n,lab,st,_=cv2.connectedComponentsWithStats(body); l=lab[iy,ix]; body=(lab==l).astype(np.float32)
    # antialiased disc edge + darkness-ramped lobe (drops the soft shadow halo)
    soft=np.clip(RR+0.5-r,0,1)
    lb=((g<72)&insec&(r<RR+EXT[k])).astype(np.float32)
    lb=cv2.morphologyEx(lb,cv2.MORPH_OPEN,cv2.getStructuringElement(cv2.MORPH_ELLIPSE,(7,7)))
    lb=cv2.GaussianBlur(lb,(0,0),2.2); lb=np.clip((lb-0.35)/0.3,0,1); lb=lb*lb*(3-2*lb)
    af=np.maximum(lb*(r>RR-2), soft)
    crop=src[iy-R:iy+R, ix-R:ix+R].copy(); a=af[iy-R:iy+R, ix-R:ix+R]
    rc=r[iy-R:iy+R, ix-R:ix+R]
    outside=(rc>RR-1)
    crop[outside]=np.minimum(crop[outside],np.array([48,50,50],np.uint8))
    rgba=np.dstack([crop, (a*255).astype(np.uint8)])
    cv2.imwrite(f'{OUT}/body_{k}.png',rgba)
    meta[k]=dict(cx=cx,cy=cy,R=R,ox=ix-R,oy=iy-R,ang0=d['ang'],rcap=d['rcap'],rbody=RR)
    prot=(body>0)&(r>RR-1)
    pm=cv2.dilate(prot.astype(np.uint8),cv2.getStructuringElement(cv2.MORPH_ELLIPSE,(9,9)))
    pm[r<RR-1]=0
    # inpaint from panel only: mask also the disc so it is not a source
    src_mask=np.maximum(pm,(r<RR+2).astype(np.uint8))
    filled=texture_fill(img,src_mask,feather=0.01)
    a2=cv2.GaussianBlur(pm.astype(np.float32),(0,0),1.5); a2=np.maximum(a2,pm)[...,None]
    img=np.clip(img*(1-a2)+filled*a2,0,255).astype(np.uint8)
    print(k,'lobe px',int(prot.sum()))
for k in ['early','late','diffusion','damping','predelay','lowcut','highcut','mix','doubling']:
    meta[k]['rcap']=G[k]['rcap']
meta['drive']['rcap']=G['drive']['rcap']
meta['decay']['rcap']=G['decay']['rcap']

# ---------- meter needle ----------
# geometric needle mask: line through pivot (813,631) at -44.8 deg
PX,PY=813.0,631.0; a=math.radians(-44.8); ux,uy=math.sin(a),-math.cos(a)
px_=xx-PX; py_=yy-PY; along=px_*ux+py_*uy; perp=np.abs(-px_*uy+py_*ux)
bi=src.astype(np.float32); pink=bi[...,2]-(bi[...,1]+bi[...,0])/2
core=(along>20)&(along<285.5)&(perp<12)
ticks=(g<120)&(perp>4.5)&(along>150)
ticks=cv2.dilate(ticks.astype(np.uint8),np.ones((5,5),np.uint8)).astype(bool)
zero=np.zeros_like(core); zero[408:438,590:616]=True
glyph=cv2.dilate((zero&(g<160)&(pink<4)&(along>285)).astype(np.uint8),np.ones((3,3),np.uint8)).astype(bool)
smudge=(along>268)&(along<300)&(perp<16)&(g>135)&(g<208)
fm=core&~glyph&~ticks&(yy<554)
# normalized-conv fill from clean face pixels
valid=((~fm)&(yy<554)).astype(np.float32)
y0,y1,x0,x1=360,560,580,840
sub=img[y0:y1,x0:x1].astype(np.float32); v=valid[y0:y1,x0:x1]
num=cv2.GaussianBlur(sub*v[...,None],(0,0),4); den=cv2.GaussianBlur(v,(0,0),4)[...,None]
fill=num/np.maximum(den,1e-4)
rng=np.random.default_rng(1); fill+=rng.normal(0,1.2,fill.shape)
m=fm[y0:y1,x0:x1].astype(np.float32); m=np.maximum(cv2.GaussianBlur(m,(0,0),0.8),m)[...,None]
img[y0:y1,x0:x1]=np.clip(sub*(1-m)+fill*m,0,255).astype(np.uint8)
# desaturate remaining pink in window / edge
pm=((pink>3)&(perp<14)&(along>20)&(along<300)&(yy>=540))
ys,xs=np.nonzero(pm); px=img[ys,xs].astype(np.float32)
gg=px[:,1:2]*0.5+px[:,0:1]*0.5
img[ys,xs]=np.clip(np.repeat(gg,3,1),0,255).astype(np.uint8)
meta['meter']=dict(px=813.0,py=631.0,r=284.0,a0=-44.8,a1=44.8,winTop=558)

# toggles
meta['tog_power']=dict(cx=373.5,cy=503.5,hw=52,hh=49,img_state='down')
meta['tog_input']=dict(cx=373.5,cy=799.0,hw=52,hh=49,img_state='down')
meta['lamp']=dict(cx=373,cy=303)

for name,(tcx,tcy) in {'power':(373.5,503.5),'input':(373.5,799.0)}.items():
    hw,hh=62,62
    x0,y0=int(round(tcx-hw)),int(round(tcy-hh))
    # vertical mirror about tcy, sampled with sub-pixel accuracy
    mapx=np.tile(np.arange(x0,x0+2*hw,dtype=np.float32),(2*hh,1))
    mapy=np.tile((2*tcy-np.arange(y0,y0+2*hh,dtype=np.float32))[:,None],(1,2*hw))
    flip=cv2.remap(img,mapx,mapy,cv2.INTER_CUBIC)
    yy2,xx2=np.mgrid[0:2*hh,0:2*hw]
    # soft rounded-rect mask: full inside the nut/lever area, feathered to the panel
    dx=np.maximum(np.abs(xx2+0.5-hw)-46,0); dy=np.maximum(np.abs(yy2+0.5-hh)-48,0)
    dist=np.sqrt(dx*dx+dy*dy)
    a=np.clip(1.0-dist/13.0,0,1); a=a*a*(3-2*a)
    cv2.imwrite(f'{OUT}/toggle_up_{name}.png',np.dstack([flip,(a*255).astype(np.uint8)]))
    meta['tog_'+name+'_sprite']=dict(ox=x0,oy=y0,w=2*hw,h=2*hh)
cv2.imwrite(f'{OUT}/panel.png',img)
cv2.imwrite(f'{OUT}/panel_q.jpg',img,[cv2.IMWRITE_JPEG_QUALITY,95])
json.dump(meta,open(f'{OUT}/meta.json','w'),indent=1)
