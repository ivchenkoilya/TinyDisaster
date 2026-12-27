"""Build PBR maps. python build_maps.py /path/to/downloads (see SOURCES.md)"""
from pathlib import Path
import sys, json, zipfile, struct
from io import BytesIO
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageOps
root=Path(__file__).resolve().parent
src=Path(sys.argv[1])
dst=root.parent/'PropMaps'
dst.mkdir(exist_ok=True)
slots={}
def slot(name, maps=None, tint=(1,1,1), roughness=1., metallic=0.):
    slots['P_'+name]=dict(maps=maps or name,tint=tint,roughness=roughness,metallic=metallic)
def save(n,b,c,r):
    for label, im in zip(('BaseColor','NormalDX','Roughness'),(b,c,r)):
        if not isinstance(im, Image.Image):
            im=Image.fromarray(np.clip(im,0,255).astype('uint8'))
        im.convert('L' if label=='Roughness' else 'RGB').save(dst/(n+'_'+label+'.jpg'),quality=95,subsampling=0)
def mat(s):
    with zipfile.ZipFile(src/(s+'.zip')) as z:
        return {x.split('_')[-1][:-4]:np.asarray(Image.open(BytesIO(z.read(x))),dtype='float32') for x in z.namelist() if x.endswith('.jpg')}
c=mat('Cork001')
p=mat('Plastic013B')
s=mat('SurfaceImperfections008')
scuffs=(s['Opacity']-90)/90
rng=np.random.default_rng(21)
grain=rng.normal(0,1,(1024,1024)).astype('float32')
wear=scuffs*6+grain*3
save('Cork',c['Color']*[.99,1.12,1.01]*(.72+.28*c['AmbientOcclusion'][...,None]/255),c['NormalDX'],c['Roughness'])
slot('Cork')
normal=(p['NormalDX']-[128,128,255])*.34+[128,128,255]
save('Cap',p['Color']+wear[...,None],normal,p['Roughness']+scuffs*17)
slot('Cap',tint=(.035,.12,.23),roughness=.87)
slot('Resin','Cap',(.46,.117,.041),.68)
slot('Ivory','Cap',(.87,.78,.64),.90)
mt=[np.asarray(Image.open(root.parent/'Surfaces'/('Metal_'+label+'.jpg')).resize((1024,1024)),dtype='float32') for label in ('BaseColor','NormalDX','Roughness')]
save('Nickel',mt[0]*(184/mt[0].mean())+wear[...,None],(mt[1]-[128,128,255])*.54+[128,128,255],mt[2]*(91/mt[2].mean())+scuffs*22)
slot('Nickel',metallic=.94)
slot('Alloy','Nickel',(1.0,.70,.32),1.12,.86)
im=Image.new('RGB',(1024,1024),(33,32,32))
d=ImageDraw.Draw(im)
white=(238,235,221)
def text(x,y,sz,txt,f='arialbd',fill=white):
    d.text((x,y),txt,anchor='mm',font=ImageFont.truetype('C:/Windows/Fonts/'+f+'.ttf',sz),fill=fill)
d.rectangle((748,0,1024,1024),fill='#d09a36')
d.rectangle((739,0,744,1024),fill='#d1ba96')
d.rectangle((0,0,19,1024),fill='#bcb4a3')
d.rectangle((1001,0,1024,1024),fill='#ab792b')
for y in (256,768):
    text(473,y-25,147,'AA','ARIALNB')
    text(473,y+63,38,'LR6  1.5V','ARIALN')
    text(870,y,140,'+')
    text(105,y,118,'–')
    text(470,y+215,32,'A L K A L I N E   •   0 %  H g','ARIALNB')
    text(470,y+251,18,'DO NOT RECHARGE  /  RESPECT POLARITY','arial')
    text(870,y+224,19,'12  •  2031','arial')
for k in range(49):
    x=90+k*5
    d.rectangle((x,499,x+rng.integers(1,4).item(),555),fill=white)
a=np.array(im,dtype='float32')
worn=np.clip((s['Opacity']-153)*.008,0,.42)
a=a+(wear*.85)[...,None]+(193-a)*worn[...,None]
save('Sleeve',a,s['NormalDX'],96+wear*2+np.maximum(0,grain*7))
slot('Sleeve',metallic=.13)
for stem,names in [('dice',['Dice']),('eraser',['Rubber','Wrap']),('spool-of-thread',['Thread']),('pencil',['Pencil'])]:
    raw=(root/'Sources'/(stem+'.glb')).read_bytes()
    n=struct.unpack('<I',raw[12:16])[0]
    j=json.loads(raw[20:20+n])
    def tex(i):
        v=j['bufferViews'][j['images'][j['textures'][i]['source']]['bufferView']]
        start=28+n+v.get('byteOffset',0)
        return Image.open(BytesIO(raw[start:start+v['byteLength']])).convert('RGB').resize((1024,1024),Image.Resampling.LANCZOS)
    for name,m in zip(names,j['materials']):
        pm=m['pbrMetallicRoughness']
        color=tex(pm['baseColorTexture']['index'])
        r=tex(pm['metallicRoughnessTexture']['index']).getchannel(1)
        x,y,z=tex(m['normalTexture']['index']).split()
        normal=Image.merge('RGB',(x,ImageOps.invert(y),z))
        save(name,np.array(color)*.89+wear[...,None],normal,np.array(r)+wear*1.6)
        slot(name)
(dst/'slots.json').write_text(json.dumps(slots,indent=2)+'\n')\n