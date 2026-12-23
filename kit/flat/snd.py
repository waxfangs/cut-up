import numpy as np,json
from scipy.signal import butter,sosfilt
from scipy.io import wavfile
sr=44100; d=json.load(open('ev.json')); N=int(sr*(d['n']/12+.02)); L=np.zeros(N+sr*3);Rr=np.zeros(N+sr*3); g=np.random.default_rng(3)
def bp(x,a,b): return sosfilt(butter(2,[a/(sr/2),min(b,20000)/(sr/2)],'band',output='sos'),x)
env=lambda n,t:np.exp(-np.arange(n)/sr/t)
def add(x,t,v=1.,pan=0.):
    i=int(t*sr); n=min(len(x),len(L)-i); L[i:i+n]+=x[:n]*v*min(1,1-pan);Rr[i:i+n]+=x[:n]*v*min(1,1+pan)
ns=lambda s:g.normal(0,1,int(s*sr))
def snip():
    a=bp(ns(.05),2500,9000)*env(int(.05*sr),.006); b=bp(ns(.09),3500,12000)*env(int(.09*sr),.012); o=np.zeros(int(.16*sr)); o[:len(a)]+=a*.6; k=int(.045*sr); o[k:k+len(b)]+=b; t=np.arange(len(b))/sr; o[k:k+len(b)]+=.25*np.sin(2*np.pi*g.uniform(4800,5600)*t)*env(len(b),.02); return o*.33
def slap(f=120): x=bp(ns(.25),150,3800)*env(int(.25*sr),.022); t=np.arange(len(x))/sr; return x*.55+.7*np.sin(2*np.pi*(f*t-90*t*t))*env(len(x),.05)
def thud(): t=np.arange(int(.6*sr))/sr; return 1.0*np.sin(2*np.pi*(48*t+3.2*(1-np.exp(-t*28))))*env(len(t),.16)+.5*bp(ns(.6),200,2500)*env(len(t),.02)
def pluck(f,dec=.9,br=.5):   # a note off an old tape: slightly bent, dull
    n=int(2.4*sr); t=np.arange(n)/sr; w=1+.0025*np.sin(2*np.pi*4.3*t+g.uniform(0,6))+.0015*np.sin(2*np.pi*.7*t); ph=2*np.pi*f*np.cumsum(w)/sr; x=sum(br**k/(k+1)*np.sin((k+1)*ph*(1+.0004*k*k))*np.exp(-t*(1.2+k*1.6)/dec) for k in range(7)); return x*np.minimum(1,t/.004)
def whoosh(): x=bp(ns(.55),500,4200); t=np.linspace(0,1,len(x)); return x*np.sin(np.pi*t)**2*.13
def tick(f=900): t=np.arange(int(.09*sr))/sr; return np.sin(2*np.pi*f*t)*env(len(t),.014)*.45+bp(ns(.09),900,6000)*env(len(t),.006)*.3
SC=[110,164.81,220,246.94,293.66,329.63,440]  # open fifths, nothing sweet about it
for t,k,p in d['ev']:
    if k=='snip': add(snip(),t,.9,-.3)
    elif k=='slap': add(slap(),t,.75)
    elif k=='thud': add(thud(),t,.8); add(pluck([82.41,110,73.42][p%3],1.1),t,.35)
    elif k=='land': add(slap(150),t,.65,.3); add(pluck(SC[[0,2,4,5,3,6][p%6]]),t,.42,.15); add(pluck(SC[[0,2,4,5,3,6][p%6]]*2,.4,.3),t+.25,.12,-.4)
    elif k=='whoosh': add(whoosh(),t-.08,1.)
    elif k=='tick': add(tick(g.uniform(700,1100)),t,.7,.2)
    elif k=='pop': add(tick(420)+tick(840),t,.9)
    elif k=='blink': add(tick(1500),t,.35); add(tick(1150),t+.09,.3)
    elif k=='click': add(tick(1900),t,.9); add(slap(200)*.4,t+.05); add(snip(),t+.09,.6)
    elif k=='roll': x=bp(ns(1.05),120,1500)*(.6+.4*np.sin(np.arange(int(1.05*sr))/sr*2*np.pi*11)); add(x*np.sin(np.linspace(0,np.pi,len(x))),t,.22)
    elif k=='num': add(tick(600),t,.8); add(pluck(SC[3+p%4],.6),t,.34,-.2+.15*p)
    elif k=='stamp': add(thud(),t,1.); add(slap(90),t,.8); add(pluck(55,1.6),t,.6); add(pluck(82.41,1.4),t,.35)
    elif k=='step': add(tick(300 if p%2 else 380),t,.8,.3*(-1)**p)
# bass walks in with the poster, on the same 120 the scraps land on
bass=[55,55,82.41,73.42,55,65.41,49,55]
for i in range(int((402-216)/6)): add(pluck(bass[i%8],.35,.62),(216+i*6)/12,.36)
for i in range(int((402-300)/3)):
    if i%2: add(bp(ns(.06),5000,14000)*env(int(.06*sr),.012),(300+i*3)/12,.10,.3*(-1)**(i//2))
for i in range(12): add(pluck([440,329.63,493.88,293.66,440,587.33][i%6],.7,.35),(366+i*3)/12,.17,.35*(-1)**i)
# tape bed: hiss, wow, a held low fifth
t=np.arange(len(L))/sr; w=2*np.pi*np.cumsum(1+.003*np.sin(2*np.pi*.45*t))/sr; dr=sum(a*np.sin(f*w+p) for f,a,p in((55,.5,0),(82.5,.33,1),(110.3,.2,2),(164.6,.07,.5)))*(.6+.4*np.sin(2*np.pi*.11*t)); T=d['n']/12; e=np.minimum(1,t/2.5)*np.clip((T-t)/1.6,0,1); h=bp(g.normal(0,1,len(t)),900,7000)
L+=(dr*.085+h*.0035)*e; Rr+=(np.roll(dr,700)*.085+np.roll(h,999)*.0035)*e
# small room
x=np.stack([L,Rr],1); 
for ms,a in((37,.16),(61,.11),(97,.07)): k=int(sr*ms/1000); x[k:]+=a*x[:-k][:,::-1]
x=x[:N]; f=np.ones(N); f[-int(.5*sr):]=np.linspace(1,0,int(.5*sr)); x=np.tanh(x*1.15)*f[:,None]; x=x/np.abs(x).max()*.89; wavfile.write('s.wav',sr,(x*32767).astype('i2')); print(N/sr,20*np.log10(np.sqrt((x**2).mean())))
