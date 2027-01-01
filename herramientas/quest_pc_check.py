"""Compare the local PC and mobile quest contracts without running the server."""
from pathlib import Path
import json
import re

ROOT = Path(__file__).resolve().parents[1]


def source(name):
    # Contract identifiers use ASCII even in the legacy client files.
    return (ROOT / name).read_bytes().decode('latin1')


def require(condition, field):
    if not condition:
        raise ValueError('Quest contract mismatch: ' + field)


def compare():
    ui = '../client/assets/root/'
    pc = '../client-src/src/UserInterface/'
    quests = '../server/share/locale/english/quest/'
    char = source(ui + 'uicharacter.py')
    packet = source(pc + 'Packet.h')
    network = source(pc + 'PythonNetworkStreamPhaseGame.cpp')
    mobile = source('compartido/src/GameClient.cpp')
    npc = source('compartido/src/NpcInteraction.cpp')
    commands = re.findall(r'"(\/stat [a-z]+)"', char)
    require(len(commands) == 4 and commands == re.findall(r'"(\/stat [a-z]+)"', mobile), 'attributes')
    require('quest.GetQuestIndex(' in char and 'uiquestnavigation.open_quest(questIndex' in char,
            'journal selection')
    navigation = source(ui + 'uiquestnavigation.py')
    require('(-2147483648+identity) if info else identity' in navigation and
            'std::uint32_t(id)|(details?0x80000000u:0u)' in mobile, 'quest details flag')

    # Compare the seven optional fields read by RecvQuestInfoPacket in wire order.
    names = re.findall(r'QUEST_SEND_(\w+)\s*=\s*1\s*<<\s*(\d+)', packet)
    require(names == list(zip('IS_BEGIN TITLE CLOCK_NAME CLOCK_VALUE COUNTER_NAME COUNTER_VALUE ICON_FILE'.split(),
                              '0123456')), 'journal flags')
    widths = [1]
    for label in ('Title', 'ClockName', 'CounterName', 'IconFileName'):
        match = re.search(r'char\s+sz' + label + r'\[(\d+)\s*\+\s*1\]', network)
        require(match is not None, label)
        widths.append(int(match[1]) + 1)
        if label in ('ClockName', 'CounterName'):
            require('int i' + label[:-4] + 'Value' in network, label + ' value')
            widths.append(4)
    require('QuestWidths[]={' + ','.join(map(str, widths)) + '}' in npc, 'journal widths')

    headers = {}
    for name in ('SCRIPT_ANSWER', 'SCRIPT_BUTTON', 'SCRIPT_SELECT_ITEM', 'QUEST_INPUT_STRING',
                 'QUEST_CANCEL', 'QUEST_INFO'):
        match = re.search(r'\b' + name + r'\s*=\s*(0x[\da-fA-F]+)', packet)
        require(match is not None, name)
        headers[name] = match[1]
        number = int(match[1], 16)
        if name in ('SCRIPT_SELECT_ITEM', 'QUEST_CANCEL'):
            length = 8 if name == 'SCRIPT_SELECT_ITEM' else 4
            prefix = ','.join(map(str, [number & 255, number >> 8, length, 0]))
            require('={' + prefix in mobile, name)
        elif name == 'QUEST_INFO':
            require('header==' + match[1] in mobile, name)
        else:
            require('.data(),' + match[1] + ')' in mobile, name)
    require(re.search(r'QUEST_INPUT_STRING_MAX_NUM\s*=\s*64\b', packet) and
            'szString[QUEST_INPUT_STRING_MAX_NUM+1]' in packet and
            'text.size()>64' in npc and 'std::array<unsigned char,69> packet' in mobile, 'text limit')
    require('input()' in source(quests + 'arena_manager.quest'), 'arena')
    require('SendSelectItemPacket(0)' in source(ui + 'uiselectitem.py') and
            'selected_item_cell == 0' in source(quests + 'guild_building_melt.quest') and
            '||!cell||cell>=270' in mobile, 'zero cell')
    return dict(commands=commands, journal_widths=widths, headers=headers,
                details_bit=31, text_limit_bytes=64, reserved_cell=0)


if __name__ == '__main__':
    print(json.dumps(compare(), indent=2))
