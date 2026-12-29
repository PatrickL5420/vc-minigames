import numpy as np,sys
from PIL import Image
from scipy.ndimage import gaussian_filter as G, zoom, map_coordinates
NX,VIS,NY,MAXP=400,320,200,9000
FR=NX*NY*2+MAXP*6
SKY={'fair':((74,118,168),(158,190,212)),'grey':((120,132,146),(168,176,182)),'rain':((66,98,140),(150,172,190)),'mist':((92,112,140),(206,190,180))}
LOW={'fair':(98,116,152),'grey':(88,97,113),'rain':(62,74,98),'mist':(168,172,184)}
HIGH={'fair':(255,252,244),'grey':(208,211,213),'rain':(255,248,236),'mist':(236,226,216)}
def load(f):
    b=np.fromfile(f,np.float32); g=b[-NX:].view(np.int32); b=b[:-NX].reshape(-1,FR); return b,g
def height(P,W,H):
    """The front of the cloud: small puffs sit on bigger ones, those on bigger ones still."""
    h=np.zeros((H,W),np.float32)
    for k in range(3):
        base=h.copy(); q=P[(P[:,5]>0)&(P[:,4]==k)]
        for x,y,r,z,_,_ in q:
            if r<1 or x-r>=W-1 or y-r>=H-1 or x+r<1 or y+r<1: continue
            i,j=int(np.clip(x,0,W-1)),int(np.clip(y,0,H-1)); b=(6+z*9) if k==0 else base[j,i]*.95+z*r*.2-r*(.45 if k==1 else .68)
            x0,x1,y0,y1=max(int(x-r),0),min(int(x+r)+2,W),max(int(y-r),0),min(int(y+r)+2,H)
            yy,xx=np.ogrid[y0:y1,x0:x1]; d=r*r-(xx+.5-x)**2-(yy+.5-y)**2
            s=np.where(d>0,b+np.sqrt(np.maximum(d,0)),0); h[y0:y1,x0:x1]=np.maximum(h[y0:y1,x0:x1],s)
    return h
def draw(b,gy,kind,sun=(-.52,-.70,.49)):
    H,W=400,640; c=zoom(b[:NX*NY].reshape(NY,NX),2,order=1)[:,:W]; r=zoom(b[NX*NY:2*NX*NY].reshape(NY,NX),2,order=1)[:,:W]; P=b[2*NX*NY:].reshape(MAXP,6)
    t=(np.arange(H)/280).clip(0,1)[:,None,None]; top,bot=[np.array(x) for x in SKY[kind]]; img=np.broadcast_to(top+(bot-top)*t,(H,W,3)).copy()
    lo,hi=np.array(LOW[kind]),np.array(HIGH[kind]); ys,xs=np.mgrid[0:H,0:W].astype(np.float32)
    B=np.array([[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]])/16; dith=np.tile(B,(H//4,W//4))-.47; qz=lambda x,n:np.clip(np.floor(x*n+dith*.8+.5)/n,0,1)
    if kind=='mist': a=qz(1-np.exp(-np.maximum(c*20-.06,0)*3.6),8)[...,None]; img=img*(1-a)+hi*a
    else:
        def layer(img):
            body=.6*c+.25*G(c,(1.2,4))+.36*G(c,(1.6,9)); h=height(P,W,H)
            # cloud thins towards its base and dry edges; below the level where it forms there's none
            a=np.clip(h/5,0,1)*np.clip((G(c,(1.0,5))-.0008)/.0022,0,1)
            dens=body*26; tau=np.zeros_like(dens)
            for k in range(1,34): d=k*2.6+1; tau+=map_coordinates(dens,[ys+sun[1]*1.2*d,xs+sun[0]*1.2*d],order=1,mode='nearest')*2.6
            tau=G(tau,(4,9)); through=.66*np.exp(-tau*.075)+.34*np.exp(-tau*.018)
            hs=G(h,1.1); hx,hy=np.gradient(hs,axis=1),np.gradient(hs,axis=0); n=1/np.sqrt(hx**2+hy**2+1); face=(-hx*sun[0]-hy*sun[1]+sun[2])*n; upw=-hy*n*-1
            # and the big lumps turn away from the sun as a whole
            big=G(h,6)*1.5; bx,by=np.gradient(big,axis=1),np.gradient(big,axis=0); m=1/np.sqrt(bx**2+by**2+1); wide=(-bx*sun[0]-by*sun[1]+sun[2])*m
            sh=np.zeros_like(h) # one billow shades the next
            for k in range(1,12): d=k*2.4; sh=np.maximum(sh,(map_coordinates(hs,[ys+sun[1]*d,xs+sun[0]*d],order=1,mode='nearest')-hs-sun[2]*.95*d)/(3+d*.3))
            sh=np.clip(sh,0,1); ao=np.clip((G(h,5)-h)/8,0,1); bao=np.clip((G(h,14)-G(h,3))/12,0,1)
            lit=through*np.clip(face*.62+wide*.5+.10,0,1.15)*(1-.55*sh)*1.08
            amb=(.17+.12*np.clip(-by*m,-1,1)*-1)*(1-.4*ao)*(1-.5*bao)*(.45+.55*np.exp(-tau*.03))
            v=np.clip(lit+amb,0,1)
            L=qz(v,10)[...,None]; a=qz(a,8)[...,None]; shade=lo+(hi-lo)*L
            # shadow is cool, full sun a little warm
            return img*(1-a)+shade*a
        img=layer(img)
    ra=(1-np.exp(-G(r,(4,1))*170))[...,None]*.6; img=img*(1-ra)+np.array((112,126,146))*ra
    g=np.repeat(gy,2)[:W]*2; m=ys>=g; img[m]=(58,72,46); img[ys>=g+5]=(66,46,34)
    return Image.fromarray(img.clip(0,255).astype(np.uint8))
def row(a): f,k,i=a; s,g=load(f+'/'+k+'.bin'); return draw(s[i],g,k.split('_')[0])
if __name__=='__main__':
    from concurrent.futures import ProcessPoolExecutor as E
    ks=sys.argv[2:]; js=[(sys.argv[1],k,i) for k in ks for i in range(len(load(sys.argv[1]+'/'+k+'.bin')[0]))]
    with E(4) as p: ims=list(p.map(row,js))
    n=max(j[2] for j in js)+1; o=Image.new('RGB',(n*644,len(ks)*404))
    for j,im in zip(js,ims): o.paste(im,(j[2]*644,ks.index(j[1])*404))
    o.save(sys.argv[1]+'/sheet.png')
