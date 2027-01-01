"""Check one sustained, isolated flag defense. The carrier must lose the flag without scoring."""
import re


def at_base(w,home):
    return (w.get('map_name')=='metin2_map_t4' and w.get('secure') and w.get('terrain_loaded')
            and w.get('revival_town') is True and w.get('revival_confirmed')==1
            and not w.get('death_modal',True) and not w.get('combat_dead',True)
            and w.get('combat_hp',0)>0 and w.get('flag_color')==0
            and (w.get('local_x'),w.get('local_y'))==home)


def audit(result,channel):
    def require(test):
        if not test:
            raise ValueError('unconfirmed flag defense')
    require(result['participants']==2 and result['returned'] and result['arena']['map_name']=='metin2_map_t4')
    require(channel.count('WarMap +m ')==2 and 'WarMap +o ' not in channel)
    instances=re.findall(r'CreateMap id\((\d+) vs (\d+)\), type\(2\), map\(111\)',channel)
    require(len(instances)==1)
    guard,visitor=sorted(instances[0],key=int)
    require(guard!=visitor and 'GuildWarScore Set ' not in channel and 'WarMap::CheckScore end score' not in channel)
    d=result['defense']
    require(d['revivals']==1 and d['damage_packets']>=3 and d['flag_color_at_death']==0
            and d['hp_at_death']==0 and d['hp_after']>0)
    strikes=[e for e in result['events'] if e.startswith(('SCORE ','STRIKE ','CLOSED '))]
    require(strikes==[f'STRIKE {i+1}' for i in range(len(strikes)-1)]+['CLOSED 0'])
    require(len(strikes)-1>=d['damage_packets'])
    pickup=f'type 222 apply 0 {guard} flag '
    kill=f'WarMap::OnKill {guard} {visitor}'
    require(channel.count('WarMap::OnKill ')==1 and kill in channel)
    combat,_,after=channel.partition(kill)
    require(combat.count(pickup)==1 and combat.split(pickup)[1].count('CalcMeleeDamage RESULT')>=3)
    drop=re.search(r'WarMap::AddFlag \d+ \S+ id '+guard+r'\b',after)
    require(drop and 'do_restart: restart town' in after[drop.end():])
    require(pickup not in after[:drop.start()])
    return dict(defender=int(guard),carrier=int(visitor),strikes=len(strikes)-1,
                picked_up_again=pickup in after[drop.end():],
                dropped=True,returned_to_base=True,points=0)
