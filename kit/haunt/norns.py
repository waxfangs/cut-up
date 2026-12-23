from g1 import *; import g2,g3; from g2 import dolores; from g3 import ember
F3={c:r for c,r in zip("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-, ",
"25755 65656 34443 65556 74647 74644 34553 55755 72227 11152 55655 44447 57755 65555 25552 65644 25563 65655 34216 72222 55557 55552 55775 55255 55222 71247 75557 26227 61247 61216 55711 74616 34652 71222 25252 25316 00002 00700 00024 00000".split())}
def px(a,t,x,y,v):
    for c in t.upper():
        for j,r in enumerate(F3[c]):
            for i in range(3):
                if int(r)>>(2-i)&1 and 0<=y+j<64 and 0<=x+i<128: a[y+j,x+i]=v
        x+=4
    return x
def stamp(a,rows,cx,cy,key):
    h_,w_=len(rows),len(rows[0]); x0=int(round(cx-w_/2)); y0=int(round(cy-h_/2))
    for j,r in enumerate(rows):
        for i,c in enumerate(r):
            if c!='.' and 0<=y0+j<64 and 0<=x0+i<128: a[y0+j,x0+i]=key[c]
def sprite(f,H_,L=(-.5,.6,.7),gray=None,hm=1.,k=8,gain=1.12,bias=12,wi=4.6):
    """the very same solid ghost, squeezed onto a pixel grid"""
    S,i=f(); S.lines=[]; W_=int(H_*1.2); b=frame(S,W_*k,H_*k,i['cy'],i['h']*hm,L=L)
    for m in S.mats: m.pop('lc',None); m.pop('li',None); m['spec']=0
    im=toon(S,b,ink='#000000',wo=7.5,wi=wi); g=cv2.cvtColor(np.clip(im[...,:3],0,255).astype('u1'),cv2.COLOR_RGB2GRAY).astype('f4')*gain+bias
    g=np.where(b['ink']>.5,0,g); g=cv2.resize(g,(W_,H_),interpolation=cv2.INTER_AREA); a=cv2.resize((im[...,3]/255).astype('f4'),(W_,H_),interpolation=cv2.INTER_AREA); hit=cv2.resize((b['g']>=0).astype('f4'),(W_,H_),interpolation=cv2.INTER_AREA)
    lv=np.clip(np.round((g/255)**.85*15),0,15); lv=np.where(hit>.5,np.maximum(lv,1),0); return lv.astype(int),a>.5,b,S
def put(a,lv,al,x,y):
    H_,W_=lv.shape
    for j in range(H_):
        for i in range(W_):
            if al[j,i] and 0<=y+j<64 and 0<=x+i<128: a[y+j,x+i]=lv[j,i]
def eyes(a,pts):
    for x,y,v in pts: a[y,x]=v
def show(a,p,k=8):
    t=(a/15.)[...,None]*np.array([236,244,255.]); t[a==0]=(5,6,9); big=np.kron(t,np.ones((k,k,1))); 
    big[k-1::k]*=.80; big[:,k-1::k]*=.80; cv2.imwrite(p,cv2.cvtColor(np.clip(big,0,255).astype('u1'),cv2.COLOR_RGB2BGR))
