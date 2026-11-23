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
    private final SoundPool pool;
    private final Map<Integer, Integer> samples = new HashMap<>();
    private final Map<Integer, Integer> streams = new HashMap<>();
    private static final class NearbyStream {
        final int id;
        final float gain;
        NearbyStream(int id, float gain) {
            this.id = id;
            this.gain = gain;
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
        AudioAttributes effects = new AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_GAME).setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION).build();
        pool = new SoundPool.Builder().setMaxStreams(8).setAudioAttributes(effects).build();
        pool.setOnLoadCompleteListener((source, id, status) -> {
            if (status == 0) loaded.add(id);
            else Log.w(TAG, "Sample failed to load: " + id);
        });
        for (int bank = 0; bank < SKILL_BANKS.length; bank++) {
            for (int clip = 0; clip < 4; clip++) {
                load(bank * 4 + clip, "effects/" + SKILL_BANKS[bank] + "/sound" + clip + ".wav");
            }
        }
        try {
            String[] soundFiles = assets.list("audio/sfx");
            if (soundFiles != null) {
                for (String file : soundFiles) {
                    if (file.matches("[0-9]{1,3}\\.wav")) {
                        load(Integer.parseInt(file.substring(0, file.length() - 4)), "audio/sfx/" + file);
                    }
                }
            }
            String[] musicFiles = assets.list("audio/music");
            if (musicFiles != null) tracks.addAll(Arrays.asList(musicFiles));
        } catch (IOException error) {
            Log.w(TAG, "Could not list audio assets", error);
        }
    }

    private void load(int id, String file) {
        try (AssetFileDescriptor source = assets.openFd(file)) {
            samples.put(id, pool.load(source, 1));
        } catch (IOException error) {
            Log.w(TAG, "Could not load " + file, error);
        }
    }

    void play(int clip) {
        Integer sample = samples.get(clip);
        if (!foreground || !focused || effectsGain == 0f || sample == null || !loaded.contains(sample)) return;
        Integer previous = streams.remove(clip);
        if (previous != null) pool.stop(previous);
        int stream = pool.play(sample, effectsGain, effectsGain, 1, 0, 1f);
        if (stream != 0) streams.put(clip, stream);
    }

    void playNearby(int clip, float gain) {
        Integer sample = samples.get(clip);
        if (!foreground || !focused || effectsGain == 0f || sample == null || !loaded.contains(sample)
                || !(gain > 0f && gain <= 1f)) return;
        NearbyStream previous = nearbyStreams.remove(clip);
        if (previous != null) pool.stop(previous.id);
        float volume = effectsGain * gain;
        int stream = pool.play(sample, volume, volume, 0, 0, 1f);
        if (stream != 0) nearbyStreams.put(clip, new NearbyStream(stream, gain));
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
            if (effectsGain == 0f) stopEffects();
            else {
                for (int stream : streams.values()) pool.setVolume(stream, effectsGain, effectsGain);
                for (NearbyStream stream : nearbyStreams.values()) {
                    float volume = effectsGain * stream.gain;
                    pool.setVolume(stream.id, volume, volume);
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
        String next = requested.toLowerCase(Locale.ROOT);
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
        focused = change == AudioManager.AUDIOFOCUS_GAIN;
        if (!focused) stopEffects();
        updatePlayback();
    }

    private void updatePlayback() {
        if (!prepared) return;
        boolean playing = music.isPlaying();
        if (foreground && focused && musicGain > 0f) {
            if (!playing) music.start();
        } else if (playing) music.pause();
    }

    void resume() {
        foreground = true;
        focused = audioManager.requestAudioFocus(focus) == AudioManager.AUDIOFOCUS_REQUEST_GRANTED;
        prepareMusic();
        updatePlayback();
    }

    void pause() {
        foreground = focused = false;
        stopEffects();
        updatePlayback();
        audioManager.abandonAudioFocusRequest(focus);
    }

    private void stopEffects() {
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
        pause();
        releaseMusic();
        pool.setOnLoadCompleteListener(null);
        pool.release();
    }
}
