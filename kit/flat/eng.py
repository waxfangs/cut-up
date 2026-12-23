import numpy as np, ctypes as C, cv2, math, os
D=os.path.dirname(os.path.abspath(__file__)); lib=C.CDLL(D+'/e.so')
PT=np.dtype([('type','i4'),('group','i4'),('mat','i4'),('op','i4'),('k','f4'),('R','f4',9),('p','f4',3),('a','f4',8),('cut','f4',4),('hascut','f4'),('shell','f4'),('br','f4')])
GT=np.dtype([('c','f4',3),('r','f4'),('s','i4'),('e','i4'),('amp','f4'),('fr','f4')])
def V(*a): return np.array(a,float)
def nz(v): v=np.asarray(v,float); return v/(np.linalg.norm(v)+1e-9)
def rot(rx=0,ry=0,rz=0):
    a,b,c=[math.radians(t) for t in (rx,ry,rz)]
    X=np.array([[1,0,0],[0,math.cos(a),-math.sin(a)],[0,math.sin(a),math.cos(a)]])
    Y=np.array([[math.cos(b),0,math.sin(b)],[0,1,0],[-math.sin(b),0,math.cos(b)]])
    Z=np.array([[math.cos(c),-math.sin(c),0],[math.sin(c),math.cos(c),0],[0,0,1]])
    return Z@Y@X
def hexc(h): h=h.lstrip('#'); return np.array([int(h[i:i+2],16) for i in (0,2,4)],float)
def spline(pts,n=20):
    P=np.asarray(pts,float); m=len(P)
    if m==2: return np.array([P[0]+(P[1]-P[0])*t for t in np.linspace(0,1,n)])
    Q=np.vstack([2*P[0]-P[1],P,2*P[-1]-P[-2]]); out=[]
    for u in np.linspace(0,m-1-1e-6,n):
        i=int(u); t=u-i; a,b,c,d=Q[i:i+4]
        out.append(.5*((2*b)+(-a+c)*t+(2*a-5*b+4*c-d)*t*t+(-a+3*b-3*c+d)*t**3))
    return np.array(out)
