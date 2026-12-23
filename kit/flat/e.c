#include <math.h>
#include <stdlib.h>
#include <string.h>
typedef struct{int type,group,mat,op;float k;float R[9];float p[3];float a[8];float cut[4];float hascut,shell;float br;}Prim;
typedef struct{float c[3],r;int s,e;float amp,fr;}Grp;
static inline float mx(float a,float b){return a>b?a:b;}static inline float mn(float a,float b){return a<b?a:b;}
static inline float l3(float x,float y,float z){return sqrtf(x*x+y*y+z*z);}
static float prim(const Prim*q,const float*P){
 float dx=P[0]-q->p[0],dy=P[1]-q->p[1],dz=P[2]-q->p[2];const float*R=q->R;
 float x=R[0]*dx+R[3]*dy+R[6]*dz,y=R[1]*dx+R[4]*dy+R[7]*dz,z=R[2]*dx+R[5]*dy+R[8]*dz;const float*a=q->a;float d;
 switch(q->type){
 case 0:{float k0=l3(x/a[0],y/a[1],z/a[2]);float k1=l3(x/(a[0]*a[0]),y/(a[1]*a[1]),z/(a[2]*a[2]));d=k1>1e-6f?k0*(k0-1)/k1:-mn(a[0],mn(a[1],a[2]));}break;
 case 1:{/* round cone a[0..2]=b-a, a3=r1,a4=r2 (world axes)*/
  float bx=a[0],by=a[1],bz=a[2],r1=a[3],r2=a[4];float l2=bx*bx+by*by+bz*bz,rr=r1-r2,a2=l2-rr*rr,il2=1/l2;
  float yy=dx*bx+dy*by+dz*bz,zz=yy-l2;float vx=dx*l2-bx*yy,vy=dy*l2-by*yy,vz=dz*l2-bz*yy;float x2=vx*vx+vy*vy+vz*vz;float y2=yy*yy*l2,z2=zz*zz*l2;
  float kk=(rr>0?1:-1)*rr*rr*x2;
  if((zz>0?1:-1)*a2*z2>kk)d=sqrtf(x2+z2)*il2-r2;else if((yy>0?1:-1)*a2*y2<kk)d=sqrtf(x2+y2)*il2-r1;else d=(sqrtf(x2*a2*il2)+yy*rr)*il2-r1;}break;
 case 3:{float qx=fabsf(x)-a[0]+a[3],qy=fabsf(y)-a[1]+a[3],qz=fabsf(z)-a[2]+a[3];d=l3(mx(qx,0),mx(qy,0),mx(qz,0))+mn(mx(qx,mx(qy,qz)),0)-a[3];}break;
 case 4:{float q0=sqrtf(x*x+z*z)-a[0];d=sqrtf(q0*q0+y*y)-a[1];}break;
 case 5:{float q0=sqrtf(x*x+z*z)-a[0]+a[2],q1=fabsf(y)-a[1]+a[2];d=mn(mx(q0,q1),0)+sqrtf(mx(q0,0)*mx(q0,0)+mx(q1,0)*mx(q1,0))-a[2];}break;
 case 6:{/* capped cone h,r1(bottom),r2(top),round */float h=a[0],r1=a[1],r2=a[2];float qx=sqrtf(x*x+z*z),qy=y;float k1x=r2,k1y=h,k2x=r2-r1,k2y=2*h;
  float cax=qx-mn(qx,qy<0?r1:r2),cay=fabsf(qy)-h;float t=((k1x-qx)*k2x+(k1y-qy)*k2y)/(k2x*k2x+k2y*k2y);t=mx(0,mn(1,t));float cbx=qx-k1x+k2x*t,cby=qy-k1y+k2y*t;
  float s=(cbx<0&&cay<0)?-1:1;d=s*sqrtf(mn(cax*cax+cay*cay,cbx*cbx+cby*cby))-a[3];}break;
 default:d=1e9;}
 if(q->shell>0)d=fabsf(d)-q->shell;
 if(q->hascut>0){float c=q->cut[0]*x+q->cut[1]*y+q->cut[2]*z-q->cut[3];d=mx(d,c);}
 return d;}
static float map(const Prim*pr,const Grp*g,int ng,const float*P,int*G,int*M){
 float best=1e9;int bg=-1,bm=-1;
 for(int i=0;i<ng;i++){float lo=l3(P[0]-g[i].c[0],P[1]-g[i].c[1],P[2]-g[i].c[2])-g[i].r;if(lo>best)continue;if(lo>0.25f&&!G){best=lo;continue;}
  float d=1e9,dm=1e9;int m=-1;
  for(int j=g[i].s;j<g[i].e;j++){const Prim*q=pr+j;
   if(q->op==0){float lb=l3(P[0]-q->p[0],P[1]-q->p[1],P[2]-q->p[2])-q->br;if(lb>d+q->k)continue;float di=prim(q,P);
    if(di<dm){dm=di;m=q->mat;}
    if(q->k>0){float h=mx(q->k-fabsf(d-di),0)/q->k;d=mn(d,di)-h*h*q->k*0.25f;}else d=mn(d,di);}
   else{float di=-prim(q,P);if(di>d&&q->mat>=0)m=q->mat;if(q->k>0){float h=mx(q->k-fabsf(d-di),0)/q->k;d=mx(d,di)+h*h*q->k*0.25f;}else d=mx(d,di);}
  }
  if(g[i].amp>0){float f=g[i].fr;d+=g[i].amp*(sinf(f*P[0]+1.3f*sinf(f*.7f*P[1]))*sinf(f*P[1]+.5f)*sinf(f*P[2]+1.1f));}
  if(d<best){best=d;bg=i;bm=m;}}
 if(G){*G=bg;*M=bm;}return best;}
