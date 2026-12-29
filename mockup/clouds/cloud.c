// A study, not part of the game: a sky on its own, to compare with photographs before clouds go into the garden.
// 2 px boxes, on the same miniature scale as core/src/air.c. Water is in shares of what air at 25 degrees holds.
//   gcc -O3 -march=native -ffast-math cloud.c -o cloud -lm
//   ./cloud fair 5 42 14 fair.bin      kind (fair, grey, rain, mist, or rows, sheet, lens, wave, ice), seed, seconds, seconds between pictures, file, then any setting and its value
//   then light.c draws them
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
enum { A=2, NX=400, VIS=320, NY=200 };
#define LIFT 47.f
#define COOLS (.0098f*6.67f)
static float LATENT=50.f; // high up it's far colder than this small sky makes it. Cold air holds little water, so condensing there gives off little heat
static float u[NY][NX],v[NY+1][NX],th[NY][NX],q[NY][NX],c[NY][NX],r[NY][NX],p_[NY][NX]; static int gy[NX];
static float P_t0,P_dew,P_mix,P_lid,P_above,P_flux,P_wind,P_shear,P_conf,P_qtop,P_relax,P_jump,P_sun,P_cool,P_stir=1,P_deep=36,P_wide=1,P_mixc=.25f,P_side=.1f,P_one=0,P_onew=120,P_lift=0,P_taper=60,P_low=.88f,P_reach=24,P_clump=0,P_feed=.02f,P_min=.1f,P_rows=0; static int P_rain,P_valley;
#define W(i) (((i)+NX)%NX)
#define OP(i,j) ((j)>=0&&(j)<gy[i])
static float cl(float x,float a,float b){return x<a?a:x>b?b:x;}
static float steam(float t){return expf(17.67f*t/(t+243.5f))/expf(17.67f*25/268.5f);}
static float rn(void){return rand()/(float)RAND_MAX;}
enum { GR=280 }; // px, ground
static float hgt(int j){return GR-(j*A+1);}
static float T(int i,int j){return th[j][i]-COOLS*hgt(j);}
// The other shapes come from air in layers, away from the ground: K_ says which, LO to HI is the damp layer, and its cloud starts at CB.
enum { HEAP, ROWS, SHEET, LENS, WAVE, ICE }; static int K_; static float P_lo,P_hi,P_cb,P_rh=.5f,P_rad,P_jet,P_thick=12,P_hill,P_hillw=34,P_patch,P_gaps,P_fall=7,P_ice=1,P_thr=.004f;
static float P_cap=0; static float env_th(float z){ if(K_){ float s=P_above; if(K_==WAVE)return P_t0+s*z; if(K_==LENS)return P_t0+s*fminf(z,P_hi+8)+.25f*s*fmaxf(z-P_hi-8,0); return P_t0+s*fminf(z,P_lo)+(z>P_hi?(z-P_hi)*s+P_jump*cl((z-P_hi)/8,0,1):0); } return P_t0+cl(z-P_mix,0,45)*P_cap+(z>P_mix?fminf(z-P_mix,1e9f)*P_above:0)+cl((z-P_lid)/16,0,1)*P_jump; }
static float wind(float z){
  if(K_==WAVE)return P_wind+.5f*P_jet*tanhf((z-P_hi)*2/P_thick);   // two winds, one sliding over the other
  if(K_==ICE)return P_wind-P_shear*cl(P_lo-z,0,90);                 // one wind in the layer, slower and slower below it
  return P_wind+P_shear*z; }
static float env_q(float z){ if(K_){ float t=env_th(z)-COOLS*z,dry=P_rh*steam(t); if(K_==LENS){float a=0;for(int k=0;k<3;k++){float m=P_lo+k*(P_hi-P_lo)/2,g=(z-m)/P_thick;a=fmaxf(a,expf(-g*g)*(k==1?1:.985f));}return dry+(P_cb*steam(t)-dry)*a;} // thin damp layers, one over another
    if(K_==WAVE)return z>P_hi?dry:z>P_lo?fmaxf(dry,steam(t)*(1+.16f*cl((z-P_lo)/14,0,1))):dry; if(z<P_lo||z>P_hi)return dry+(steam(env_th(P_cb)-COOLS*P_cb)-dry)*expf(-fmaxf(P_lo-z,z-P_hi)/(z<P_lo?10:3)); return steam(env_th(P_cb)-COOLS*P_cb); } // well mixed below the clouds; above, as damp as RH says: P_low at cloud level, down to P_qtop at the lid, and dry beyond
  float qm=steam(P_dew); if(z<=P_mix)return qm; float k=cl((z-P_mix)/(P_lid-P_mix+1),0,1),rh=P_low+(P_qtop-P_low)*k; if(z>P_lid)rh=P_qtop*(1-.5f*cl((z-P_lid)/20,0,1)); return fminf(qm,rh*steam(env_th(z)-COOLS*z)); }
