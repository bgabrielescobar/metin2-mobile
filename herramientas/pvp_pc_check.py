"""Read the supplied PC and server sources and verify the duel and war conventions."""
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]


def read(path):
    return (ROOT / path).read_bytes().decode('latin1')


def require(ok, label):
    if not ok:
        raise ValueError('PvP check failed: ' + label)


def check():
    pc = '../client-src/src/UserInterface/'
    server = '../server-src/src/game/'
    packet = read(pc + 'Packet.h')
    network = read(pc + 'PythonNetworkStreamPhaseGame.cpp')
    target = read('../client/assets/root/uitarget.py')
    game = read('compartido/src/GameClient.cpp')
    mobile = read('plataformas/android/GameResources.cpp')
    score = read('compartido/src/SocialClient.inc')
    require(re.search(r'PVP\s*=\s*0x0414;', packet) and 'header==0x0414' in game, 'packet')
    fields = re.findall(r'(uint\d+_t)\s+(\w+);', packet.split('typedef struct packet_pvp')[1].split('}')[0])
    require([name for _, name in fields] == ['header','length','dwVIDSrc','dwVIDDst','bMode'], 'PVP fields')
    size = sum(int(re.search(r'\d+', kind)[0]) // 8 for kind, _ in fields)
    require(size == 13 and 'source=Read32(packet+4),destination=Read32(packet+8)' in game, 'PVP offsets')
    phases = re.findall(r'^\s*PVP_MODE_(\w+),', packet, re.M)
    require(phases == ['NONE','AGREE','FIGHT','REVENGE'], 'PVP modes')
    for phase, handler in zip(phases, ('RemovePVPKey','RememberChallengeInstance','InsertPVPKey','RememberRevengeInstance')):
        body = network.split('case PVP_MODE_' + phase + ':')[1].split('break;')[0]
        require(handler in body, phase)
    require(all(key in game for key in ('packet[12]==2?DuelState::Fighting','packet[12]==0?DuelState::None',
            'destination!=world.vid?DuelState::Requested','packet[12]==3?DuelState::Revenge:DuelState::Challenge')), 'direction')
    require(all('self.buttonDict[self.BTN_' + btn + '].SetEvent(ui.__mem_func__(self.OnPVP))' in target
                for btn in ('FIGHT','ACCEPT_FIGHT','AVENGE')), 'action binding')
    require('"/pvp %d"' in target and '"/pvp "+std::to_string(vid)' in game and
            'game.RequestDuel(actor->vid)' in mobile, 'request')
    require('GuildWarPoint.dwGainGuildID, GuildWarPoint.dwOpponentGuildID, GuildWarPoint.lPoint' in network and
            'a==social.guildId?it->second.ours:it->second.theirs' in score and 'score=Signed32(p+13)' in score,
            'war score')
    rows = re.findall(r'\{\s*(11[01]),\s*0,\s*100,\s*50,\s*0,\s*(\d+)\s*\}', read(server + 'constants.cpp'))
    require(rows == [('110','100'), ('111','10')], 'default goals')
    require('SendGuildWarScore(dwKillerGuild, dwDeadGuild, 1, ch->GetLevel())' in read(server + 'war_map.cpp'),
            'point per kill')
    return dict(header='0x0414', packet_bytes=size, modes=phases, actions=['request','accept','revenge'],
                default_goals={key:int(value) for key,value in rows}, battle_points_per_kill=1)


if __name__ == '__main__':
    print(json.dumps(check(), indent=2))
