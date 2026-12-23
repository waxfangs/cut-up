from cut import *
import subprocess
K=.5   # canvas is drawn at 2x and used at 1x
class Sp:
    def __init__(s,im,ox,oy): s.im=im; s.ox,s.oy=ox,oy   # rgba float, origin of its own coordinates inside the crop
def sprite(fn,ox=1024,oy=768):
    a=np.zeros((H,W,3),'f4'); b=np.full((H,W,3),255.,'f4'); fn(a); fn(b); al=1-np.clip((b-a).mean(-1)/255,0,1)
    al=cv2.resize(al,(1024,768),interpolation=cv2.INTER_AREA); a=down(a); ys,xs=np.where(al>.004); y0,y1,x0,x1=max(0,ys.min()-2),ys.max()+3,max(0,xs.min()-2),xs.max()+3
    return Sp(np.dstack([a[y0:y1,x0:x1],al[y0:y1,x0:x1]*255]).astype('f4'),ox*K-x0,oy*K-y0)   # premultiplied colour
def put(img,sp,x,y,rot=0,sc=1.,piv=(0,0),M2=None):
    """stick a scrap down: its pivot point lands on x,y"""
    t=math.radians(rot); A=np.array([[math.cos(t),-math.sin(t)],[math.sin(t),math.cos(t)]])*sc if M2 is None else np.asarray(M2,float); hh,ww=sp.im.shape[:2]; p0=np.array([sp.ox+piv[0],sp.oy+piv[1]]); T=np.array([x,y])-A@p0
    C=np.array([[0,0],[ww,0],[0,hh],[ww,hh]])@A.T+T; x0,y0=np.floor(C.min(0)).astype(int)-1; x1,y1=np.ceil(C.max(0)).astype(int)+1; x0,y0=max(0,x0),max(0,y0); x1,y1=min(img.shape[1],x1),min(img.shape[0],y1)
    if x1-x0<2 or y1-y0<2: return
    M=np.hstack([A,(T-[x0,y0])[:,None]]).astype('f4'); w_=cv2.warpAffine(sp.im,M,(int(x1-x0),int(y1-y0)),flags=cv2.INTER_LINEAR,borderValue=0); r=img[y0:y1,x0:x1]; r*=1-w_[...,3:]/255; r+=w_[...,:3]
Z=lambda:Fig(1024,768,.80)
def rig():
    f=Z(); R={}
    R['legL']=sprite(lambda i:(f.limb(i,[(-70,330),(-95,520),(-80,700)],[44,34,30],seed=3),f.paper(i,[(-60,676),(-52,722),(-190,730),(-196,704),(-120,684)],BLACK,5,PAPER)))
    R['legR']=sprite(lambda i:(f.limb(i,[(95,330),(85,500),(130,690)],[44,34,30],seed=4),f.paper(i,[(112,672),(112,716),(262,716),(258,686),(176,672)],BLACK,6,PAPER)))
    R['coat']=sprite(lambda i:f.bit(i,'cup',COAT,(8,90),1.95,8,tint=OCHRE,seed=3,kind=(6.5,60,'line'),gam=.8))
    R['sauc']=sprite(lambda i:f.bit(i,'cup',SAUC,(0,-185),1.75,2,vflip=-1,tint=RED,seed=4,gam=.7,hi=.8))
    R['armL']=sprite(lambda i:f.limb(i,[(-250,-150),(-390,30),(-330,230)],[46,36,28],seed=7)); R['armR']=sprite(lambda i:f.limb(i,[(250,-150),(420,-250),(440,-470)],[46,36,28],seed=8))
    R['spL']=sprite(lambda i:f.bit(i,'cup',SPOON,(-338,300),1.75,196,tint=ICE,seed=5,gam=.8,hi=.85)); R['spR']=sprite(lambda i:f.bit(i,'cup',SPOON,(452,-560),1.75,150,tint=ICE,seed=5,gam=.8,hi=.85))
    R['neck']=sprite(lambda i:f.limb(i,[(0,-290),(6,-420)],[70,60],seed=9)); y=-600; sc=2.35; r=math.radians(-7); Q=lambda P:[(a*math.cos(r)-b*math.sin(r),y+a*math.sin(r)+b*math.cos(r)) for a,b in P]
    def cup(i):
        f.bit(i,'cup',CUPBODY,(0,y),sc,-7,tint=PAPER,seed=6,gam=.62,edge=PAPER,ew=9); m=fill(f.T(rough_poly(Q(ell(-6,-25,188,118,20)),3))); g=i.copy(); comp(g,m,OCHRE); k=(i.sum(-1)>420)[...,None]; i[:]=np.where(k,g,i)
    R['cup']=sprite(cup); R['pup']=sprite(lambda i:(f.paper(i,Q(ell(4,-40,84,84,16)),BLACK,4),f.paper(i,Q(ell(34,-70,20,20,9)),PAPER,5,j=1)))
    R['lid']=sprite(lambda i:f.paper(i,Q([(-292,-70),(-262,-150),(-190,-205),(-60,-232),(80,-232),(200,-200),(270,-140),(292,-62),(180,-82),(20,-92),(-150,-86)]),RED,7,PAPER,7))
    R['shut']=sprite(lambda i:f.paper(i,Q([(-286,-40),(-262,-150),(-190,-205),(-60,-232),(80,-232),(200,-200),(270,-140),(286,-40),(236,60),(120,112),(0,124),(-130,108),(-236,58)]),RED,8,PAPER,7))
    R['mou']=sprite(lambda i:f.paper(i,Q([(-74,170),(-10,176),(78,160),(80,174),(-8,194),(-76,186)]),BLACK,8,PAPER,5,j=1)); return R
