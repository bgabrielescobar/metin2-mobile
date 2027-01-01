import android.os.SystemClock;
import android.view.InputDevice;
import android.view.InputEvent;
import android.view.MotionEvent;
import java.lang.reflect.Method;
import java.io.ByteArrayOutputStream;
import java.util.LinkedHashMap;
import java.util.Map;
import org.json.JSONObject;
import org.json.JSONArray;

/** Bounded shell-only real multitouch, reading this debuggable app only. */
public final class TouchControlsGesture {
    private static Object manager;private static Method inject;private static long down;
    private static final LinkedHashMap<Integer,float[]> points=new LinkedHashMap<>();
    private static JSONObject read(String name)throws Exception {
        Process p=new ProcessBuilder("run-as","dev.metin2local.portable","cat","files/"+name).start();
        ByteArrayOutputStream out=new ByteArrayOutputStream();byte[] bytes=new byte[4096];int n;
        while((n=p.getInputStream().read(bytes))>0){out.write(bytes,0,n);if(out.size()>1048576)throw new Exception("State bound");}
        if(p.waitFor()!=0)throw new Exception("State unavailable");return new JSONObject(out.toString("UTF-8"));
    }
    private static JSONObject state()throws Exception{return read("world-state.json");}
    private static void event(int kind,int changed)throws Exception {
        int count=points.size(),index=0,changedIndex=0;
        MotionEvent.PointerProperties[] props=new MotionEvent.PointerProperties[count];MotionEvent.PointerCoords[] coords=new MotionEvent.PointerCoords[count];
        for(Map.Entry<Integer,float[]> row:points.entrySet()){
            if(row.getKey()==changed)changedIndex=index;props[index]=new MotionEvent.PointerProperties();props[index].id=row.getKey();props[index].toolType=MotionEvent.TOOL_TYPE_FINGER;
            coords[index]=new MotionEvent.PointerCoords();coords[index].x=row.getValue()[0];coords[index].y=row.getValue()[1];coords[index].pressure=1;coords[index].size=.1f;index++;
        }
        if(kind==MotionEvent.ACTION_POINTER_DOWN||kind==MotionEvent.ACTION_POINTER_UP)kind|=changedIndex<<MotionEvent.ACTION_POINTER_INDEX_SHIFT;
        MotionEvent e=MotionEvent.obtain(down,SystemClock.uptimeMillis(),kind,count,props,coords,0,0,1,1,0,0,InputDevice.SOURCE_TOUCHSCREEN,0);
        try{if(!Boolean.TRUE.equals(inject.invoke(manager,e,2)))throw new Exception("Touch rejected");}finally{e.recycle();}
    }
    private static void press(int id,float x,float y)throws Exception {
        if(points.isEmpty())down=SystemClock.uptimeMillis();points.put(id,new float[]{x,y});event(points.size()==1?MotionEvent.ACTION_DOWN:MotionEvent.ACTION_POINTER_DOWN,id);SystemClock.sleep(20);
    }
    private static void lift(int id)throws Exception {event(points.size()==1?MotionEvent.ACTION_UP:MotionEvent.ACTION_POINTER_UP,id);points.remove(id);SystemClock.sleep(20);}
    private static void move(int id,float x,float y)throws Exception {points.put(id,new float[]{x,y});event(MotionEvent.ACTION_MOVE,id);}
    private static void tapHeld(int id,float x,float y)throws Exception {press(id,x,y);lift(id);}
    private static float[] box(JSONObject g,String key)throws Exception {JSONArray a=g.getJSONArray(key);float[] v=new float[a.length()];for(int i=0;i<v.length;i++){v[i]=(float)a.getDouble(i);if(!Float.isFinite(v[i])||v[i]<0||v[i]>32768)throw new Exception("Geometry");}return v;}
    private static JSONObject walking(JSONObject g)throws Exception {
        float[] stick=box(g,"touch_stick"),surface=box(g,"surface");
        press(7,stick[0],stick[1]);move(7,stick[0],stick[1]+stick[2]*.62f);SystemClock.sleep(650);
        float x1=surface[0]*.52f,y=surface[1]*.55f,x2=surface[0]*.70f;
        press(11,x1,y);
        for(int i=1;i<=12;i++){move(11,x1+i*8,y+i);SystemClock.sleep(16);}
        x1+=96;y+=12;press(14,x2,y);
        boolean orbit=state().optBoolean("stick_held")&&state().optInt("camera_drags")>0;
        for(int i=1;i<=12;i++){points.put(11,new float[]{x1-i*6,y});move(14,x2+i*6,y);SystemClock.sleep(16);}
        SystemClock.sleep(150);JSONObject simultaneous=state();lift(7);SystemClock.sleep(200);
        lift(14);lift(11);SystemClock.sleep(350);JSONObject stopped=state();
        JSONObject r=new JSONObject();r.put("orbit_while_stick",orbit);r.put("pinch_while_stick",simultaneous.optBoolean("stick_held")&&simultaneous.optInt("camera_pinches")>0);
        r.put("release_stopped",!stopped.optBoolean("stick_held")&&!stopped.optBoolean("walking")&&!stopped.optBoolean("camera_gesture_active"));return r;
    }
    private static JSONObject modal(JSONObject g)throws Exception {
        float[] stick=box(g,"touch_stick"),inventory=box(g,"world_inventory");press(7,stick[0],stick[1]);move(7,stick[0],stick[1]+stick[2]*.62f);SystemClock.sleep(250);
        tapHeld(2,inventory[0]+inventory[2]/2,inventory[1]+inventory[3]/2);SystemClock.sleep(150);lift(7);SystemClock.sleep(350);
        JSONObject s=state(),r=new JSONObject();r.put("modal_stopped",s.optBoolean("inventory_open")&&!s.optBoolean("stick_held")&&!s.optBoolean("walking"));return r;
    }
    private static void prepareFreeStrike(JSONObject g)throws Exception {
        // TargetActionRect and TargetCloseRect share the same safe-area offset.
        float[] close=box(g,"world_target_close");
        float scale=close[2]/40f;
        if(scale<=0 || !state().optBoolean("target_server_confirmed"))
            throw new Exception("Target not ready");
        float row=close[1]+80*scale;
        tapHeld(2,close[0]-30*scale,row); // Approach
        long end=SystemClock.uptimeMillis()+14000;
        while(true){
            JSONObject s=state();
            if(!s.optBoolean("target_selected") || SystemClock.uptimeMillis()>end)
                throw new Exception("Target out of reach");
            if("Objetivo al alcance".equals(s.optString("movement_message")) && !s.optBoolean("walking"))break;
            SystemClock.sleep(50);
        }
        tapHeld(2,close[0]-146*scale,row); // Look along the enemy bearing
        SystemClock.sleep(100);
        tapHeld(2,close[0]+close[2]/2,close[1]+close[3]/2);
        end=SystemClock.uptimeMillis()+2500;
        while(state().optBoolean("target_selected",true)){
            if(SystemClock.uptimeMillis()>end)throw new Exception("Selection not cleared");
            SystemClock.sleep(30);
        }
    }