static float mixf(float a,float b,float k){return a+(b-a)*k;}
static float su(float x,float y){y=cl(y-.5f,0,NY-1.001f);float f=floorf(x);int i=W((int)f),k=W(i+1),j=y;float a=x-f,e=y-j;return mixf(mixf(u[j][i],u[j][k],a),mixf(u[j+1][i],u[j+1][k],a),e);}
static float sv(float x,float y){x-=.5f;y=cl(y,0,NY-.001f);float f=floorf(x);int i=W((int)f+0),k=W(i+1),j=y;float a=x-f,e=y-j;return mixf(mixf(v[j][i],v[j][k],a),mixf(v[j+1][i],v[j+1][k],a),e);}
static float lim(float a,float b){return a*b>0?2*a*b/(a+b):0;}
static float pass(float a,float ll,float l,float rr0,float rr){ return a>0?a*(l+.5f*(1-a)*lim(l-ll,rr0-l)):a*(rr0-.5f*(1+a)*lim(rr0-l,rr-rr0)); }
static float wmax;
static void step(float dt){
  static float warm[NX]; static float phase; phase+=dt; float d=dt/A;
  // ground: sunlit patches of different warmth, as wide as the layer under the clouds is deep
  for(int i=0;i<NX;i++){int j=gy[i]-1; float x=i*2*3.14159f/NX; float pat=.9f+P_wide*(.8f*sinf(3*x+phase*.05f+1)+.5f*sinf(5*x-phase*.07f+1)+.3f*sinf(9*x+phase*.1f+2)); pat=fmaxf(pat,0);
    if(P_one>0){float g=(i*A-300)/P_onew;pat=pat*.35f+P_one*expf(-g*g)*(1+P_clump*(sinf(13*x+phase*.35f)+sinf(19*x-phase*.5f+1)));} // ground that stays warmer: a broad, steady updraught
    // eddies too small to see mix the ground's warmth through the lowest part of the air
    if(P_flux>0){int n=P_deep/A;for(int k=0;k<n&&j-k>=0;k++){float w=2*(1-k/(float)n)/n;th[j-k][i]+=P_flux*pat*2*dt*w;q[j-k][i]+=P_flux*pat*.028f*2*dt*w;}}
    if(P_cool>0){ float gt=P_t0-P_cool; float low=1; for(int k=0;k<3;k++)if(j-k>=0){float t=T(i,j-k); if(t>gt){th[j-k][i]-=(t-gt)*.10f*low*dt;} low*=.5f;} } }
  for(int j=0;j<NY;j++){float z=hgt(j);if(z<0)break;float et=env_th(z),eq=env_q(z);float k=K_==LENS?0:dt/P_relax,mt=0,mq=0;for(int i=0;i<NX;i++){mt+=th[j][i];mq+=q[j][i]+c[j][i];}mt/=NX;mq/=NX; // the country's air holds the average, not each cloud
    for(int i=0;i<NX;i++)if(OP(i,j)){th[j][i]+=(et-mt)*k;q[j][i]=fmaxf(q[j][i]+(eq-mq)*k,0);} 
    // clear air out of sight dries what drifts there
  }
  // Air from in front and behind, which a flat sky hasn't got, mixes into whatever isn't rising: old cloud is eaten away, the core of an updraught is spared.
  for(int j=0;j<NY;j++){float z=hgt(j);if(z<2)break;float et=env_th(z),eq=env_q(z);for(int i=0;i<NX;i++)if(OP(i,j)){float up=-.5f*(v[j][i]+v[j+1][i]),k=z<P_mix?P_feed*dt:dt*fmaxf(P_side*cl((z-P_mix)/P_taper,P_min,2.2f),.03f)*(1-.85f*cl(up/(5+.22f*fmaxf(z-P_mix,0)),0,1));th[j][i]+=(et-th[j][i])*k;q[j][i]+=(eq-q[j][i])*k;c[j][i]*=1-k;}}
  // A broad, gentle rise under the cloud, where air flows together: over a warm hill, say.
  if(P_lift>0)for(int j=1;j<NY;j++){float z=hgt(j);if(z<4||z>P_mix+P_reach)continue;float up=P_lift*fminf(z/30,1)*fminf((P_mix+P_reach-z)/20,1);for(int i=0;i<NX;i++){float g=(i*A-300)/P_onew,w=expf(-g*g);if(P_rows>0){static const float sz[4]={1,.55f,.85f,.4f};float x=P_rows*i/(float)NX-phase*.004f;x-=floorf(x/P_rows)*P_rows;int q=(int)x%4;float y=(x-(int)x-.5f)*2.9f;w=sz[q]*expf(-y*y*y*y);}v[j][i]+=(-up*w-v[j][i])*w*fminf(1,1.2f*dt);}}
  if(P_rad>0)for(int j=0;j<NY;j++){float z=hgt(j);float a=z>P_hi-8&&z<P_hi?-1:z>P_lo&&z<P_lo+8?1:0;if(a)for(int i=0;i<NX;i++){float w=1;if(P_patch>0){float x=(i*A-0)*6.2832f/(NX*A);w=cl(.5f+P_patch*(sinf(2*x+1)+.7f*sinf(5*x+2.2f)+.5f*sinf(9*x)),0,1.6f);}th[j][i]+=a*w*P_rad*dt;}} // the top of the layer loses warmth to space, its base gains some from the ground
  if(P_hill>0){for(int j=0;j<NY;j++){float z=hgt(j);if(z<0||z>100)continue;for(int i=0;i<NX;i++){float g=(i*A-150)/P_hillw,h=P_hill*expf(-g*g);v[j][i]+=(P_wind*2*g/P_hillw*h-v[j][i])*fminf(1,6*dt);}} // a hill off to one side lifts the air that flows over it
    for(int i=VIS+6;i<NX;i++){float k=fminf(1,4*dt);for(int j=0;j<NY;j++){float z=hgt(j);if(z<0)break;th[j][i]+=(env_th(z)-th[j][i])*k;q[j][i]+=(env_q(z)-q[j][i])*k;c[j][i]*=1-k;v[j][i]*=1-k;u[j][i]+=(wind(z)-u[j][i])*k;}} } // out of sight the waves die away
  // lift
  static float li[NY][NX]; for(int j=0;j<NY;j++){float m=0;int n=0;for(int i=0;i<NX;i++)if(OP(i,j)){li[j][i]=th[j][i]+(3.6f*q[j][i]-6*(c[j][i]+r[j][i]))*(LATENT/50);m+=li[j][i];n++;}if(n)m/=n;for(int i=0;i<NX;i++)li[j][i]-=m;}
  for(int j=1;j<NY;j++)for(int i=0;i<NX;i++)if(OP(i,j))v[j][i]-=.5f*(li[j][i]+li[j-1][i])*LIFT*dt;
  for(int j=0;j<NY;j++){float z=hgt(j),want=wind(z),m=0;for(int i=0;i<NX;i++)m+=u[j][i];m/=NX;for(int i=0;i<NX;i++)u[j][i]+=(want-m)*dt/6;}
  // small curls put back
  static float w[NY][NX]; for(int j=1;j<NY-1;j++)for(int i=0;i<NX;i++){w[j][i]=.25f*(v[j][W(i+1)]+v[j+1][W(i+1)]-v[j][W(i-1)]-v[j+1][W(i-1)])/A-.25f*(u[j+1][i]+u[j+1][W(i+1)]-u[j-1][i]-u[j-1][W(i+1)])/A;}
  if(P_conf>0)for(int j=2;j<NY-2;j++)for(int i=0;i<NX;i++)if(OP(i,j+1)){float gx=fabsf(w[j][W(i+1)])-fabsf(w[j][W(i-1)]),gz=fabsf(w[j+1][i])-fabsf(w[j-1][i]),l=sqrtf(gx*gx+gz*gz)+1e-5f; gx/=l;gz/=l; float k=P_conf*A*dt*w[j][i]*(c[j][i]>1e-4f?1:.3f); u[j][i]+=gz*k; v[j][i]-=gx*k;}
  // Tumbling in the third direction, which a flat sky can't have: small random eddies, as strong as the air there is moving. They only stir.
  { static float ps[2][NY/4+3][NX/4+4]; static const int sc[2]={4,8}; float keep=expf(-dt/.35f),ad=sqrtf(1-keep*keep);
    for(int o=0;o<2;o++)for(int j=0;j<NY/4+3;j++)for(int i=0;i<NX/4;i++)ps[o][j][i]=ps[o][j][i]*keep+(rn()+rn()+rn()-1.5f)*1.4f*ad;
    static float P[NY+1][NX],e[NY][NX]; 
    for(int j=0;j<NY;j++)for(int i=0;i<NX;i++){float x=.5f*(v[j][i]+v[j+1][i]);float g=(c[j][i]>5e-4f?1:0)*fminf(fabsf(x),60);e[j][i]+=(g-e[j][i])*fminf(1,3*dt);}
    for(int j=0;j<=NY;j++)for(int i=0;i<NX;i++){float t=0;for(int o=0;o<2;o++){float X=i/(float)sc[o],Y=j/(float)sc[o];int a=X,b=Y,m=NX/sc[o];float fx=X-a,fy=Y-b;fx=fx*fx*(3-2*fx);fy=fy*fy*(3-2*fy);t+=(o?1.5f:1)*mixf(mixf(ps[o][b][a%m],ps[o][b][(a+1)%m],fx),mixf(ps[o][b+1][a%m],ps[o][b+1][(a+1)%m],fx),fy);}int J=j<NY?j:NY-1;P[j][i]=t*(e[J][i]+e[J][W(i-1)]);}
    float k=P_stir*8*dt; for(int j=0;j<NY;j++)for(int i=0;i<NX;i++){u[j][i]+=k*(P[j+1][i]-P[j][i]);v[j][i]-=k*(P[j][W(i+1)]-P[j][i]);} }
  // carries its own movement (there and back, to keep small curls)
  static float n1[NY][NX],n2[NY+1][NX]; float die=expf(-.06f*dt);
  for(int j=0;j<NY;j++)for(int i=0;i<NX;i++){float a=u[j][i],e=sv(i,j+.5f);n1[j][i]=su(i-a*d,j+.5f-e*d);}
  for(int j=0;j<=NY;j++)for(int i=0;i<NX;i++){float a=su(i+.5f,j),e=v[j][i];n2[j][i]=sv(i+.5f-a*d,j-e*d);}
  static float b1[NY][NX],b2[NY+1][NX];
  { static float ou[NY][NX],ov[NY+1][NX]; memcpy(ou,u,sizeof u);memcpy(ov,v,sizeof v);
    // back again
    static float eu[NY][NX],ev[NY+1][NX];
    for(int j=0;j<NY;j++)for(int i=0;i<NX;i++){float a=ou[j][i],e=sv(i,j+.5f);eu[j][i]=i+a*d;b1[j][i]=j+.5f+e*d;}
    for(int j=0;j<=NY;j++)for(int i=0;i<NX;i++){float a=su(i+.5f,j),e=ov[j][i];ev[j][i]=i+.5f+a*d;b2[j][i]=j+e*d;}
    memcpy(u,n1,sizeof u);memcpy(v,n2,sizeof v);
    static float r1[NY][NX],r2[NY+1][NX]; for(int j=0;j<NY;j++)for(int i=0;i<NX;i++)r1[j][i]=su(eu[j][i],b1[j][i]); for(int j=0;j<=NY;j++)for(int i=0;i<NX;i++)r2[j][i]=sv(ev[j][i],b2[j][i]);
    for(int j=0;j<NY;j++)for(int i=0;i<NX;i++){float lo=1e9f,hi=-1e9f;for(int a=-1;a<2;a++)for(int e=-1;e<2;e++){int J=(int)cl(j+e,0,NY-1);float x=ou[J][W(i+a)];lo=fminf(lo,x);hi=fmaxf(hi,x);}u[j][i]=cl(n1[j][i]+.5f*(ou[j][i]-r1[j][i]),lo,hi)*die;}
    for(int j=0;j<=NY;j++)for(int i=0;i<NX;i++){float lo=1e9f,hi=-1e9f;for(int a=-1;a<2;a++)for(int e=-1;e<2;e++){int J=(int)cl(j+e,0,NY);float x=ov[J][W(i+a)];lo=fminf(lo,x);hi=fmaxf(hi,x);}v[j][i]=cl(n2[j][i]+.5f*(ov[j][i]-r2[j][i]),lo,hi)*die;}
  }
  for(int j=0;j<14;j++)for(int i=0;i<NX;i++)v[j][i]*=1-2*dt;
  for(int j=0;j<=NY;j++)for(int i=0;i<NX;i++){if(!OP(i,j)||!OP(i,j-1))v[j][i]=0; if(j<NY&&(!OP(i,j)||!OP(W(i-1),j)))u[j][i]=0;}
  for(int n=0;n<(K_==LENS?90:24);n++)for(int k=0;k<2;k++)for(int j=0;j<NY;j++)for(int i=(j+k)&1;i<NX;i+=2)if(OP(i,j)){int R=W(i+1),L=W(i-1),l=OP(L,j),x=OP(R,j),t=OP(i,j-1),e=OP(i,j+1),s=l+x+t+e;if(!s)continue;float p=-(u[j][R]-u[j][i]+v[j+1][i]-v[j][i])/s*1.8f;if(l)u[j][i]-=p;if(x)u[j][R]+=p;if(t)v[j][i]-=p;if(e)v[j+1][i]+=p;}
  // carry warmth, vapour, cloud, rain
  static float fx[4][NY][NX],fy[4][NY+1][NX]; float (*const f[4])[NX]={th,q,c,r}; wmax=0; for(int j=0;j<NY;j++)for(int i=0;i<NX;i++)wmax=fmaxf(wmax,fmaxf(fabsf(v[j][i]),fabsf(u[j][i])));
#define G(z,I,J,own) (OP(I,J)?f[z][J][I]:own)
  for(int j=0;j<NY;j++)for(int i=0;i<NX;i++){int L=W(i-1);for(int z=0;z<4;z++){if(!OP(i,j)||!OP(L,j)){fx[z][j][i]=0;continue;}float a=cl(u[j][i]*d,-.9f,.9f),l=f[z][j][L],x=f[z][j][i],mix=c[j][i]+c[j][L]>1e-4f?P_mixc:1.2f;fx[z][j][i]=pass(a,G(z,W(i-2),j,l),l,x,G(z,W(i+1),j,x))+mix*dt*(l-x);}}
  for(int j=0;j<=NY;j++)for(int i=0;i<NX;i++)for(int z=0;z<4;z++){if(!OP(i,j)||!OP(i,j-1)){fy[z][j][i]=0;continue;}float a=v[j][i]*d,l=f[z][j-1][i],x=f[z][j][i],up=th[j][i]-th[j-1][i],mix=c[j][i]+c[j-1][i]>1e-4f?P_mixc:up>-.01f?1.2f:.06f; if(z==3){float rr=.5f*(l+x);a+=rr>1e-5f?cl(9*powf(rr*20,.1364f),0,14)*4*d*1.0f:0;} a=cl(a,-.9f,.9f);fy[z][j][i]=pass(a,G(z,i,j-2,l),l,x,G(z,i,j+1,x))+mix*dt*(l-x);}
  for(int j=0;j<NY;j++)for(int i=0;i<NX;i++)if(OP(i,j)){int R=W(i+1);float out=cl(u[j][R]*d,-.9f,.9f)-cl(u[j][i]*d,-.9f,.9f)+cl(v[j+1][i]*d,-.9f,.9f)-cl(v[j][i]*d,-.9f,.9f),was=th[j][i];
    for(int z=0;z<4;z++)f[z][j][i]+=fx[z][j][i]-fx[z][j][R]+fy[z][j][i]-fy[z][j+1][i]; th[j][i]+=was*out; if(!OP(i,j+1))r[j][i]*=1-fminf(1,8*dt);
    if(q[j][i]<0)q[j][i]=0; if(c[j][i]<0)c[j][i]=0; if(r[j][i]<0)r[j][i]=0;
    float t=T(i,j),most=steam(t),sl=most*17.67f*243.5f/((t+243.5f)*(t+243.5f)),x=(q[j][i]-most)/(1+LATENT*sl);if(x<-c[j][i])x=-c[j][i];q[j][i]-=x;c[j][i]+=x;th[j][i]+=LATENT*x;
    if(P_rain){ // Kessler, 1 s here = 97 s; 1 g/kg = .05 of these units
      float k=fmaxf(c[j][i]-.05f,0)*.001f*97*dt; k+=2.2f*c[j][i]*powf(r[j][i]*.02f,.875f)*97*dt; k=fminf(k,c[j][i]*.5f); c[j][i]-=k; r[j][i]+=k;
      if(q[j][i]<most&&r[j][i]>0){float e=fminf(r[j][i],(most-q[j][i])*sqrtf(r[j][i])*.35f*dt);r[j][i]-=e;q[j][i]+=e;th[j][i]-=LATENT*e;} }
  }
}
// Puffs: round lumps of cloud that drift with the air. They're born where there's cloud and too few of them, and shrink away where it dries out.
enum { MAXP=9000 }; static struct { float x,y,r,z,on; int k; } pf[MAXP]; static int np;
static const float SIZE[3]={24,12,5.5f}, NEED[3]={.0035f,.0025f,.002f};
static float soft[3][NY][NX];
static void blur(float (*o)[NX],float (*in)[NX],int rx,int ry){static float t[NY][NX];for(int j=0;j<NY;j++){float m=0;for(int i=-rx;i<=rx;i++)m+=in[j][W(i)];for(int i=0;i<NX;i++){t[j][i]=m/(2*rx+1);m+=in[j][W(i+rx+1)]-in[j][W(i-rx)];}}
  for(int i=0;i<NX;i++){for(int j=0;j<NY;j++){float m=0;for(int k=-ry;k<=ry;k++)m+=t[(int)cl(j+k,0,NY-1)][i];o[j][i]=m/(2*ry+1);}}}
