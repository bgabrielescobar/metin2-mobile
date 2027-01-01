"""One isolated Android field scenario per process, with separate evidence."""
import argparse
import json
import os
import re
import runpy
import sys

import world_live_smoke as world
from paired_queries import paired_queries
from qa_read_retry import RetryReads

SCENARIOS = {
    **{name: ('arena_war', ['--mode',name]) for name in ('full','fight','counter','guarded','hud','siege')},
    'duel': ('duel', []),
    'rematch': ('duel', ['--rematch']),
    'town': ('duel', ['--town']),
    'crosschat': ('cross_chat', []),
    'reply': ('quest_reply', []),
    'journal': ('quest_journal', ['--phone']),
    'attributes': ('attributes', ['--phone']),
    'pets': ('companion', []),
    'training': ('training', []),
    'auto': ('training', ['--auto-tools']),
    'craft': ('workshop', ['--batch-recipe', '50816', '--budget']),
    'refine': ('workshop', ['--scroll']),
    **{name: ('professions', ['--site', name])
       for name in ('river', 'north', 'south', 'east', 'west', 'center')},
}


def audit_battle(folder):
    """Pair the completed Android report with the channel slice from this run."""
    from battle_audit import verify_finish
    from arena_war_live_smoke import board_sample
    report=json.loads((folder/'result.json').read_bytes())
    game=report['results']['android_world']
    log=(folder/'channel99.log').read_text(encoding='utf8')
    result=verify_finish(report,log,game['guild_id'])
    for score in (0,1,9,50,99):
        label=f'point-{score}' if score else 'opening'
        sample=game['boards'][label]
        panel=dict(surface=sample['surface'],war_board=sample['box'],war_goal=sample['goal'],
                   war_ours=sample['ours'],war_theirs=sample['theirs'],war_carrier=sample['carrier'])
        if not board_sample(panel,100,score):
            raise ValueError('invalid battle HUD sample')
    result['verified_boards']=[0,1,9,50,99]
    (folder/'audit.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf8')


def main():
    parser = argparse.ArgumentParser(allow_abbrev=False)
    parser.add_argument('--case', choices=SCENARIOS, required=True)
    parser.add_argument('--report-folder', required=True)
    parser.add_argument('--qa-folder', required=True)
    args, rest = parser.parse_known_args()
    if (os.getenv('COMPOSE_PROJECT_NAME'), os.getenv('COMPOSE_FILE')) != ('m2qa269', 'compose.qa269.yaml'):
        parser.error('Se requiere el entorno de pruebas aislado.')
    for name in (args.report_folder, args.qa_folder):
        if not re.fullmatch(r'qa[0-9]+[a-z]?', name):
            parser.error('Invalid QA directory')
    path = args.report_folder + '/' + args.case
    apk = world.PROJECT/'build'/args.qa_folder/'Metin2-Base-Android.apk'
    if not apk.is_file():
        parser.error('Missing QA package')
    original = world.main

    def isolated_main():
        class Phone(RetryReads, world.PhoneWorld):
            startup_timeout = 90
            qa_apk = apk
            report_name = path + '/result.json'
            capture_folder = world.PROJECT/'build'/path

        Phone.capture_folder.mkdir(parents=True, exist_ok=False)
        world.PhoneWorld = Phone
        with paired_queries():
            status=original()
        if status==0 and args.case=='full':
            try:
                audit_battle(Phone.capture_folder)
            except (OSError,ValueError,KeyError,TypeError):
                print('Falta validar el cierre de la batalla. Revisa result.json y channel99.log.',file=sys.stderr)
                return 1
        return status

    module, options = SCENARIOS[args.case]
    world.main = isolated_main
    sys.argv[1:] = [*options, *rest]
    runpy.run_module(module + '_live_smoke', run_name='__main__')


if __name__ == '__main__':
    main()
