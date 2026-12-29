"""Extract CC0 production effects from BigSoundBank BWF (see Art/Kitchen/SOURCES.md)."""
from pathlib import Path
import subprocess, wave, sys
import numpy as np

cues = {
 'Step1':('0514',.30,.52),'Step2':('0514',1.01,.52),
 'Dish1':('1189',.99,1.1),'Dish2':('1190',.89,1.1),'Cutlery':('1191',.13,1.3),
 'Slide1':('1499',0,1.13),'Slide2':('1500',.09,1.24),
 'Splash1':('1529',.04,1.6),'Splash2':('1530',.08,1.6),'Surge':('1519',0,2.9),
 'Switch1':('0026',.11,.46),'Switch2':('0052',.10,.49),
 'Crash1':('1643',.04,1.69),'Crash2':('1644',.04,1.32),
 'Pour':('0652',6,6),'Fill':('1242',.2,3.8),'Boil':('0149',2,5.1),
 'Hum':('1157',11,8),'Steam':('0660',105,4.8),'Sizzle':('0143',.2,5.8),
 'Motor':('0059',15,6),'Seal':('1158',7.06,1.18)
}
if __name__=='__main__':
    base=Path(__file__).resolve().parents[1]
    for name,(source,start,seconds) in cues.items():
        data=subprocess.check_output(['ffmpeg','-loglevel','error','-ss',str(start),'-t',str(seconds),
             '-i',str(Path(sys.argv[1])/(source+'.wav')),'-ar','48000','-ac','1','-f','f32le','-'])
        x=np.frombuffer(data,np.float32).copy()
        assert len(x)>1000
        x-=x.mean()
        if name in ('Hum','Motor','Sizzle','Pour','Boil'):
            n=16800
            x[:n]=np.linspace(1,0,n)*x[-n:]+np.linspace(0,1,n)*x[:n]
            x=x[:-n]
        else:
            x[:192]*=np.linspace(0,1,192)
            x[-2400:]*=np.linspace(1,0,2400)
        with wave.open(str(base/'Art'/'Audio'/('Kitchen'+name+'.wav')),'wb') as f:
            f.setparams((1,2,48000,len(x),'NONE',''))
            f.writeframes((x*(23500/np.max(abs(x)))).astype('<i2').tobytes())

