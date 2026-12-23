from lett import *
import skimage,sklearn,sys
from PIL import Image,ImageDraw,ImageFont
W,H=2048,1536
_d=os.path.dirname(skimage.__file__)+'/data/';_k=os.path.dirname(sklearn.__file__)+'/datasets/images/'
SRC=dict(cup=_d+'coffee.png',moto=_d+'motorcycle_left.png',cat=_d+'chelsea.png',flower=_k+'flower.jpg',temple=_k+'china.jpg',moon=_d+'moon.png')
PAPER='#ece8de';BLACK='#1c1a20';RED='#e2452a';OCHRE='#e9a62f';ICE='#a9c4c6';BLUE='#2f4f8f'
_c={}
def src(n):
    if n not in _c:
        a=load(SRC[n]); a=cv2.resize(a,None,fx=3,fy=3,interpolation=cv2.INTER_CUBIC); g=cv2.cvtColor(np.clip(a,0,255).astype('u1'),cv2.COLOR_RGB2GRAY); g=cv2.createCLAHE(3.0,(4,4)).apply(g); _c[n]=(a,g)
    return _c[n]
FD='/usr/share/fonts/truetype/google-fonts/ofl/'
def F_(s,n='anton/Anton-Regular.ttf'): return ImageFont.truetype(FD+n,int(s))
HC='/usr/share/texmf/fonts/opentype/public/tex-gyre/texgyreheroscn-bold.otf'
def H_(s): return ImageFont.truetype(HC,int(s))
def ptext(img,t,x,y,ft,col,anchor='ls',rough=True,ang=0):
    m=Image.new('L',(img.shape[1],img.shape[0]),0); ImageDraw.Draw(m).text((x,y),t,font=ft,fill=255,anchor=anchor); m=np.asarray(m).copy()
    if ang: m=cv2.warpAffine(m,cv2.getRotationMatrix2D((x,y),ang,1),(m.shape[1],m.shape[0]))
    if rough: m=wear(m)
    comp(img,m,col); return m
WR=None
def wear(m,amt=1.):
    """dry ink: pinholes and soft edge, like a cheap press"""
    global WR
    if WR is None or WR.shape!=m.shape:
        hh,ww=m.shape; r=np.random.default_rng(5); a=cv2.GaussianBlur(r.random((hh,ww)).astype('f4'),(0,0),1.5); b=smooth_noise(hh,ww,160,3); a=(a-a.mean())/a.std(); WR=(a+1.2*(b-.5)>2.9)
    return np.where(WR,(m*.25).astype(m.dtype),m)
def screen_(H,W,cell=9,ang=30,kind='dot'):
    Y,X=np.mgrid[0:H,0:W].astype('f4'); a=math.radians(ang); u=(X*math.cos(a)+Y*math.sin(a))*math.pi/cell; v=(-X*math.sin(a)+Y*math.cos(a))*math.pi/cell
    return (np.sin(u)*np.sin(v)*.5+.5) if kind=='dot' else (np.sin(v*1.15)*.5+.5)
SC={}
def scr(k):
    if k not in SC: SC[k]=screen_(H,W,*k)
    return SC[k]
def rough_poly(P,seed=1,j=2.2):
    """scissors: long straight-ish snips, not perfect curves"""
    r=np.random.default_rng(seed); return np.asarray(P,float)+r.normal(0,j,(len(P),2))
def ell(cx,cy,rx,ry,n=22,a0=0,a1=360): return [(cx+rx*math.cos(t),cy+ry*math.sin(t)) for t in np.radians(np.linspace(a0,a1,n,endpoint=(a1-a0)!=360))]
def fill(P,sh=(H,W)):
    m=np.zeros(sh,'u1'); cv2.fillPoly(m,[(np.asarray(P)*16).round().astype(int)],255,cv2.LINE_AA,4); return m
