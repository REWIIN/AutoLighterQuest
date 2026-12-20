# AutoLighter

Quest standalone mod for Beat Saber `1.40.6` (`1.40.6_6407`). AutoLighter adds
basic-channel light and movement events to the in-memory transformed beatmap
when its existing lightshow is below the configured threshold. It does not
modify or repackage song files.

## Build

Install QPM, CMake, Ninja, and Android NDK `27.3.13750724`, then run:

```sh
qpm restore
cmake -G Ninja -B build \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a \
  -DANDROID_PLATFORM=29 \
  -DANDROID_STL=c++_static
cmake --build build --parallel
qpm qmod build
```

The GitHub Actions workflow performs the same restore, build, and packaging
steps and uploads the `.qmod` as an artifact.

## Settings

Open the **AutoLighter** tab in the Gameplay Setup Mods panel. The UI controls
enablement, whether maps with any lights should be skipped, intensity mode, and
the minimum existing light-event count considered sufficient.

The `Psycho` preset increases channel coverage and movement on drops but does
not add rapid strobe patterns.
