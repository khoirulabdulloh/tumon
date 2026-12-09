# Releasing

1. **Bump the version** in the places listed under *Building the installer*.
2. **Update [CHANGELOG.md](../CHANGELOG.md)**: move the *Unreleased* entries under the new version with
   today's date, and add the compare link at the bottom.
3. **Merge** the pull request into `main`. CI must be green.
4. **Test on a clean Windows 11 machine**: install, check Tumon Camera appears in the Windows Camera app and
   in TeamTalk, uninstall, check it is gone. Record anything unexpected in the changelog.
5. **Publish a GitHub release** with tag `vX.Y.Z` on `main`, title `Tumon vX.Y.Z`, and the changelog
   section as the notes (in English). Releases are published by a maintainer, not by agents.
6. **Code signing** is not set up yet; release notes say the installer is unsigned. Releases up to 0.3.0 were marked
   *pre-release*. From 0.4.0 the maintainer chose to publish normal releases; decide each time.

## Phone app (APK)

The workflow *Phone APK for a release* (`.github/workflows/phone-apk-release.yml`) builds the phone app and attaches
`tumon-phone-X.Y.Z-test.apk` to the **draft** release `vX.Y.Z`. Run it from the repository's *Actions* tab with
*Run workflow* and the tag. If the release does not exist it is made as a draft with the notes from
`docs/release-notes/vX.Y.Z.md`. It never publishes, and it refuses a release that is already published (releases are
immutable): attach the installer and the source archives to the same draft, then publish by hand. The APK is a
debug-signed test build until a release signing key is set up.

## Windows installer on GitHub

The workflow *Windows installer for a release* (`.github/workflows/installer-release.yml`) builds
`Tumon-Setup-X.Y.Z.exe` on a GitHub Windows runner from the commit the **draft** release `vX.Y.Z` points at, runs the
tests, and attaches the installer with the source archives (Qt `qtbase`, FFmpeg, vcpkg's `ports/ffmpeg`, our recipe) to
that draft. The big Qt and FFmpeg archives are copied from the latest published release that carries the same pinned
versions (the FFmpeg one is checked against vcpkg's SHA-512). Run it from the *Actions* tab with the tag, after the
draft exists. It never publishes and refuses a published release. Install the attached file on a test PC before
publishing. Building on a PC as below still works.

## Building the installer

```powershell
$cmake = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
& $cmake --build "$env:USERPROFILE\build\tumon" --config Release
& "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe" "/DBuildDir=$env:USERPROFILE\build\tumon\Release" packaging\windows\installer.iss
```

The version is written in `cpp/CMakeLists.txt`, `cpp/app/resource.h`, `cpp/app/app.manifest` and
`packaging/windows/installer.iss`: change them together. Also update the version named in the bug-report form,
`SECURITY.md` and `PRIVACY.md`.

## FFmpeg duties (releases that ship the FFmpeg DLLs)

Build with `TUMON_FFMPEG_DIR` set, and attach to the same GitHub release, besides the installer:

1. the FFmpeg source archive of the exact version (tag `n9.1` of `FFmpeg/FFmpeg`, as named in vcpkg's port);
2. vcpkg's `ports/ffmpeg` folder at the baseline in `packaging/ffmpeg/vcpkg.json` (its patches and build script);
3. our `packaging/ffmpeg` folder (recipe and triplet).

The source archive is `https://github.com/FFmpeg/FFmpeg/archive/n9.1.tar.gz`; its SHA-512 must equal the one in
vcpkg's `ports/ffmpeg/portfile.cmake`. Keep the attachments outside the repository.

Say in the release notes that FFmpeg (LGPL 2.1 or later) is included and where its source is. Check that the DLLs still
report LGPL with no `--enable-gpl` or `--enable-nonfree` ([ADR 0004](decisions/0004-rtsp-with-ffmpeg.md)).

## Qt duties (releases that ship the Qt DLLs)

1. Put Qt's `LGPL-3.0-only.txt` and `GPL-3.0-only.txt` (from the `LICENSES` folder of the same version's `qtbase`
   source package) in `packaging/qt/`; the installer copies them beside the app and does not compile without them.
2. Attach to the release the `qtbase` source package of the exact version in `packaging/qt/get-qt.ps1`.
3. Say in the release notes that Qt (LGPL v3) is included, where its source is, and that the DLLs can be replaced
   ([ADR 0005](decisions/0005-qt-widgets-app.md)).

## Background effects (releases that ship ONNX Runtime and the model)

1. Configure with `TUMON_AI_DIR` set (`packaging/ai/get-ai.ps1`; versions and SHA-256 are pinned there).
2. With a background effect running, check that Tumon makes no network connection (the runtime's telemetry must stay
   off), and keep `THIRD_PARTY_NOTICES.md` and `PRIVACY.md` true.

## Checklist for the first release

- Install on a Windows 11 PC that never had Tumon; start Tumon; choose a camera; see it in TeamTalk.
- Install the same version again (upgrade path), then uninstall and check that the camera, the files and the "run at
  sign-in" entry are gone.
- Release notes state: unsigned (SmartScreen warns), the frame channel can be written by other programs of signed-in
  users, the TeamTalk phone app swaps red and blue, some lag on phones.

## Versioning

[Semantic Versioning](https://semver.org/): a new feature or visible change bumps the minor version (0.1.0 → 0.2.0), a
fix bumps the patch version (0.2.0 → 0.2.1). 1.0.0 will mark the end of the early versions. Published releases are listed on
the [releases page](https://github.com/khoirulabdulloh/tumon/releases).