class Fig:
    """a figure = a pile of flat paper; T moves the whole pile"""
    def __init__(s,x,y,sc=1.,rot=0): s.x,s.y,s.sc,s.r=x,y,sc,math.radians(rot)
    def T(s,P): P=np.asarray(P,float)*s.sc; c,q=math.cos(s.r),math.sin(s.r); return P@np.array([[c,q],[-q,c]])+[s.x,s.y]
    def paper(s,img,P,col,seed=1,edge=None,ew=6,j=2.2,tex=True):
        Q=s.T(rough_poly(P,seed,j)); m=fill(Q)
        if edge: comp(img,dil(m,ew*s.sc),edge)
        comp(img,wear(m) if tex else m,col); return m
    def limb(s,img,pts,ws,col=BLACK,seed=1,edge=PAPER,ew=5):
        P=np.asarray(pts,float); d=np.gradient(P,axis=0); d/=np.linalg.norm(d,axis=1)[:,None]; n=np.stack([-d[:,1],d[:,0]],1); w=np.asarray(ws,float)[:,None]/2
        return s.paper(img,np.vstack([P+n*w,(P-n*w)[::-1]]),col,seed,edge,ew,1.2)
    def bit(s,img,name,poly,at,sc,rot=0,flip=1,tint=PAPER,ink=BLACK,kind=(6.5,30,'dot'),seed=1,edge=PAPER,ew=7,gam=1.,off=(6,5),vflip=1,lo=0.,hi=1.):
        """snip `poly` (fractions of the photo) out, print it, stick it down"""
        a,g=src(name); hh,ww=g.shape; P=np.array([(x*ww,y*hh) for x,y in poly]); c=(P.min(0)+P.max(0))/2; P=rough_poly(P,seed,2.); k=sc/3*s.sc; t=math.radians(rot)+s.r; ct,st=math.cos(t),math.sin(t)
        o=s.T([at])[0]; A=np.array([[k*flip*ct,-k*vflip*st],[k*flip*st,k*vflip*ct]]); b=o-A@c; M=np.hstack([A,b[:,None]]); Q=P@A.T+b; m=fill(Q)
        v=cv2.warpAffine(g,M,(W,H),flags=cv2.INTER_CUBIC,borderMode=cv2.BORDER_REPLICATE).astype('f4')/255; v=np.clip((v-lo)/(hi-lo),0,1)**gam
        dots=(np.clip((scr(kind)-(v*1.12-.04))*5+.5,0,1)*255).astype('u1')
        if edge: comp(img,dil(m,ew*s.sc),edge)
        comp(img,m,edge or PAPER); comp(img,cv2.min(shift(m,*off),dil(m,2)),tint); comp(img,wear(cv2.min(dots,m)),ink); return m,M
def paperbg(col=PAPER,seed=2):
    b=np.zeros((H,W,3),'f4')+hexc(col); b+=(smooth_noise(H,W,5,seed)-.5)[...,None]*7+(smooth_noise(H,W,260,seed+1)-.5)[...,None]*8; return b
def block(img,P,col,seed=1): m=fill(rough_poly(P,seed,3)); comp(img,wear(m),col); return m
CUP=ell(.484,.28,.2,.238)+[]
CUPBODY=[(.288,.24),(.30,.13),(.35,.065),(.43,.04),(.52,.04),(.60,.065),(.66,.13),(.685,.23),(.675,.34),(.655,.43),(.62,.53),(.55,.585),(.47,.60),(.39,.58),(.335,.52),(.305,.40)]
SPOON=[(.665,.17),(.70,.165),(.712,.20),(.672,.44),(.652,.60),(.678,.66),(.682,.73),(.66,.79),(.62,.822),(.575,.81),(.545,.76),(.54,.69),(.565,.62),(.615,.585),(.64,.44),(.655,.30)]
def understudy(img,f,upto=99,eye=True):
    st=[lambda:(f.limb(img,[(-70,330),(-95,520),(-80,700)],[44,34,30],seed=3),f.limb(img,[(95,330),(85,500),(130,690)],[44,34,30],seed=4),f.paper(img,[(-60,676),(-52,722),(-190,730),(-196,704),(-120,684)],BLACK,5,PAPER),f.paper(img,[(112,672),(112,716),(262,716),(258,686),(176,672)],BLACK,6,PAPER)),
     lambda:f.bit(img,'cup',[(.70,.02),(.985,.04),(.99,.95),(.80,.93),(.74,.88),(.69,.93)],(8,90),1.95,8,tint=OCHRE,seed=3,kind=(6.5,60,'line'),gam=.8),
     lambda:f.bit(img,'cup',[(.125,.62)]+[(x,y) for x,y in ell(.463,.60,.338,.385,16,172,8)],(0,-185),1.75,2,vflip=-1,tint=RED,seed=4,gam=.7,hi=.8),
     lambda:(f.limb(img,[(-250,-150),(-390,30),(-330,230)],[46,36,28],seed=7),f.bit(img,'cup',SPOON,(-338,300),1.75,196,tint=ICE,seed=5,gam=.8,hi=.85)),
     lambda:(f.limb(img,[(250,-150),(420,-250),(440,-470)],[46,36,28],seed=8),f.bit(img,'cup',SPOON,(452,-560),1.75,150,tint=ICE,seed=5,gam=.8,hi=.85)),
     lambda:f.limb(img,[(0,-290),(6,-420)],[70,60],seed=9),
     lambda:head(img,f,0,-600,2.35,-7)]
    for i,g in enumerate(st):
        if i<upto: g()
