# Changelog

What changed for people who use Box4, newest first. Each release has one section, `## <version> (<date>)`;
its text becomes the release notes.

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
