"""Export the original animation for the server-resolved warrior skill Tocón."""
import json

from pulse_assets import PROJECT, generate_motion, package_offensive_motion

ROOT = PROJECT/'dependencias/tocon'
CLIP = 'daejin'
EVENT = dict(impact=1.240876, window=.3, radius=250., center=[0., 0., 0.], hit_processing=False)


def package_stomp(archive):
    return package_offensive_motion(archive, ROOT, CLIP, 'm2stomp-v1', 'event', EVENT, 'stomp-manifest.json')


if __name__ == '__main__':
    motion = generate_motion(ROOT, PROJECT/'build/stomp-conversion68', CLIP, 2., {2: EVENT})
    manifest = dict(format='m2stomp-v1', event=EVENT, **motion)
    (ROOT/'manifest.json').write_text(json.dumps(manifest, indent=2)+'\n', encoding='utf-8')