def head(img,f,x,y,sc,rot):
    f.bit(img,'cup',CUPBODY,(x,y),sc,rot,tint=PAPER,seed=6,gam=.62,edge=PAPER,ew=9)
    r=math.radians(rot); R=lambda P:[(x+a*math.cos(r)-b*math.sin(r),y+a*math.sin(r)+b*math.cos(r)) for a,b in P]
    # the coffee is the iris: flat colour, a cut pupil, one lazy lid
    m=fill(f.T(rough_poly(R(ell(-6,-25,188,118,20)),3))); g=img.copy(); comp(g,m,OCHRE); k=(img.sum(-1)>420)[...,None]; img[:]=np.where(k,g,img)
    f.paper(img,R(ell(4,-40,84,84,16)),BLACK,4); f.paper(img,R(ell(34,-70,20,20,9)),PAPER,5,j=1)
    f.paper(img,R([(-292,-70),(-262,-150),(-190,-205),(-60,-232),(80,-232),(200,-200),(270,-140),(292,-62),(180,-82),(20,-92),(-150,-86)]),RED,7,PAPER,7)
    f.paper(img,R([(-74,170),(-10,176),(78,160),(80,174),(-8,194),(-76,186)]),BLACK,8,PAPER,5,j=1)
def save2(p,b): save(p,down(b))

def crops(b,x0,y0,x1,y1,c=BLACK,L=46,g=16):
    for x,y,dx,dy in((x0,y0,-1,-1),(x1,y0,1,-1),(x0,y1,-1,1),(x1,y1,1,1)):
        for P in([(x+dx*g,y),(x+dx*(g+L),y)],[(x,y+dy*g),(x,y+dy*(g+L))]): cv2.line(b,tuple(map(int,P[0])),tuple(map(int,P[1])),tuple(hexc(c)),4,cv2.LINE_AA)
def dash(b,P,col,w=5,on=20,off=15,closed=True):
    P=np.asarray(P,float); P=np.vstack([P,P[:1]]) if closed else P; d=np.r_[0,np.cumsum(np.hypot(*np.diff(P,axis=0).T))]; t=0
    while t<d[-1]: q=np.linspace(t,min(t+on,d[-1]),6); X=np.stack([np.interp(q,d,P[:,0]),np.interp(q,d,P[:,1])],1); cv2.polylines(b,[(X*16).astype(int)],False,tuple(hexc(col)),w,cv2.LINE_AA,4); t+=on+off
def s1():
    b=paperbg(BLACK); block(b,[(0,0),(372,0),(344,1536),(0,1536)],RED); block(b,[(330,1300),(2048,1262),(2048,1536),(320,1536)],PAPER,4)
    f=Fig(0,0); f.bit(b,'cup',[(.72,.0),(1,.0),(1,.95),(.74,.95)],(1900,1000),1.5,4,tint=OCHRE,kind=(6.5,60,'line'),seed=2,gam=.8)
    a,g=src('cup'); P=rough_poly([(420,84),(1964,62),(1984,1206),(436,1236)],3,3); m=fill(P); comp(b,dil(m,12),PAPER); x0,y0=410,50; k=1590/ (533*3); M=np.float32([[k,0,x0-40*3*k],[0,k,y0]]); v=cv2.warpAffine(a,M,(W,H),flags=cv2.INTER_CUBIC,borderMode=cv2.BORDER_REPLICATE); q=m[...,None]/255.; b=b*(1-q)+v*q
    ptext(b,'HAUNT',306,1486,F_(322),PAPER,'ls',ang=90)
    ptext(b,'NOTHING TO SEE.',430,1452,F_(120),BLACK); ptext(b,'No. 0047',1900,1392,H_(52),BLACK,'rs'); ptext(b,'A  TAKE IT',1900,1456,H_(52),RED,'rs'); save2('../out/4a.png',b); return b
