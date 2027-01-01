"""Package the existing game audio and original class attack cues."""

import hashlib
import json
from pathlib import Path
import re
import struct
import wave
from zipfile import ZIP_STORED

from class_skill_audio import RELEASE_SOUND_BASE


CLIENT = Path(__file__).resolve().parents[2] / 'client'
SOUND_PACKS = ('sound_m', 'sound2', 'Sound', 'patch2')
SKILLS = ('geomgyeong', 'jeongwi', 'cheongeun', 'palbang', 'gigongcham', 'gyeoksan')
BUFF_SCRIPTS = (
    (1, 'assassin', {49: 'gyeonggong'}),
    (2, 'sura', {63: 'gwigeom', 64: 'gongpo', 65: 'jumagap', 79: 'heuksin'}),
    (3, 'shaman', {94: 'hosin_me', 95: 'boho_me', 96: 'gicheon_me',
                   109: 'jeongeop_me', 110: 'kwaesok_me', 111: 'jeungryeok_me'}),
)
OFFENSIVE_PREP_SCRIPTS = (
    (1, 'assassin', {31: 'amseup', 48: 'hwajo'}),
    (2, 'sura', {61: 'swaeryeong', 76: 'maryeong'}),
    (3, 'shaman', {91: 'bipabu', 106: 'noejeon'}),
)
OFFENSIVE_RELEASE_FILES = {
    31: 'sound/pc/assassin/skill/amseup.wav',
    48: 'sound/pc/assassin/skill/hwajo_shot.wav',
    61: 'sound/pc/sura/skill/swaeryeong_explo.wav',
    76: 'sound/pc/sura/skill/maryeong_eff.wav',
    91: 'sound/pc/shaman/skill/bipa_s.wav',
    106: 'sound/pc/shaman/skill/noejeon_eff.wav',
}
OFFENSIVE_ARRIVAL_FILES = {
    76: 'sound/pc/sura/skill/maryeong_explo.wav',
    81: 'sound/pc/sura/skill/geomhwan_explo.wav',
    91: 'sound/pc/shaman/skill/bipa_explo.wav',
    106: 'sound/pc/shaman/skill/noejeon_explo.wav',
}
ARRIVAL_SOUND_BASE = 400
MUSIC = ('login_window.mp3', 'characterselect.mp3', 'enter_the_east.mp3',
         'back_to_back.mp3', 'm2bg.mp3')
FIRST_SAMPLE = 8  # Tocón and Golpe de espada use IDs 0 through 7.


def sound_file(name):
    for pack in SOUND_PACKS:
        source = CLIENT / 'assets' / pack / name
        if source.is_file():
            return source
    raise FileNotFoundError(name)


def soundpool_sample(name):
    source = sound_file(name)
    with wave.open(str(source)) as clip:
        decoded_bytes = clip.getnchannels() * 2 * clip.getnframes()
        if (clip.getnchannels() not in (1, 2) or clip.getsampwidth() not in (1, 2)
                or not 0 < decoded_bytes <= 1024 * 1024):
            raise ValueError(f'El efecto no cabe en SoundPool: {source}')
    return source


def sound_cues(script):
    source = script.read_text(encoding='utf-8-sig')
    rows = re.findall(r'^SoundData\d+\s+([\d.]+)\s+"([^"]+)"\s*$', source, re.M)
    count = re.search(r'^SoundDataCount\s+(\d+)', source, re.M)
    if not count or len(rows) != int(count[1]):
        raise ValueError(f'Guion de audio incompleto: {script}')
    return sorted((float(time), name.lower().replace('\\', '/')) for time, name in rows)


def pc_sound_time(time):
    # AudioLib/Type.cpp quantizes MSS times to float32 frame indices at 60 FPS.
    f32=lambda value:struct.unpack('<f',struct.pack('<f',value))[0]
    return int(f32(f32(time)/f32(1/60)))/60


