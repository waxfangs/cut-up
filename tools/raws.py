# turns the test photos into plain .raw files (camera-shaped 4:3) + a list
import cv2,glob,os,sys,numpy as np
S=sys.argv[1];O=sys.argv[2];L=[]
def put(n,a):
    h,w=a.shape[:2]
    if w/h>4/3: d=int(w-h*4/3)//2; a=a[:,d:w-d]
    elif w/h<4/3: d=int(h-w*3/4)//2; a=a[d:h-d]
    a=cv2.resize(a,(960,720),interpolation=cv2.INTER_AREA if w>960 else cv2.INTER_CUBIC); a[:,:,::-1].tofile(f'{O}/{n}.raw'); cv2.imwrite(f'{O}/{n}.jpg',cv2.resize(a,(320,240),interpolation=cv2.INTER_AREA)); L.append(n)
people={'38','813','1198','566','240','1078','1101','1380','1660','181','304','365','421','558','550','614','632','734','738','754','76','793','847','986','1291','929','1717','1072','1107','1120','1163','1231','1841','2','402','518','724','786'}
for f in sorted(glob.glob(S+'/image-*.jpg')):
    n=os.path.basename(f)[6:-4]
    if n not in people: put(n,cv2.imread(f))
for n in ('38','2','724','813','1198','566'): put('p'+n,cv2.imread(S+f'/image-{n}.jpg'))
import skimage,sklearn
d=os.path.dirname(skimage.__file__)+'/data/';k=os.path.dirname(sklearn.__file__)+'/datasets/images/'
for n,f in dict(cup=d+'coffee.png',moto=d+'motorcycle_left.png',chelsea=d+'chelsea.png',flower=k+'flower.jpg',temple=k+'china.jpg',moon=d+'moon.png',coins=d+'coins.png',brick=d+'brick.png',gravel=d+'gravel.png',page=d+'page.png').items(): put(n,cv2.imread(f))
r=np.random.default_rng(1);Y,X=np.mgrid[0:720,0:960]
put('wall',np.clip((190+X*.03-Y*.04)[...,None]+r.normal(0,3,(720,960,3)),0,255).astype('u1'))
put('dark',np.clip(9+r.normal(0,4,(720,960,3)),0,255).astype('u1'))
open(O+'/list','w').write('\n'.join(L))