def n1():
    a=np.zeros((64,128),int); rg=np.random.default_rng(4)
    Y,X=np.mgrid[0:64,0:128]; a[np.hypot(X-104,Y-15)<11]=4; a[np.hypot(X-104,Y-15)<9]=6; a[np.hypot(X-101,Y-12)<2]=5; a[np.hypot(X-108,Y-18)<2.5]=5
    for _ in range(26): a[rg.integers(1,36),rg.integers(0,90)]=rg.integers(2,6)
    for x,w_,t in((0,9,44),(9,7,48),(16,12,40),(82,10,46),(92,8,38),(100,14,49),(114,14,42)): a[t:,x:x+w_]=1; a[t,x:x+w_]=3; a[t+4,x+3]=7; a[t+5,x+3]=7
    a[58:]=0; a[58]=3
    lv,al,b,S=sprite(slosh,54,gain=1.2,bias=20); put(a,lv,al,24,1); A=lambda x,y,z:project(b,V(x,y,z))[:2]/8+[24,1]
    K={'#':0,'W':15,'L':12,'M':9,'D':4,'G':6}
    e=A(-.3,.74,.8); stamp(a,['MMMMM#','#WWWW#','#WW#W#','#WW#W#','.#WW#.'],*e,K); e=A(.34,.8,.8); stamp(a,['#MMMMM','#WWWWW','#W#WWW','#W#WWW','#WWWW#','.####.'],*e,K)
    e=A(-.02,-.1,1.0); stamp(a,['.#########.','###########','##WW#WW#WW#','##WW#WW#WW#','.#########.'],*e,K); e=A(.0,.33,1.2); stamp(a,['#LL#','LWWL','LWWL','#LL#'],*e,K)
    px(a,'OLD SLOSH',2,59,9); px(a,'GRUMPY',104,59,4)
    for i,(x,h_) in enumerate(((92,2),(94,4),(96,3),(98,5),(100,2))): a[63-h_:64,x-4]=6
    return a
def n2():
    a=np.zeros((64,128),int)
    for i in range(0,128,14): a[0:50,i]=1
    for j in range(5,50,14): a[j,:]=1
    a[50]=9; a[51:54]=3; a[54]=1
    # jars that hum along
    for x,h_,v in((6,16,3),(20,11,2),(102,19,3),(115,12,2)): a[50-h_:50,x:x+9]=v; a[50-h_-2:50-h_,x+1:x+8]=8; a[50-h_+2:49,x+1]=v+4; a[50-h_//2:50,x+2:x+8]=v+2
    lv,al,b,S=sprite(dolores,52); put(a,lv,al,33,-1); A=lambda x,y,z:project(b,V(x,y,z))[:2]/8+[33,-1]
    K={'#':0,'W':15,'L':12,'M':9,'D':4,'G':6}
    e=A(.02,.5,.8); stamp(a,['.####...####.','#MMMM#.#MMMM#','##W#W#.#W#W##','#.WWW...WWW.#'],*e,K)
    e=A(0,-.25,1.05); stamp(a,['..WW#..#WW..','.WWWWWWWWWW.','WWW######WWW','WW#LL#LL##WW','.WWW####WWW.','...WWWWWW...'],*e,{**K,'W':12,'L':15})
    px(a,'DOLORES GRAVY',2,58,11); px(a,'WOBBLING',94,58,4); return a
def n3():
    a=np.zeros((64,128),int); rg=np.random.default_rng(6); Y,X=np.mgrid[0:64,0:128]
    a[0]=5; 
    for x in range(128): a[int(2+1.2*math.sin(x/6)),x]=3
    for _ in range(46): a[rg.integers(6,56),rg.integers(0,128)]=rg.integers(1,5)
    for r,v in((30,1),(24,2)):
        q=np.abs(np.hypot((X-63),(Y-26))-r)<.5; q&=((X+Y)%2==0); a[q]=np.maximum(a[q],v)
    a[3:9,104]=8; a[9:12,103:106]=6; a[12,103:106]=15; a[13,104]=15
    lv,al,b,S=sprite(ember,62,gain=1.25,bias=22,wi=3.2); put(a,lv,al,26,0); A=lambda x,y,z:project(b,V(x,y,z))[:2]/8+[26,0]
    K={'#':0,'W':15,'L':12,'M':9,'D':4,'G':6}
    c=A(-.0,.9,.45); d=np.hypot(X-c[0],Y-c[1]); a[d<8.8]=0; a[d<7.9]=15; a[d<6.0]=9
    stamp(a,['#...#.#...#','.###...###.'],c[0]+.5,c[1]-.5,K); stamp(a,['##'],c[0]+.3,c[1]+4,K)
    for i in range(6): a[10+i*8,1:(4 if i%2==0 else 3)]=4
    a[38,1:5]=15; px(a,'SISTER',98,48,11); px(a,'EMBER',98,55,11); px(a,'146',7,36,6); return a
if __name__=='__main__':
    for i,f in enumerate((n1,n2,n3),1): a=f(); assert a.max()<=15; show(a,f'../out/{i}d.png'); np.save(f'../out/{i}d.npy',a)
