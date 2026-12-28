"""Extract rigid shoe view meshes from the supplied local rigs, in each foot's bind space."""
from pathlib import Path
import numpy as np
from prepare_first_person_interactions import read_glb,write_glb,accessor,world_matrices

root=Path(__file__).resolve().parents[1]
out=root/'SourceAssets/Characters/FirstPersonFeet';out.mkdir(exist_ok=True)
for character,source in [('Inmate','InmateV2/Inmate_AllMotions.glb'),('Mischief','Mischief/Mischief_Walks.glb')]:
 doc,raw=read_glb(root/'SourceAssets/Characters'/source)
 primitive=doc['meshes'][0]['primitives'][0]
 attr={k:accessor(doc,raw,v) for k,v in primitive['attributes'].items()}
 faces=accessor(doc,raw,primitive['indices']).reshape(-1,3)
 matrices=world_matrices(doc);nodes=doc['nodes'];joints=doc['skins'][0]['joints']
 model=next(matrices[i] for i,n in enumerate(nodes) if n.get('mesh')==0)
 points=attr['POSITION']@model[:3,:3].T+model[:3,3]
 normals=attr['NORMAL']@np.linalg.inv(model[:3,:3])
 for side in ['Left','Right']:
  foot=next(i for i,n in enumerate(nodes) if n.get('name','').endswith(':'+side+'Foot'))
  included=[i for i,n in enumerate(joints) if nodes[n]['name'].split(':')[-1].startswith((side+'Foot',side+'Toe'))]
  weights=np.sum(attr['WEIGHTS_0']*np.isin(attr['JOINTS_0'],included),axis=1)
  selected=faces[(np.mean(weights[faces],axis=1)>.15)&(np.max(points[faces,1],axis=1)<matrices[foot][1,3]+.04)]
  used,indices=np.unique(selected.flatten(),return_inverse=True);assert len(indices)>90
  inverse=np.linalg.inv(matrices[foot])
  positions=points[used]@inverse[:3,:3].T+inverse[:3,3]
  norm=normals[used]@matrices[foot][:3,:3];norm/=np.linalg.norm(norm,axis=1,keepdims=True)
  arrays=[positions,norm,attr['TEXCOORD_0'][used],indices[:,None]]
  name=f'{character}_{side}Foot'
  result={'asset':{'version':'2.0'},'scene':0,'scenes':[{'nodes':[0]}],'nodes':[{'name':name,'mesh':0}],
   'meshes':[{'name':name,'primitives':[{'attributes':{'POSITION':0,'NORMAL':1,'TEXCOORD_0':2},'indices':3}]}],'accessors':[],'bufferViews':[]}
  buffer=bytearray()
  for i,array in enumerate(arrays):
   data=array.astype('<u4' if i==3 else '<f4');buffer.extend(bytes(-len(buffer)%4))
   result['bufferViews'].append(dict(buffer=0,byteOffset=len(buffer),byteLength=data.nbytes));buffer.extend(data.tobytes())
   result['accessors'].append(dict(bufferView=i,componentType=5125 if i==3 else 5126,count=len(data),type=['VEC3','VEC3','VEC2','SCALAR'][i],min=data.min(axis=0).tolist(),max=data.max(axis=0).tolist()))
  write_glb(out/(name+'.glb'),result,buffer)
  print(name,len(indices)//3,'triangles',np.round(np.ptp(positions,axis=0)*100,1),'cm')
