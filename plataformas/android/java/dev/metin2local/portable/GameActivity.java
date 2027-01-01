package dev.metin2local.portable;

import android.app.NativeActivity;
import android.content.Intent;
import android.content.pm.ApplicationInfo;
import android.graphics.Color;
import android.graphics.Rect;
import android.media.AudioManager;
import android.os.Build;
import android.os.Bundle;
import android.text.Editable;
import android.text.InputFilter;
import android.text.InputType;
import android.text.Spanned;
import android.text.TextWatcher;
import android.text.method.PasswordTransformationMethod;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.ViewTreeObserver;
import android.view.WindowInsets;
import android.view.WindowInsetsAnimation;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.view.inputmethod.BaseInputConnection;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import android.widget.EditText;

import java.util.List;

/** NativeActivity with an invisible text-input connection. All visible controls
 * and text remain drawn from the original game resources by the native client. */
public final class GameActivity extends NativeActivity {
    static {System.loadLibrary("m2portable");}
    private static final int NONE=0, USERNAME=1, PASSWORD=2, CHAT=3, INVENTORY_SEARCH=4, CHARACTER_NAME=5, WHISPER_PEER=6, WHISPER_BODY=7, GUILD_NAME=8, YANG=9, SHOP_TITLE=10, STORAGE_KEY=11, QUEST_ANSWER=12;
    private static final int NEXT=1, DONE=2, HIDDEN=3, BACKGROUND=5;
    private BridgeEditText editor;
    private GameAudio audio;
    private View decor;
    private View restoreFocus;
    private int activeField=NONE;
    private boolean suppress=false, paused=false;
    private boolean lastImeVisible=false;
    // Some keyboards dismiss without delivering KEYCODE_BACK to onKeyPreIme.
    // Keep the draft, release focus and never send a chat or an offer on dismissal.
    private boolean isGameEditor() {
        return activeField==CHAT || activeField==INVENTORY_SEARCH ||
                (activeField>=WHISPER_PEER && activeField<=QUEST_ANSWER);
    }
    private final Runnable finishHiddenEditor=()-> {
        if(!paused&&isGameEditor()&&!lastImeVisible)hideOnUiThread();
    };
    private int lastImeBottom=-1;
    private ViewTreeObserver.OnGlobalLayoutListener layoutListener;

    private static native void nativeTextChanged(int field,String text,int start,int end,int composingStart,int composingEnd);
    private static native void nativeAction(int action,int field);
    private static native void nativeImeChanged(boolean visible,int bottom);
    private static native void nativeSystemInsets(int left,int top,int right,int bottom);
    private static native void nativeSetStreamingPaused(boolean paused);
    private static native void nativeRequestModelTrim();

    private final InputFilter controlFilter=new InputFilter() {
        @Override public CharSequence filter(CharSequence source,int start,int end,Spanned destination,int dstart,int dend) {
            StringBuilder clean=null;
            for(int offset=start;offset<end;) {
                int point=Character.codePointAt(source,offset);
                int count=Character.charCount(point);
                if(offset+count>end){point=0xfffd;count=1;}
                boolean invalid=Character.isISOControl(point)||point==0x2028||point==0x2029;
                if(invalid && clean==null)clean=new StringBuilder(source.subSequence(start,offset));
                if(!invalid && clean!=null)clean.appendCodePoint(point);
                offset+=count;
            }
            return clean; // null preserves composing spans when no filtering is needed.
        }
    };

