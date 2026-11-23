import android.os.SystemClock;
import android.view.InputDevice;
import android.view.InputEvent;
import android.view.MotionEvent;
import java.lang.reflect.Method;

/** Shell-only QA injector: real Android touchscreen events, never app commands. */
public final class CameraGesture {
    private static Object manager;
    private static Method inject;
    private static long down;
    private static void event(int action,float[] xy) throws Exception {
        int count=xy.length/2;
        MotionEvent.PointerProperties[] properties=new MotionEvent.PointerProperties[count];
        MotionEvent.PointerCoords[] coords=new MotionEvent.PointerCoords[count];
        for(int i=0;i<count;i++){
            properties[i]=new MotionEvent.PointerProperties();properties[i].id=i;properties[i].toolType=MotionEvent.TOOL_TYPE_FINGER;
            coords[i]=new MotionEvent.PointerCoords();coords[i].x=xy[i*2];coords[i].y=xy[i*2+1];coords[i].pressure=1;coords[i].size=.1f;
        }
        MotionEvent e=MotionEvent.obtain(down,SystemClock.uptimeMillis(),action,count,properties,coords,0,0,1,1,0,0,InputDevice.SOURCE_TOUCHSCREEN,0);
        try {if(!Boolean.TRUE.equals(inject.invoke(manager,e,2)))throw new Exception("Touch injection rejected");} finally {e.recycle();}
    }
    public static void main(String[] args) throws Exception {
        boolean pinch=args.length==9&&args[0].equals("pinch");
        if(!pinch&&!(args.length==5&&args[0].equals("drag")))throw new IllegalArgumentException("Bounded drag or pinch only");
        float[] values=new float[args.length-1];
        for(int i=0;i<values.length;i++){values[i]=Float.parseFloat(args[i+1]);if(!Float.isFinite(values[i])||values[i]<0||values[i]>32768)throw new IllegalArgumentException("Coordinate");}
        Class<?> type;
        try {type=Class.forName("android.hardware.input.InputManagerGlobal");}catch(ClassNotFoundException old){type=Class.forName("android.hardware.input.InputManager");}
        manager=type.getMethod("getInstance").invoke(null);inject=type.getMethod("injectInputEvent",InputEvent.class,int.class);
        down=SystemClock.uptimeMillis();event(MotionEvent.ACTION_DOWN,new float[]{values[0],values[1]});
        if(pinch)event(MotionEvent.ACTION_POINTER_DOWN|(1<<MotionEvent.ACTION_POINTER_INDEX_SHIFT),new float[]{values[0],values[1],values[2],values[3]});
        int dimensions=pinch?4:2;
        for(int step=1;step<=24;step++){
            float[] xy=new float[dimensions];float fraction=step/24f;
            for(int i=0;i<dimensions;i++)xy[i]=values[i]+(values[i+dimensions]-values[i])*fraction;
            event(MotionEvent.ACTION_MOVE,xy);SystemClock.sleep(16);
        }
        if(pinch){event(MotionEvent.ACTION_POINTER_UP|(1<<MotionEvent.ACTION_POINTER_INDEX_SHIFT),new float[]{values[4],values[5],values[6],values[7]});event(MotionEvent.ACTION_UP,new float[]{values[4],values[5]});}
        else event(MotionEvent.ACTION_UP,new float[]{values[2],values[3]});
        System.out.println("PASS Android touchscreen "+args[0]);
    }
}
