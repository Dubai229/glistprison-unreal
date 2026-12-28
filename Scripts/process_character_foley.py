"""Keep generated source takes private; trim silence and gently level mono game effects."""
import wave,struct,math,json,shutil
from pathlib import Path
root=Path(__file__).resolve().parents[1]
source=root/'SourceAssets/CharacterFoley/GeneratedOriginals'
archive=root/'Saved/AudioOriginals/CharacterFoley'
if source.exists():
 archive.parent.mkdir(parents=True,exist_ok=True)
 assert source.resolve().is_relative_to(root.resolve()) and archive.resolve().is_relative_to(root.resolve())
 assert not archive.exists()
 shutil.move(str(source),str(archive))
rows=[]
for sex in ['female','male']:
 for action in ['jump','lift','inhale']:
  with wave.open(str(archive/f'{sex}_{action}_sound.wav'),'rb') as w:
   rate=w.getframerate();channels=w.getnchannels();assert w.getsampwidth()==2
   raw=struct.unpack('<'+'h'*(w.getnframes()*channels),w.readframes(w.getnframes()))
  samples=[sum(raw[i:i+channels])/channels/32768 for i in range(0,len(raw),channels)]
  windows=[math.sqrt(sum(v*v for v in samples[i:i+480])/480) for i in range(0,len(samples),480)]
  threshold=max(windows)*.055
  active=[i for i,v in enumerate(windows) if v>threshold]
  start=max(0,active[0]*480-int(rate*.035));end=min(len(samples),(active[-1]+1)*480+int(rate*.08))
  samples=samples[start:end];peak=max(abs(v) for v in samples);gain=.49/peak
  fade=int(rate*.012)
  samples=[v*gain*min(1,i/fade,(len(samples)-1-i)/fade) for i,v in enumerate(samples)]
  name=sex.title()+action.title()
  dst=root/f'SourceAssets/CharacterFoley/{name}.wav'
  with wave.open(str(dst),'wb') as w:
   w.setnchannels(1);w.setsampwidth(2);w.setframerate(rate)
   w.writeframes(struct.pack('<'+'h'*len(samples),*(int(max(-1,min(1,v))*32767) for v in samples)))
  rows.append(dict(name=name,seconds=len(samples)/rate,peak=max(abs(v) for v in samples),rms=math.sqrt(sum(v*v for v in samples)/len(samples))))
(root/'Saved/character_foley_levels.json').write_text(json.dumps(rows,indent=2))
print(json.dumps(rows))