    @Override protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        // Development-only lifecycle probe. Never changes account/game state.
        if(isDebuggable()&&intent.getBooleanExtra("m2.qa.recreate",false)) {
            intent.removeExtra("m2.qa.recreate");recreate();
        }
    }
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        setVolumeControlStream(AudioManager.STREAM_MUSIC);
        audio=new GameAudio(this);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if(Build.VERSION.SDK_INT>=28) {
            WindowManager.LayoutParams attributes=getWindow().getAttributes();
            attributes.layoutInDisplayCutoutMode=WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            getWindow().setAttributes(attributes);
        }
        getWindow().setNavigationBarColor(Color.TRANSPARENT);
        if(Build.VERSION.SDK_INT>=29)getWindow().setNavigationBarContrastEnforced(false);
        decor=getWindow().getDecorView();
        decor.setSystemUiVisibility(View.SYSTEM_UI_FLAG_LAYOUT_STABLE|View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN|View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
        restoreFocus=getCurrentFocus();
        editor=new BridgeEditText();
        editor.setSingleLine(true);
        editor.setBackgroundColor(Color.TRANSPARENT);
        editor.setTextColor(Color.TRANSPARENT);
        editor.setCursorVisible(false);
        editor.setPadding(0,0,0,0);
        editor.setAlpha(0f);
        // A hidden text editor must not remain a focus candidate. Otherwise
        // Android can restore its InputConnection and keyboard after Home.
        editor.setFocusableInTouchMode(false);
        editor.setFocusable(false);
        editor.setClickable(false);
        editor.setLongClickable(false);
        editor.setSaveEnabled(false);
        editor.setSaveFromParentEnabled(false);
        editor.setFreezesText(false);
        editor.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
        editor.setImportantForAutofill(View.IMPORTANT_FOR_AUTOFILL_NO_EXCLUDE_DESCENDANTS);
        ((ViewGroup)decor).addView(editor,new ViewGroup.LayoutParams(1,1));
        editor.addTextChangedListener(new TextWatcher() {
            @Override public void beforeTextChanged(CharSequence value,int start,int count,int after) {}
            @Override public void onTextChanged(CharSequence value,int start,int before,int count) {}
            @Override public void afterTextChanged(Editable value) {emitText();}
        });
        editor.setOnEditorActionListener((view,action,event)-> {
            if(paused||activeField==NONE)return false;
            boolean enter=event!=null&&event.getKeyCode()==KeyEvent.KEYCODE_ENTER;
            if(enter&&event.getAction()!=KeyEvent.ACTION_UP)return true;
            if(action==EditorInfo.IME_ACTION_NEXT || action==EditorInfo.IME_ACTION_DONE || action==EditorInfo.IME_ACTION_SEND ||
                    action==EditorInfo.IME_ACTION_SEARCH || enter) {
                finishComposition();
                nativeAction(activeField==USERNAME?NEXT:DONE,activeField);
                if(activeField==PASSWORD||activeField==INVENTORY_SEARCH||activeField==CHARACTER_NAME||activeField==WHISPER_PEER||activeField>=GUILD_NAME)hideOnUiThread(false);
                return true;
            }
            return false;
        });
        layoutListener=this::reportInsets;
        decor.getViewTreeObserver().addOnGlobalLayoutListener(layoutListener);
        if(Build.VERSION.SDK_INT>=30)Api30.install(this,editor);
        decor.post(this::reportInsets);
    }

    /** Called by JNI from the game thread; the actual widget work runs on UI. */
    public void showTextInput(final int field,final String value,final boolean password,final int maxChars) {
        runOnUiThread(()-> {
            if(paused||editor==null||field<USERNAME||field>QUEST_ANSWER)return;
            editor.removeCallbacks(finishHiddenEditor);
            View focused=getCurrentFocus();
            if(focused!=null&&focused!=editor)restoreFocus=focused;
            suppress=true;
            activeField=field;
            editor.setFocusable(true);
            editor.setFocusableInTouchMode(true);
            editor.setFilters(new InputFilter[]{controlFilter,new InputFilter.LengthFilter(Math.max(1,Math.min(128,maxChars)))});
            int type=InputType.TYPE_CLASS_TEXT;
            if(field==YANG)type=InputType.TYPE_CLASS_NUMBER;
            else if(field==CHAT)type|=InputType.TYPE_TEXT_FLAG_CAP_SENTENCES;
            else if(field==QUEST_ANSWER||field==INVENTORY_SEARCH||field==CHARACTER_NAME||field==GUILD_NAME||field==WHISPER_PEER||field==WHISPER_BODY)type|=InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS;
            else type|=InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS|
                    (password?InputType.TYPE_TEXT_VARIATION_PASSWORD:InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD);
            editor.setInputType(type);
            editor.setTransformationMethod(password?PasswordTransformationMethod.getInstance():null);
            editor.setImeOptions((field==USERNAME?EditorInfo.IME_ACTION_NEXT:(field==CHAT||field==WHISPER_BODY)?EditorInfo.IME_ACTION_SEND:
                    field==INVENTORY_SEARCH?EditorInfo.IME_ACTION_SEARCH:EditorInfo.IME_ACTION_DONE)
                    |EditorInfo.IME_FLAG_NO_EXTRACT_UI|EditorInfo.IME_FLAG_NO_FULLSCREEN|EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING);
            editor.setText(value==null?"":value);
            editor.setSelection(editor.length());
            editor.requestFocus();
            suppress=false;
            emitText();
            editor.post(()-> {
                if(paused||activeField!=field||!editor.hasFocus())return;
                InputMethodManager manager=(InputMethodManager)getSystemService(INPUT_METHOD_SERVICE);
                if(manager!=null){manager.restartInput(editor);manager.showSoftInput(editor,InputMethodManager.SHOW_IMPLICIT);}
                editor.requestApplyInsets();
            });
        });
    }

    public void hideTextInput(){runOnUiThread(this::hideOnUiThread);}
    public void clearTextInput(){runOnUiThread(()-> {hideOnUiThread(false);clearEditor();});}
    public void commitTextInput(){runOnUiThread(()-> {
        if(paused||editor==null||activeField==NONE)return;
        finishComposition();
        nativeAction(DONE,activeField);
        hideOnUiThread(false);
    });}

    private void finishComposition() {
        if(editor==null)return;
        BaseInputConnection.removeComposingSpans(editor.getText());
        emitText();
    }

    private void emitText() {
        if(suppress||paused||editor==null||activeField==NONE)return;
        Editable text=editor.getText();
        nativeTextChanged(activeField,text.toString(),editor.getSelectionStart(),editor.getSelectionEnd(),
                BaseInputConnection.getComposingSpanStart(text),BaseInputConnection.getComposingSpanEnd(text));
    }

    private void clearEditor() {
        if(editor==null)return;
        editor.removeCallbacks(finishHiddenEditor);
        suppress=true;
        activeField=NONE;
        editor.setFocusableInTouchMode(false);
        editor.setFocusable(false);
        BaseInputConnection.removeComposingSpans(editor.getText());
        editor.getText().clear();
        editor.clearFocus();
        suppress=false;
    }

    private void restoreGameFocus() {
        if(paused||decor==null)return;
        if(restoreFocus!=null&&restoreFocus!=editor&&restoreFocus.isAttachedToWindow()&&restoreFocus.requestFocus())return;
        View content=findViewById(android.R.id.content);
        if(content!=null&&content!=editor&&content.requestFocus()){restoreFocus=content;return;}
        // NativeActivity normally restores NativeContentView above. A non-text
        // decor focus is a safe fallback and cannot reopen an IME connection.
        decor.setFocusableInTouchMode(true);
        decor.requestFocus();
    }

    private void requestKeyboardHide() {
        if(editor==null)return;
        InputMethodManager manager=(InputMethodManager)getSystemService(INPUT_METHOD_SERVICE);
        if(manager!=null)manager.hideSoftInputFromWindow(editor.getWindowToken(),0);
        if(Build.VERSION.SDK_INT>=30)Api30.hide(this);
    }

    private void hideOnUiThread() {
        hideOnUiThread(true);
    }

    private void hideOnUiThread(boolean snapshot) {
        if(editor==null)return;
        final int previous=activeField;
        if(!paused&&snapshot)finishComposition();
        requestKeyboardHide();
        clearEditor();
        restoreGameFocus();
        if(previous!=NONE)nativeAction(HIDDEN,previous);
        decor.post(this::reportInsets);
    }

    private void reportIme(boolean visible,int bottom) {
        if(paused){visible=false;bottom=0;}
        if(isGameEditor()&&visible!=lastImeVisible){
            editor.removeCallbacks(finishHiddenEditor);
            if(!visible)editor.postDelayed(finishHiddenEditor,400);
        }
        bottom=visible?Math.max(0,bottom):0;
        if(visible!=lastImeVisible||bottom!=lastImeBottom) {
            lastImeVisible=visible;lastImeBottom=bottom;
            nativeImeChanged(visible,bottom);
        }
        // Ignore transient IME visibility changes during keyboard restarts.
    }

    private void reportInsets() {
        if(editor==null||decor==null)return;
        if(Build.VERSION.SDK_INT>=30) {
            WindowInsets insets=decor.getRootWindowInsets();
            if(insets!=null){Api30.report(this,insets);return;}
        }
        WindowInsets stable=decor.getRootWindowInsets();
        if(stable!=null) {
            if(Build.VERSION.SDK_INT>=28)Api28.report(stable);
            else nativeSystemInsets(stable.getStableInsetLeft(),stable.getStableInsetTop(),stable.getStableInsetRight(),stable.getStableInsetBottom());
        }
        Rect visible=new Rect();decor.getWindowVisibleDisplayFrame(visible);
        int[] origin=new int[2];decor.getLocationOnScreen(origin);
        int bottom=Math.max(0,decor.getHeight()-(visible.bottom-origin[1]));
        int threshold=Math.max((int)(100*getResources().getDisplayMetrics().density),decor.getHeight()/6);
        reportIme(bottom>threshold,bottom);
    }

    @Override protected void onResume() {
        super.onResume();paused=false;
        nativeSetStreamingPaused(false);
        if(audio!=null)audio.resume();
        if(editor!=null&&activeField==NONE){clearEditor();restoreGameFocus();requestKeyboardHide();}
        if(decor!=null)decor.post(()-> {
            if(!paused&&activeField==NONE){clearEditor();restoreGameFocus();requestKeyboardHide();}
            reportInsets();
        });
    }

    @Override public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if(focused&&!paused&&editor!=null&&activeField==NONE) {
            clearEditor();restoreGameFocus();requestKeyboardHide();
            decor.post(this::reportInsets);
        }
    }

    @Override protected void onPause() {
        paused=true;
        nativeSetStreamingPaused(true);
        if(audio!=null)audio.pause();
        if(editor!=null){hideOnUiThread(false);clearEditor();}
        lastImeVisible=false;lastImeBottom=0;
        nativeImeChanged(false,0);
        nativeAction(BACKGROUND,NONE);
        super.onPause();
    }

    @Override public void onTrimMemory(int level) {
        super.onTrimMemory(level);
        if(level>=TRIM_MEMORY_RUNNING_LOW)nativeRequestModelTrim();
    }

    @Override public void onLowMemory() {
        super.onLowMemory();
        nativeRequestModelTrim();
    }

    @Override protected void onDestroy() {
        paused=true;
        if(audio!=null){audio.release();audio=null;}
        if(editor!=null)clearEditor();
        if(decor!=null&&layoutListener!=null&&decor.getViewTreeObserver().isAlive())
            decor.getViewTreeObserver().removeOnGlobalLayoutListener(layoutListener);
        if(editor!=null&&editor.getParent() instanceof ViewGroup)((ViewGroup)editor.getParent()).removeView(editor);
        super.onDestroy();
    }

    @Override public void onBackPressed() {
        if(editor!=null&&activeField!=NONE){hideOnUiThread();return;}
        super.onBackPressed();
    }

    public void playGameSound(int clip) {
        runOnUiThread(() -> {
            if (!paused && audio != null) audio.play(clip);
        });
    }

    public void playNearbyGameSound(int clip, float gain, float pan) {
        runOnUiThread(() -> {
            if (!paused && audio != null) audio.playNearby(clip, gain, pan);
        });
    }

    private long lastCombatHaptic;

    public void playCombatHaptic(boolean critical) {
        runOnUiThread(() -> {
            if (paused || !hasWindowFocus()) return;
            long now = android.os.SystemClock.uptimeMillis();
            if (now - lastCombatHaptic < 80) return;
            lastCombatHaptic = now;
            int pulse = critical ? android.view.HapticFeedbackConstants.LONG_PRESS
                                 : android.view.HapticFeedbackConstants.CLOCK_TICK;
            getWindow().getDecorView().performHapticFeedback(pulse);
        });
    }

    public void setGameMusic(String track,float volume,boolean inWorld) {
        runOnUiThread(() -> {
            if (audio != null) audio.setTrack(track,volume,inWorld);
        });
    }

    public int loadGameSetting(String key, int fallback) {
        return getSharedPreferences("game-settings", MODE_PRIVATE).getInt(key, fallback);
    }

    public void saveGameSetting(String key, int percent) {
        getSharedPreferences("game-settings", MODE_PRIVATE).edit().putInt(key, percent).apply();
        if (GameAudio.MUSIC_VOLUME.equals(key) || GameAudio.EFFECTS_VOLUME.equals(key)) {
            runOnUiThread(() -> { if (audio != null) audio.setUserVolume(key, percent); });
        }
    }

    public String savedLoginUser(String server){return new SavedLogin(this).username(server);}
    public byte[] savedLoginPassword(String server,String username){return new SavedLogin(this).read(server,username);}
    public boolean saveLogin(String server,String username,byte[] password){return new SavedLogin(this).save(server,username,password);}
    public boolean forgetLogin(){return new SavedLogin(this).forget();}

    public boolean isDebuggable(){return (getApplicationInfo().flags&ApplicationInfo.FLAG_DEBUGGABLE)!=0;}

    private final class BridgeEditText extends EditText {
        BridgeEditText(){super(GameActivity.this);}
        @Override protected void onSelectionChanged(int start,int end) {super.onSelectionChanged(start,end);emitText();}
        @Override public boolean onKeyPreIme(int code,KeyEvent event) {
            if(code==KeyEvent.KEYCODE_BACK&&activeField!=NONE) {
                if(event.getAction()==KeyEvent.ACTION_UP)hideOnUiThread();
                return true;
            }
            return super.onKeyPreIme(code,event);
        }
    }

    private static final class Api28 {
        static void report(WindowInsets insets) {
            android.view.DisplayCutout cutout=insets.getDisplayCutout();
            nativeSystemInsets(Math.max(insets.getStableInsetLeft(),cutout==null?0:cutout.getSafeInsetLeft()),
                Math.max(insets.getStableInsetTop(),cutout==null?0:cutout.getSafeInsetTop()),
                Math.max(insets.getStableInsetRight(),cutout==null?0:cutout.getSafeInsetRight()),
                Math.max(insets.getStableInsetBottom(),cutout==null?0:cutout.getSafeInsetBottom()));
        }
    }
    private static final class Api30 {
        static void hide(GameActivity activity) {
            WindowInsetsController controller=activity.getWindow().getInsetsController();
            if(controller!=null)controller.hide(WindowInsets.Type.ime());
        }
        static void report(GameActivity activity,WindowInsets insets) {
            activity.reportIme(insets.isVisible(WindowInsets.Type.ime()),insets.getInsets(WindowInsets.Type.ime()).bottom);
            android.graphics.Insets safe=insets.getInsetsIgnoringVisibility(WindowInsets.Type.systemBars()|WindowInsets.Type.displayCutout());
            // Immersive mode can overlay a transient status bar without reporting
            // it as visible. Keep the top toolbar outside its touch region.
            nativeSystemInsets(safe.left,safe.top,safe.right,safe.bottom);
        }
        static void install(GameActivity activity,View target) {
            target.setOnApplyWindowInsetsListener((view,insets)-> {report(activity,insets);return insets;});
            target.setWindowInsetsAnimationCallback(new WindowInsetsAnimation.Callback(WindowInsetsAnimation.Callback.DISPATCH_MODE_CONTINUE_ON_SUBTREE) {
                @Override public WindowInsets onProgress(WindowInsets insets,List<WindowInsetsAnimation> running) {report(activity,insets);return insets;}
            });
        }
    }
}
