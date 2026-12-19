"""Original Run++ loops. Run with numpy, scipy and ffmpeg installed."""
from pathlib import Path
import subprocess
import numpy as np
from scipy.signal import fftconvolve, butter, sosfilt

R = 44100
rng = np.random.default_rng(42)
out = Path(__file__).resolve().parents[1] / 'assets/audio'
# Scale degrees. Each slot is an eighth, . sustains and - rests.
skip = """
1:3.5-6.53 5:2..35.2- 6:1.3-5.63 4:4..32.1-
2:2.46-642 1:3.58..53 4:6.54-321 5:2...-123
1:3.5-6.58 5:7..59.7- 6:8.75-653 3:5...-235
4:6.8-9.86 1:5..32.13 2:4.32-164 5:5...-567
6:8..70.8- 3:7.53..-5 4:6..58.6- 1:5.31..-3
2:4.6-8.64 6:3..56.8- 2:9.86-864 5:7...-532
1:3.5-6.53 5:2..35.2- 6:1.3-5.68 3:7...-975
4:6.8-9.86 5:7.59..75 1:8..53.2- 1:1...-125
"""
waltz = """
1:5..321 3:3...-5 4:6..584 1:5....-
2:4.2.16 6:5..321 4:2.46.8 5:7...-5
1:8..753 3:5.3..5 4:6..589 1:0....8
2:9.86.4 6:3..568 5:7..952 1:1....-
6:3..568 4:6...54 1:3.58.9 5:7....5
6:6.80.9 4:8..654 2:6..842 5:5...-7
1:8..753 3:5...32 4:4.68.9 6:0....8
2:9..864 5:5.27.9 1:8...53 1:1....3
"""

def mix(start, wave, pan):
    start = round(start * R) % len(song)
    x = wave[:, None] * np.sqrt([1-pan, 1+pan])
    n = min(len(x), len(song)-start)
    song[start:start+n] += x[:n]
    song[:len(x)-n] += x[n:]

