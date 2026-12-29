// Draws what cloud.c works out. A cloud has no surface: it's a volume that light passes through.
//   gcc -O3 -march=native -ffast-math light.c -o light -lm ; ./light fair.bin fair fair.rgb     (640 x 400 pictures, one after another)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
enum { NX=400, NY=200, MAXP=9000, VX=320, VY=164, VZ=20, W=640, H=400 }; // the volume: 2 px boxes across and up, 6 px deep
#define DZ 6.f
static float c[NY][NX],r[NY][NX],pf[MAXP][6]; static int gy[NX];
static float D[VZ][VY][VX],Li[VZ][VY][VX],Up[VZ][VY][VX],tmp[VZ][VY][VX];
static float K=0,SOFT=1.3f,SPREAD=3; // how much a thickness of cloud dims light
static float cl(float x,float a,float b){return x<a?a:x>b?b:x;}
static float mixf(float a,float b,float k){return a+(b-a)*k;}
static float tri(float (*F)[VY][VX],float z,float y,float x){ if(z<0||z>VZ-1.01f||y<0||y>VY-1.01f||x<0||x>VX-1.01f){ if(z<0||z>VZ-1.01f||y<0||y>VY-1.01f)return 0; x=cl(x,0,VX-1.01f);} int k=z,j=y,i=x;float a=x-i,b=y-j,e=z-k;
  #define L1(k,j) mixf(F[k][j][i],F[k][j][i+1],a)
  return mixf(mixf(L1(k,j),L1(k,j+1),b),mixf(L1(k+1,j),L1(k+1,j+1),b),e); }
static void blur3(float (*F)[VY][VX],int n){ for(int t=0;t<n;t++){
  for(int k=0;k<VZ;k++)for(int j=0;j<VY;j++)for(int i=0;i<VX;i++)tmp[k][j][i]=(F[k][j][i?i-1:0]+2*F[k][j][i]+F[k][j][i<VX-1?i+1:i])*.25f;
  for(int k=0;k<VZ;k++)for(int j=0;j<VY;j++)for(int i=0;i<VX;i++)F[k][j][i]=(tmp[k][j?j-1:0][i]+2*tmp[k][j][i]+tmp[k][j<VY-1?j+1:j][i])*.25f;
  for(int k=0;k<VZ;k++)for(int j=0;j<VY;j++)for(int i=0;i<VX;i++)tmp[k][j][i]=(F[k?k-1:0][j][i]+6*F[k][j][i]+F[k<VZ-1?k+1:k][j][i])*.125f; memcpy(F,tmp,sizeof tmp);} }
static void blur2(float (*o)[NX],float (*in)[NX],int rx,int ry){static float t[NY][NX];for(int j=0;j<NY;j++)for(int i=0;i<NX;i++){float m=0;for(int k=-rx;k<=rx;k++)m+=in[j][(i+k+NX)%NX];t[j][i]=m/(2*rx+1);}for(int j=0;j<NY;j++)for(int i=0;i<NX;i++){float m=0;for(int k=-ry;k<=ry;k++)m+=t[(int)cl(j+k,0,NY-1)][i];o[j][i]=m/(2*ry+1);}}
// Each puff is ragged in its own way, and keeps its shape as it drifts.
static float hash(int x,int y,int z){unsigned h=x*374761393u+y*668265263u+z*2147483647u*3u;h=(h^(h>>13))*1274126177u;h^=h>>16;return (h&65535)/65535.f;}
static float rough(float x,float y,float z){int i=floorf(x),j=floorf(y),k=floorf(z);x-=i;y-=j;z-=k;x=x*x*(3-2*x);y=y*y*(3-2*y);z=z*z*(3-2*z);
  return mixf(mixf(mixf(hash(i,j,k),hash(i+1,j,k),x),mixf(hash(i,j+1,k),hash(i+1,j+1,k),x),y),mixf(mixf(hash(i,j,k+1),hash(i+1,j,k+1),x),mixf(hash(i,j+1,k+1),hash(i+1,j+1,k+1),x),y),z);}