void render(const Prim*pr,const Grp*g,int ng,const float*cam,const float*L,int W,int H,float*pos,float*nrm,short*gid,short*mid,unsigned char*sh){
 /*cam: o3 r3 u3 f3 scale ortho*/ float sc=cam[12],ortho=cam[13],tmax=cam[14];
 #pragma omp parallel for schedule(dynamic,8)
 for(int j=0;j<H;j++)for(int i=0;i<W;i++){int id=j*W+i;gid[id]=-1;mid[id]=-1;sh[id]=0;
  float u=(i+.5f-W*.5f)/(H*.5f),v=-(j+.5f-H*.5f)/(H*.5f);float o[3],d[3];
  for(int c=0;c<3;c++){if(ortho>0){o[c]=cam[c]+sc*(u*cam[3+c]+v*cam[6+c]);d[c]=cam[9+c];}else{o[c]=cam[c];d[c]=cam[9+c]+sc*(u*cam[3+c]+v*cam[6+c]);}}
  float n=l3(d[0],d[1],d[2]);for(int c=0;c<3;c++)d[c]/=n;
  float t=0;int hit=0;float P[3];
  for(int s=0;s<220;s++){for(int c=0;c<3;c++)P[c]=o[c]+t*d[c];float ds=map(pr,g,ng,P,0,0);if(ds<0.0012f){hit=1;break;}t+=ds*0.86f;if(t>tmax)break;}
  if(!hit)continue;
  int G,M;map(pr,g,ng,P,&G,&M);gid[id]=G;mid[id]=M;
  float e=0.0025f,N[3]={0,0,0};static const float K[4][3]={{1,-1,-1},{-1,-1,1},{-1,1,-1},{1,1,1}};
  for(int q=0;q<4;q++){float Q[3]={P[0]+e*K[q][0],P[1]+e*K[q][1],P[2]+e*K[q][2]};float v=map(pr,g,ng,Q,0,0);for(int c=0;c<3;c++)N[c]+=v*K[q][c];}
  n=l3(N[0],N[1],N[2])+1e-9f;for(int c=0;c<3;c++){N[c]/=n;nrm[id*3+c]=N[c];pos[id*3+c]=P[c];}
  if(N[0]*L[0]+N[1]*L[1]+N[2]*L[2]>0){float tt=0.03f;for(int s=0;s<48;s++){float Q[3];for(int c=0;c<3;c++)Q[c]=P[c]+N[c]*0.02f+tt*L[c];float ds=map(pr,g,ng,Q,0,0);if(ds<0.004f){sh[id]=1;break;}tt+=mx(ds,.015f);if(tt>L[3])break;}}
  else sh[id]=1;
 }}
static unsigned rs=1;static float rnd(){rs=rs*1664525u+1013904223u;return (rs>>8)/16777216.f;}
/* gouache painter: ref & canvas are uint8 HxWx3, blurred refs supplied */
void paint(const unsigned char*ref,const unsigned char*ang,unsigned char*cv,int W,int H,float r,float dens,float len,float jit,float thr,int seed){
 rs=seed*7919+1;int n=(int)(W*(double)H/(r*r)*dens);float br[64];
 for(int s=0;s<n;s++){int x0=rnd()*W,y0=rnd()*H;int id=(y0*W+x0)*3;float df=0;for(int c=0;c<3;c++)df+=fabsf((float)ref[id+c]-cv[id+c]);if(df<thr&&rnd()<.92f)continue;
  float th=ang[y0*W+x0]/255.f*3.14159f+(rnd()-.5f)*.5f;float ct=cosf(th),st=sinf(th);
  /* extend both ways while colour similar */float L[2];for(int k=0;k<2;k++){float sg=k?1:-1;L[k]=0;float mxl=r*len*(.4f+rnd());while(L[k]<mxl){int xx=x0+sg*ct*(L[k]+r*.5f),yy=y0+sg*st*(L[k]+r*.5f);if(xx<0||yy<0||xx>=W||yy>=H)break;int q=(yy*W+xx)*3;float e=0;for(int c=0;c<3;c++)e+=fabsf((float)ref[id+c]-ref[q+c]);if(e>34)break;L[k]+=r*.5f;}}
  float jb=(rnd()-.5f)*jit;float col[3];for(int c=0;c<3;c++)col[c]=mx(0,mn(255,ref[id+c]+jb+(rnd()-.5f)*jit*.5f));
  float hw=r*(.55f+.4f*rnd());for(int k=0;k<64;k++)br[k]=.62f+.38f*rnd();float bend=(rnd()-.5f)*.25f/r;
  float ext=mx(L[0],L[1])+hw+2;int xa=mx(0,x0-ext),xb=mn(W-1,x0+ext),ya=mx(0,y0-ext),yb=mn(H-1,y0+ext);
  for(int y=ya;y<=yb;y++)for(int x=xa;x<=xb;x++){float dx=x-x0,dy=y-y0;float u=ct*dx+st*dy,v=-st*dx+ct*dy;v-=bend*u*u*.15f;if(fabsf(v)>hw)continue;
   float bu=br[(int)((v/hw*.5f+.5f)*63)];float e0=-L[0]-hw*.6f*bu,e1=L[1]+hw*.9f*(bu*2-1);float a=mn(1,mn(u-e0,e1-u)/2.f+.5f);a=mn(a,(hw-fabsf(v))/1.2f);if(a<=0)continue;a=mn(a,1)*(.55f+.45f*bu);
   int q=(y*W+x)*3;for(int c=0;c<3;c++)cv[q+c]=cv[q+c]+(col[c]-cv[q+c])*a;}
 }}
