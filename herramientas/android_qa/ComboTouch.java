import android.os.SystemClock;
import android.view.InputDevice;
import android.view.InputEvent;
import android.view.MotionEvent;
import java.lang.reflect.Method;
import java.io.ByteArrayOutputStream;
import org.json.JSONObject;

/** Shell-only, bounded real touchscreen test of our debuggable app. */
public final class ComboTouch {
    private static Object manager; private static Method inject;
    private static void send(float x,float y,long down,int action) throws Exception {
        MotionEvent e=MotionEvent.obtain(down,SystemClock.uptimeMillis(),action,x,y,0);
        e.setSource(InputDevice.SOURCE_TOUCHSCREEN);
        try {
            if(!Boolean.TRUE.equals(inject.invoke(manager,e,2)))throw new Exception("Touch rejected");
        }finally{e.recycle();}
    }
    private static void hold(float x,float y) throws Exception {
        long down=SystemClock.uptimeMillis();
        int observed=0;
        try {
            send(x,y,down,MotionEvent.ACTION_DOWN);
            while(SystemClock.uptimeMillis()-down<8000){
                JSONObject s=state();
                observed|=s.optInt("combat_combo_stage_mask");
                if(!"world".equals(s.optString("state"))||s.optBoolean("combat_dead")||
                   observed==15||(observed!=0&&!s.optBoolean("combat_active")))break;
                SystemClock.sleep(20);
            }
        }finally{send(x,y,down,MotionEvent.ACTION_UP);}
        JSONObject result=new JSONObject();
        result.put("touches",1);result.put("stage_mask",observed);result.put("held",true);
        System.out.println(result.toString());
    }
    private static void tap(float x,float y) throws Exception {
        long down=SystemClock.uptimeMillis();
        for(int action:new int[]{MotionEvent.ACTION_DOWN,MotionEvent.ACTION_UP}){
            send(x,y,down,action);
            SystemClock.sleep(18);
        }
    }
    private static JSONObject state() throws Exception {
        Process p=new ProcessBuilder("run-as","dev.metin2local.portable","cat","files/world-state.json").start();
        ByteArrayOutputStream out=new ByteArrayOutputStream();byte[] bytes=new byte[4096];int n;
        while((n=p.getInputStream().read(bytes))>0){out.write(bytes,0,n);if(out.size()>1048576)throw new Exception("State bound");}
        if(p.waitFor()!=0)throw new Exception("State unavailable");return new JSONObject(out.toString("UTF-8"));
    }
    public static void main(String[] args) throws Exception {
        boolean held=args.length==3&&"hold".equals(args[2]);
        if(args.length!=2&&!held)throw new IllegalArgumentException("One fixed button only");float x=Float.parseFloat(args[0]),y=Float.parseFloat(args[1]);
        if(!Float.isFinite(x)||!Float.isFinite(y)||x<0||y<0||x>32768||y>32768)throw new IllegalArgumentException("Coordinate");
        Class<?> type;try{type=Class.forName("android.hardware.input.InputManagerGlobal");}catch(ClassNotFoundException old){type=Class.forName("android.hardware.input.InputManager");}
        manager=type.getMethod("getInstance").invoke(null);inject=type.getMethod("injectInputEvent",InputEvent.class,int.class);
        JSONObject initial=state();if(!initial.optBoolean("target_selected")||!initial.optBoolean("combat_ready"))throw new Exception("Not ready");
        if(held){hold(x,y);return;}
        tap(x,y);long deadline=SystemClock.uptimeMillis()+16000,lastTouch=0;int[] tries=new int[5];int total=1,observed=0;
        while(SystemClock.uptimeMillis()<deadline){
            JSONObject s=state();if(!s.optString("state").equals("world")||s.optBoolean("combat_dead"))break;
            int step=s.optInt("combat_combo_step");observed|=s.optInt("combat_combo_stage_mask");
            if(s.optInt("combat_enemy_deaths")>0||(!s.optBoolean("target_selected")&&observed!=0)||(!s.optBoolean("combat_active")&&observed==15))break;
            // Poll-based frame windows are unreliable under device load. Real
            // taps remain bounded; the game rejects any outside its input window.
            if(s.optBoolean("combat_active")&&step>=1&&step<=3&&!s.optBoolean("combat_combo_buffered")&&tries[step]<8&&SystemClock.uptimeMillis()-lastTouch>110){
                // A fresh step can be published before its input buffer opens.
                // At 1.42x the 35 ms animation floor takes 24.7 ms on the clock.
                // Skip this delay once this step's attack has already queued.
                if(tries[step]==0&&s.optInt("combat_attacks_queued")<step)
                    SystemClock.sleep(45);
                tap(x,y);tries[step]++;total++;lastTouch=SystemClock.uptimeMillis();
            }
            SystemClock.sleep(12);
        }
        JSONObject result=new JSONObject();result.put("touches",total);result.put("stage_mask",observed);System.out.println(result.toString());
    }
}
