"""Confirm warrior skills with a two-handed weapon on the private LAN."""
import json
import shutil
import subprocess
import sys

from offensive_live_smoke import SpinAccount, verify_rules
from skills_live_smoke import world


BASE_PROBE = world.run_probe


class GreatswordAccount(SpinAccount):
    mental_skill = 0

    def create_character(self, probe, host, auth_port, game_port, timeout):
        result = super().create_character(probe, host, auth_port, game_port, timeout)
        self.place_actor_fixture('enemy_dog', world.validate_actor_fixtures())
        if not self.fresh_created_in_this_run or self.selection_attempted or not self.fixture_applied:
            raise world.SmokeError('GREATSWORD_QA_NOT_COLD')
        _, login, stored, social, marker = self.owned_record()
        pid, aid = world.temporary_id(self.player_id), world.temporary_id(self.account_id)
        # Give only the owned, never-selected warrior a health reserve while it
        # waits for a natural attack, and equip the original Guja.
        guards = (
            "p.id=%d AND p.name='%s' AND p.level=5 AND p.job=0 AND p.playtime=0 "
            "AND p.skill_group=%d AND p.skill_point=4 AND a.id=%d AND a.login='%s' "
            "AND a.password='%s' AND a.social_id='%s' AND a.email='%s' "
            "AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1"
            % (pid, self.character_name, self.fixture_skill_groups['enemy_dog'], aid, login, stored, social, marker)
        )
        joins = ("player.player p JOIN account.account a ON a.id=p.account_id "
                 "JOIN player.player_index pi ON pi.pid1=p.id AND pi.id=a.id ")
        health = world.auth.rows(f"UPDATE {joins} SET p.random_hp=12000,p.hp=12000 "
                                 f"WHERE {guards}; SELECT ROW_COUNT();")
        item = world.auth.rows(
            "INSERT INTO player.item (owner_id,window,pos,count,vnum) "
            f"SELECT p.id,'EQUIPMENT',4,1,3000 FROM {joins} WHERE {guards} "
            "AND NOT EXISTS (SELECT 1 FROM player.item i WHERE i.owner_id=p.id AND i.window='EQUIPMENT' AND i.pos=4); "
            "SELECT ROW_COUNT();"
        )
        if health != [['1']] or item != [['1']]:
            raise world.SmokeError('GREATSWORD_QA_SETUP_FAILED')
        return result


def run_probe(probe, mode, host, auth_port, game_port, account, timeout):
    if mode != '--world':
        return BASE_PROBE(probe, mode, host, auth_port, game_port, account, timeout)
    account.owned_record()
    account.selection_attempted = True
    account.checkpoint()
    mode_flag = {0: '--greatsword-skills-test', 16: '--spirit-pulse-test',
                 17: '--mental-strike-test'}[account.mental_skill]
    args = [str(probe), mode_flag, host, str(auth_port), str(game_port), '0']
    response = subprocess.run(args, input=account.login+'\n'+account.password+'\n',
                              text=True, capture_output=True, timeout=timeout, cwd=world.GAME)
    data = json.loads(response.stdout)
    result = world.safe_probe(data, mode)
    for key in ('greatsword_stage', 'greatsword_vnum', 'learned', 'aura_confirmed', 'aura_mana_debit',
                'attack_grade_delta', 'spin_mana_debit', 'spin_hits', 'spin_damage'):
        result[key] = data.get(key)
    result['success'] &= response.returncode == 0 and data.get('greatsword_stage') == 'complete'
    return result


if __name__ == '__main__':
    for flag, skill in (('--pulse', 16), ('--strike', 17)):
        if flag in sys.argv:
            sys.argv.remove(flag)
            GreatswordAccount.mental_skill = skill
            GreatswordAccount.fixture_skill_groups = {'npc_vendor': 1, 'enemy_dog': 2}
    skill = GreatswordAccount.mental_skill
    recovery = any(arg == '--recover' or arg.startswith('--recover=') for arg in sys.argv[1:])
    if not recovery:
        verify_rules()
        if skill:
            rules = world.auth.rows(
                "SELECT szSPCostPoly,szCooldownPoly,setFlag,iMaxHit,dwTargetRange "
                f"FROM player.skill_proto WHERE dwVnum={skill};"
            )
            cost, hits = {16: ('60+120*k', '4'), 17: ('60+150*k', '8')}[skill]
            if rules != [[cost, '15', 'ATTACK,USE_MELEE_DAMAGE', hits, '0']]:
                raise world.SmokeError('MENTAL_SKILL_PUBLIC_RULES_CHANGED')
    if not skill:
        world.ACTOR_FIXTURES['enemy_dog'].update(x=483200, y=906200)
    world.TemporaryWorldAccount = GreatswordAccount
    world.run_probe = run_probe
    result = world.main()
    if not recovery:
        report = {0: 'hito61-greatsword-skills-live.json', 16: 'hito62-spirit-pulse-live.json',
                  17: 'hito64-mental-strike-live.json'}[skill]
        shutil.copyfile(world.PROJECT/'build/resultado-world-live.json', world.PROJECT/'build'/report)
    raise SystemExit(result)