static float RAG=1.1f;
int main(int n,char**a){
  FILE*f=fopen(a[1],"rb");const char*kind=a[2];FILE*o=fopen(a[3],"wb"); int from=n>4?atoi(a[4]):0,to=n>5?atoi(a[5]):1<<20,by=n>6?atoi(a[6]):1; if(n>7)K=atof(a[7]); if(n>8)SOFT=atof(a[8]); if(n>9)SPREAD=atof(a[9]); if(n>10)RAG=atof(a[10]);
  const long FR=sizeof c+sizeof r+sizeof pf; fseek(f,0,SEEK_END);long all=(ftell(f)-sizeof gy)/FR;fseek(f,all*FR,SEEK_SET);if(!fread(gy,sizeof gy,1,f))return 1;
  int g=!strcmp(kind,"grey"),ra=!strcmp(kind,"rain"),mi=!strcmp(kind,"mist");
  float top[3]={74,118,168},bot[3]={158,190,212},sunc[3]={1.0f,.955f,.885f},sky[3]={.50f,.64f,.90f},gnd[3]={.42f,.42f,.40f};float SUN=1.12f,AMB=.44f;
  if(g){float t[3]={120,132,146},b[3]={168,176,182},s[3]={.80f,.82f,.84f},k[3]={.60f,.65f,.71f};memcpy(top,t,12);memcpy(bot,b,12);memcpy(sunc,s,12);memcpy(sky,k,12);SUN=.50f;AMB=.58f;}
  if(ra){float t[3]={66,98,140},b[3]={150,172,190},k[3]={.42f,.56f,.84f};memcpy(top,t,12);memcpy(bot,b,12);memcpy(sky,k,12);AMB=.37f;}
  if(mi){float t[3]={92,112,140},b[3]={206,190,180},s[3]={1,.90f,.78f},k[3]={.72f,.72f,.76f};memcpy(top,t,12);memcpy(bot,b,12);memcpy(sunc,s,12);memcpy(sky,k,12);AMB=.8f;SUN=.6f;}
  if(ra)SPREAD=5;if(K<=0)K=ra?.085f:g?.06f:mi?.055f:.075f;
  const float sx=-.50f,sy=-.72f,sz=-.48f; // towards the sun: up, to the left, and on our side
  for(int q=from;q<all&&q<to;q+=by){ fseek(f,q*FR,SEEK_SET); if(!fread(c,sizeof c,1,f)||!fread(r,sizeof r,1,f)||!fread(pf,sizeof pf,1,f))break;
    static float c1[NY][NX],c2[NY][NX],c3[NY][NX]; blur2(c1,c,1,1);blur2(c2,c,5,3);blur2(c3,c,10,6); memset(D,0,sizeof D);
    // How deep the cloud goes, front to back: round, so thin at its edges
    static float R[NY][NX]; for(int j=0;j<NY;j++)for(int i=0;i<NX;i++){float t=cl(c3[j][i]/.022f,0,1);R[j][i]=56*powf(t,.8f)*cl(c2[j][i]/.006f,0,1)+1;}
    if(!mi)for(int p=0;p<MAXP;p++){ if(pf[p][5]<1)break; float X=pf[p][0]/2-.5f,Y=pf[p][1]/2-.5f,rr=pf[p][2]*(pf[p][4]>1?1.6f:1.25f)/2; int kk=pf[p][4]; if(rr<.6f||X-rr>VX||Y-rr>=VY||Y<0)continue; int ii=((int)X+NX)%NX,jj=cl(Y,0,NY-1);
      float Z=(VZ-1)*.5f+pf[p][3]*R[jj][ii]/DZ*.8f,rz=pf[p][2]*(kk>1?1.6f:1.25f)/DZ; if(rz<1)rz=1; float w=(kk==0?.42f:kk==1?.62f:.42f)*cl(c1[jj][ii]/(.022f*SOFT),0,1.1f)*cl(c3[jj][ii]/.010f,.15f,1);if(w<.01f)continue;
      for(int k=cl(Z-rz,0,VZ-1);k<=(int)cl(Z+rz+1,0,VZ-1);k++)for(int j=cl(Y-rr,0,VY-1);j<=(int)cl(Y+rr+1,0,VY-1);j++)for(int i=cl(X-rr,0,VX-1);i<=(int)cl(X+rr+1,0,VX-1);i++){float dx=(i-X)/rr,dy=(j-Y)/rr,dz=(k-Z)/rz,d=1-dx*dx-dy*dy-dz*dz;if(d>0){float l=pf[p][3]*977,q1=(i-X)*2,q2=(j-Y)*2,q3=(k-Z)*DZ;d-=RAG*(1.15f-d*.55f)*(.62f*rough(q1/7+l,q2/7,q3/9)+.38f*rough(q1/3.4f,q2/3.4f+l,q3/6));}if(d>0)D[k][j][i]+=w*(d*1.5f);} }
    // The lowest cloud over each spot: below the height where it forms there is none. Everywhere else the puffs end where they end, each at its own place, so edges are feathered.
    static float low[NX]; for(int i=0;i<NX;i++){int j=NY-1;while(j>0&&c2[j][i]<.0025f)j--;low[i]=j;} {static float l1[NX];for(int i=0;i<NX;i++){l1[i]=low[i];for(int k=-16;k<=16;k++){float v=low[(i+k+NX)%NX];if(v>l1[i]&&(v<low[i]+22||low[i]<2))l1[i]=v;}}memcpy(low,l1,sizeof low);} for(int t=0;t<3;t++){static float l2[NX];for(int i=0;i<NX;i++){float m=0,w=0;for(int k=-5;k<=5;k++){float v=low[(i+k+NX)%NX];if(v>1){m+=v;w++;}}l2[i]=w?m/w:0;}memcpy(low,l2,sizeof low);}
    #pragma omp parallel for
    for(int k=0;k<VZ;k++)for(int j=0;j<VY;j++)for(int i=0;i<VX;i++){ float d; if(mi)d=cl(1-fabsf(k-(VZ-1)*.5f)/9,0,1)*cl(c1[j][i]/.02f,0,1.6f)*.55f; else { float z=fabsf(k-(VZ-1)*.5f)*DZ/R[j][i]; d=D[k][j][i]+cl(1-z*z,0,1)*.22f*cl(c2[j][i]/.03f,0,1); d*=cl((low[i]+1.5f-j)/3.5f,0,1); } D[k][j][i]=d>1.6f?1.6f:d; }
    blur3(D,1);
    // Sunlight on its way in. What has been scattered many times still gets deep: each further scattering counts less, but is dimmed less (Wrenninge's way).
    #pragma omp parallel for
    for(int k=0;k<VZ;k+=1)for(int j=0;j<VY;j+=2)for(int i=0;i<VX;i+=2){ float t=0,s=1.2f; for(int m=0;m<18;m++){float d=s*(1+m*.16f);float at=0;at=(m*(1+m*.08f)+.6f)*2.4f; t+=tri(D,k+sz*at/DZ,j+sy*at/2,i+sx*at/2)*2.4f*(1+m*.16f);(void)d;}
      t*=K; float v=.50f*expf(-t)+.30f*expf(-t*.32f)+.20f*expf(-t*.10f); float up=0; for(int m=1;m<9;m++)up+=(j-m*3>=0?D[k][j-m*3][i]:0)*6; float dn=0;for(int m=1;m<7;m++)dn+=(j+m*3<VY?D[k][j+m*3][i]:0)*6;
      float e=.65f*expf(-up*K*.28f)+.35f*expf(-up*K*.06f),b2=.7f*expf(-dn*K*.25f)+.3f*expf(-dn*K*.05f); for(int y=0;y<2;y++)for(int x=0;x<2;x++){Li[k][j+y<VY?j+y:j][i+x]=v;Up[k][j+y<VY?j+y:j][i+x]=e*.78f+b2*.22f;} }
    // and it spreads sideways from lit parts into shaded ones
    static float soft[VZ][VY][VX]; memcpy(soft,Li,sizeof Li); blur3(soft,(int)(SPREAD*4)); for(int k=0;k<VZ;k++)for(int j=0;j<VY;j++)for(int i=0;i<VX;i++)Li[k][j][i]=.55f*Li[k][j][i]+.45f*soft[k][j][i]; blur3(Li,1);blur3(Up,3);
    static unsigned char img[H][W][3]; static const float B[4][4]={{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){ float px[3],h=cl(y/280.f,0,1);for(int z=0;z<3;z++)px[z]=top[z]+(bot[z]-top[z])*h; int gg=gy[x/2]*2; if(y>=gg){float G1[3]={58,72,46},G2[3]={66,46,34};for(int z=0;z<3;z++)img[y][x][z]=y>=gg+5?G2[z]:G1[z];continue;}
      float T=1,C[3]={0,0,0},Y=y*.5f-.25f,X=x*.5f-.25f; if(Y<VY-1.02f){Y=cl(Y,0,VY-1.02f);X=cl(X,0,VX-1.02f);
        for(int k=0;k<VZ&&T>.01f;k++){int j=Y,i=X;float A=X-i,E=Y-j;
          #define S2(F) mixf(mixf(F[k][j][i],F[k][j][i+1],A),mixf(F[k][j+1][i],F[k][j+1][i+1],A),E)
          float d=S2(D);if(d<.002f)continue;float ab=1-expf(-d*K*DZ*1.0f),li=S2(Li),am=S2(Up); for(int z=0;z<3;z++)C[z]+=T*ab*(SUN*sunc[z]*li*.98f+AMB*sky[z]*am); T*=1-ab;} }
      float al=1-T; float rj=y*.5f;int j=cl(rj,0,NY-2),i=x/2; float rn=0; for(int m=-3;m<=3;m++)rn+=r[j][(i+m+NX)%NX]/7; float R1=(1-expf(-rn*120))*.45f;
      float dth=(B[y&3][x&3]+.5f)/16-.5f; al=floorf(al*24+.5f+dth*.7f)/24; float al2=cl(al,0,1); float k2=1-T>1e-3f?al2/(1-T):0; float RC[3]={118,132,152};
      for(int z=0;z<3;z++){float bg=px[z]*(1-R1)+RC[z]*R1; float col=C[z]*k2; { float b=al2>1e-3f?col/al2:0; b=b>.74f?.74f+.28f*(1-expf(-(b-.74f)/.28f)):b; col=b*al2; } float v=bg*(1-al2)+255*(col); v=floorf(v/6+.5f+dth*.7f)*6; img[y][x][z]=cl(v,0,255);} }
    fwrite(img,sizeof img,1,o); }
  return 0;}
