"""Validate PC Sun and Moon Elixir switches using Android inventory controls."""
import argparse
import json
import os
import secrets
import subprocess
import time

import tower_normal as normal
from inventory_live_smoke import InventoryPhone

world=normal.world


class ElixirPhone(normal.Journey):
    def check_elixirs(self,account,report):
        roster=self.roster(account,60)
        if not roster['success'] or roster['occupied_slots']!=1:
            raise world.SmokeError('ELIXIR_ROSTER')
        account.selection_attempted=True
        account.checkpoint()
        self.tap('select_start')
        self.await_state(lambda p,s:s.get('world_entered') and s.get('secure') and
                         s.get('inventory_ready') and s.get('character_draws',0)>10,'ENTER',90)
        self.tap('world_inventory')
        self.await_state(lambda p,s:s.get('inventory_open'),'OPEN')
        for vnum in (72726,72730):
            for active in (1,0):
                before=self.state('world-state.json')
                item=InventoryPhone.item(before,vnum)
                if item['sockets'][0]==active or item['count']!=1:
                    raise world.SmokeError('ELIXIR_INITIAL')
                InventoryPhone.click_cell(self,item['cell'])
                self.await_state(lambda p,s:s.get('inventory_selected')==item['cell'],'SELECT')
                self.tap('inventory_action_0')
                self.await_state(lambda p,s:s.get('item_confirmation')==4,'DIALOG')
                self.capture('confirm-'+str(vnum)+'-'+str(active))
                self.tap('item_confirm')
                _,after=self.await_state(lambda p,s:not s.get('inventory_action_pending') and
                    s.get('inventory_actions_completed',0)>before['inventory_actions_completed'],'ACK')
                seen=InventoryPhone.item(after,vnum)
                if (seen['count']!=1 or seen['cell']!=item['cell'] or seen['sockets'][0]!=active
                        or seen['sockets'][2]!=item['sockets'][2] or seen['sockets'][1]<item['sockets'][1]
                        or after['inventory_action_timeouts'] or after['inventory_actions_rejected']):
                    raise world.SmokeError('ELIXIR_INVALID_ACK')
                report['changes'].append(dict(vnum=vnum,active=active,count=seen['count'],
                    used=seen['sockets'][1],capacity=seen['sockets'][2]))
                self.capture('item-'+str(vnum)+'-'+str(active))
                print('Confirmed',vnum,active,flush=True)
        self.tap('inventory_close')


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--run',type=int,required=True)
    args=parser.parse_args()
    if os.getenv('COMPOSE_PROJECT_NAME')!='m2qa269' or os.getenv('COMPOSE_FILE')!='compose.qa269.yaml':
        raise SystemExit('QA only')
    container=json.loads(subprocess.check_output(['docker','inspect','m2qa269-database-1']))[0]
    if '/var/lib/mysql' not in container['HostConfig']['Tmpfs'] or container['State']['Health']['Status']!='healthy':
        raise SystemExit('RAM server required')
    folder=normal.folder=world.PROJECT/'build/qa304'/('elixir'+str(args.run))
    folder.mkdir(exist_ok=False)
    normal.started=time.monotonic()
    report=normal.summary=dict(success=False,changes=[])
    phone=ElixirPhone(None,'emulator-5584',secrets.token_hex(16))
    phone.qa_apk=folder.parent/'Metin2-Base-Android.apk'
    try:
        phone.require_visible()
        report['apk_sha256']=phone.apk_sha256
        a=world.TemporaryWorldAccount.new()
        a.create()
        a.create_character(world.PROJECT/'build/windows/compartido/Release/m2_game_probe.exe',
                           json.loads((world.GAME/'network.json').read_bytes())['host'],11000,11011,60)
        normal.load_character(a,elixirs=True)
        phone.check_elixirs(a,report)
        report['success']=True
    except Exception as exc:
        report['error']=str(exc) if isinstance(exc,world.SmokeError) else type(exc).__name__
        raise
    finally:
        normal.save()
        if phone.owns_flag:
            report['gate_removed']=phone.close()
            normal.save()