class Scene:
    """y up, camera on +z. every shape is a solid."""
    def __init__(s): s.P=[];s.G=[];s.mats=[];s.lines=[];s.g=None;s.T=(np.eye(3),np.zeros(3),1.0);s.tag=None
    def place(s,x=0,y=0,z=0,sc=1,rx=0,ry=0,rz=0): s.T=(rot(rx,ry,rz),V(x,y,z),sc); return s
    def tp(s,p): return s.T[0]@(np.asarray(p,float)*s.T[2])+s.T[1]
    def mat(s,base,shade=None,hi=None,pat=None,line=False,flat=False,spec=0,ink=None,glow=0,gray=None):
        b=hexc(base) if isinstance(base,str) else np.asarray(base,float)
        sh=b*np.array([.62,.55,.72]) if shade is None else (hexc(shade) if isinstance(shade,str) else shade)
        hi=b+(255-b)*.55 if hi is None else (hexc(hi) if isinstance(hi,str) else hi)
        s.mats.append(dict(b=b,s=sh,h=hi,pat=pat,line=line,flat=flat,spec=spec,glow=glow,T=s.T)); return len(s.mats)-1
    def grp(s,amp=0,fr=6): s.G.append([amp,fr]); s.g=len(s.G)-1; return s.g
    def add(s,type,p,a,mat,k=0,op=0,R=None,cut=None,shell=0,br=1):
        TR,Tt,sc=s.T; R=np.eye(3) if R is None else R
        s.P.append((type,s.g,mat,op,k*sc,(TR@R).ravel(),TR@(np.asarray(p,float)*sc)+Tt,a,(0,0,0,0) if cut is None else (*nz(cut[:3]),cut[3]*sc),0 if cut is None else 1,shell*sc,br*sc))
    def ell(s,p,r,m,k=0,R=None,**w):
        r=np.broadcast_to(np.asarray(r,float),3); sc=s.T[2]; s.add(0,p,(*(r*sc),0,0,0,0,0),m,k,R=R,br=max(r),**w)
    def cone(s,a,b,r1,r2,m,k=0,**w):
        a=np.asarray(a,float);b=np.asarray(b,float);sc=s.T[2]; d=s.T[0]@((b-a)*sc)
        if abs(r1-r2)>=np.linalg.norm(b-a)*.98: r2=r1-np.sign(r1-r2)*np.linalg.norm(b-a)*.97
        s.add(1,a,(*d,r1*sc,r2*sc,0,0,0),m,k,br=np.linalg.norm(b-a)+max(r1,r2),**w)
    def tube(s,pts,rad,m,n=22,k=.05,**w):
        Q=spline(pts,n); r=np.interp(np.linspace(0,1,n),np.linspace(0,1,len(rad)),rad)
        for i in range(n-1): s.cone(Q[i],Q[i+1],r[i],r[i+1],m,k,**w)
        return Q
    def box(s,p,h,m,r=.03,k=0,R=None,**w): sc=s.T[2]; s.add(3,p,(h[0]*sc,h[1]*sc,h[2]*sc,r*sc,0,0,0,0),m,k,R=R,br=np.linalg.norm(h),**w)
    def tor(s,p,R0,r,m,k=0,R=None,**w): sc=s.T[2]; s.add(4,p,(R0*sc,r*sc,0,0,0,0,0,0),m,k,R=R,br=R0+r,**w)
    def cyl(s,p,r,h,m,rd=.02,k=0,R=None,**w): sc=s.T[2]; s.add(5,p,(r*sc,h*sc,rd*sc,0,0,0,0,0),m,k,R=R,br=math.hypot(r,h),**w)
    def ccone(s,p,h,r1,r2,m,rd=.02,k=0,R=None,**w): sc=s.T[2]; s.add(6,p,(h*sc,r1*sc,r2*sc,rd*sc,0,0,0,0),m,k,R=R,br=math.hypot(max(r1,r2),h)+rd,**w)
    def line(s,pts,w=1.,n=24,tol=.25): s.lines.append((np.array([s.tp(q) for q in spline(pts,n)]),w,tol*s.T[2]))
    # ---- cartoon parts
    def eye(s,c,r,gaze=(0,0,1),white='#fff6d8',iris=None,pup=.42,ir=.62,lid=None,lidm=None,low=None,lw=1.09,shade=None,tilt=0,glint=True,ink='#120a16',slit=0):
        r3=np.broadcast_to(np.asarray(r,float),3); g=s.T[0]@nz(gaze); cc=s.tp(c); sc=s.T[2]; TR=s.T[0]
        gl=nz(g+TR@V(-.28,.34,.1)); irc=hexc(iris) if iris else None; ik=hexc(ink)
        up=nz(TR@V(0,1,0)); side=nz(np.cross(up,g)); up2=np.cross(g,side)
        def pat(P,N,col,lit):
            q=((P-cc)@TR)/(r3*sc); q=q@TR.T; q/=np.linalg.norm(q,axis=1,keepdims=True)
            a=np.arccos(np.clip(q@g,-1,1))
            if slit:
                xx=q@side; yy=q@up2; a2=np.where(q@g>0,np.hypot(xx*slit,yy/1.25),9)
            else: a2=a
            if irc is not None: col[a<ir+.05]=ik; col[a<ir-.03]=irc
            col[a2<pup]=ik
            if glint: col[np.arccos(np.clip(q@gl,-1,1))<pup*.42]=255
            return col
        s.grp(); m=s.mat(white,shade or '#c9b79a',pat=pat); s.mats[m]['eye']=1; s.ell(c,r3,m)
        if lid is not None:
            s.grp(); s.ell(c,r3*lw,lidm,R=rot(0,0,tilt),cut=(0,-1,.25,-lid*r3[1]))
        if low is not None:
            s.grp(); s.ell(c,r3*lw,lidm,R=rot(0,0,tilt*.5),cut=(0,1,.25,low*r3[1]))
    def build(s):
        A=np.zeros(len(s.P),PT); order=sorted(range(len(s.P)),key=lambda i:(s.P[i][1],))
        for n,i in enumerate(order): A[n]=s.P[i]
        G=np.zeros(len(s.G),GT)
        for i,(amp,fr) in enumerate(s.G):
            q=A[A['group']==i]; idx=np.where(A['group']==i)[0]
            if len(q)==0: G[i]=((99,99,99),0,0,0,0,0); continue
            ad=q[q['op']==0]; c=(ad['p']-ad['br'][:,None]).min(0)/2+(ad['p']+ad['br'][:,None]).max(0)/2
            r=(np.linalg.norm(ad['p']-c,axis=1)+ad['br']).max()+ad['k'].max()*.5+amp+.01
            G[i]=(c,r,idx[0],idx[-1]+1,amp,fr)
        return A,G
    def render(s,W,H,cam,L=(-.5,.7,.6),shd=3.):
        A,G=s.build(); L=np.append(nz(L),shd).astype('f4'); cam=np.asarray(cam,'f4')
        o=dict(pos=np.zeros((H,W,3),'f4'),n=np.zeros((H,W,3),'f4'),g=np.zeros((H,W),'i2'),m=np.zeros((H,W),'i2'),sh=np.zeros((H,W),'u1'))
        p=lambda a:a.ctypes.data_as(C.c_void_p)
        lib.render(p(A),p(G),len(G),p(cam),p(L),W,H,p(o['pos']),p(o['n']),p(o['g']),p(o['m']),p(o['sh']))
        o['L']=L[:3];o['cam']=cam;o['W']=W;o['H']=H; return o
