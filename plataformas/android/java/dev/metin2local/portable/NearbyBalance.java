package dev.metin2local.portable;

/** Per-effect stereo balance. The effects slider scales both sides equally. */
final class NearbyBalance {
    final float left, right;
    final int slot;

    NearbyBalance(int clip, float gain, float pan) {
        // Keep the near channel at the original level, with some sound in
        // the far ear even at the edge of the scene.
        float balance = Float.isFinite(pan) ? Math.max(-.75f, Math.min(.75f, pan)) : 0f;
        left = gain * (1f - Math.max(0f, balance));
        right = gain * (1f + Math.min(0f, balance));
        slot = clip * 3 + (balance < -.2f ? 0 : balance > .2f ? 2 : 1);
    }
}