COAT=[(.70,.02),(.985,.04),(.99,.95),(.80,.93),(.74,.88),(.69,.93)]; SAUC=[(.125,.62)]+[(x,y) for x,y in ell(.463,.60,.338,.385,16,172,8)]
u=.4  # figure units -> film pixels
def fig(img,R,x,y,parts,jig=0,lean=0,head=0,px_=0,py=0,lid='lid',aL=0,aR=0,lL=0,lR=0,dy=0,s=1.,hdy=0):
    g=np.random.default_rng(jig); j=lambda a=.7:(g.random()-.5)*2*a
    t=math.radians(lean); W_=lambda px,py_:(x+s*(px*u*math.cos(t)-py_*u*math.sin(t)),y+dy+s*(px*u*math.sin(t)+py_*u*math.cos(t)))
    def P(n,piv,rot=0,off=(0,0),j_=1): a,b=W_(*piv); put(img,R[n],a+off[0]+j(.5),b+off[1]+j(.5),lean+rot+j(.6)*j_,s,(piv[0]*u,piv[1]*u))
    for n in parts:
        if n=='legL': P(n,(-70,330),lL)
        elif n=='legR': P(n,(95,330),lR)
        elif n in('armL','spL'): P(n,(-250,-150),aL,j_=0)
        elif n in('armR','spR'): P(n,(250,-150),aR,j_=0)
        elif n in('cup','lid','shut','mou','pup','neck'):
            if n=='lid' and lid!='lid': n='shut' if lid=='shut' else None
            if n is None: continue
            o=(px_*s,py*s) if n=='pup' else (0,0); P(n,(3,-420),head,(o[0],o[1]+hdy*s),0)
        else: P(n,(0,0))
ALL=['legL','legR','coat','sauc','armL','spL','armR','spR','neck','cup','pup','lid','mou']
_T={}
def txt(t,size,col,f=None,ang=0):
    k=(t,size,str(col),ang,str(f))
    if k not in _T: _T[k]=sprite(lambda i:ptext(i,t,200,900,(f or F_)(size),col,ang=ang),200,900)
    return _T[k]
