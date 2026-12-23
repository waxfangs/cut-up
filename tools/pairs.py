import sys,numpy as np
from PIL import Image
A=[a.split(':')[0] for a in sys.argv[1:]]; s=Image.open('/tmp/a.png'); W,H,h=340,384,150; o=Image.new('RGB',(W*6,(H+h)*4),(28,26,32))
for i,n in enumerate(A):
    x,y=i%6,i//6; o.paste(s.crop((x*W,y*H,x*W+W,y*H+H)),(x*W,y*(H+h)+h)); p=Image.fromarray(np.fromfile(f'/home/claude/raw/{n}.raw','u1').reshape(720,960,3)).resize((184,138),Image.LANCZOS); o.paste((236,232,222),(x*W+74,y*(H+h)+2,x*W+266,y*(H+h)+148)); o.paste(p,(x*W+78,y*(H+h)+6))
o.save('/home/claude/look/24 photos 24 characters.jpg',quality=92)
