"""One-shot shop and bench foley, made from existing CC0 takes. Python 3 + NumPy."""
from pathlib import Path
import wave
import numpy as np

source=Path(__file__).resolve().parents[1]/'Art'/'Audio'
rate=48000

def layer(name,begin,end,at,speed,amplitude,low=100,high=13000,tail=24):
    """Offsets in ms in the original and destination. Filter before resampling."""
    with wave.open(str(source/(name+'.wav')),'rb') as w:
        assert (w.getnchannels(),w.getsampwidth(),w.getframerate())==(1,2,rate)
        w.setpos(round(begin*48))
        a=np.frombuffer(w.readframes(round((end-begin)*48)),dtype='<i2').astype(float)
    a-=a.mean()
    a[:72]*=np.sin(np.linspace(0,np.pi/2,72))**2
    a[-360:]*=np.cos(np.linspace(0,np.pi/2,360))**2
    f=np.fft.rfftfreq(len(a),1/rate)*speed
    response=1/np.sqrt((1+(low/(1+f))**4)*(1+(f/high)**8))
    x=np.fft.irfft(np.fft.rfft(a)*response,len(a))
    x=np.interp(np.arange(0,len(x)-1,speed),np.arange(len(x)),x)
    x[:38]*=np.sin(np.linspace(0,np.pi/2,38))**2
    n=min(round(48*tail),len(x)//2)
    x[-n:]*=np.cos(np.linspace(0,np.pi/2,n))**2
    return np.pad(x*amplitude/np.amax(abs(x)),(round(at*48),0))

def render(name,*takes):
    length=max(map(len,takes))
    x=sum(np.pad(t,(0,length-len(t))) for t in takes)
    x=np.tanh(x*1.62)
    x*=.71/np.amax(abs(x))
    pcm=np.rint(x*32767).astype('<i2')
    assert pcm[0]==pcm[-1]==0 and abs(pcm).max()<24000
    with wave.open(str(source/(name+'.wav')),'wb') as w:
        w.setparams((1,2,rate,0,'NONE','not compressed'))
        w.writeframes(pcm.tobytes())
    print(name,len(pcm)/rate,'s',round(10*np.log10(np.mean(x*x)),2),'dBFS RMS')

# Clink of two different-sized coins, the second bouncing into the purse.
render('Change',
       layer('Satchel',118,280,0,1.34,.16,130,2900),
       layer('Grapnel',151,195,17,1.18,.21,420,8700),
       layer('Impact',21,422,15,1.47,.76,840,13200,65),
       layer('Impact',22,209,80,1.79,.43,710,11500),
       layer('Impact',119,410,116,1.55,.29,620,10700),
       layer('Satchel',192,322,123,.97,.17,75,2600),
       layer('Impact',209,500,154,1.24,.11,970,9200,96))

# A strap pulled tight, the quickening teeth, then the tool laid back on wood.
teeth=[layer('SwitchOn',116,167,t,speed,amp,320,8800,11)
       for t,speed,amp in [(72,.81,.38),(122,.89,.44),(165,.94,.39),
                           (203,.97,.33),(237,1.03,.3)]]
render('Ratchet',
       layer('Satchel',128,315,0,.87,.22,90,4200),
       layer('Grapnel',149,195,12,.70,.43,95,5150),
       *teeth,
       layer('Coil',636,810,263,.85,.6,79,4900,67),
       layer('Grapnel',201,357,274,.78,.33,300,9400,69))
