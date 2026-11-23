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
    private static void tap(float x,float y) throws Exception {
        long down=SystemClock.uptimeMillis();
        for(int action:new int[]{MotionEvent.ACTION_DOWN,MotionEvent.ACTION_UP}){
            MotionEvent e=MotionEvent.obtain(down,SystemClock.uptimeMillis(),action,x,y,0);e.setSource(InputDevice.SOURCE_TOUCHSCREEN);
            try {if(!Boolean.TRUE.equals(inject.invoke(manager,e,2)))throw new Exception("Touch rejected");}finally{e.recycle();}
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
        if(args.length!=2)throw new IllegalArgumentException("One fixed button only");float x=Float.parseFloat(args[0]),y=Float.parseFloat(args[1]);
        if(!Float.isFinite(x)||!Float.isFinite(y)||x<0||y<0||x>32768||y>32768)throw new IllegalArgumentException("Coordinate");
        Class<?> type;try{type=Class.forName("android.hardware.input.InputManagerGlobal");}catch(ClassNotFoundException old){type=Class.forName("android.hardware.input.InputManager");}
        manager=type.getMethod("getInstance").invoke(null);inject=type.getMethod("injectInputEvent",InputEvent.class,int.class);
        JSONObject initial=state();if(!initial.optBoolean("target_selected")||!initial.optBoolean("combat_ready"))throw new Exception("Not ready");
        tap(x,y);long deadline=SystemClock.uptimeMillis()+16000,lastTouch=0;int[] tries=new int[5];int total=1,observed=0;
        while(SystemClock.uptimeMillis()<deadline){
            JSONObject s=state();if(!s.optString("state").equals("world")||s.optBoolean("combat_dead"))break;
            int step=s.optInt("combat_combo_step");observed|=s.optInt("combat_combo_stage_mask");
            if(s.optInt("combat_enemy_deaths")>0||(!s.optBoolean("target_selected")&&observed!=0)||(!s.optBoolean("combat_active")&&observed==15))break;
            // Poll-based frame windows are unreliable under device load. Real
            // taps remain bounded; the game rejects any outside its input window.
            if(s.optBoolean("combat_active")&&step>=1&&step<=3&&!s.optBoolean("combat_combo_buffered")&&tries[step]<8&&SystemClock.uptimeMillis()-lastTouch>110){
                tap(x,y);tries[step]++;total++;lastTouch=SystemClock.uptimeMillis();
            }
            SystemClock.sleep(12);
        }
        JSONObject result=new JSONObject();result.put("touches",total);result.put("stage_mask",observed);System.out.println(result.toString());
    }
}
