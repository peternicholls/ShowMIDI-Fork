# JUCE 7 and current macOS SDKs

The default remains the JUCE 7.0.12 gitlink `4f43011b96eb0636104cb3e433894cda98243626`. With SDK 27, its window snapshot implementation calls `CGWindowListCreateImage`, which the SDK declares unavailable. The same declaration is unavailable in the installed 26.5 SDK. The upstream 7.0.13–7.0.15 security tags retain that call.

## Local compatibility experiment

The opt-in `SHOWMIDI_JUCE7_SDK_COMPAT` uses a first-party AppKit adapter for this call. It force-includes a header for the JUCE GUI translation unit and for the juceaide bootstrap. It checks the original windowing source hash before configuring. The pinned checkout, gitlink, deployment target and signing settings remain unchanged. Use a fresh build directory when enabling or disabling this option because juceaide has its own CMake cache.

From a clean checkout with the pinned submodule initialized, use Ninja for the strict build.

```sh
git submodule update --init --recursive
cmake -G Ninja -S . -B build/sdk7-release \
  -DCMAKE_BUILD_TYPE=Release -DSHOWMIDI_JUCE7_SDK_COMPAT=ON \
  -DSHOWMIDI_WERROR=ON -DSHOWMIDI_NATIVE_TESTS=ON
cmake --build build/sdk7-release --parallel 2
build/sdk7-release/ShowMIDIWindowSnapshot
build/sdk7-release/ShowMIDINative
```

For Xcode Debug on Xcode 27, compiler identification rejects the existing 11.7 target. An explicit local 12.0 override permits a Debug experiment. This changes the minimum OS for that local build only.

```sh
cmake -G Xcode -S . -B build/sdk7-xcode-debug \
  -DSHOWMIDI_JUCE7_SDK_COMPAT=ON -DCMAKE_OSX_DEPLOYMENT_TARGET=12.0
cmake --build build/sdk7-xcode-debug --config Debug --parallel 2 \
  --target ShowMIDI_Standalone ShowMIDI_AU ShowMIDI_VST3
```

The adapter caches the window's content view via AppKit. It can omit child windows, GPU-only surfaces and compositor effects. It returns a transparent 1×1 image if capture fails. The native pixel test verifies a solid JUCE content view, including Retina dimensions. It does not establish equivalence for arbitrary host windows. Window access must occur on the AppKit message thread.

On macOS arm64, Xcode 27.0 (27A266a), Apple Clang 21, the Ninja Release build used the pinned JUCE 7 source and produced Standalone, AU and VST3 with strict first-party warnings. `vtool -show-build` reported minos 11.7 and SDK 27.3 for the Standalone. The pixel test passed at 480×320 with center FFE02030. ShowMIDINative passed the editor/MIDI test with 100 concurrent editor cycles. An injected unused static function in DeviceListener.cpp failed with `-Werror,-Wunused-function`; removing it restored the build. The Xcode Debug build produced Standalone, AU and VST3 at the explicit 12.0 target. The checked macOS Debug archive was created with the packaging script. Standalone remained alive for four seconds before the test terminated its process. The source-hash guard rejected JUCE 8 as expected. Third-party compiler warnings remain visible. No distribution signature or physical host acceptance is established by these checks.

## Upgrade assessment

JUCE 8.0.10 at `3af3ce009f6a02f6fa651008fffb5b41743a9fab` also built locally. Its font metrics and text shaping can affect geometry. The project already uses conditional font APIs to retain legacy metrics. Review [upstream breaking changes](https://github.com/juce-framework/JUCE/blob/8.0.10/BREAKING_CHANGES.md), rerun the DPI, rendering, MIDI, host and platform checks, and review the [JUCE 8 licence](https://juce.com/legal/juce-8-licence/) before changing the pin. JUCE 8 uses AGPLv3 or the JUCE licence, and Windows rendering changes warrant specific testing. See the [Unicode overview](https://juce.com/blog/juce-8-feature-overview-unicode/) and [Direct2D overview](https://juce.com/blog/juce-8-feature-overview-direct-2d/).

A permanent dependency upgrade, deployment target change or distribution signing policy remains an owner decision. Windows MSVC and distribution signing remain unverified.
