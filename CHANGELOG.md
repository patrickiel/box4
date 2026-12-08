# Changelog

What changed for people who use Box4, newest first. Each release has one section, `## <version> (<date>)`;
its text becomes the release notes.

## 0.3.3 (2026-12-07)

- Fixed: the delay crackled while you turned a knob, any knob on every model. The sound now changes without crackling as you turn.
- Nothing else changes: the modulation and filter pedals, your projects and your stored presets play as before.
- There is no 0.3.2 download: this release takes its place.

## 0.3.2 (2026-12-07)

- Fixed: the delay crackled while you turned a knob, any knob on every model. The sound now changes without crackling as you turn.
- Nothing else changes: the modulation and filter pedals, your projects and your stored presets play as before.

## 0.3.1 (2026-12-07)

- Fixed on macOS: Box4 crashed as soon as a pedal started, in Logic, in other hosts and in the standalone app. It happened right after adding the firmware, and from then on every time the host started. The firmware you added was fine and stays installed: nothing has to be added again.
- Nothing changes on Windows and Linux.

## 0.3.0 (2026-12-07)

- Fixed: the knobs now play exactly as set, on all three pedals. Box4 behaved as if an expression pedal were plugged in and half down, which held every knob back: the delay's Mix fully up stayed about half dry, and Delay Time and the other knobs never reached their full range. Mix fully up is now 100% wet, as on the pedal, and presets play exactly the sound stored in them.
- Your projects and stored presets load as before, but they may sound different now, because they play their real settings.
- New: the **Input** button in the top bar. **Auto** (the default): a signal on one input side only, such as a guitar on one channel, plays on both sides, as with one cable in the pedal's Left/Mono input. Real stereo stays stereo, and nothing is ever taken away. **Stereo**: left and right always stay apart.
- The window can now be resized to any shape; in a narrow window the knobs move under the selector. The pedal's state is now shown under the pedal, next to the switches.

## 0.2.1 (2026-12-06)

- Fixed on Linux: on most systems the Box4 window stayed empty, so there was no pedal and no way to add firmware. The pedal now appears, and nothing extra has to be installed.
- Linux: where WebKitGTK is not installed, Box4 now opens its plainer window instead of an empty one.
- Nothing changes on Windows and macOS.

## 0.2.0 (2026-12-06)

- New on macOS: Box4 is now also an Audio Unit, so it loads in Logic, GarageBand and other hosts that take Audio Units. Copy `Box4.component` from the macOS download to `~/Library/Audio/Plug-Ins/Components`; the README in the download has the details.
- The Audio Unit finds the firmware you already added for the VST3 or the app.
- Nothing changes on Windows and Linux.

## 0.1.0 (2026-12-06)

The first release.

- Runs the original firmware of the DL4 (1.03), MM4 (1.0) and FM4 (1.0) as a VST3 plugin and a standalone app, on Windows, macOS and Linux.
- You add your own firmware image once, by dragging it onto the plugin or with **Add ROMs…**: a `.bin`, a folder or a `.zip`. Every instance and project finds it again.
- Everything works as on the pedal: the model selector, the knobs, presets A, B and C (MM4 and FM4: also D), storing presets, tap tempo and the DL4 Loop Sampler.
- Each pedal keeps its own settings and stored presets. A project saves all three, without the firmware.
