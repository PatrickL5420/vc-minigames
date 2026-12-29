import numpy as np,sys
from PIL import Image
from scipy.ndimage import gaussian_filter as G, zoom, map_coordinates
NX,VIS,NY=400,320,200
def load(f):
    b=np.fromfile(f,np.float32); g=b[-NX:].view(np.int32); return b[:-NX].reshape(-1,2,NY,NX),g
SKY={'fair':((74,118,168),(158,190,212)),'grey':((120,132,146),(168,176,182)),'rain':((66,98,140),(150,172,190)),'mist':((92,112,140),(206,190,180))}
def draw(c,r,gy,kind,sun=(-.55,-.83)):
    H,W=400,640; c=zoom(c,2,order=1)[:,:W]; r=zoom(r,2,order=1)[:,:W]
    # thickness front to back: about as deep as it is wide here
    if kind!='mist':
        wide=G(c,(1.6,9)); near=G(c,(1.2,4)); c=.6*c+.25*near+.36*wide
    dens=c*(26 if kind!='mist' else 20)
    ys,xs=np.mgrid[0:H,0:W].astype(np.float32); tau=np.zeros_like(dens); 
    for k in range(1,34): d=k*2.6+1; tau+=map_coordinates(dens,[ys+sun[1]*d,xs+sun[0]*d],order=1,mode='nearest')*2.6
    tau=G(tau,(3,7))
    direct=.5*np.exp(-tau*.17)+.38*np.exp(-tau*.05)+.12*np.exp(-tau*.012)
    # roundness: the front of each billow bulges toward you
    h=np.zeros_like(dens)
    solid=1-np.exp(-dens*2.2)
    for s,w in ((1.3,1.7),(3,2.0),(6,1.6)): h+=G(solid,s)*w*s*.55
    gx=np.gradient(h,axis=1);gy2=np.gradient(h,axis=0); n=1/np.sqrt(gx**2+gy2**2+1); side=(-gx*sun[0]*1-gy2*sun[1]*1+.55)*n; side=np.clip(side,0,1.2)
    lit=direct*(.62+.62*side)
    up=np.exp(-G(dens,3)*0)*(.5+.5*np.clip(1-tau*.02,0,1))
    a=1-np.exp(-np.maximum(dens-.06,0)*(9 if kind!='mist' else 3.6))
    lo=np.array({'fair':(126,142,166),'grey':(112,120,132),'rain':(92,104,124),'mist':(168,172,184)}[kind]);hi=np.array({'fair':(255,252,244),'grey':(205,208,210),'rain':(255,248,236),'mist':(236,226,216)}[kind])
    B=np.array([[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]])/16; dith=np.tile(B,(H//4,W//4))-.47
    q=lambda x,n:np.clip(np.floor(x*n+dith*.8+.5)/n,0,1)
    L=q(np.clip(lit*1.15,0,1),9)[...,None]; a=q(a,8)[...,None]
    t=(np.arange(H)/280).clip(0,1)[:,None,None]; top,bot=[np.array(x) for x in SKY[kind]]; img=np.broadcast_to(top+(bot-top)*t,(H,W,3)).copy()
    img=img*(1-a)+(lo+(hi-lo)*L)*a
    ra=(1-np.exp(-G(r,(4,1))*170))[...,None]*.6; img=img*(1-ra)+np.array((128,142,160))*ra
    g=np.repeat(gy,2)[:W]*2; m=ys>=g; img[m]=(58,72,46); img[ys>=g+5]=(66,46,34)
    if kind=='mist': f=a*.6*m[...,None]*0; img=img*(1-f)+hi*f
    return Image.fromarray(img.clip(0,255).astype(np.uint8))
if __name__=='__main__':
    ks=sys.argv[2:]; ims=[]
    for k in ks:
        kind=k.split('_')[0]; s,g=load(sys.argv[1]+'/'+k+'.bin'); ims.append([draw(s[i,0],s[i,1],g,kind) for i in range(len(s))])
    n=max(map(len,ims)); o=Image.new('RGB',(n*644,len(ims)*404))
    for y,row in enumerate(ims):
        for x,i in enumerate(row): o.paste(i,(x*644,y*404))
    o.save(sys.argv[1]+'/sheet.png')