def whisper_chime():
    import io,math,struct,wave
    output=io.BytesIO()
    rate=24000
    with wave.open(output,'wb') as wav:
        wav.setparams((1,2,rate,0,'NONE','not compressed'))
        samples=[]
        for i in range(rate//4):
            t=i/rate
            tone=0.
            for start,hz in ((0.,740.),(.065,988.)):
                age=t-start
                if age>=0:
                    tone+=math.sin(math.tau*hz*age)*min(1.,age/.006)*math.exp(-22*age)
            samples.append(int(6200*tone*min(1.,(.25-t)/.018)))
        wav.writeframes(struct.pack('<%dh'%len(samples),*samples))
    return output.getvalue()


def package_game_audio(archive):
    samples = {}
    files = {}
    cues = {}
    substitutions = []

    def ninja_voice(animation, time, requested, alternate):
        # Resolve only these two missing PC2 voices. Defer extra IDs so all
        # other animation samples retain their existing numbers.
        try:
            return add_sample(requested)
        except FileNotFoundError:
            substitutions.append(dict(animation=animation, time=time, requested=requested, source=alternate))
            return None

    def add_sample(name):
        if name not in samples:
            source = soundpool_sample(name)
            sample = FIRST_SAMPLE + len(samples)
            samples[name] = sample
            files[f'sfx/{sample}.wav'] = source
        return samples[name]

    add_sample('sound/common/hit/hit_sword_2.wav')
    for race, pack, pc in ((0, 'sound_m', 'pc'), (4, 'sound2', 'pc2')):
        base = CLIENT / 'assets' / pack / 'sound' / pc / 'warrior'
        scripts = {clip: base / 'skill' / f'{clip}.mss' for clip in SKILLS}
        for folder, animation in (('onehand_sword', 'attack'), ('twohand_sword', 'attack_twohand')):
            for step in range(1, 5):
                clip = animation if step == 1 else f'{animation}{step}'
                scripts[clip] = base / folder / f'combo_{step:02}.mss'
        for clip, script in scripts.items():
            cues[f'{race}/{clip}'] = [(time, add_sample(name)) for time, name in sound_cues(script)]

    for race, pack, pc in ((2, 'sound_m', 'pc'), (6, 'sound2', 'pc2')):
        base = CLIENT / 'assets' / pack / 'sound' / pc / 'sura' / 'onehand_sword'
        for step in range(1, 5):
            clip = 'attack' if step == 1 else f'attack{step}'
            cues[f'{race}/{clip}'] = [(time, add_sample(name)) for time, name in sound_cues(base / f'combo_{step:02}.mss')]

    for race, pack, pc in ((1, 'sound_m', 'pc'), (5, 'sound2', 'pc2')):
        base = CLIENT / 'assets' / pack / 'sound' / pc / 'assassin' / 'onehand_sword'
        for step in range(1, 8):
            clip = 'attack' if step == 1 else f'attack{step}'
            cues[f'{race}/{clip}'] = [(time, add_sample(name)) for time, name in sound_cues(base / f'combo_{step:02}.mss')]

    for race, pack, pc in ((1, 'sound_m', 'pc'), (5, 'sound2', 'pc2')):
        base = CLIENT / 'assets' / pack / 'sound' / pc / 'assassin' / 'dualhand_sword'
        for step in range(1, 9):
            clip = 'attack_dagger' if step == 1 else f'attack_dagger{step}'
            cue = cues[f'{race}/{clip}'] = []
            for time, name in sound_cues(base / f'combo_{step:02}.mss'):
                if (race, step, name) == (5, 7, 'sound/pc2/assassin/dualhand_sword/combo7.wav'):
                    sample = ninja_voice('5/attack_dagger7', time, name, 'sound/pc2/assassin/onehand_sword/combo7.wav')
                else:
                    sample = add_sample(name)
                cue.append((time, sample))

    for race, pack, pc in ((1, 'sound_m', 'pc'), (5, 'sound2', 'pc2')):
        script = CLIENT / 'assets' / pack / 'sound' / pc / 'assassin/bow/attack.mss'
        cue = cues[f'{race}/attack_bow'] = []
        for time, name in sound_cues(script):
            if (race, name) == (5, 'sound/pc2/assassin/bow/attack1.wav'):
                sample = ninja_voice('5/attack_bow', time, name, 'sound/pc2/assassin/bow/attack.wav')
            else:
                sample = add_sample(name)
            cue.append((time, sample))

    for race,pack,pc in ((1,'sound_m','pc'),(5,'sound2','pc2')):
        script=CLIENT/'assets'/pack/'sound'/pc/'assassin/bow/run.mss'
        cues[f'{race}/run_bow']=[(pc_sound_time(time),add_sample(name)) for time,name in sound_cues(script)]

    for offset, pack, pc in ((0, 'sound_m', 'pc'), (4, 'sound2', 'pc2')):
        for job, family, scripts in BUFF_SCRIPTS:
            base = CLIENT / 'assets' / pack / 'sound' / pc / family / 'skill'
            for skill_id, script in scripts.items():
                cues[f'{offset + job}/{skill_id}'] = [(time, add_sample(name))
                                                      for time, name in sound_cues(base / f'{script}.mss')]

    for offset, pack, pc in ((0, 'sound_m', 'pc'), (4, 'sound2', 'pc2')):
        for job, family, scripts in OFFENSIVE_PREP_SCRIPTS:
            base = CLIENT / 'assets' / pack / 'sound' / pc / family / 'skill'
            for skill_id, script in scripts.items():
                excluded = {OFFENSIVE_RELEASE_FILES[skill_id]}
                if skill_id == 106:
                    excluded.add('sound/pc/shaman/skill/noejeon_explo.wav')
                prep = [(time, add_sample(name)) for time, name in sound_cues(base / f'{script}.mss')
                        if name not in excluded]
                if prep:
                    cues[f'{offset + job}/prep_{skill_id}'] = prep

    for track in MUSIC:
        files[f'music/{track}'] = CLIENT / 'bgm' / track
    for race, pack, pc in ((2,'sound_m','pc'),(6,'sound2','pc2')):
        base=CLIENT/'assets'/pack/'sound'/pc/'sura'/'skill'
        swirl=sound_cues(base/'yonggwon.mss')
        if any(sound_cues(base/f'yonggwon_{grade}.mss')!=swirl for grade in (2,3,4)):
            raise ValueError('Dragon Swirl sound cues differ by grade')
        cues[f'{race}/yonggwon']=[(time,add_sample(name)) for time,name in swirl]
        flame=sound_cues(base/'hwayeom.mss')
        if any(sound_cues(base/f'hwayeom_{grade}.mss')!=flame for grade in (2,3,4)):
            raise ValueError('Flame Strike sound cues differ by grade')
        cues[f'{race}/hwayeom']=[(time,add_sample(name)) for time,name in flame]
    for race, pack, pc in ((2,'sound_m','pc'),(6,'sound2','pc2')):
        base=CLIENT/'assets'/pack/'sound'/pc/'sura'/'skill'
        spirit=sound_cues(base/'muyeong.mss')
        if any(sound_cues(base/f'muyeong_{grade}.mss')!=spirit for grade in (2,3,4)):
            raise ValueError('Flame Spirit sound cues differ by grade')
        cues[f'{race}/78']=[(time,add_sample(name)) for time,name in spirit]
    impact=sound_cues(CLIENT/'assets/sound_m/sound/pc/sura/effect/muyeong_blow.mss')
    if len(impact)!=1 or impact[0][0]!=0.:
        raise ValueError('Flame Spirit impact sound cue changed')
    cues['2/muyeong_blow']=[(0.,add_sample(impact[0][1]))]
    for race, pack, pc in ((2,'sound_m','pc'),(6,'sound2','pc2')):
        base=CLIENT/'assets'/pack/'sound'/pc/'sura'/'skill'
        spirit_strike=sound_cues(base/'tusok.mss')
        if any(sound_cues(base/f'tusok_{grade}.mss')!=spirit_strike for grade in (2,3,4)):
            raise ValueError('Spirit Strike sound cues differ by grade')
        cues[f'{race}/prep_80']=[(time,add_sample(name)) for time,name in spirit_strike]
    for race, pack, pc, first in ((2,'sound_m','pc','mahwan_2'),(6,'sound2','pc2','mahwan')):
        base=CLIENT/'assets'/pack/'sound'/pc/'sura'/'skill'
        dark_orb=sound_cues(base/f'{first}.mss')
        if any(sound_cues(base/f'mahwan_{grade}.mss')!=dark_orb for grade in (2,3,4)):
            raise ValueError('Dark Orb sound cues differ by grade')
        cues[f'{race}/prep_81']=[(time,add_sample(name)) for time,name in dark_orb]
    orb_impact=CLIENT/'assets/sound_m/sound/pc/sura/effect/geomhwangyeok_blow.mss'
    if sound_cues(orb_impact)!=[(0.,OFFENSIVE_ARRIVAL_FILES[81])]:
        raise ValueError('Dark Orb impact sound cue changed')
    for race, pack, pc in ((2, 'sound_m', 'pc'), (6, 'sound2', 'pc2')):
        base = CLIENT / 'assets' / pack / 'sound' / pc / 'sura/skill'
        dispel = sound_cues(base / 'pabeop.mss')
        if any(sound_cues(base / f'pabeop_{grade}.mss') != dispel for grade in (2, 3, 4)):
            raise ValueError('Dispel sound cues differ by grade')
        cues[f'{race}/prep_66'] = [(time, add_sample(name)) for time, name in dispel]
    # Only the ungraded impact MSE has a corresponding PC sound script.
    dispel_impact = CLIENT / 'assets/sound_m/sound/pc/sura/effect/pabeopsul_blow.mss'
    cues['2/pabeopsul_blow'] = [(time, add_sample(name)) for time, name in sound_cues(dispel_impact)]
    for race, pack, pc in ((0, 'sound_m', 'pc'), (4, 'sound2', 'pc2')):
        base = CLIENT / 'assets' / pack / 'sound' / pc / 'warrior/skill'
        for clip in ('samyeon', 'tanhwan'):
            for suffix in ('', '_2', '_3', '_4'):
                name = clip + suffix
                cues[f'{race}/{name}'] = [(pc_sound_time(t), add_sample(sample))
                                           for t, sample in sound_cues(base / (name+'.mss'))]
    for race, pack, pc in ((3, 'sound_m', 'pc'), (7, 'sound2', 'pc2')):
        base = CLIENT / 'assets' / pack / 'sound' / pc / 'shaman/skill'
        for clip in ('yongpa', 'paeryong', 'byeorak', 'pokroe'):
            for suffix in ('', '_2', '_3', '_4'):
                name = clip + suffix
                cues[f'{race}/{name}'] = [(pc_sound_time(t), add_sample(sample))
                                          for t, sample in sound_cues(base / (name+'.mss'))]
    for race, pack, pc in ((1, 'sound_m', 'pc'), (5, 'sound2', 'pc2')):
        base = CLIENT / 'assets' / pack / 'sound' / pc / 'assassin/skill'
        for name in ('gungsin', 'charyun', 'sangong', 'yeonsa', 'gwangyeok', 'dokgigung'):
            for suffix in ('', '_2', '_3', '_4'):
                script = base / (name + suffix + '.mss')
                # These two base-grade scripts are absent from the PC pack.
                if race == 1 and not suffix and name in ('sangong', 'dokgigung') and not script.exists():
                    continue
                cues[f'{race}/{name}{suffix}'] = [
                    (pc_sound_time(t), add_sample(sample)) for t, sample in sound_cues(script)]
    for replacement in substitutions:
        sequence = cues[replacement['animation']]
        index = sequence.index((replacement['time'], None))
        sequence[index] = (replacement['time'], add_sample(replacement['source']))
    manifest = {'animations': cues, 'files': {}, 'missing_samples': [], 'substitutions': substitutions}
    for key, catalog, base in (
        ('skill_releases', OFFENSIVE_RELEASE_FILES, RELEASE_SOUND_BASE),
        ('skill_arrivals', OFFENSIVE_ARRIVAL_FILES, ARRIVAL_SOUND_BASE),
    ):
        rows = []
        for skill_id, source in catalog.items():
            sample = base + skill_id
            path = f'sfx/{sample}.wav'
            if path in files:
                raise ValueError(f'Sample ID collision: {sample}')
            files[path] = soundpool_sample(source)
            rows.append([skill_id, sample])
        manifest[key] = rows
    for path, source in files.items():
        payload = source.read_bytes()
        archive.writestr(f'assets/audio/{path}', payload, compress_type=ZIP_STORED)
        manifest['files'][path] = hashlib.sha256(payload).hexdigest()
    if 'sfx/999.wav' in files:raise ValueError('Whisper sample ID collision')
    tone=whisper_chime()
    archive.writestr('assets/audio/sfx/999.wav',tone,compress_type=ZIP_STORED)
    manifest['files']['sfx/999.wav']=hashlib.sha256(tone).hexdigest()
    archive.writestr('assets/audio/manifest.json', json.dumps(manifest, indent=2) + '\n')
    return {'tracks': len(MUSIC), 'samples': len(files) + 1 - len(MUSIC), 'animations': len(cues),
            'skill_releases': len(OFFENSIVE_RELEASE_FILES), 'skill_arrivals': len(OFFENSIVE_ARRIVAL_FILES)}
