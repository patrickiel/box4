---
name: release
description: Cut a Box4 release (version, changelog, tag) so that CI builds it and creates a draft GitHub release, or publish that draft. Only when the user types /release.
disable-model-invocation: true
argument-hint: "[patch | minor | major | 1.2.3 | publish]"
---

# Releasing Box4

The user decides when a release happens: this skill runs only because they typed `/release`. Arguments: `$ARGUMENTS`.

How a release works: a tag `vX.Y.Z` pushed to GitHub starts `.github/workflows/release.yml`. It checks the tag, builds Linux, macOS and Windows, and creates a **draft** release with one zip per platform. A draft is not public. Publishing it is a second, separate decision.

## `/release publish`

1. Find the draft: `gh release list --json tagName,isDraft,name`.
2. Show the user its notes and assets (`gh release view <tag>`), and ask whether to publish it.
3. Only on a yes: `gh release edit <tag> --draft=false`. Report the release URL.

## `/release` with a version, a bump, or nothing

Stop and tell the user at the first check that fails. Do not work around a failed check.

1. **State of the repo**
   - On `main`, working tree clean, and equal to `origin/main` after `git fetch`.
   - The Build workflow succeeded on `HEAD`: `gh run list --workflow build.yml --commit $(git rev-parse HEAD) --json conclusion`.
   - No draft release is already waiting.
2. **Legal gate**
   - `git ls-files | grep -i -E '\.(bin|rom|hex|p24|asm|wav|syx)$'` prints nothing, and no tracked file is exactly 65536 bytes.
   - `LICENSE`, `LICENSE-AGPL-3.0` and `THIRD-PARTY-NOTICES.md` exist.
   - If the pinned JUCE or dsp56300 version changed since the last tag, `THIRD-PARTY-NOTICES.md` and `plugin/collect-licenses.sh` say the same.
3. **Version**
   - The current version is in `plugin/CMakeLists.txt` (`project(FW4 VERSION X.Y.Z`). The last release is the newest `v*` tag.
   - No tag yet: release the current version as it stands.
   - An explicit version or `patch` / `minor` / `major`: use it.
   - Nothing given: propose one from the commits since the last tag. A `feat` means minor, only fixes means patch. A change that breaks saved projects or the ROM folder means major (minor while the version is 0.x), and the notes must say so.
4. **Changelog**
   - Read `git log <last tag>..HEAD` and the diffs where a message is unclear.
   - Add a section `## X.Y.Z (YYYY-MM-DD)` at the top of the list in `CHANGELOG.md`.
   - Write for someone who plays through the plugin, not for a developer: what is new, what is fixed, what they must do. Leave out refactors, CI and repo housekeeping. A few bullets, plain words, no commit hashes.
   - Never mention where firmware can be downloaded, and never name the pedals' maker except in the standing trademark line that `plugin/release-notes.sh` adds by itself.
   - Check the result: `plugin/release-notes.sh X.Y.Z`.
5. **Ask the user** to confirm, showing the version and the notes exactly as they will appear. They may edit either. Nothing has left the machine up to here.
6. **Only on a yes**
   - Set the version in `plugin/CMakeLists.txt`.
   - Commit `CHANGELOG.md` and `plugin/CMakeLists.txt` as `chore(release): vX.Y.Z` (style in `.den/commit-style.md`).
   - `git tag -a vX.Y.Z -m "Box4 X.Y.Z"`, then `git push origin main vX.Y.Z`.
7. **Follow the run** (`gh run watch` on the Release workflow, in the background). When it ends, give the user the draft's URL and say that `/release publish` or the Publish button makes it public. If it fails, report the failing step and its log lines. A fix needs a new version: do not move or reuse a tag that was pushed.

Never publish the draft in the same run that created it.