def flat(fn): b=paperbg(); fn(b); return down(b)
EV=[]
def ev(fr,kind,p=0): EV.append((fr/12.,kind,p))
ease=lambda t:1-(1-t)**3
def back(t,o=1.9): t=t-1; return t*t*((o+1)*t+o)+1
def scene_finder(R,n=42):
    a,_=src('cup'); base=flat(lambda b:(block(b,[(-9,-9),(2060,-9),(2060,1545),(-9,1545)],BLACK),block(b,[(0,0),(372,0),(344,1536),(0,1536)],RED),block(b,[(330,1300),(2048,1262),(2048,1536),(320,1536)],PAPER,4),Fig(0,0).bit(b,'cup',[(.72,.0),(1,.0),(1,.95),(.74,.95)],(1900,1000),1.5,4,tint=OCHRE,kind=(6.5,60,'line'),seed=2,gam=.8),ptext(b,'CUT-UP',306,1486,F_(322),PAPER,'ls',ang=90),ptext(b,'NOTHING TO SEE.',430,1452,F_(120),BLACK),ptext(b,'No. 0047',1900,1392,H_(52),BLACK,'rs')))
    P=np.array([(420,84),(1964,62),(1984,1206),(436,1236)])*K; hi=cv2.resize(fill(rough_poly(P*2,3,3)),(1024,768),interpolation=cv2.INTER_AREA); wm=cv2.resize(dil(fill(rough_poly(P*2,3,3)),12),(1024,768),interpolation=cv2.INTER_AREA)
    for i in range(n):
        t=i/n; f=base.copy(); comp(f,wm,PAPER); w_=1-ease(min(1,t*1.35)); g=np.random.default_rng(i); z=(1.18+.22*w_)*770/1800; dx=170*w_*math.cos(3.1*t+1)+3*math.sin(i*.6); dy=90*w_*math.sin(4*t)+2.4*math.cos(i*.5)
        M=np.float32([[z,0,600-900*z+dx],[0,z,325-600*z+dy]]); v=cv2.warpAffine(a,M,(1024,768),flags=cv2.INTER_AREA,borderMode=cv2.BORDER_REPLICATE); 
        if w_>.35: v=cv2.blur(v,(int(1+16*w_),1))
        q=hi[...,None]/255.; f=f*(1-q)+v*q; on=(i//4)%2==0 or i>=36; put(f,txt('A  TAKE IT',52,RED if on else BLACK,H_),842,728); yield f
    ev(41,'click')
def scene_cuts(R,t0):
    f0=Fig(0,0); at=(295,305); ps=1.72; th=math.radians(-3); c0=np.array([300,200.]); A=np.array([[math.cos(th),-math.sin(th)],[math.sin(th),math.cos(th)]])*ps*K
    L=lambda P:(np.asarray(P)*[600,400]-c0)@A.T+at
    pr=sprite(lambda i:Fig(1024,768).bit(i,'cup',[(.02,.02),(.98,.03),(.985,.97),(.015,.98)],(0,0),ps,-3,tint=PAPER,seed=2,ew=14,gam=.62,off=(0,0)))
    col=load(SRC['cup']); 
    def cpr(i):
        m=fill(np.vstack([ (np.array([p])*[600,400]-c0)@(A.T*2)+[1024,768] for p in rough_poly([(.02,.02),(.98,.03),(.985,.97),(.015,.98)],2,0)])); comp(i,dil(m,14),PAPER); M=np.hstack([A*2,(np.array([1024,768])-A*2@c0)[:,None]]); v=cv2.warpAffine(col,M,(W,H),flags=cv2.INTER_CUBIC,borderMode=cv2.BORDER_REPLICATE); q=m[...,None]/255.; i[:]=i*(1-q)+v*q
    cs=sprite(cpr); base=flat(lambda b:block(b,[(-9,-9),(2060,-9),(2060,1545),(-9,1545)],OCHRE)); right=sprite(lambda i:block(i,[(1190,-20),(2060,-20),(2060,1560),(1130,1560)],PAPER,3),0,0)
    S1=[sprite(lambda i,sg=sg:scis(i,sg)) for sg in(1,-1)]
    # (name, outline on the photo, start, land, home position in figure units, its print scale, rotation, vflip)
    J=[('coat',COAT,72,102,(8,90),1.95,8,1),('sauc',SAUC,102,123,(0,-185),1.75,2,-1),('cup',CUPBODY,126,147,(0,-600),2.35,-7,1),('spR',SPOON,150,165,(452,-560),1.75,150,1),('spL',SPOON,0,171,(-338,300),1.75,196,1)]
    ho=np.array([820,425.]); holes=[]; end=208; T0=45
    for n,P,s,l,*_ in J: holes.append((l,cv2.resize(fill(rough_poly(L(P)*2,1,2)),(1024,768),interpolation=cv2.INTER_AREA)))
    for i in range(45,end):
        f=base.copy(); g=np.random.default_rng(i//1); x=-520+815*ease(min(1,(i-45)/6)); r0=0 if i>=51 else -9*(1-(i-45)/6)
        wp=np.clip((i-54)/11,0,1)
        if wp<1: put(f,cs,x,305,r0)
        if wp>0:
            k=pr.im.copy(); ww=k.shape[1]; cut=int(ww*wp); k[:,cut:]=0; put(f,Sp(k,pr.ox,pr.oy),x,305)
            if wp<1: X=int(x-pr.ox+cut); cv2.rectangle(f,(X-16,150),(X+16,470),tuple(hexc(BLACK)),-1); cv2.rectangle(f,(X-5,120),(X+5,500),tuple(hexc(BLACK)),-1)
        if i>=60: put(f,right,0 if i>=66 else 480*(1-ease((i-60)/6)),0)
        done=[]; act=None
        for q,(n,P,s,l,hm,sc,ro,vf) in enumerate(J):
            fl=l-(9 if q<4 else 5)       # lift-off
            if i>=fl and not (q==4): comp(f,holes[q][1],RED if n=='cup' else BLACK)
            if s and s<=i<fl:            # scissors walk the outline
                Q=L(P); Q=np.vstack([Q,Q[:1]]); d=np.r_[0,np.cumsum(np.hypot(*np.diff(Q,axis=0).T))]; e=(i-s+1)/(fl-s); D=d[-1]*e; tt=np.linspace(0,D,60); X=np.stack([np.interp(tt,d,Q[:,0]),np.interp(tt,d,Q[:,1])],1); dash(f,Q,RED,3,10,8,False); cv2.polylines(f,[(X*16).astype(int)],False,tuple(hexc(PAPER)),5,cv2.LINE_AA,4); cv2.polylines(f,[(X*16).astype(int)],False,tuple(hexc(BLACK)),2,cv2.LINE_AA,4)
                a,b=X[-1],np.array([np.interp(min(D+14,d[-1]),d,Q[:,0]),np.interp(min(D+14,d[-1]),d,Q[:,1])]); an=math.degrees(math.atan2(*(b-X[-4])[::-1]))+90; act=(a,an,(4,20)[i%2])
                if i%2==0: ev(i,'snip',q)
            if i>=l: done.append(n)
        pt=[]; late=dict(legL=106,legR=109,neck=147,armR=163,armL=170,pup=177,lid=182,mou=187)
        for n in ALL:
            if n in late:
                if i>=late[n]: pt.append(n)
            elif n in done: pt.append(n)
        lid='shut' if i in(192,193,198) else 'lid'; lk=0 if i<189 else -13 if i<196 else 12 if i<201 else 0; sq=max([0]+[1-(i-l)/3 for *_,l in [(0,q[3]) for q in J]+[(0,v) for v in late.values()] if 0<=i-l<3])
        fig(f,R,ho[0],ho[1],pt,i//2,px_=lk,lid=lid,dy=5*sq,head=(-6 if i>=189 and i<196 else 3 if i>=196 else 0),aR=(0 if i<196 else 8*math.sin(i*1.05)))
        for q,(n,P,s,l,hm,sc,ro,vf) in enumerate(J):   # scraps in the air
            fl=l-(9 if q<4 else 5)
            if fl<=i<l:
                e=(i-fl+1)/(l-fl+.0); e=min(1,e); e2=ease(e) if e<1 else 1; Pf=np.array([(a*600,b*400) for a,b in P]); c=(Pf.min(0)+Pf.max(0))/2; st=(c-c0)@A.T+at; hm2=ho+np.array(hm)*u; pos=st*(1-e2)+hm2*e2+[0,-120*math.sin(math.pi*e2)]
                # sprite is already in its final orientation; undo that at the start
                r1=math.radians(-3); r2=math.radians(ro); sr=ps*K/(sc*u); s_=sr*(1-e2)+1*e2; s_*=1+.18*math.sin(math.pi*e2); rr=(r1-vf*r2 if vf<0 else r1-r2)*(1-e2)
                fy=1 if vf>0 else -1+2*e2; fy=math.copysign(max(abs(fy),.08),fy); M=np.array([[math.cos(rr),-math.sin(rr)],[math.sin(rr),math.cos(rr)]])@np.diag([1,fy])*s_; put(f,R[n],*pos,M2=M,piv=(hm[0]*u,hm[1]*u))
        if act: a,an,op=act; [put(f,S1[z],a[0],a[1],an+(op if z==0 else -op),.72,(0,-165)) for z in(0,1)]
        c=sum(i>=q[3] for q in J); c=max(1,min(5,c+(1 if i>=72 and c<5 else 0)))
        if i>=69: put(f,txt('CUT',210,BLACK),35,735); put(f,txt(str(c),210,RED),200,735,0,1.12 if any(i==q[3]+(-0) for q in J) else 1); put(f,txt('OF 5',210,BLACK),276,735)
        yield f
    ev(51,'slap'); ev(54,'roll'); ev(66,'slap'); ev(69,'thud')
    for q,j in enumerate(J): ev(j[3]-(9 if q<4 else 5),'whoosh'); ev(j[3],'land',q)
    for k,v in late.items(): ev(v,'tick' if k!='pup' else 'pop')
    for v in(192,198): ev(v,'blink')
def scis(b,sg):
    f=Fig(1024,768,1.,0); f.paper(b,[(-16*sg,30),(20*sg,20),(10*sg,-330),(-4*sg,-350)],BLACK,3,PAPER,6); f.limb(b,[(4*sg,20),(-30*sg,110)],[34,28],seed=4,edge=PAPER); m=fill(f.T(ell(-58*sg,196,70,92,18))); i=fill(f.T(ell(-58*sg,196,40,60,14))); comp(b,cv2.subtract(dil(m,6),cv2.erode(i,np.ones((9,9)))),PAPER); comp(b,cv2.subtract(m,i),BLACK); cv2.circle(b,(1024,768),13,tuple(hexc(PAPER)),-1,cv2.LINE_AA)
def scene_poster(R,t0=208,end=300):
    base=flat(lambda b:None); red=sprite(lambda i:block(i,[(1010,-20),(2068,-20),(2068,1556),(1110,1556)],RED),0,0); circ=sprite(lambda i:comp(i,wear(fill(rough_poly(ell(1024,768,430,430,30),2,3))),ICE)); x=595
    slam=[(216,'THE',150,BLACK,95),(222,'UNDER',330,PAPER,260),(228,'STUDY',330,PAPER,425)]; nums=[('NERVE',2),('VOLUME',4),('MANNERS',9),('WEIGHT',0)]
    stamp=sprite(lambda i:(comp(i,fill([(548,588),(1502,596),(1494,992),(556,984)]),PAPER),comp(i,wear(fill([(562,602),(1488,610),(1480,978),(570,970)])),BLACK),ptext(i,'KEPT',1024,935,F_(350),PAPER,'ms')))
    for i in range(t0,end):
        f=base.copy(); 
        if i>=210: put(f,circ,280,280,0,back(min(1,(i-209)/5)))
        dx=530*(1-ease(min(1,(i-t0+1)/6))); beat=(i%6)<3; wv=10*math.sin(i*.9) if 232<=i<262 else 0; bl='shut' if i in(236,237,258,284) else 'lid'
        fig(f,R,290+dx,434,ALL,i//2,aR=wv,aL=-wv*.6,head=(4 if beat else -3) if i>=232 else 0,px_=10 if i>=228 and i<270 else 0,lid=bl,dy=(-3 if beat and i>=232 else 0))
        put(f,red,560*(1-ease(min(1,(i-t0+1)/7))),0)
        for a,t,s,c,y in slam:
            if i>=a: put(f,txt(t,s,c),x,y,0,1+.28*max(0,1-(i-a)/2.))
        if i>=234: put(f,txt('Waiting to be asked.',64,BLACK,H_),x,465)
        for q,(t,v) in enumerate(nums):
            a=240+q*6
            if i>=a-6: vv=v if i>=a else np.random.default_rng(i*7+q).integers(0,10); put(f,txt(str(vv),210,BLACK),x+q*104,600,0,1+.15*(i==a))
            if i>=a: put(f,txt(t,42,PAPER,H_),x+q*104,631)
        if i>=264: cv2.rectangle(f,(x,655),(985,659),tuple(hexc(BLACK)),-1); put(f,txt('A  KEEP',84,PAPER if i<276 or i%4<2 else OCHRE),x,712); put(f,txt('B  LET GO',84,BLACK),780,712)
        if i>=282: s=1+.7*max(0,1-(i-282)/2.); put(f,stamp,285,560,-12,s*.72)
        yield f
    ev(214,'slap'); [ev(a,'thud',q) for q,(a,*_) in enumerate(slam)]; [ev(240+q*6,'num',q) for q in range(4)]; ev(276,'click'); ev(282,'stamp'); ev(236,'blink'); ev(258,'blink')
def scene_grid(R,t0=300,end=360):
    C=[(RED,'THE UNDERSTUDY',PAPER),(ICE,'SUNDAY DRIVER',BLACK),(PAPER,'THE DOWAGER',BLACK),(PAPER,'THE LANDLORD',BLACK),(OCHRE,'THREE NEIGHBORS',BLACK),(BLACK,'ABSENT FRIEND',PAPER)]
    fn=[None,lambda i:moto(i,1024,788,.82),lambda i:flower(i,1024,788,.8),lambda i:temple(i,1024,758,.72),lambda i:cat(i,1024,768,.76),lambda i:moon(i,1024,768,.76)]; sp=[None]+[sprite(q) for q in fn[1:]]
    bl=[sprite(lambda i,q=q,c=c:block(i,[(1024-346,768-388),(1024+346,768-388),(1024+346,768+388),(1024-346,768+388)],c,q)) for q,(c,_,_) in enumerate(C)]; base=flat(lambda b:block(b,[(-9,-9),(2060,-9),(2060,1545),(-9,1545)],BLACK)); od=[0,4,2,3,1,5]
    for i in range(t0,end):
        f=base.copy()
        for q in range(6):
            a=t0+od.index(q)*6
            if i<a: continue
            cx,cy=171+(q%3)*341.3,192+(q//3)*384; s=back(min(1,(i-a+1)/3)); put(f,bl[q],cx,cy,(1-min(1,(i-a+1)/3))*8,s)
            if i>=a+1:
                w_=(1 if ((i//3)+q)%2 else -1)
                if q==0: fig(f,R,cx,cy-11,ALL,i//3,s=.5,head=3*w_,aR=6*w_,dy=-2*(w_>0),lid='shut' if i%31==0 else 'lid')
                else: put(f,sp[q],cx,cy-27-(2 if w_>0 else 0),2.2*w_,1.)
                put(f,txt(C[q][1],66,C[q][2]),cx-156,cy+177)
        yield f
    [ev(t0+q*6,'land',q+1) for q in range(6)]; [ev(t0+36+q*3,'tick' if q%2 else 'snip') for q in range(8)]
def scene_norns(R,t0=360,end=402):
    import re; s=open('../haunt/norns.py').read(); G={}; exec('import numpy as np,cv2\n'+s[s.index('F3='):s.index('def stamp')]+s[s.index('def show'):s.index('def n1')].replace("cv2.imwrite(p,cv2.cvtColor(np.clip(big,0,255).astype('u1'),cv2.COLOR_RGB2BGR))","return np.clip(big,0,255).astype('f4')"),G)
    st=np.zeros((768,1024,3),'f4'); b2=np.zeros((H,W,3),'f4'); block(b2,[(0,0),(1120,0),(1040,1024),(0,1024)],'#8c8c8c'); comp(b2,fill(rough_poly(ell(540,400,360,360,24),1,2)),'#c8c8c8'); st=down(b2)
    for i in range(t0,end):
        b=st.copy(); w_=min(1,(i-t0)/22); X=-120+390*w_; sw=26*math.sin((i-t0)*1.05) if w_<1 else 0; b[:, :]=b; tmp=b.copy(); fig(tmp,R,X,296,ALL,0,s=.655,lL=sw,lR=-sw,aL=-sw*.5,aR=sw*.4 if w_<1 else 9*math.sin(i*.8),lean=2 if w_<1 else 0,dy=-4*abs(math.cos((i-t0)*1.05)) if w_<1 else 0,px_=4,lid='shut' if i==394 else 'lid')
        tmp[:512,560:]=0; g=cv2.cvtColor(np.clip(tmp[:512],0,255).astype('u1'),cv2.COLOR_RGB2GRAY); g=cv2.resize(g,(128,64),interpolation=cv2.INTER_AREA).astype('f4'); a=np.clip(np.round((g-22)/215*15),0,15).astype(int); a[:,70:]=0
        for j,(t,k,v) in enumerate((('THE',370,7),('UNDER-',376,15),('STUDY',382,15))):
            if i>=k: c=np.zeros((64,128),int); G['px'](c,t,0,0,1); c=np.kron(c[:5,:30],np.ones((2,2),int)); y=6+j*13; a[y:y+10,74:128]=c[:,:54]*v
        for z in range(26):    # his little song
            v=int(6*abs(math.sin(z*.55+i*.7)*math.sin(i*.31+z*.2))); a[60-v:61,74+z*2]=9 if v>3 else 5
        f=np.full((768,1024,3),8,'f4'); f[128:640]=G['show'](a,None); yield f
    [ev(t0+q*3,'step',q) for q in range(8)]; [ev(k,'num',q) for q,k in enumerate((370,376,382))]
def scene_end(R,t0=402,end=432):
    base=flat(lambda b:(block(b,[(-9,-9),(2060,-9),(2060,1545),(-9,1545)],RED),block(b,[(1500,-10),(2060,-10),(2060,1545),(1330,1545)],BLACK)))
    for i in range(t0,end):
        f=base.copy(); s=1+.35*max(0,1-(i-t0)/2.); put(f,txt('CUT-UP',520,PAPER),50,470,0,s)
        if i>=t0+6: put(f,txt('Everybody was a photograph once.',64,PAPER,H_),58,545)
        fig(f,R,862,440 if i>=t0+9 else 440+500*(1-ease((i-t0)/9)),ALL,i//2,s=.72,lid='shut' if i in(t0+18,t0+19) else 'lid',px_=-9,aR=10*math.sin(i*.8)); yield f
    ev(t0,'stamp'); ev(t0+9,'slap'); ev(t0+18,'blink')
def run(only=None,out='../out/cutup_silent.mp4'):
    R=rig(); seq=[scene_finder(R),(np.full((768,1024,3),v,'f4') for v in (8,8,245)),scene_cuts(R,45),scene_poster(R),scene_grid(R),scene_norns(R),scene_end(R)]; n=0
    p=None if only else subprocess.Popen(['ffmpeg','-y','-loglevel','error','-f','rawvideo','-pix_fmt','rgb24','-s','1024x768','-r','12','-i','-','-r','24','-c:v','libx264','-crf','17','-preset','medium','-pix_fmt','yuv420p','-movflags','+faststart',out],stdin=subprocess.PIPE)
    for s in seq:
        for f in s:
            f8=np.clip(f,0,255).astype('u1')
            if only: 
                if n in only: only[n]=f8
            else: p.stdin.write(f8.tobytes())
            n+=1
    if p: p.stdin.close(); p.wait()
    import json; json.dump(dict(ev=EV,n=n),open('ev.json','w')); return n
if __name__=='__main__':
    if sys.argv[1:]==['test']:
        o={k:None for k in(6,40,58,80,95,115,121,135,145,158,180,200,212,226,244,290,312,350,368,392,404,425)}; print(run(o)); v=[cv2.resize(o[k],(512,384),interpolation=cv2.INTER_AREA) for k in o]; v+=[v[0]*0]*(-len(v)%5); save('/tmp/f.png',np.vstack([np.hstack(v[i:i+5]) for i in range(0,len(v),5)]))
    else: print(run())