def camera(eye=(0,0,8),at=(0,0,0),fov=.22,ortho=0,tmax=30):
    f=nz(V(*at)-V(*eye)); r=nz(np.cross(f,(0,1,0))); u=np.cross(r,f); return [*eye,*r,*u,*f,fov,ortho,tmax]
def project(b,P):
    c=b['cam'].astype(float); d=np.asarray(P)-c[:3]; x,y,z=d@c[3:6],d@c[6:9],d@c[9:12]; sc=c[12]*(1 if c[13]>0 else z)
    return np.stack([(x/sc)*b['H']/2+b['W']/2,-(y/sc)*b['H']/2+b['H']/2,z],-1)
def smooth_noise(H,W,s,seed):
    r=np.random.default_rng(seed).random((max(2,H//s+2),max(2,W//s+2))).astype('f4'); return cv2.resize(r,(W,H),interpolation=cv2.INTER_CUBIC)
def toon(s,b,ink='#1a0f1f',wo=7,wi=3.2,th=.12,seed=1,spec=.93,deep=True,lineboost=1.,ink_in=None):
    """returns straight rgba float image; flat cel tones + brush-like ink"""
    H,W=b['H'],b['W']; img=np.zeros((H,W,3),'f4'); M=b['m']; hit=b['g']>=0; N=b['n']; L=b['L']
    ndl=N@L; vw=-b['cam'][9:12]; hv=nz(L+vw); nh=N@hv.astype('f4'); hf=hit.astype('f4'); sg=H/300.
    bw=cv2.GaussianBlur(hf,(0,0),sg)+1e-4; ms=lambda x:cv2.GaussianBlur(x*hf,(0,0),sg)/bw
    nh=ms(nh); lit=(ms(((ndl>th)&(b['sh']==0)).astype('f4'))>.5)&hit
    for i,m in enumerate(s.mats):
        q=M==i
        if not q.any(): continue
        l=lit[q]; 
        def shade_(c0,c1,ch):
            col=np.where(l[:,None],c0,c1).astype('f4')
            if m['spec']: col[(nh[q]>m['spec'])&l]=ch
            return col
        col=shade_(m['b'],m['s'],m['h']) if not m['flat'] else np.repeat(m['b'][None],l.size,0).astype('f4')
        if m['pat'] is not None: col=m['pat'](b['pos'][q].astype(float),N[q],col,l)
        img[q]=col
    ik=hexc(ink); G=b['g'].astype(int)
    nx=smooth_noise(H,W,max(8,W//40),seed)
    # inner ink
    e=np.zeros((H,W),bool); nc=np.array([bool(m.get('nc')) for m in s.mats]+[False])[M]; line=np.array([bool(m['line']) for m in s.mats]+[False]); ml=line[M]
    dep=(b['pos']-b['cam'][:3])@b['cam'][9:12]
    for ax in (0,1):
        g2=np.roll(G,-1,ax);m2=np.roll(M,-1,ax);d2=np.roll(dep,-1,ax);n2=np.roll(N,-1,ax);h2=np.roll(hit,-1,ax);l2=np.roll(ml,-1,ax)
        both=hit&h2; na=np.abs(N@b['cam'][6:9 ] if ax==0 else N@b['cam'][3:6]); fz=np.maximum(-(N@b['cam'][9:12]),.04); pxw=2*b['cam'][12]*(1 if b['cam'][13]>0 else 8.)/H; thr=.045+3.5*pxw*na/fz
        e|=both&((G!=g2)|((M!=m2)&(ml|l2))|(np.abs(dep-d2)>thr)|(((N*n2).sum(-1)<.55)&~nc))
    e[[0,-1]]=0;e[:,[0,-1]]=0
    dt=cv2.distanceTransform((~e).astype('u1'),cv2.DIST_L2,5) if e.any() else np.full((H,W),99.,'f4')
    wv=wi*(.55+.75*nx)*(np.where(lit,.85,1.25)); a_in=np.clip(wv-dt+.5,0,1)*hit
    # surface lines
    for Q,w,tol in s.lines:
        p=project(b,Q); n=400; t=np.linspace(0,1,n); xs=np.interp(t,np.linspace(0,1,len(p)),p[:,0]);ys=np.interp(t,np.linspace(0,1,len(p)),p[:,1]);zs=np.interp(t,np.linspace(0,1,len(p)),p[:,2])
        r=wi*w*lineboost*(.15+.85*np.sin(np.pi*np.clip(t*.92+.04,0,1))**.7); lm=np.zeros((H,W),'u1')
        for x,y,z,rr in zip(xs,ys,zs,r):
            xi,yi=int(x),int(y)
            if 0<=xi<W and 0<=yi<H and hit[yi,xi] and abs(dep[yi,xi]-z)<tol: cv2.circle(lm,(int(x*16),int(y*16)),int(rr*16),255,-1,cv2.LINE_AA,4)
        a_in=np.maximum(a_in,lm/255.*hit)
    # silhouette
    hu=hit.astype('u1'); do=cv2.distanceTransform(1-hu,cv2.DIST_L2,5); bl=cv2.GaussianBlur(hu.astype('f4'),(0,0),wo*1.2)
    gx=cv2.Sobel(bl,cv2.CV_32F,1,0);gy=cv2.Sobel(bl,cv2.CV_32F,0,1);gm=np.sqrt(gx*gx+gy*gy)+1e-6
    dirf=(gx*L[0]-gy*L[1])/gm  # + where facing light -> gradient points inward
    w=wo*(.72+.42*np.clip(dirf,-1,1)+.35*(nx-.5)); a_out=np.clip(w-do+.5,0,1)*(1-hu)
    ikc=ik if ink_in is None else hexc(ink_in)
    b['ink']=np.where(hit,a_in,a_out)
    if any('lc' in m for m in s.mats):
        LC=np.array([hexc(m['lc']) if 'lc' in m else ik for m in s.mats]+[ik],'f4')
        _,lab=cv2.distanceTransformWithLabels(1-hu,cv2.DIST_L2,5,labelType=cv2.DIST_LABEL_PIXEL); mp=np.full(lab.max()+1,-1,int); mp[lab[hit]]=M[hit]
        LI=LC[np.where(hit,M,mp[lab])]; LN=np.array([hexc(m.get('li',m.get('lc',ink))) for m in s.mats]+[ik],'f4')[M]; LI=np.where(hit[...,None],LN,LI); img=img*(1-a_in[...,None])+LI*a_in[...,None]; img=np.where(hit[...,None],img,LI)
        b['line']=np.dstack([np.where(LI.sum(-1,keepdims=True)<200,0,LI),np.maximum(a_in,a_out)*255]).astype('f4'); return np.dstack([img,np.where(hit,1.,a_out)*255]).astype('f4')
    img=img*(1-a_in[...,None])+ikc*a_in[...,None]; A=np.where(hit,1.,a_out); img=np.where(hit[...,None],img,ik)
    return np.dstack([img,A*255]).astype('f4')
def down(x,f=2): return cv2.resize(x,(x.shape[1]//f,x.shape[0]//f),interpolation=cv2.INTER_AREA)
def downa(x,f=2):
    a=x[...,3:]/255; y=down(np.dstack([x[...,:3]*a,x[...,3]]),f); y[...,:3]/=np.maximum(y[...,3:]/255,1e-4); return y
def over(bg,fg,x=0,y=0,op=1.):
    h,w=fg.shape[:2];H,W=bg.shape[:2];x0,y0=max(0,x),max(0,y);x1,y1=min(W,x+w),min(H,y+h)
    if x1<=x0 or y1<=y0: return bg
    f=fg[y0-y:y1-y,x0-x:x1-x];a=f[...,3:]/255*op;bg[y0:y1,x0:x1,:3]=bg[y0:y1,x0:x1,:3]*(1-a)+f[...,:3]*a;return bg
def painterly(ref,sizes=(26,13,6),seed=1,jit=16,ang=None,base=None,dens=1.1,ln=5,thr=26):
    ref=np.ascontiguousarray(np.clip(ref[...,:3],0,255).astype('u1')); H,W=ref.shape[:2]
    cv=np.ascontiguousarray(cv2.GaussianBlur(ref,(0,0),30) if base is None else base.copy()); p=lambda a:a.ctypes.data_as(C.c_void_p)
    for i,r in enumerate(sizes):
        rb=np.ascontiguousarray(cv2.GaussianBlur(ref,(0,0),r*.35)); g=cv2.cvtColor(rb,cv2.COLOR_RGB2GRAY).astype('f4')
        gx=cv2.Sobel(g,5,1,0,ksize=5);gy=cv2.Sobel(g,5,0,1,ksize=5);s=r*1.2
        J=[cv2.GaussianBlur(v,(0,0),s) for v in (gx*gx,gy*gy,gx*gy)]; th=.5*np.arctan2(2*J[2],J[0]-J[1])+np.pi/2
        en=J[0]+J[1]; na=(smooth_noise(H,W,max(200,W//4),seed+i)-.5)*1.5+(.35 if ang is None else ang); wgt=np.clip(en/(np.percentile(en,70)+1e-3),0,1)
        th=np.where(wgt>.25,th,na)%np.pi; an=np.ascontiguousarray((th/np.pi*255).astype('u1'))
        lib.paint(p(rb),p(an),p(cv),W,H,C.c_float(r),C.c_float(dens*(1.6 if i==0 else 1.2)),C.c_float(ln),C.c_float(jit*(1 if i==0 else .7)),C.c_float(-1 if i==0 else thr),seed+i)
    return cv.astype('f4')
def load(p): return cv2.cvtColor(cv2.imread(p),cv2.COLOR_BGR2RGB).astype('f4')
def save(p,x): cv2.imwrite(p,cv2.cvtColor(np.clip(x[...,:3],0,255).astype('u1'),cv2.COLOR_RGB2BGR))
