"""Export Golpe's original body, weapon and hit timings for both warriors."""
import json

from pulse_assets import PROJECT, generate_motion, package_offensive_motion

ROOT = PROJECT/'dependencias/golpe'
CLIP = 'gyeoksan'
EVENTS = [
    dict(impact=.997567, window=.2, radius=120., center=[0., -170., 50.]),
    dict(impact=1.046229, window=.2, radius=115., center=[0., -380., 50.]),
    dict(impact=1.090024, window=.2, radius=110., center=[0., -580., 50.]),
]


def package_strike(archive):
    return package_offensive_motion(archive, ROOT, CLIP, 'm2strike-v1', 'events', EVENTS, 'strike-manifest.json')


def generate():
    motion = generate_motion(ROOT, PROJECT/'build/strike-conversion64', CLIP, 2., dict(enumerate(EVENTS, 1)))
    manifest = dict(format='m2strike-v1', events=EVENTS, **motion)
    (ROOT/'manifest.json').write_text(json.dumps(manifest, indent=2)+'\n', encoding='utf-8')


if __name__ == '__main__':
    generate()