def scissors(b,x,y,rot,sc=1.,op=17):
    for sg in(1,-1):
        f=Fig(x,y,sc,rot+sg*op); f.paper(b,[(-16*sg,30),(20*sg,20),(10*sg,-330),(-4*sg,-350)],BLACK,3,PAPER,6)
        f.limb(b,[(4*sg,20),(-30*sg,110)],[34,28],seed=4,edge=PAPER); o=f.T(ell(-58*sg,196,70,92,18)); m=fill(o); i=fill(f.T(ell(-58*sg,196,40,60,14))); r=cv2.subtract(m,i); comp(b,cv2.subtract(dil(m,6),cv2.erode(i,np.ones((9,9)))),PAPER); comp(b,r,BLACK)
    cv2.circle(b,(int(x),int(y)),int(13*sc),tuple(hexc(PAPER)),-1,cv2.LINE_AA)
def s2():
    b=paperbg(OCHRE); block(b,[(1190,0),(2048,0),(2048,1536),(1130,1536)],PAPER,3)
    f=Fig(0,0); at=(590,610); sc=1.72; f.bit(b,'cup',[(.02,.02),(.98,.03),(.985,.97),(.015,.98)],at,sc,-3,tint=PAPER,seed=2,ew=14,gam=.62,off=(0,0))
    t=math.radians(-3); c0=np.array([.5*600,.5*400]); 
    def L(P): Q=(np.asarray(P)*[600,400]-c0)*sc; return Q@np.array([[math.cos(t),math.sin(t)],[-math.sin(t),math.cos(t)]])+at
    for i,P in enumerate((CUPBODY,[(.72,.03),(.975,.04),(.975,.95),(.80,.93),(.74,.88),(.70,.93)],[(.125,.62)]+ell(.463,.60,.338,.385,16,172,8))): m=fill(rough_poly(L(P),i,2)); comp(b,m,BLACK if i!=0 else RED)
    dash(b,L(SPOON),RED,7); scissors(b,*L([(.60,.86)])[0]+np.array([10,130]),-38,.86)
    g=Fig(1640,850,.80); understudy(b,g,3)
    for P in([(1010,330),(1150,250),(1300,250),(1410,300)],[(1100,840),(1260,930),(1440,900),(1500,880)]): dash(b,spline([(*p,0) for p in P],40)[:,:2],BLACK,6,closed=False)
    head(b,Fig(1600,330,.80),0,0,2.1,-24)
    ptext(b,'CUT',70,1470,F_(210),BLACK); ptext(b,'5',400,1470,F_(210),RED); ptext(b,'OF 9',520,1470,F_(210),BLACK); save2('../out/4b.png',b); return b
def s3():
    b=paperbg(); block(b,[(1010,0),(2048,0),(2048,1536),(1110,1536)],RED); m=fill(rough_poly(ell(560,560,430,430,30),2,3)); comp(b,wear(m),ICE); understudy(b,Fig(580,868,.80))
    x=1190; 
    for i,(t,s_) in enumerate((('THE',150),('UNDER',330),('STUDY',330))): ptext(b,t,x,[190,520,850][i],F_(s_),PAPER if i else BLACK)
    ptext(b,'Waiting to be asked.',x,930,H_(64),BLACK)
    for i,(t,v) in enumerate((('NERVE','2'),('VOLUME','4'),('MANNERS','9'),('WEIGHT','0'))): X=x+i*208; ptext(b,v,X,1200,F_(210),BLACK); ptext(b,t,X,1262,H_(42),PAPER)
    cv2.rectangle(b,(x,1310),(1970,1318),tuple(hexc(BLACK)),-1)
    ptext(b,'A  KEEP',x,1424,F_(84),PAPER); ptext(b,'B  LET GO',1560,1424,F_(84),BLACK); save2('../out/4c.png',b); return b