static void puffs(float dt){
  blur(soft[0],c,6,5);blur(soft[1],c,3,2);blur(soft[2],c,1,1);
  static unsigned short cnt[3][64][160]; memset(cnt,0,sizeof cnt);
  for(int q=0;q<np;q++){int j=cl(pf[q].y/A,0,NY-1),i=W((int)(pf[q].x/A));int k=pf[q].k;float g=.9f*SIZE[k];int cx=pf[q].x/g,cy=pf[q].y/g;cx=cx<0?0:cx>159?159:cx;cy=cy<0?0:cy>63?63:cy;
    int want=soft[k][j][i]>NEED[k]; if(want&&cnt[k][cy][cx]>2)want=0; if(pf[q].on>0&&want)cnt[k][cy][cx]++;
    pf[q].on+=(want?1:-1)*dt/(k==0?1.6f:k==1?1.1f:.8f); if(pf[q].on>1)pf[q].on=1; if(pf[q].on<=0){pf[q--]=pf[--np];continue;}
    pf[q].x+=su(pf[q].x/A,pf[q].y/A)*dt;pf[q].y+=sv(pf[q].x/A,pf[q].y/A)*dt; if(pf[q].x<0)pf[q].x+=NX*A;if(pf[q].x>=NX*A)pf[q].x-=NX*A;}
  for(int t=0;t<2600*dt*20;t++){int i=rand()%NX,j=rand()%NY,k=rand()%8;k=k<1?0:k<3?1:2; if(np>=MAXP||soft[k][j][i]<NEED[k]*1.3f)continue;float g=.9f*SIZE[k];int cx=i*A/g,cy=j*A/g;if(cx>159||cy>63||cnt[k][cy][cx]>=1)continue;cnt[k][cy][cx]++;
    pf[np].x=i*A+rn()*A;pf[np].y=j*A+rn()*A;pf[np].k=k;pf[np].r=SIZE[k]*(.72f+.6f*rn());pf[np].z=rn()*2-1;pf[np].on=.01f;np++;}
}
// Ice: crystals that fall out of the heads. Heads are bits of air in the layer that shed crystals for as long as there's cloud in them, each with crystals of its own size.
enum { HEADS=210, MAXI=1500000 }; static struct { float x,y,life,fall,rate; } hd[HEADS]; static struct { float x,y,m,f,d; } ic[MAXI]; static int ni; static float ig[GR][VIS*A];
static float at(float (*f)[NX],float x,float y){x=x/A-.5f;y=cl(y/A-.5f,0,NY-1.01f);float g=floorf(x);int i=W((int)g),k=W(i+1),j=y;float a=x-g,e=y-j;return mixf(mixf(f[j][i],f[j][k],a),mixf(f[j+1][i],f[j+1][k],a),e);}
static void ice(float dt){
  static int on; if(!on){on=1;for(int k=0;k<HEADS;k++)hd[k].life=rn()*12;} for(int k=0;k<HEADS;k++){ hd[k].life-=dt; if(hd[k].life<=0){ for(int t=0;t<12;t++){float x=rn()*NX*A,y=GR-(P_lo+rn()*(P_hi-P_lo));if(at(c,x,y)>P_thr){hd[k].x=x;hd[k].y=y;hd[k].life=3+rn()*9;hd[k].fall=.65f+.8f*rn();hd[k].rate=.3f+1.7f*rn()*rn();break;}} continue; }
    hd[k].x+=su(hd[k].x/A,hd[k].y/A)*dt;hd[k].y+=.6f*sv(hd[k].x/A,hd[k].y/A)*dt; if(hd[k].x<0)hd[k].x+=NX*A;if(hd[k].x>=NX*A)hd[k].x-=NX*A;
    float here=hd[k].rate>0?at(c,hd[k].x,hd[k].y):0; if(here<P_thr*.6f){hd[k].life-=3*dt;} float want=hd[k].rate*cl(here/P_thr,0,2)*120*dt; while(want>0&&(want>=1||rn()<want)){want-=1;if(ni<MAXI){ic[ni].x=hd[k].x+(rn()+rn()-1)*2.2f;ic[ni].y=hd[k].y+(rn()+rn()-1)*2;ic[ni].m=1;ic[ni].f=hd[k].fall*(.86f+.28f*rn());ic[ni].d=(rn()+rn()-1)*.9f;ni++;}} }
  for(int k=0;k<ni;k++){ float z=GR-ic[k].y; float dry=cl((P_lo-10-z)/90,0,1); ic[k].m-=(.010f+.15f*dry)*dt/ic[k].f; if(ic[k].m<=0||z<3){ic[k--]=ic[--ni];continue;} // dry air takes them back, the small ones first; the smaller they get, the slower they fall
    float f=P_fall*ic[k].f*(.35f+.65f*ic[k].m); ic[k].x+=su(ic[k].x/A,ic[k].y/A)*dt+ic[k].d*dt;ic[k].y+=(sv(ic[k].x/A,ic[k].y/A)*.6f+f)*dt; if(ic[k].x<0)ic[k].x+=NX*A;if(ic[k].x>=NX*A)ic[k].x-=NX*A; } }
