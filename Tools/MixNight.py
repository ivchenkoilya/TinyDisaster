"""python Tools/MixNight.py <BigSoundBank BWF directory>.  See Art/Night/SOURCES.md."""
import numpy as np
import subprocess, sys, wave
from pathlib import Path

def clip(number, start, duration, rate=1., low=9500, high=80):
    payload = subprocess.check_output(['ffmpeg','-v','error','-ss',str(start),'-t',str(duration),
        '-i',str(Path(sys.argv[1])/(number+'.wav')),'-ac','1','-af',
        f'aresample=48000,asetrate={round(48000*rate)},aresample=48000,highpass=f={high},lowpass=f={low}',
        '-f','f32le','-'])
    x=np.frombuffer(payload,np.float32).copy()
    x-=x.mean()
    x/=np.max(abs(x))
    return x

def write(name,x,seam=0):
    if seam:
        n=int(48000*seam)
        w=np.linspace(0,1,n)
        x[:n]=x[:n]*w+x[-n:]*(1-w)
        x=x[:-n]
    else:
        x[:288]*=np.linspace(0,1,288)
        x[-3200:]*=np.linspace(1,0,3200)
    with wave.open(str(Path(__file__).resolve().parents[1]/'Art'/'Audio'/('Night'+name+'.wav')),'wb') as f:
        f.setparams((1,2,48000,len(x),'NONE',''))
        f.writeframes((x*(23600/np.max(abs(x)))).astype('<i2').tobytes())

if __name__=='__main__':
    write('Street',clip('0680',8,38,1,1100,54),3)
    write('Breath',clip('2195',5,19,.92,3500),.8)
    write('Silk',clip('0137',4,1.25,1.55,12200,640))
    write('Hiss',clip('0629',.22,.8,.68,5800,380))
    taps=clip('1427',.4,2.1,2.8,9600,530)
    grit=clip('0137',1,1.8,2,13000,1300)
    grit[:len(taps)]+=.67*taps
    write('Skitter',grit)
