"""Edit authorized local metal takes into restrained latch/rail foley, retaining source files."""
import math,struct,wave,json
from pathlib import Path
root=Path(__file__).resolve().parents[1]
rate=48000
def read(path):
 with wave.open(str(path),'rb') as w:
  n=w.getnchannels();r=w.getframerate();raw=struct.unpack('<'+'h'*(w.getnframes()*n),w.readframes(w.getnframes()))
 mono=[sum(raw[i:i+n])/n/32768 for i in range(0,len(raw),n)]
 return [mono[min(len(mono)-1,int(i*r/rate))] for i in range(int(len(mono)*rate/r))]
takes=[read(root/f'Saved/AudioReview/LandMetal{i}.wav') for i in range(1,4)]
def highpass(s):
 a=math.exp(-2*math.pi*260/rate);y=prev=0;out=[]
 for x in s:y=a*(y+x-prev);prev=x;out.append(y)
 return out
def mix(out,src,at,gain=1,pitch=1):
 offset=int(at*rate);count=int(len(src)/pitch)
 for i in range(count):
  j=i*pitch;k=int(j);v=src[k]*(1-(j-k))+src[min(k+1,len(src)-1)]*(j-k)
  if offset+i<len(out):out[offset+i]+=v*gain*min(1,i/(rate*.008),(count-i-1)/(rate*.025))
levels=[]
for name,duration in [('MetalDoor',1.25),('MetalGrille',1.45)]:
 out=[0.0]*int(rate*duration)
 mix(out,takes[0],0,.7,1.3)
 if name=='MetalDoor':
  mix(out,highpass(takes[1]),.12,.8,.68)
  mix(out,takes[2],.83,.5,1.15)
 else:
  for i in range(11):
   piece=highpass(takes[i%3])[int(.025*rate):int(.20*rate)]
   mix(out,piece,.12+i*.085,.22*math.sin(math.pi*(i+1)/12),.9+(i%3)*.06)
  mix(out,takes[2],1.05,.48,1.12)
 peak=max(abs(v) for v in out);gain=.58/peak
 out=[v*gain for v in out]
 with wave.open(str(root/f'SourceAssets/CharacterFoley/{name}.wav'),'wb') as w:
  w.setparams((1,2,rate,0,'NONE',''));w.writeframes(struct.pack('<'+'h'*len(out),*(int(v*32767) for v in out)))
 levels.append(dict(name=name,seconds=duration,peak=max(abs(v) for v in out),rms=math.sqrt(sum(v*v for v in out)/len(out))))
(root/'Saved/metal_door_foley_levels.json').write_text(json.dumps(levels,indent=2))
print(json.dumps(levels))
