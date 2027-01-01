package dev.metin2local.portable;

import android.app.Activity;
import android.app.Instrumentation;
import android.os.Bundle;
import android.os.SystemClock;
import java.lang.reflect.Field;
import java.util.Map;
import java.util.Collection;

/** Debug-only, linked to the installed client by Android instrumentation. */
public final class AudioProbe extends Instrumentation {
    private GameAudio audio;

    @Override public void onCreate(Bundle arguments) {
        super.onCreate(arguments);
        start();
    }

    private Object field(String name) {
        try {
            Field f = GameAudio.class.getDeclaredField(name);
            f.setAccessible(true);
            return f.get(audio);
        } catch (Exception e) { throw new AssertionError(e); }
    }

    private int count(String name) {
        Object value = field(name);
        return value instanceof Map ? ((Map<?,?>)value).size() : ((Collection<?>)value).size();
    }

    private static void check(boolean ok, String label) {
        if (!ok) throw new AssertionError(label);
    }

    private void ui(Runnable action) {
        Throwable[] failure = new Throwable[1];
        runOnMainSync(() -> {
            try { action.run(); } catch (Throwable e) { failure[0] = e; }
        });
        if (failure[0] != null) throw new AssertionError(failure[0]);
    }

    private void ready() {
        int[] values = new int[3];
        long until=SystemClock.uptimeMillis()+10000;
        do {
            ui(() -> {
                values[0]=count("loaded");
                values[1]=(int)field("awaiting");
                values[2]=(int)field("failed");
            });
            check(values[1]>=0 && values[1]<=12,"in-flight limit");
            check(values[2]==0,"failed sample");
            if (values[0]==199) return;
            SystemClock.sleep(20);
        } while (SystemClock.uptimeMillis()<until);
        throw new AssertionError("loaded "+values[0]);
    }

    @Override public void onStart() {
        Bundle result=new Bundle();
        int code=Activity.RESULT_CANCELED;
        try {
            ui(() -> {
                audio=new GameAudio(getTargetContext());
                audio.resume();
                audio.setTrack("login_window.mp3",.5f,false);
                check(field("pool")==null && count("loaded")==0,"title allocated effects");
                check(count("files")==199,"catalog");
                audio.setTrack("characterselect.mp3",.5f,false);
                audio.play(999);
                check(count("early")==1,"early notification");
                audio.pause();
                check(count("early")==0 && count("pending")==199,"pause");
            });
            SystemClock.sleep(100);
            ui(() -> {
                check(count("pending")==199,"background load");
                audio.resume();
            });
            ready();
            ui(() -> {
                audio.play(999);
                audio.playNearby(8,.65f,-.75f);
                audio.playNearby(8,.65f,.75f);
                check(count("streams")==1 && count("nearbyStreams")==2,"two nearby channels");
                audio.setUserVolume(GameAudio.EFFECTS_VOLUME,50);
                check(count("nearbyStreams")==2,"volume change");
                audio.setUserVolume(GameAudio.EFFECTS_VOLUME,0);
                check(field("pool")==null && count("loaded")==0 && count("nearbyStreams")==0,"mute");
                audio.setUserVolume(GameAudio.EFFECTS_VOLUME,100);
            });
            ready();
            ui(() -> {
                audio.setTrack("",0f,false);
                check(field("pool")==null && count("samples")==0,"return to title");
                audio.setTrack("characterselect.mp3",.5f,false);
                audio.release();
                audio.resume();
                check(field("pool")==null && count("pending")==0,"released");
            });
            result.putString("test","PASS title=0 loaded=199 stereoStreams=2 mute=0 reload=199 pause=ok release=ok");
            code=Activity.RESULT_OK;
        } catch (Throwable failure) {
            result.putString("test","FAIL " + failure.toString());
        } finally {
            if(audio!=null)ui(() -> audio.release());
            finish(code,result);
        }
    }
}
