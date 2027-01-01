"""Synthesize short, original combat cues for the six class attacks."""
from io import BytesIO
from math import exp, expm1, pi, sin
from random import Random
from struct import pack
from typing import NamedTuple
import wave

SAMPLE_RATE = 24000
RELEASE_SOUND_BASE = 200


class Tone(NamedTuple):
    start: float
    length: float
    gain: float
    from_hz: float
    to_hz: float


class Noise(NamedTuple):
    start: float
    length: float
    gain: float
    low_hz: float
    high_hz: float


# Layered cuts, a bow snap and flame, a palm strike, then three spell textures.
RELEASE_SOUNDS = {
    31: (Noise(0, .13, .7, 940, 5500), Tone(.016, .08, .40, 430, 145),
         Tone(.020, .10, .23, 1670, 910)),
    48: (Tone(0, .09, .50, 620, 220), Noise(0, .055, .76, 1400, 8000),
         Noise(.033, .24, .76, 320, 2100), Tone(.034, .20, .17, 230, 107)),
    61: (Tone(.006, .15, .72, 181, 65), Noise(0, .095, .64, 420, 2700),
         Tone(.021, .13, .23, 405, 130)),
    76: (Tone(0, .32, .52, 183, 81), Tone(.021, .29, .29, 257, 92),
         Noise(.012, .20, .45, 190, 1120)),
    91: (Tone(0, .20, .42, 630, 890), Tone(.029, .26, .36, 945, 1320),
         Tone(.057, .25, .29, 1570, 1930), Noise(.009, .15, .34, 1400, 4100)),
    106: (Noise(0, .057, .73, 1550, 6900), Tone(.008, .145, .30, 1090, 370),
          Noise(.050, .064, .59, 2100, 7600), Noise(.12, .115, .40, 870, 4500)),
}


def render_release_sound(skill_id):
    layers = RELEASE_SOUNDS[skill_id]
    frames = round(max(layer.start + layer.length for layer in layers) * SAMPLE_RATE)
    signal = [0.0] * frames
    noise = Random(skill_id)
    for layer in layers:
        start = round(layer.start * SAMPLE_RATE)
        count = round(layer.length * SAMPLE_RATE)
        if isinstance(layer, Noise):
            fast_coeff = -expm1(-2 * pi * layer.high_hz / SAMPLE_RATE)
            slow_coeff = -expm1(-2 * pi * layer.low_hz / SAMPLE_RATE)
            fast = slow = 0.0
        for frame in range(count):
            t = frame / SAMPLE_RATE
            attack = min(1, t / .005)
            tail = min(1, (count - 1 - frame) / (SAMPLE_RATE * .014))
            envelope = attack * tail * exp(-3.0 * t / layer.length)
            if isinstance(layer, Tone):
                sweep = (layer.to_hz - layer.from_hz) / layer.length
                voice = sin(2 * pi * (layer.from_hz * t + .5 * sweep * t * t))
            else:
                raw = noise.uniform(-1, 1)
                fast += fast_coeff * (raw - fast)
                slow += slow_coeff * (raw - slow)
                voice = fast - slow
            signal[start + frame] += layer.gain * envelope * voice

    peak = max(abs(value) for value in signal)
    scale = 0.60 * 32767 / peak
    pcm = pack(f'<{frames}h', *(round(scale * value) for value in signal))
    buffer = BytesIO()
    with wave.open(buffer, 'wb') as wav:
        wav.setparams((1, 2, SAMPLE_RATE, frames, 'NONE', 'not compressed'))
        wav.writeframes(pcm)
    return buffer.getvalue()
