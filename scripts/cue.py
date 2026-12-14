"""An original 20.08-second cue, synthesized entirely from oscillators."""
from pathlib import Path
import json,wave,sys,math
import numpy as np
sr=48000
n=sr*502//25
out=np.zeros((n,2),float)
rng=np.random.default_rng(3889)
def voice(at,note,dur,amp,pan=.5,kind='key'):
 start=round(sr*at);m=min(n-start,round(dur*sr))
 if m<1:return
 t=np.arange(m)/sr
 f=440*2**((note-69)/12)
 p=2*np.pi*f*t
 edge=np.minimum(1,np.maximum(0,(dur-t)*10))
 if kind=='key':
  tone=sum(w*np.sin(p*r*(1+.00062*r)+.02*np.sin(27*t))*np.exp(-(2.08+.51*r)*t) for r,w in [(1,.87),(2,.33),(3,.16),(4,.043),(6.31,.04)])
  tone*=np.minimum(1,t*202)
 elif kind=='pad':
  tone=(np.sin(p)+.5*np.sin(p*1.0024+.7)+.22*np.sin(2.004*p)+.20*np.cos(3*p))*.53
  tone*=np.sin(np.pi*t/dur)**1.3
 elif kind=='drop':
  tone=np.sin(p+26*(1-np.exp(-t*41)))*np.exp(-13*t)*np.minimum(1,t*370)
 elif kind=='wood':
  tone=(np.cos(p)+.4*np.sin(p*2.63)+.19*np.sin(p*4.91)+rng.normal(0,.05,m))*np.minimum(1,t*460)*np.exp(-29*t)
 for j,wt in enumerate([np.cos(pan*1.5708),np.sin(pan*1.5708)]):out[start:start+m,j]+=tone*edge*amp*wt
def write(cuts,path):
 chords=[[38,45,52,57,61,66],[33,45,52,59,61,64],[35,42,50,54,57,62],[31,43,50,57,59,62],[38,45,52,57,61,64],[33,40,52,57,61,64]]
 for i,at in enumerate([0,3.36,6.48,10.24,13.68,16]):
  chord=chords[i]
  for j,note in enumerate(chord):
   voice(at+.04*j,note,4.7 if i<5 else 4.02-.04*j,.115 if j<2 else .062,.25+(j%4)*.17,'pad')
  voice(at,chord[0]+12,1.8,.165,.43)
  voice(at,35,.48,.25 if i!=5 else .16,.5,'drop')
 for i,frame in enumerate(cuts[0:37]):
  t=frame/25
  melody=[69,76,73,71,69,64,73,76,81,76,73,69,66,62,69,71,74,78,74,71,69,67,66,62,69,71,73,76,78,81,76,73,71,69,64,69,73]
  voice(t,melody[i],1.68,.185 if i<5 else .134 if i<17 else .101,.49+.24*math.sin(4*i))
  if i>=4:voice(t,84+i%4,.32,.049,.23+.55*(i%2),'wood')
  if i in [3,6,10,13,17,20,24,28,32,36]:voice(t,32,.5,.136,.54,'drop')
 for i,(t,key) in enumerate([(16,62),(16.03,69),(16.07,76),(17.32,73),(18.42,69),(19.04,62),(19.07,66),(19.1,73)]):
  voice(t,key,2.2,.18,.37+i*.035)
 for lag,gain in [(0.109,.17),(.171,.13),(.312,.095),(.496,.067),(.698,.046)]:
  k=round(sr*lag)
  out[k:]+=gain*out[:-k,::-1]
 y=np.tanh(1.7*out)
 y[:1440]*=np.linspace(0,1,1440)[:,None];y[-19200:]*=np.linspace(1,0,19200)[:,None]
 y=y*(.81/np.max(abs(y)))
 with wave.open(str(path),'wb') as w:
  w.setparams((2,2,sr,n,'NONE','NONE'));w.writeframes(np.asarray(y*32767,dtype='<i2').tobytes())
if __name__=='__main__':write(json.loads(Path(sys.argv[1]).read_text()),sys.argv[2])