    private static JSONObject combat(JSONObject g,boolean assisted)throws Exception {
        float[] stick=box(g,"touch_stick"),attack=box(g,"touch_attack");
        if(!assisted)prepareFreeStrike(g);
        press(7,stick[0],stick[1]);
        move(7,stick[0],stick[1]+stick[2]*(assisted?.62f:-.32f));
        SystemClock.sleep(assisted?180:80);
        JSONObject before=state();
        boolean unselected=!before.optBoolean("target_selected",true);
        int priorRequests=before.getInt("target_requests");
        boolean acquired=false;
        if(!assisted&&!unselected)throw new Exception("Unexpected preselection");
        if(assisted){
            // Recenter without lifting finger 7 so aim assist can face the selected actor.
            move(7,stick[0],stick[1]);
            SystemClock.sleep(120);
        }
        tapHeld(2,attack[0]+attack[2]/2,attack[1]+attack[3]/2);
        long deadline=SystemClock.uptimeMillis()+16000,last=0;int[] tries=new int[5];int total=1,mask=0;boolean simultaneous=false;
        while(SystemClock.uptimeMillis()<deadline){
            JSONObject s=state();if(!s.optString("state").equals("world")||s.optBoolean("combat_dead"))break;
            int step=s.optInt("combat_combo_step"),frame=s.optInt("animation_frame");mask|=s.optInt("combat_combo_stage_mask");
            acquired|=unselected && s.optInt("target_requests")>priorRequests &&
                s.optBoolean("target_server_confirmed") && s.optBoolean("target_hp_known");
            simultaneous|=s.optBoolean("stick_held")&&s.optBoolean("combat_active")&&s.optInt("touch_attack_clicks")>0;
            if(s.optInt("combat_enemy_deaths")>0||(!s.optBoolean("combat_active")&&!s.optBoolean("target_selected")&&mask!=0)||(!s.optBoolean("combat_active")&&mask==15))break;
            if(step>=1&&step<=3&&frame>=3&&frame<=7&&!s.optBoolean("combat_combo_buffered")&&tries[step]<2&&SystemClock.uptimeMillis()-last>95){
                tapHeld(2,attack[0]+attack[2]/2,attack[1]+attack[3]/2);tries[step]++;total++;last=SystemClock.uptimeMillis();}
            SystemClock.sleep(12);
        }
        lift(7);SystemClock.sleep(180);JSONObject s=state(),r=new JSONObject();
        r.put("requests_before_press",priorRequests);
        r.put("acquired_after_contact",acquired);
        r.put("touches",total);r.put("stage_mask",mask);r.put("assisted",assisted);r.put("unselected_at_press",unselected);r.put("simultaneous_stick_attack",simultaneous);r.put("stick_moved",s.optInt("stick_steps")>0);
        r.put("released",!s.optBoolean("stick_held")&&!s.optBoolean("stick_driving"));return r;
    }
    private static JSONObject tower(JSONObject g)throws Exception {
        float[] attack=box(g,"touch_attack");
        JSONObject initial=state();
        if(!"metin2_map_deviltower1".equals(initial.optString("map_name")) ||
           !initial.optBoolean("target_server_confirmed") || initial.optBoolean("combat_dead") ||
           attack[2]<=0 || attack[3]<=0)throw new Exception("Tower target required");
        long deadline=SystemClock.uptimeMillis()+14000;
        int taps=0,active=0,usedActive=0;
        press(2,attack[0]+attack[2]/2,attack[1]+attack[3]/2);
        while(SystemClock.uptimeMillis()<deadline){
            JSONObject s=state();
            if(!initial.getString("map_name").equals(s.optString("map_name")) || s.optBoolean("combat_dead"))break;
            JSONObject ui=read("original-resources.json");
            if(ui.optInt("tower_room")!=g.optInt("tower_room") || ui.optBoolean("field_open"))break;
            if(!s.optBoolean("target_server_confirmed") || !s.optBoolean("target_hp_known")){
                // Keep clearing nearby enemies only in the two initial combat rooms.
                int room=g.optInt("tower_room");
                if((room!=2 && room!=3) || SystemClock.uptimeMillis()+1200>=deadline)break;
                lift(2);
                SystemClock.sleep(150);
                float[] next=box(ui,"touch_target");
                if(next[2]<=0 || next[3]<=0)break;
                tapHeld(3,next[0]+next[2]/2,next[1]+next[3]/2);
                SystemClock.sleep(250);
                JSONObject chosen=state();
                if(!chosen.optBoolean("target_server_confirmed") || !chosen.optBoolean("target_hp_known") ||
                   !"enemy".equals(chosen.optString("target_kind")) || chosen.optBoolean("combat_dead"))break;
                press(2,attack[0]+attack[2]/2,attack[1]+attack[3]/2);
                continue;
            }
            if(ui.optBoolean("quick_hp_ready") && s.optInt("combat_hp")<s.optInt("combat_max_hp")-1000){
                float[] life=box(ui,"quick_hp");
                if(life[2]<=0 || life[3]<=0)break;
                boolean combo=s.optBoolean("combat_active");
                int count=ui.getInt("quick_hp_count");
                tapHeld(3,life[0]+life[2]/2,life[1]+life[3]/2);
                taps++;
                SystemClock.sleep(180);
                if(combo){
                    active++;
                    if(read("original-resources.json").getInt("quick_hp_count")<count)usedActive++;
                }
            }else SystemClock.sleep(65);
        }
        if(points.containsKey(2))lift(2);
        JSONObject r=new JSONObject();
        r.put("taps",taps);
        r.put("during_combo",active);
        r.put("observed_decreases_during_combo",usedActive);
        r.put("hp_stacks_before",g.optInt("quick_hp_count"));
        r.put("hp_stacks_after",read("original-resources.json").optInt("quick_hp_count"));
        r.put("attacks",state().optInt("combat_attacks_sent")-initial.optInt("combat_attacks_sent"));
        return r;
    }
    public static void main(String[] args)throws Exception {
        if(args.length!=1||!(args[0].equals("tower")||args[0].equals("move-camera")||args[0].equals("modal")||args[0].equals("combat")||args[0].equals("assisted")))throw new IllegalArgumentException("Fixed test only");
        Class<?> type;try{type=Class.forName("android.hardware.input.InputManagerGlobal");}catch(ClassNotFoundException old){type=Class.forName("android.hardware.input.InputManager");}
        manager=type.getMethod("getInstance").invoke(null);inject=type.getMethod("injectInputEvent",InputEvent.class,int.class);
        JSONObject geometry=read("original-resources.json"),r;
        try{r=args[0].equals("tower")?tower(geometry):args[0].equals("move-camera")?walking(geometry):args[0].equals("modal")?modal(geometry):combat(geometry,args[0].equals("assisted"));}
        finally{if(!points.isEmpty()){event(MotionEvent.ACTION_CANCEL,points.keySet().iterator().next());points.clear();}}
        System.out.println(r.toString());
    }
}