static void icepic(void){ memset(ig,0,sizeof ig); for(int k=0;k<ni;k++){float x=ic[k].x-.5f,y=ic[k].y-.5f;int i=x,j=y;if(i<0||j<0||i>=VIS*A-1||j>=GR-1)continue;float a=x-i,e=y-j,m=ic[k].m;ig[j][i]+=m*(1-a)*(1-e);ig[j][i+1]+=m*a*(1-e);ig[j+1][i]+=m*(1-a)*e;ig[j+1][i+1]+=m*a*e;} }
int main(int n,char**a){ // kind seed secs every out
  const char*kind=a[1];srand(atoi(a[2]));float secs=atof(a[3]);float every=atof(a[4]);const char*out=a[5];
  P_t0=20;P_dew=13;P_mix=104;P_lid=165;P_above=.022f;P_flux=.75f;P_wind=2;P_shear=.03f;P_conf=.7f;P_qtop=.88f;P_relax=25;P_jump=4;P_stir=.14f;P_deep=80;P_mixc=.8f;P_sun=1;
  if(!strcmp(kind,"grey")){P_t0=14;P_dew=11.0f;P_mix=104;P_lid=104;P_above=.012f;P_flux=.22f;P_jump=6;P_qtop=.97f;P_deep=40;P_wide=.3f;P_relax=18;P_shear=.02f;}
  if(!strcmp(kind,"rain")){P_t0=23;P_dew=20.2f;P_mix=60;P_lid=205;P_above=.021f;P_flux=.8f;P_qtop=.85f;P_jump=9;P_wide=1.3f;P_deep=50;P_relax=40;P_rain=1;P_shear=.035f;}
  if(!strcmp(kind,"mist")){P_t0=12;P_dew=11.2f;P_mix=30;P_lid=64;P_qtop=.55f;P_above=.02f;P_jump=3;P_flux=0;P_cool=10;P_stir=.05f;P_wind=.6f;P_shear=.02f;P_relax=60;P_valley=1;}
  if(!strcmp(kind,"fair")){P_stir=.13f;P_dew=14;P_relax=14;P_wide=1.2f;P_conf=.5f;P_side=.06f;P_min=.5f;P_feed=.1f;P_low=1;P_qtop=.66f;P_cap=.006f;P_clump=.3f;P_lift=42;P_reach=42;P_rows=4;P_flux=.35f;P_above=.025f;P_lid=175;P_jump=3;}
  if(!strcmp(kind,"grey")){P_stir=.08f;P_dew=11.9f;P_relax=7;P_jump=9;P_flux=.25f;P_qtop=.6f;P_side=.03f;}
  if(!strcmp(kind,"rain")){P_wind=1;P_shear=.02f;P_low=1;P_qtop=.7f;P_side=.10f;P_min=.4f;P_taper=100;P_above=.024f;P_cap=.006f;P_lid=250;P_jump=4;P_lift=75;P_reach=80;P_one=.6f;P_onew=230;P_clump=.8f;P_flux=.3f;P_feed=.15f;P_stir=.3f;}
  if(!strcmp(kind,"mist"))P_stir=.2f;
  { static const char*nm[]={"heap","rows","sheet","lens","wave","ice"}; for(int k=1;k<6;k++)if(!strcmp(kind,nm[k]))K_=k; }
  if(K_){P_mix=0;P_flux=0;P_side=0;P_deep=0;P_cool=0;P_relax=12;P_jump=0;P_t0=18;P_stir=.12f;P_conf=.4f;P_mixc=.5f;P_shear=0;}
  if(K_==ROWS){LATENT=40;P_above=.03f;P_lo=172;P_hi=200;P_cb=178;P_rh=.8f;P_rad=.09f;P_wind=3;P_jump=2;P_stir=.03f;P_relax=8;P_gaps=.03f;}
  if(K_==SHEET){LATENT=6;P_above=.035f;P_lo=108;P_hi=146;P_cb=117;P_rh=.75f;P_rad=.012f;P_gaps=.06f;P_relax=5;P_wind=3;P_stir=.03f;P_jump=2;}
  if(K_==LENS){LATENT=5;P_above=.02f;P_lo=126;P_hi=172;P_thick=20;P_cb=.995f;P_rh=.5f;P_wind=20;P_shear=.05f;P_hill=48;P_hillw=46;P_relax=8;P_stir=0;P_conf=0;P_mixc=.2f;}
  if(K_==WAVE){LATENT=5;P_above=.03f;P_lo=146;P_hi=180;P_rh=.7f;P_wind=4;P_jet=44;P_thick=12;P_relax=30;P_gaps=.1f;P_stir=.02f;P_conf=.3f;P_mixc=.2f;}
  if(K_==ICE){LATENT=4;P_above=.025f;P_lo=222;P_hi=248;P_cb=234;P_rh=.5f;P_relax=6;P_cb=229;P_rad=.03f;P_gaps=.5f;P_fall=11;P_patch=0;P_wind=16;P_shear=.24f;P_jump=1;}
  for(int k=6;k+1<n;k+=2){struct{const char*n;float*p;}t[]={{"t0",&P_t0},{"dew",&P_dew},{"mix",&P_mix},{"lid",&P_lid},{"above",&P_above},{"flux",&P_flux},{"wind",&P_wind},{"shear",&P_shear},{"conf",&P_conf},{"qtop",&P_qtop},{"relax",&P_relax},{"jump",&P_jump},{"cool",&P_cool},{"stir",&P_stir},{"deep",&P_deep},{"wide",&P_wide},{"mixc",&P_mixc},{"side",&P_side},{"one",&P_one},{"onew",&P_onew},{"lift",&P_lift},{"taper",&P_taper},{"low",&P_low},{"cap",&P_cap},{"reach",&P_reach},{"clump",&P_clump},{"feed",&P_feed},{"min",&P_min},{"rows",&P_rows},{"lo",&P_lo},{"hi",&P_hi},{"cb",&P_cb},{"rh",&P_rh},{"rad",&P_rad},{"jet",&P_jet},{"thick",&P_thick},{"hill",&P_hill},{"hillw",&P_hillw},{"patch",&P_patch},{"fall",&P_fall},{"thr",&P_thr},{"lat",&LATENT},{"gaps",&P_gaps}};for(int i=0;i<43;i++)if(!strcmp(a[k],t[i].n))*t[i].p=atof(a[k+1]);}
  for(int i=0;i<NX;i++){float x=i/(float)NX*6.2832f;gy[i]=GR/A-(P_valley?(int)(7*cosf(x*2+2.6f)+4*cosf(x*3+.5f)-6):0);if(gy[i]>NY)gy[i]=NY;}
  for(int j=0;j<NY;j++)for(int i=0;i<NX;i++)if(OP(i,j)){float z=hgt(j);th[j][i]=env_th(z)+(rn()-.5f)*(K_==LENS?.02f:.2f);q[j][i]=fminf(env_q(z)*(1+.03f*(rn()-.5f)),steam(th[j][i]-COOLS*z)); float q0=env_q(z);if(K_==WAVE&&P_gaps>0){float x=i*6.2832f/NX;q0*=1+P_gaps*cl(.8f*sinf(x+.6f)+.7f*sinf(3*x+2)+.45f*sinf(7*x+1),-1.6f,.25f);}if(P_gaps>0){float x=i*6.2832f/NX;q[j][i]*=1+P_gaps*cl(.8f*sinf(x+.6f+.012f*z)+.7f*sinf(3*x+2+.02f*z)+.45f*sinf(7*x+1),-1.6f,.25f);} u[j][i]=wind(z);if(K_==WAVE){float m=steam(th[j][i]-COOLS*z),e=q0;if(e>m){c[j][i]=e-m;q[j][i]=m;}}}
  FILE*f=fopen(out,"wb"),*fi=0;if(K_==ICE){char nm[300];snprintf(nm,300,"%s.ice",out);fi=fopen(nm,"wb");}float t=0,next=every;int shots=0;int steps=0;while(t<secs){float dt=fminf(.05f,.7f*A/fmaxf(wmax,1));if(dt<.002f){printf("%s blew up at %.1f\n",kind,t);return 1;}step(dt);puffs(dt);if(K_==ICE)ice(dt);steps++;t+=dt;if(t>=next-1e-3f){next+=every;fwrite(c,sizeof c,1,f);fwrite(r,sizeof r,1,f);{static float o[MAXP][6];memset(o,0,sizeof o);for(int q=0;q<np;q++){o[q][0]=pf[q].x;o[q][1]=pf[q].y;o[q][2]=pf[q].r*pf[q].on*(2-pf[q].on);o[q][3]=pf[q].z;o[q][4]=pf[q].k;o[q][5]=1;}fwrite(o,sizeof o,1,f);}if(fi){icepic();fwrite(ig,sizeof ig,1,fi);}shots++;}}
  fwrite(gy,sizeof gy,1,f);fclose(f);if(fi)fclose(fi);float m=0;int cov=0;for(int j=0;j<NY;j++)for(int i=0;i<NX;i++){m=fmaxf(m,c[j][i]);cov+=c[j][i]>.002f;}
  printf("%d crystals, %d puffs, %s %s shots %d thickest %.3f boxes with cloud %d wmax %.0f\n",ni,np,kind,a[2],shots,m,cov,wmax);return 0;}