def eye(f,b,x,y,r,c=PAPER,pr=.45,dx=0,dy=0,lid=None,seed=1):
    f.paper(b,ell(x,y,r,r,16),c,seed,None); f.paper(b,ell(x+dx*r,y+dy*r,r*pr,r*pr,12),BLACK,seed+1,None,j=1)
    if lid: f.paper(b,[(x-r*1.15,y-r*1.1),(x+r*1.15,y-r*1.1),(x+r*1.15,y-r*.12),(x-r*1.15,y+r*.05)],lid,seed+2,None)
def moto(b,x,y,s=1.):
    f=Fig(x,y,s); f.limb(b,[(-60,180),(-90,330)],[34,26]); f.limb(b,[(60,180),(110,330)],[34,26]); f.paper(b,[(-150,-180),(130,-200),(190,230),(-190,220)],BLACK,3,PAPER)
    f.bit(b,'moto',[(.03,.24),(.36,.24),(.36,.40),(.05,.42)],(4,196),.98,2,tint=OCHRE,seed=4,gam=.7)
    for sx,p,r in((-1,(.268,.635,.112,.172),-4),(1,(.812,.722,.112,.180),8)): f.bit(b,'moto',ell(*p,20),(sx*128,-130),1.65,r,tint=PAPER,seed=5,gam=.75); f.paper(b,ell(sx*128+14,-118,32,32,12),RED,6,PAPER,5)
    f.bit(b,'moto',[(.19,.33),(.23,.31),(.33,.385),(.40,.38),(.47,.375),(.495,.40),(.40,.455),(.345,.47),(.27,.41),(.20,.40)],(0,30),1.7,4,tint=RED,seed=7); f.paper(b,[(-200,-330),(-60,-355),(-50,-318),(-196,-296)],BLACK,3); f.paper(b,[(60,-340),(210,-310),(200,-276),(56,-306)],BLACK,4)
def flower(b,x,y,s=1.):
    f=Fig(x,y,s); f.limb(b,[(0,-40),(26,120),(-10,360)],[30,34,40]); f.bit(b,'flower',[(.02,.14),(.24,.10),(.22,.42),(.10,.52),(.03,.44)],(-110,170),1.0,38,tint=BLUE,seed=3,gam=.8,hi=.7); f.bit(b,'flower',[(.72,.30),(.96,.24),(.98,.60),(.80,.66)],(120,210),.95,-28,tint=BLUE,seed=4,gam=.8,hi=.7)
    f.bit(b,'flower',ell(.482,.522,.222,.325,26),(0,-150),1.5,0,tint=RED,seed=5,gam=.75); f.paper(b,ell(0,-140,112,128,18),PAPER,6,BLACK,5)
    eye(f,b,-44,-160,27,OCHRE,.5,.1,.1,lid=BLACK,seed=3); f.paper(b,ell(50,-150,46,46,16),BLACK,4); f.paper(b,ell(50,-150,34,34,14),ICE,5); f.paper(b,ell(54,-146,13,13,10),BLACK,6); f.limb(b,[(92,-130),(120,-40),(96,40)],[5,5,5],edge=None)
    f.paper(b,[(-10,-140),(4,-140),(22,-84),(-22,-86)],RED,8,j=1); f.paper(b,[(-34,-54),(34,-62),(34,-53),(-34,-44)],BLACK,9,j=1)
