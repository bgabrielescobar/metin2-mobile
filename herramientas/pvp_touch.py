"""Use Android's reported control bounds for duel and battle QA actions."""
import math
import re

import world_live_smoke as world


def hold_attack(phone):
    phone.require_visible()
    panel = phone.state()
    try:
        x, y, width, height = panel['world_attack']
        sw, sh = panel['surface']
        if (not all(isinstance(a, (int, float)) and math.isfinite(a)
                    for a in (x, y, width, height, sw, sh))
                or not (width > 0 and height > 0 and x >= 0 and y >= 0 and
                        x + width <= sw + 1 and y + height <= sh + 1 and sw > sh > 0)):
            raise ValueError()
    except (KeyError, TypeError, ValueError, OverflowError):
        raise world.SmokeError('PVP_ATTACK_BOUNDS') from None
    sizes = re.findall(r'(?:Physical|Override) size:\s*(\d+)x(\d+)',
                       phone.command(['shell', 'wm', 'size']).stdout)
    if not sizes:
        raise world.SmokeError('PVP_DISPLAY')
    small, large = sorted(map(int, sizes[-1]))
    if large + 1 < sw or small + 1 < sh:
        raise world.SmokeError('PVP_DISPLAY_CHANGED')
    point = [str(round(x + width/2 + max(0, large-sw)/2)), str(round(y + height/2 + max(0, small-sh)/2))]
    phone.command(['shell', 'input', 'swipe', *point, *point, '1450'])
