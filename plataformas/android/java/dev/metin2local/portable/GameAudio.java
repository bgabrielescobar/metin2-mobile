package dev.metin2local.portable;

import android.content.Context;
import android.content.res.AssetFileDescriptor;
import android.content.res.AssetManager;
import android.media.AudioAttributes;
import android.media.AudioFocusRequest;
import android.media.AudioManager;
import android.media.MediaPlayer;
import android.media.SoundPool;
import android.util.Log;
import android.os.Handler;
import android.os.Looper;
import java.util.ArrayDeque;
import java.util.LinkedHashMap;

import java.io.IOException;
import java.util.Arrays;
import java.util.HashMap;
import java.util.HashSet;
import java.util.Locale;
import java.util.Map;
import java.util.Set;

/** Short effects and one streaming music track, owned by the activity's UI thread. */
final class GameAudio {
    private static final String TAG = "M2Audio";
    static final String MUSIC_VOLUME = "music-volume-percent";
    static final String EFFECTS_VOLUME = "effects-volume-percent";
    private static final String[] SKILL_BANKS = {"stomp", "sword-shot"};
    private final AudioAttributes musicAttributes = new AudioAttributes.Builder()
            .setUsage(AudioAttributes.USAGE_GAME).setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build();
    private final AudioManager audioManager;
    private final AudioFocusRequest focus;
    private final AssetManager assets;
    private SoundPool pool;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final Map<Integer, String> files = new LinkedHashMap<>();
    private final ArrayDeque<Integer> pending = new ArrayDeque<>();
    private final Runnable loadBatch = this::loadEffectBatch;
    private boolean needsEffects, closed;
    private int awaiting, failed;
    private static final class EarlySound {
        final int clip;
        final float gain, pan;
        final long at = android.os.SystemClock.uptimeMillis();
        EarlySound(int clip, float gain, float pan) {
            this.clip = clip;
            this.gain = gain;
            this.pan = pan;
        }
    }
    private final ArrayDeque<EarlySound> early = new ArrayDeque<>();
    private static final int BATCH = 6, MAX_PENDING = 12;
    private final Map<Integer, Integer> samples = new HashMap<>();
    private final Map<Integer, Integer> streams = new HashMap<>();
    private static final class NearbyStream {
        final int id;
        final NearbyBalance balance;
        NearbyStream(int id, NearbyBalance balance) {
            this.id = id;
            this.balance = balance;
        }
    }
    private final Map<Integer, NearbyStream> nearbyStreams = new HashMap<>();
    private final Set<Integer> loaded = new HashSet<>();
    private final Set<String> tracks = new HashSet<>();
    private MediaPlayer music;
    private String track = "";
    private float volume;
    private float musicGain, effectsGain;
    private boolean foreground, focused, prepared;
    private final Set<Integer> observedClips = new HashSet<>();

    GameAudio(Context context) {
        android.content.SharedPreferences preferences = context.getSharedPreferences("game-settings", Context.MODE_PRIVATE);
        musicGain = gain(preferences.getInt(MUSIC_VOLUME, 100));
        effectsGain = gain(preferences.getInt(EFFECTS_VOLUME, 100));
        assets = context.getAssets();
        audioManager = context.getSystemService(AudioManager.class);
        focus = new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
                .setAudioAttributes(musicAttributes)
                .setWillPauseWhenDucked(true)
                .setOnAudioFocusChangeListener(this::onAudioFocusChange)
                .build();
        // The title and login screens only need streaming music. Register
        // the two time-sensitive samples first, ahead of the skill banks.
        files.put(999, "audio/sfx/999.wav");
        files.put(8, "audio/sfx/8.wav");
        for (int bank = 0; bank < SKILL_BANKS.length; bank++) {
            for (int clip = 0; clip < 4; clip++) {
                files.put(bank * 4 + clip, "effects/" + SKILL_BANKS[bank] + "/sound" + clip + ".wav");
            }
        }
        try {
            String[] soundFiles = assets.list("audio/sfx");
            if (soundFiles != null) {
                for (String file : soundFiles) {
                    if (file.matches("[0-9]{1,3}\\.wav")) {
                        files.put(Integer.parseInt(file.substring(0, file.length() - 4)), "audio/sfx/" + file);
                    }
                }
            }
            String[] musicFiles = assets.list("audio/music");
            if (musicFiles != null) tracks.addAll(Arrays.asList(musicFiles));
        } catch (IOException error) {
            Log.w(TAG, "Could not list audio assets", error);
        }
    }