def degree(d):
    return key + [0,2,4,5,7,9,11][(d-1)%7] + 12*((d-1)//7)

def note(at, pitch, dur, level, voice, pan=0):
    t = np.arange(int(R*dur))/R
    p = 2*np.pi*440*2**((pitch-69)/12)*t
    sin, exp = np.sin, np.exp
    attack, release = .005, .045
    if voice == 'bell':
        x = sin(p)*exp(-2.2*t)+.26*sin(2.003*p)*exp(-4*t)+.09*sin(4.14*p)*exp(-10*t)
    elif voice == 'flute':
        v = p+.095*sin(31*t)*(1-exp(-6*t))-.24*(1-exp(-65*t))
        x = (sin(v)+.21*sin(2*v)+.075*sin(3*v))*(.63+.37*exp(-7*t))
        attack, release = .025, .08
    elif voice == 'pad':
        x = .5*(sin(.997*p)+sin(1.003*p))+.13*sin(p*2)
        attack, release = .4, .65
    elif voice == 'bass':
        x = (sin(p)+.46*sin(2*p)+.2*sin(3*p))*exp(-3*t)
    else:
        x = (sin(p)+.38*sin(2*p)+.18*sin(3*p)*exp(-9*t)+.09*sin(4*p))*exp(-t*(6 if voice=='pluck' else 2.8))
    env = np.minimum(1,t/attack)*np.minimum(1,(dur-t)/release)
    mix(at, x*env*level*rng.uniform(.91,1.05), pan)

def rhythm(at, beat, bar):
    t = np.arange(int(.27*R))/R
    noise = rng.normal(size=len(t))
    env = np.minimum(1,t/.003)
    if beat in (0,4):
        mix(at,.22*env*np.sin(2*np.pi*(66*t+1.5*(1-np.exp(-53*t))))*np.exp(-17*t),0)
    if beat in (2,6):
        click = np.sin(2*np.pi*830*t)+.5*np.sin(2*np.pi*1270*t)+.36*noise
        mix(at,.105*click*env*np.exp(-42*t),-.27)
    if bar>=4 and bar not in (15,23,31):
        mix(at,.024*np.diff(noise,prepend=0)*env*np.exp(-45*t)*(1 if beat%2 else .5),.44)

for fun, score, key, bpm, name in [(True,skip,67,112,'carriage'),(False,waltz,62,88,'stardust')]:
    b = 60/bpm
    beats = 4 if fun else 3
    song = np.zeros((round(32*beats*b*R),2),np.float32)
    bars = score.split()
    assert len(bars)==32
    for bar, part in enumerate(bars):
        root, line = part.split(':')
        assert len(line)==beats*2
        r = int(root)
        base = bar*beats*b
        chord = [degree(r+i)-12 for i in [0,2,4,6]]
        bass = degree(r)-24
        if bass>49: bass -= 12
        def slot(i):
            return base+b*(i/2+(.075 if fun and i%2 else 0))
        for i,c in enumerate(line):
            at = slot(i)
            if fun: rhythm(at,i,bar)
            if not c.isdigit(): continue
            j=i+1
            while j<len(line) and line[j]=='.': j+=1
            length=slot(j)-at
            pitch=degree(int(c) or 10)
            if fun:
                note(at,pitch,length*.91,.22,'flute',-.08)
                note(at,pitch,.57,.16,'pluck',.15)
                if i==0 and bar%4 in (1,2): note(at,pitch+12,1,.054,'bell',.38)
            else:
                note(at,pitch+12,1.65,.145,'bell',.14)
                note(at,pitch,1.65,.18,'harp',-.23)
                if bar>=8 and length>b: note(at+.04,pitch,length,.095,'flute',-.33)
        if fun:
            note(base,bass,.68,.39,'bass')
            note(base+2*b,bass+7 if bar%4!=3 else bass,.56,.31,'bass')
            for i in ([1,3,6] if bar%2==0 else [2,5,7]):
                for k,p in enumerate(chord[:3]):
                    note(slot(i)+k*.012,p,.22,.11,'pluck',-.45+k*.21)
            if bar%2:
                for i,k in enumerate([2,1,0]):
                    note(slot(5+i),chord[k]+12,.8,.085,'bell',.51)
        else:
            note(base,bass,2.25,.285,'harp')
            for k,p in enumerate(chord[:3]):
                note(base-.08,p,beats*b+.57,.061,'pad',[-.6,.6,0][k])
            for i,k in enumerate([0,2,1,2,3,2] if bar%2 else [0,1,2,1,2,1]):
                note(slot(i),chord[k],1.28,.116,'harp',.47 if i%2 else -.42)
    # Circular convolution preserves the room tail across the loop boundary.
    dry=song.copy()
    for ch in range(2):
        t=np.arange(R*2)/R
        impulse=rng.normal(size=len(t))*np.exp(-t*(5 if fun else 3))
        impulse[:int(.025*R)]=0
        impulse=sosfilt(butter(2,4500,fs=R,output='sos'),impulse)
        impulse*= (.16 if fun else .24)/np.linalg.norm(impulse)
        wet=fftconvolve(dry[:,ch],impulse.astype('f'))
        song[:,ch]+=wet[:len(song)]
        song[:len(wet)-len(song),ch]+=wet[len(song):]
        song[:,ch]+=np.roll(dry[:,1-ch],round(b*.75*R))*(.075 if fun else .13)
    song=np.tanh(song*.21/np.std(song))
    song*=.84/np.max(np.abs(song))
    subprocess.run(['ffmpeg','-loglevel','error','-y','-f','f32le','-ar',str(R),'-ac','2','-i','-','-c:a','libvorbis','-q:a','5',str(out/(name+'.ogg'))],input=song.astype('<f4').tobytes(),check=True)
