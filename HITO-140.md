# Milestone 140 · New HUD, joystick zone and settings, EXP orbs and cleaner damage

## Life, mana and EXP HUD

The original PC taskbar gives way to a mobile player panel:

- **Portrait** of the character inside the metal orb of the controls, with an **Nv.** badge.
- **Large life bar** with gloss and readable numbers. The lost life stays in amber for a moment, then drains away.
- **Mana bar** and **stamina bar** below it.
- **Gold EXP bar** split into the four original quarters, with the percentage. It flashes when the EXP orbs reach the character.
- When life is low, the frame of the bar and the portrait pulse red.

The HUD size setting scales the whole panel. If the new art fails, the original HUD is drawn.

## Joystick: grab zone and settings

- **Wide grab zone** (on by default): touching anywhere in the lower-left area grabs the joystick under the finger, so the camera no longer moves by accident. World buttons inside the zone keep working.
- **Floating joystick**: the circle appears where you grabbed it and steers from there.
- **Ajustes → Joystick** (new tab):
  - Joystick size: 60 % to 160 %.
  - Horizontal and vertical position.
  - Grab zone: «Amplia» or «Solo el círculo».
  - «Restablecer» returns everything to the initial values.
  - A preview shows the joystick and the marked zone on screen.
- Left-handed mode mirrors the zone to the right.

## EXP orbs

They use the textures of the original Metin2 effect (`ga_piece_yellow`, `ga_energy_center_yellow` and `ga_center_small_yellow`) with additive glow:

- 7 orbs come out of the enemy in a radial burst and spiral towards the character, with a short comet tail.
- Each orb has a gloss core over the glow.
- On arrival, a rotating star bursts on the character's chest and the EXP bar flashes.

## Damage numbers without clutter

- Each enemy shows at most 3 numbers. The newest one sits below and the older ones get smaller and more transparent.
- No more than 9 numbers on screen at once.
- Area hits on enemies other than the selected one are shown smaller and more transparent.
- Damage received sits beside the character so it does not cover the damage dealt.
- Shorter durations: 0.95 s normal, 1.25 s critical and 0.8 s miss. The numbers stay inside the screen and do not cover the HUD.

## Verification

- arm64-v8a and x86_64 builds with no new warnings.
- Shared touch test `m2_touch_controls_test` passed, with new cases for the zone, size, position, floating joystick and left-handed mode.
- 422 Python tests passed. Three tests that pin the version now point to 1.0.40.
- The test on the Samsung is still pending.

[Android APK 1.0.40](entregas/Metin2-Base-Android.apk)