    private void prepareEffects() {
        if (closed || !foreground || !needsEffects || effectsGain == 0f) return;
        if (pool == null) {
            AudioAttributes effects = new AudioAttributes.Builder()
                    .setUsage(AudioAttributes.USAGE_GAME)
                    .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION).build();
            pool = new SoundPool.Builder().setMaxStreams(8).setAudioAttributes(effects).build();
            pool.setOnLoadCompleteListener((source, id, status) -> {
                if (source != pool) return;
                awaiting--;
                if (status == 0) {
                    loaded.add(id);
                    int count = early.size();
                    long now = android.os.SystemClock.uptimeMillis();
                    while (count-- > 0) {
                        EarlySound cue = early.removeFirst();
                        if (now - cue.at > 120) continue;
                        if (!Integer.valueOf(id).equals(samples.get(cue.clip))) early.addLast(cue);
                        else if (cue.gain == 0f) play(cue.clip);
                        else playNearby(cue.clip, cue.gain, cue.pan);
                    }
                }
                else {
                    failed++;
                    Log.w(TAG, "Sample failed to load: " + id);
                }
                if (pending.isEmpty() && awaiting == 0) reportEffects();
                else if (awaiting == MAX_PENDING - 1) scheduleBatch();
            });
            pending.addAll(files.keySet());
            Log.i(TAG, "Preparing effects count=" + pending.size());
        }
        scheduleBatch();
    }

    private void reportEffects() {
        Log.i(TAG, "Effects ready=" + loaded.size() + " failed=" + failed);
    }

    private void scheduleBatch() {
        handler.removeCallbacks(loadBatch);
        if (foreground && pool != null && !pending.isEmpty() && awaiting < MAX_PENDING)
            handler.postDelayed(loadBatch, 12);
    }

    private void loadEffectBatch() {
        if (!foreground || pool == null) return;
        for (int i = 0; i < BATCH && !pending.isEmpty() && awaiting < MAX_PENDING; i++) {
            int clip = pending.removeFirst();
            try (AssetFileDescriptor source = assets.openFd(files.get(clip))) {
                int id = pool.load(source, 1);
                if (id != 0) {
                    samples.put(clip, id);
                    awaiting++;
                } else failed++;
            } catch (IOException error) {
                failed++;
                Log.w(TAG, "Could not load clip " + clip, error);
            }
        }
        if (pending.isEmpty() && awaiting == 0) reportEffects();
        else scheduleBatch();
    }

    private Integer sampleFor(int clip, float gain, float pan) {
        if (!foreground || !focused || effectsGain == 0f || closed) return null;
        Integer sample = samples.get(clip);
        if (sample == null && files.containsKey(clip)) {
            // An early action can precede the selection music callback.
            needsEffects = true;
            if (pool == null) prepareEffects();
            if (pending.removeFirstOccurrence(clip)) pending.addFirst(clip);
        }
        if (sample != null && loaded.contains(sample)) return sample;
        if (files.containsKey(clip) && (awaiting > 0 || !pending.isEmpty())) {
            if (early.size() >= 8) early.removeFirst();
            early.addLast(new EarlySound(clip, gain, pan));
        }
        return null;
    }

    private void releaseEffects() {
        handler.removeCallbacks(loadBatch);
        if (pool == null) return;
        stopEffects();
        pool.setOnLoadCompleteListener(null);
        pool.release();
        pool = null;
        pending.clear();
        samples.clear();
        loaded.clear();
        awaiting = failed = 0;
        Log.i(TAG, "Effects released");
    }

    void play(int clip) {
        Integer sample = sampleFor(clip, 0f, 0f);
        if (sample == null) return;
        Integer previous = streams.remove(clip);
        if (previous != null) pool.stop(previous);
        int stream = pool.play(sample, effectsGain, effectsGain, 1, 0, 1f);
        if (stream != 0) {
            streams.put(clip, stream);
            if (observedClips.add(clip)) Log.i(TAG, "SoundPool started clip=" + clip);
        }
    }

    void playNearby(int clip, float gain, float pan) {
        if (!(gain > 0f && gain <= 1f)) return;
        Integer sample = sampleFor(clip, gain, pan);
        if (sample == null) return;
        NearbyBalance balance = new NearbyBalance(clip, gain, pan);
        NearbyStream previous = nearbyStreams.remove(balance.slot);
        if (previous != null) pool.stop(previous.id);
        int stream = pool.play(sample, effectsGain * balance.left, effectsGain * balance.right, 0, 0, 1f);
        if (stream != 0) nearbyStreams.put(balance.slot, new NearbyStream(stream, balance));
    }

    private static float gain(int percent) {
        return Math.max(0, Math.min(100, percent)) / 100f;
    }

    void setUserVolume(String key, int percent) {
        if (MUSIC_VOLUME.equals(key)) {
            musicGain = gain(percent);
            applyMusicVolume();
            updatePlayback();
        } else if (EFFECTS_VOLUME.equals(key)) {
            effectsGain = gain(percent);
            if (effectsGain == 0f) releaseEffects();
            else {
                prepareEffects();
                for (int stream : streams.values()) pool.setVolume(stream, effectsGain, effectsGain);
                for (NearbyStream stream : nearbyStreams.values()) {
                    pool.setVolume(stream.id, effectsGain * stream.balance.left,
                            effectsGain * stream.balance.right);
                }
            }
        }
    }

    private void applyMusicVolume() {
        if (prepared) {
            float level = volume * musicGain;
            music.setVolume(level, level);
        }
    }

    void setTrack(String requested, float level, boolean inWorld) {
        if (closed) return;
        String next = requested.toLowerCase(Locale.ROOT);
        needsEffects = inWorld || next.equals("characterselect.mp3");
        if (needsEffects) prepareEffects();
        else releaseEffects();
        if (inWorld && !tracks.contains(next)) next = "m2bg.mp3";
        if (!tracks.contains(next)) next = "";
        volume = level;
        if (next.equals(track)) {
            applyMusicVolume();
            return;
        }
        track = next;
        releaseMusic();
        if (foreground) prepareMusic();
    }

    private void prepareMusic() {
        if (track.isEmpty() || music != null) return;
        music = new MediaPlayer();
        try (AssetFileDescriptor source = assets.openFd("audio/music/" + track)) {
            music.setAudioAttributes(musicAttributes);
            music.setDataSource(source.getFileDescriptor(), source.getStartOffset(), source.getLength());
            music.setOnPreparedListener(player -> {
                if (player != music) return;
                prepared = true;
                player.setLooping(true);
                applyMusicVolume();
                updatePlayback();
            });
            music.setOnErrorListener((player, what, extra) -> {
                if (player == music) {
                    Log.w(TAG, "Could not decode " + track + " (" + what + ", " + extra + ")");
                    releaseMusic();
                }
                return true;
            });
            music.prepareAsync();
        } catch (IOException | IllegalStateException error) {
            Log.w(TAG, "Could not open " + track, error);
            releaseMusic();
        }
    }

    private void onAudioFocusChange(int change) {
        if (closed || !foreground) return;
        focused = change == AudioManager.AUDIOFOCUS_GAIN;
        if (!focused) stopEffects();
        updatePlayback();
    }

    private void updatePlayback() {
        if (!prepared) return;
        boolean playing = music.isPlaying();
        if (foreground && focused && musicGain > 0f) {
            if (!playing) {
                music.start();
                if (music.isPlaying()) Log.i(TAG, "Music playing track=" + track);
            }
        } else if (playing) music.pause();
    }

    void resume() {
        if (closed) return;
        foreground = true;
        prepareEffects();
        focused = audioManager.requestAudioFocus(focus) == AudioManager.AUDIOFOCUS_REQUEST_GRANTED;
        prepareMusic();
        updatePlayback();
    }

    void pause() {
        foreground = focused = false;
        handler.removeCallbacks(loadBatch);
        stopEffects();
        updatePlayback();
        audioManager.abandonAudioFocusRequest(focus);
    }

    private void stopEffects() {
        early.clear();
        for (int stream : streams.values()) pool.stop(stream);
        streams.clear();
        for (NearbyStream stream : nearbyStreams.values()) pool.stop(stream.id);
        nearbyStreams.clear();
    }

    private void releaseMusic() {
        prepared = false;
        if (music != null) {
            music.release();
            music = null;
        }
    }

    void release() {
        if (closed) return;
        closed = true;
        pause();
        releaseMusic();
        releaseEffects();
    }
}
