"""Prepare a differential test using the local client sources, never a second contact formula."""
from pathlib import Path
import sys
import zipfile

def between(src, first, after):
    start = src.index(first)
    return src[start:src.index(after, start)]

out = Path(sys.argv[1])
out.mkdir(exist_ok=True,parents=True)
pc = Path('../client-src/src')
math = (pc/'EterLib/GrpMath.h').read_text(encoding='latin1')
target = (pc/'GameLib/FlyTarget.cpp').read_text(encoding='latin1')
flight = (pc/'GameLib/FlyingInstance.cpp').read_text(encoding='latin1')
contact = [line.strip() for line in flight.splitlines() if 'if (square_distance_between_linesegment_and_point(' in line]
assert len(contact)==2 and contact[0]==contact[1]
(out/'pc_contact.inc').write_text(contact[0]+'\n')
(out/'pc_source.inc').write_text(target[target.index('#include "FlyTarget.h"'):]+'\n'+
    between(math,'inline float square_distance_between_linesegment_and_point','inline D3DXVECTOR3 * Vec3TransformQuaternionSafe'),encoding='latin1')
android = Path('plataformas/android')
game = Path('compartido/src/GameClient.cpp').read_text(encoding='utf8')
shots = (android/'DarkStrikeEffects.inc').read_text(encoding='utf8')
fx = (android/'LightningClawEffects.inc').read_text(encoding='utf8')
(out/'sample.inc').write_text(between(game,'GameActorPose GameClient::SampleActorAt','std::uint32_t GameClient::ServerTimeMs'))
(out/'android_source.inc').write_text(
    between(shots,'    struct ClassSkillFlight {','    static constexpr std::array<unsigned,9>')+
    between(shots,'    template<class Flight>\n    void FollowClassSkillTarget','    bool StartClassSkillProjectile')+
    between(shots,'    void AdvanceClassSkillFlight','    void UpdateClassSkillFlights')+
    between(fx,'    std::array<EffectView,3>','    void DrawLightningClawPrep')+
    between(fx,'    void DrawLightningClawFlight','    void UpdateLightningJumps'))
if len(sys.argv)>2:
    textures = out/'tracks'
    textures.mkdir(exist_ok=True)
    with zipfile.ZipFile(sys.argv[2]) as apk:
        for name in apk.namelist():
            if name.startswith('assets/effects/lightning-claw/') and name.endswith(('.dds','.m2effect')):
                (textures/Path(name).name).write_bytes(apk.read(name))
