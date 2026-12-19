"""Generate the Run++ sound effects with soft attacks and tapered tails."""
from pathlib import Path
import numpy as np
from scipy.io import wavfile

rate = 44100
out = Path(__file__).resolve().parents[1] / 'assets/audio'
# (start time, starting Hz, ending Hz, duration, relative level)
effects = {
    'coin': [(0, 659, 659, .15, .84), (.067, 988, 988, .19, .72)],
    'powerup': [(i*.075, f, f, .25, 1) for i, f in enumerate([392, 494, 587, 784])],
    'fever': [(i*.066, f, f, .26, 1) for i, f in enumerate([440, 554, 659, 880, 1109])],
    'spring': [(0, 310, 830, .24, 1), (.12, 590, 880, .18, .4)],
    'jump': [(0, 330, 630, .17, 1)],
    'double_jump': [(0, 440, 700, .12, 1), (.072, 590, 880, .15, .75)],
    'stomp': [(0, 395, 178, .18, 1), (.046, 520, 392, .15, .45)],
    'slam': [(0, 294, 130, .22, 1), (.01, 440, 196, .16, .42)],
    'shield_break': [(0, 880, 784, .17, .85), (.064, 587, 554, .21, 1), (.14, 440, 392, .2, .92)],
    'game_over': [(i*.144, f, f, .36, 1-i*.065) for i, f in enumerate([587, 494, 440, 392])],
}

for name, notes in effects.items():
    samples = np.zeros(max(round(at*rate)+round(length*rate) for at, _, _, length, _ in notes))
    for at, start, end, length, gain in notes:
        t = np.arange(round(length*rate))/rate
        # Integrate a glide that settles on its final pitch.
        phase = 2*np.pi*(end*t + (start-end)*length*(1-(1-t/length)**3)/3)
        tone = np.sin(phase)+.17*np.sin(2*phase)*np.exp(-16*t)+.06*np.sin(3*phase)*np.exp(-24*t)
        env = np.sin(np.minimum(1,t/.009)*np.pi/2)**2 * np.cos(t/length*np.pi/2)**2
        offset = round(at*rate)
        samples[offset:offset+len(t)] += gain*tone*env
    rms = .092 if name in ('coin', 'stomp') else .11
    samples *= min(.36/max(abs(samples)), rms/np.std(samples))
    wavfile.write(out/(name+'.wav'),rate,np.round(samples*32767).astype('<i2'))
