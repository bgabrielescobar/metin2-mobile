"""Read-only check of chat identifiers, pacing, and audio routing against local PC sources."""
import json
from pathlib import Path
import re
import zipfile

ROOT = Path(__file__).resolve().parents[1]


def read(path):
    return (ROOT / path).read_bytes().decode('latin1')


def check(value, label):
    if not value:
        raise ValueError('Chat contract mismatch: ' + label)


def compare(apk):
    ui = '../client/assets/root/'
    packet = read('../client-src/src/UserInterface/Packet.h')
    chat = read(ui + 'uichat.py')
    server = read('../server-src/src/game/input_main.cpp')
    client = read('compartido/src/GameClient.cpp')
    private = read('compartido/src/WhisperClient.inc')
    channels = re.findall(r'^\s*CHAT_TYPE_(\w+)\s*,', packet.split('enum EChatType')[1].split('};')[0], re.M)
    ids = {name: channels.index(name) for name in ('TALKING', 'PARTY', 'GUILD', 'SHOUT')}
    check(ids['TALKING'] == 0 and 'channel=0,bool war=false' in client, 'map')
    for name in ('PARTY', 'GUILD', 'SHOUT'):
        check(name.title() + 'Channel=' + str(ids[name]) in client, name)
    headers = re.findall(r'constexpr uint16_t\s+(?:CHAT|WHISPER)\s*=\s*(0x[\da-fA-F]+)', packet)
    check(len(headers) == 4 and headers[0] in client and headers[1] in private
          and all('header==' + tag in client for tag in headers[2:]), 'chat and whisper packets')
    check('self.lastShoutTime + 15' in chat and 'passes_per_sec * 15' in server
          and 'lastShout+std::chrono::seconds(15)' in client, 'shout delay')
    check('GetMapIndex() != ' in server and 'SendShout(chatbuf, ch->GetEmpire())' in server,
          'server map and shout routing')
    game = read(ui + 'game.py')
    music = read(ui + 'musicinfo.py')
    audio = read('plataformas/android/java/dev/metin2local/portable/GameAudio.java')
    mobile = read('plataformas/android/GameAudioUi.inc')
    check('net.GetFieldMusicFileName()' in game and 'game.World().music' in mobile, 'field track')
    check('snd.SetMusicVolume(' in game and 'snd.SetSoundVolume(' in game
          and 'volume * musicGain' in audio and 'effectsGain * balance.left' in audio and 'effectsGain * balance.right' in audio, 'separate gains')
    tracks = {}
    with zipfile.ZipFile(apk) as pack:
        for key in ('loginMusic', 'selectMusic', 'METIN2THEMA'):
            name = re.search(r'^' + key + r'\s*=\s*"([^"]+)"', music, re.M)[1].lower()
            check(name in (audio if key == 'METIN2THEMA' else mobile), name)
            info = pack.getinfo('assets/audio/music/' + name)
            check(info.file_size > 0 and info.compress_type == zipfile.ZIP_STORED, 'stream ' + name)
            tracks[key] = name
        notification = pack.getinfo('assets/audio/sfx/999.wav')
        check(notification.file_size > 44 and notification.compress_type == zipfile.ZIP_STORED, 'private alert')
    return dict(channels=ids, headers=headers, shout_seconds=15, tracks=tracks, separate_gains=True,
                private_notice_clip=999)


if __name__ == '__main__':
    import argparse
    parser = argparse.ArgumentParser()
    parser.add_argument('apk', type=Path)
    print(json.dumps(compare(parser.parse_args().apk), indent=2))
