"""Short effort variations and a softened local metal contact. No original library changes."""
import math,struct,wave
from pathlib import Path
root=Path(__file__).resolve().parents[1]
def load(p):
 with wave.open(str(p),'rb') as w:
  rate=w.getframerate();n=w.getnchannels();s=struct.unpack('<'+'h'*(w.getnframes()*n),w.readframes(w.getnframes()))
 return rate,[sum(s[i:i+n])/n/32768 for i in range(0,len(s),n)]
def save(name,rate,values,peak):
 gain=peak/max(max(abs(v) for v in values),.001)
 fade=int(rate*.012)
 values=[int(v*gain*min(1,i/fade,(len(values)-1-i)/fade)*32767) for i,v in enumerate(values)]
 with wave.open(str(root/f'SourceAssets/CharacterFoley/{name}.wav'),'wb') as w:
  w.setparams((1,2,rate,0,'NONE',''));w.writeframes(struct.pack('<'+'h'*len(values),*values))
for sex in ['Male','Female']:
 rate,s=load(root/f'SourceAssets/CharacterFoley/{sex}Jump.wav')
 for i,pitch in enumerate([.95,1.0,1.05],1):
  count=min(int(rate*.26),int(len(s)/pitch))
  values=[]
  for j in range(count):
   p=j*pitch;k=int(p);values.append(s[k]*(1-(p-k))+s[min(k+1,len(s)-1)]*(p-k))
  save(f'{sex}Effort{i}',rate,values,.42)
rate,s=load(root/'Saved/AudioReview/LandMetal2.wav')
# Keep the ringing metal onset while attenuating the low foot-thump.
prev=filtered=0;out=[];a=math.exp(-2*math.pi*140/rate)
for x in s[:int(rate*.34)]:
 filtered=a*(filtered+x-prev);prev=x;out.append(filtered)
save('MetalImpact',rate,out,.58)
print('Short effort variations and metal impact prepared')
