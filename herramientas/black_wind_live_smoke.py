"""Observe original enemies, Metin stones and ore veins in the second cities."""
import json
import shutil
import subprocess
import sys

from actor_models import actor_roster, actor_root
from portal_live_smoke import place_verified_character
import world_live_smoke as world


class BlackWindAccount(world.TemporaryWorldAccount):
    position=(395700, 856700, 3)
    probe='--black-wind-test'
    key_prefix='thief'
    result_file='hito50-black-wind-live.json'
    minimum_models=3
    map_name='metin2_map_a3'

    def create_character(self, probe, host, auth_port, game_port, timeout):
        created=super().create_character(probe,host,auth_port,game_port,timeout)
        place_verified_character(self,probe,self.position,self.map_name,timeout)
        return created


class SavagesAccount(BlackWindAccount):
    position=(345700, 833400, 3)
    probe='--savages-test'
    key_prefix='barbarian_'
    result_file='hito51-savages-live.json'


class WhiteOathAccount(BlackWindAccount):
    position=(395800, 882500, 3)
    probe='--white-oath-test'
    key_prefix='bk'
    result_file='hito52-white-oath-live.json'
    minimum_models=2


class MetinsAccount(BlackWindAccount):
    position=(367100, 831400, 3)
    probe='--metins-test'
    key_prefix='metinstone_'
    result_file='hito53-metins-live.json'
    minimum_models=1


class JayangOreAccount(BlackWindAccount):
    position=(340100,880600,3)
    probe='--jayang-veins-test'
    result_file='hito58-jayang-veins-live.json'
    minimum_models=1


class BokjungOreAccount(JayangOreAccount):
    position=(137200,267100,23)
    map_name='metin2_map_b3'
    probe='--bokjung-veins-test'
    result_file='hito58-bokjung-veins-live.json'


class BakraOreAccount(JayangOreAccount):
    position=(867600,221200,43)
    map_name='metin2_map_c3'
    probe='--bakra-veins-test'
    result_file='hito58-bakra-veins-live.json'


ORE_RACES={20047,20049,20050,20051,20052,20053,20054}
BASE_PROBE=world.run_probe


def run_probe(probe,mode,host,auth_port,game_port,account,timeout):
    if mode!='--world':
        return BASE_PROBE(probe,mode,host,auth_port,game_port,account,timeout)
    account.owned_record()
    account.selection_attempted=True
    account.checkpoint()
    completed=subprocess.run(
        [str(probe),account.probe,host,str(auth_port),str(game_port),'0'],
        input=account.login+'\n'+account.password+'\n',text=True,capture_output=True,
        timeout=timeout,cwd=world.GAME,
    )
    data=json.loads(completed.stdout)
    result=world.safe_probe(data,mode)
    races=data.get('enemy_races',[])
    models=json.loads((actor_root(world.PROJECT)/'manifest.json').read_bytes())
    active=actor_roster(models,account.map_name)
    ore_test=isinstance(account,JayangOreAccount)
    aliases={race:row['key'] for row in models['models'] if row['key'] in active for race in row['races']
             if (race in ORE_RACES if ore_test else row['key'].startswith(account.key_prefix))}
    if not isinstance(races,list) or any(type(race) is not int or race not in aliases for race in races):
        raise world.SmokeError('JAYANG_ENEMY_RACES_INVALID')
    hp=data.get('target_hp_percent')
    race=data.get('target_race')
    found={aliases[vnum] for vnum in races}
    result.update(enemy_races=races,models=sorted(found),target_race=race,target_hp_percent=hp)
    if (ore_test or isinstance(account,MetinsAccount)) and type(data.get('target_x')) is int and type(data.get('target_y')) is int:
        result['target_position']=[data['target_x'],data['target_y']]
    hp_valid=hp==-1 if ore_test else type(hp) is int and 0<hp<=100
    result['success'] &= (completed.returncode==0 and len(found)>=account.minimum_models and race in races and hp_valid)
    if ore_test:
        result['map_name']=account.map_name
        result['target_confirmed']=data.get('target_confirmed') is True
        result['success'] &= result['target_confirmed']
    return result


if __name__=='__main__':
    account_type=BlackWindAccount
    families={'--savages':SavagesAccount,'--white-oath':WhiteOathAccount,'--metins':MetinsAccount,
              '--jayang-veins':JayangOreAccount,'--bokjung-veins':BokjungOreAccount,'--bakra-veins':BakraOreAccount}
    selected=[argument for argument in sys.argv[1:] if argument in families]
    if len(selected)>1:
        raise SystemExit('Indica una sola familia de enemigos.')
    if selected:
        argument=selected[0]
        sys.argv.remove(argument)
        account_type=families[argument]
    world.TemporaryWorldAccount=account_type
    world.run_probe=run_probe
    result=world.main()
    if not any(arg=='--recover' or arg.startswith('--recover=') for arg in sys.argv):
        shutil.copyfile(world.PROJECT/'build/resultado-world-live.json',world.PROJECT/'build'/account_type.result_file)
    raise SystemExit(result)
