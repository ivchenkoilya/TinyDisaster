"""Run with the directory containing the unpacked Kenney libraries. Requires numpy and ffmpeg."""
from pathlib import Path
import sys, subprocess, wave
import numpy as np

sources={p.stem:p for p in Path(sys.argv[1]).rglob('*.ogg')}
dest=Path(__file__).resolve().parents[1]/'Art'/'Audio'
rate=48000
def cue(name,*takes):
    layers=[]
    for asset,ms,pitch,gain in takes:
        raw=subprocess.check_output(['ffmpeg','-loglevel','error','-i',str(sources[asset]),'-af',
            f'aresample=48000,asetrate={int(rate*pitch)},aresample=48000,highpass=f=80,lowpass=f=15800',
            '-ac','1','-f','f32le','-'])
        a=np.frombuffer(raw,dtype='<f4')
        pk=max(abs(a))
        ii=np.where(abs(a)>.006*pk)[0]
        a=a[max(0,ii[0]-220):ii[-1]+1100]*gain/pk
        a[:90]*=np.linspace(0,1,90)
        a[-800:]*=np.linspace(1,0,800)
        layers.append(np.pad(a,(int(ms*48),0)))
    v=sum(np.pad(a,(0,max(map(len,layers))-len(a))) for a in layers)
    v=np.tanh(v*1.25)
    print(name,round(len(v)/rate,2),'seconds')
    with wave.open(str(dest/(name+'.wav')),'wb') as f:
        f.setparams((1,2,rate,0,'NONE','not compressed'))
        f.writeframes((v*(25100/max(abs(v)))).astype('<i2').tobytes())

cue('Grapnel',('cloth4',0,1.35,.7),('impactMetal_light_002',155,1.22,.82),('metalLatch',211,1.24,.4))
cue('Tension',('creak2',0,1.4,.52),('clothBelt',22,.88,.64))
cue('Canopy',('bookFlip1',0,.7,.65),('cloth3',50,.62,.87),('bookFlip3',126,.82,.52),('cloth1',252,.59,.48))
cue('SwitchOn',('switch_004',0,.87,.83),('metalClick',26,1.48,.22))
cue('Satchel',('beltHandle2',0,1.2,.58),('handleSmallLeather',55,.78,.8))
cue('Bandage',('metalClick',0,1.27,.44),('bookFlip3',58,.93,.82),('cloth2',210,.83,.6))
cue('Coil',('clothBelt',0,.85,.84),('impactWood_medium_000',134,1.45,.44))
cue('Tumble',('cloth3',0,.7,.55),('impactSoft_heavy_001',65,.8,1),('beltHandle2',138,1,.3))