def temple(b,x,y,s=1.):
    f=Fig(x,y,s)
    for sx in(-1,1): f.limb(b,[(sx*70,200),(sx*(110 if sx>0 else 60),300),(sx*150 if sx>0 else -110,400)],[30,24,22]); fx=(150 if sx>0 else -110); f.paper(b,[(fx-14,384),(fx-10,414),(fx+80,414),(fx+76,394)],BLACK,3)
    f.bit(b,'temple',[(.305,.075),(.335,.075),(.345,.15),(.42,.22),(.50,.26),(.485,.30),(.46,.33),(.515,.40),(.505,.44),(.49,.55),(.55,.59),(.535,.64),(.53,.76),(.50,.80),(.14,.80),(.13,.65),(.10,.63),(.155,.57),(.15,.44),(.13,.42),(.17,.36),(.175,.31),(.15,.29),(.16,.255),(.26,.19),(.30,.14)],(0,-90),2.0,-3,tint=OCHRE,seed=4,gam=.7)
    f.paper(b,[(-150,-80),(150,-96),(150,-10),(-146,4)],BLACK,5,PAPER,5); eye(f,b,-68,-40,36,PAPER,.5,.35,.1,seed=3); eye(f,b,72,-48,36,PAPER,.5,.35,.1,seed=6)
    f.limb(b,[(190,40),(300,110),(280,230)],[26,22,20]); f.paper(b,[(240,226),(330,226),(340,330),(232,330)],RED,6,PAPER,5)
def cat(b,x,y,s=1.):
    f=Fig(x,y,s); f.paper(b,[(-170,400),(-190,60),(-150,-230),(-60,-380),(40,-400),(130,-300),(180,-60),(190,220),(260,330),(230,400),(120,350),(60,400),(-20,350),(-90,400)],BLACK,3,PAPER)
    f.bit(b,'cat',[(.30,.02),(.62,.02),(.60,.26),(.46,.30),(.32,.22)],(-6,230),1.5,176,tint=OCHRE,seed=6,gam=.8)
    for px_,py,r,sc in((-50,-250,-8,1.2),(44,-110,6,1.55),(-56,40,-4,1.3)): f.bit(b,'cat',ell(.378,.385,.088,.115,20),(px_,py),sc*1.35,r,tint=ICE,seed=int(sc*10),gam=.7)
def moon(b,x,y,s=1.):
    f=Fig(x,y,s); f.paper(b,[(-34,-60),(30,-66),(120,400),(-130,392)],BLUE,3,PAPER); f.limb(b,[(-20,40),(-160,150),(-110,290)],[22,18,16]); f.limb(b,[(24,40),(170,120),(230,20)],[22,18,16])
    f.bit(b,'moon',ell(.42,.44,.40,.40,28),(0,-190),1.0,-12,tint=ICE,seed=5,gam=.8,lo=.1); f.paper(b,[(-100,-210),(-36,-222),(-32,-200),(-96,-188)],BLACK,3,j=1); f.paper(b,[(40,-224),(104,-216),(100,-194),(38,-204)],BLACK,4,j=1); f.paper(b,[(-10,-110),(30,-122),(70,-104),(66,-92),(30,-108),(-6,-96)],BLACK,5,j=1); f.paper(b,[(196,-10),(262,-10),(262,50),(196,50)],PAPER,3,BLACK,5)
def s5():
    b=paperbg(); c=[(RED,'THE UNDERSTUDY',PAPER),(ICE,'SUNDAY DRIVER',BLACK),(PAPER,'THE DOWAGER',BLACK),(PAPER,'THE LANDLORD',BLACK),(OCHRE,'THREE NEIGHBORS',BLACK),(BLACK,'ABSENT FRIEND',PAPER)]
    fn=[lambda b,x,y:understudy(b,Fig(x,y+30,.40)),lambda b,x,y:moto(b,x,y+20,.82),lambda b,x,y:flower(b,x,y+20,.80),lambda b,x,y:temple(b,x,y-10,.72),lambda b,x,y:cat(b,x,y,.76),lambda b,x,y:moon(b,x,y,.76)]
    for i,(k,n,t) in enumerate(c):
        x0=(i%3)*683;y0=(i//3)*768; block(b,[(x0-4,y0-4),(x0+687,y0-4),(x0+687,y0+772),(x0-4,y0+772)],k,i)
    for i,(k,n,t) in enumerate(c):
        x0=(i%3)*683;y0=(i//3)*768; fn[i](b,x0+341,y0+330); ptext(b,n,x0+30,y0+738,F_(66),t)
    save2('../out/4e.png',b); return b
if __name__=='__main__':
    for f in sys.argv[1:]: globals()[f]()
