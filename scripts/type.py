from PIL import Image,ImageDraw,ImageFont
import os,numpy as np,math,json
from pathlib import Path
import sys
B=Path(sys.argv[1])
labels,subtitle,ending=json.loads((B/'labels').read_text())
fontfile=os.environ.get('ARC_FONT','/System/Library/Fonts/Supplemental/Songti.ttc')
(B/"type").mkdir(exist_ok=True)
def cover(text):
 k=4; Im=Image.new('L',(k*900,k*328))
 d=ImageDraw.Draw(Im)
 for words,size,step,y in [(text,96,108,128),(subtitle,40,44,236)]:
  font=ImageFont.truetype(fontfile,size*k,index=int(os.environ.get("ARC_REGULAR","6")))
  chwid=[(step*.58 if ch in '。，' else step) for ch in words]
  x=450-sum(chwid)/2+(step*.29 if words.endswith('。') else 0)
  for ch,adv in zip(words,chwid):
   l,t,r,b=d.textbbox((0,0),ch,font=font)
   dy=12 if ch in '，。' else 0
   d.text((k*(x+adv/2)-(l+r)/2,k*(y+dy)-(t+b)/2),ch,font=font,fill=255)
   x+=adv
 Im.resize((900,328),Image.Resampling.LANCZOS).save(B/'type/1.png')
def masks(text,i):
 if i==1:return cover(text)
 scale=4;size=(94 if len(text)<5 else 92) if i<=37 else 97
 if i in (2,8):size=88
 curved=i<=37
 rng=np.random.default_rng(9123+i)
 out=Image.new('L',(900*scale,208*scale));font=ImageFont.truetype(fontfile,size*scale,index=int(os.environ.get("ARC_BOLD","1")))
 adv=[(76 if ch=='·' else (79 if ch=='，' else (118 if i in (2,8) else (132 if len(text)<7 else 108)))) for ch in text]
 # In the invitation the punctuation hangs directly from the first glyph.
 cx=-sum(adv)*.5
 for a,ch in zip(adv,text):
  x=cx+a*.5;cx+=a
  m=Image.new('L',(180*scale,180*scale))
  d=ImageDraw.Draw(m)
  l,t,r,b=d.textbbox((0,0),ch,font=font)
  d.text((90*scale-(l+r)/2,90*scale-(t+b)/2),ch,font=font,fill=255)
  if curved:m=m.rotate(-math.degrees(math.atan(x/2120.)),resample=Image.Resampling.BICUBIC)
  y=x*x/4240 if curved else 0
  if ch=='，':y+=32;x-=25
  out.paste(m,(round((360+x)*scale),round((14+y)*scale)),m)
 out=out.resize((900,208),Image.Resampling.LANCZOS)
 a=np.asarray(out).astype(np.float32);f=rng.random(a.shape);speck=np.where(f<.018,.24,np.where(f<.07,.78,1.))
 grit=np.asarray(Image.fromarray(rng.integers(184,255,(30,129),dtype='uint8')).resize((900,208),Image.Resampling.BICUBIC))/255.
 a=a*speck*(.36+.64*grit)
 Image.fromarray(np.uint8(np.clip(a,0,255))).save(B/f'type/{i}.png')

for i,v in enumerate(labels+ending,1):masks(v,i)
