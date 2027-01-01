"""Capture the mobile theme through real QA navigation on a temporary account."""
import os
import subprocess
import sys
import time

from stability_live_smoke import StabilityPhone,world

OUT=world.PROJECT/'build/qa313'


class JadePhone(StabilityPhone):
    qa_apk=OUT/'Metin2-Base-Android.apk'
    report_name='qa313/ui.json'
    startup_timeout=90

    def shot(self,name):
        time.sleep(1.2)
        self.require_visible()
        png=subprocess.check_output([str(self.adb),'-s',self.serial,'exec-out','screencap','-p'],timeout=20)
        if not png.startswith(bytes.fromhex('89504e470d0a1a0a')):
            raise world.SmokeError('JADE_SCREENSHOT')
        (OUT/(name+'.png')).write_bytes(png)

    def prepare(self):
        super().prepare()
        state=self.state()
        if not state.get('user_bytes') and not state.get('password_bytes'):
            self.shot('acceso')

    def enter_world(self,account,timeout):
        roster=self.roster(account,timeout)
        if not roster['success'] or roster['occupied_slots']!=1:
            raise world.SmokeError('JADE_ROSTER')
        account.owned_record()
        self.shot('seleccion')
        account.selection_attempted=True
        account.checkpoint()
        self.start_world()
        self.wait(lambda:self.state('world-state.json').get('character_draws',0)>110,'JADE_HUD',45)
        self.shot('mundo')
        def switch(control,flag,label):
            self.tap(control)
            self.wait(lambda:self.state('world-state.json').get(flag),'JADE_'+flag.upper())
            self.shot(label)
        switch('character_button','character_open','estado')
        switch('character_tab_skills','skills_open','habilidades')
        learned=False
        if getattr(account,'qa_skill_fixture',False):
            self.tap('skill_train0')
            def learned_first():
                data=self.state('world-state.json')
                slots=data.get('doctrine_slots',[])
                return (data.get('skill_train_confirmed')==1 and data.get('skill_points')==3
                        and slots and slots[0]['level']==1 and not data.get('skill_pending'))
            self.wait(learned_first,'JADE_TRAIN')
            learned=True
            self.shot('aprendida')
        switch('character_quests','journal_open','misiones')
        for index in (1,2,0):
            self.tap('journal_filter_'+str(index))
            self.wait(lambda:self.state('world-state.json').get('journal_filter')==index,'JADE_FILTER')
        self.tap('character_tab_state')
        self.wait(lambda:self.state('world-state.json').get('character_open'),'JADE_RETURN_STATE')
        self.tap('character_close')
        self.wait(lambda:not self.state('world-state.json').get('character_open'),'JADE_CLOSE_STATE')
        self.tap('world_inventory')
        self.wait(lambda:self.state('world-state.json').get('inventory_open'),'JADE_BAG')
        self.shot('inventario')
        self.tap('inventory_close')
        self.wait(lambda:not self.state('world-state.json').get('inventory_open'),'JADE_CLOSE')
        self.open_world_menu()
        self.wait(self.menu_seconds,'JADE_MENU')
        self.shot('menu')
        self.tap('world_menu_resume')
        self.wait(lambda:not self.state().get('world_menu_open'),'JADE_RETURN')
        self.leave_world()
        self.wait(self.menu_closed_to_login,'JADE_EXIT')
        return dict(success=True,inventory=True,resume=True,logout=True,trained=learned,filters=[1,2,0],tabs=['estado','habilidades','misiones','estado'])


if __name__=='__main__':
    if os.environ.get('COMPOSE_PROJECT_NAME')!='m2qa269' or os.environ.get('COMPOSE_FILE')!='compose.qa269.yaml':
        raise SystemExit('Isolated server required')
    if '--wide16' in sys.argv:
        sys.argv.remove('--wide16')
        OUT=OUT/'16x9'
        OUT.mkdir(exist_ok=True)
        JadePhone.report_name='qa313/16x9/ui.json'
    else:
        # Only seed a newly created warrior in this run, before the first selection.
        from skills_live_smoke import SkillAccount
        class JadeWarrior(SkillAccount):
            def create_character(self,*args):
                result=super().create_character(*args)
                self.place_actor_fixture('npc_vendor',world.validate_actor_fixtures())
                return result
        world.TemporaryWorldAccount=JadeWarrior
    world.PhoneWorld=JadePhone
    sys.argv[1:1]=['--android-only','--timeout','60']
    raise SystemExit(world.main())
