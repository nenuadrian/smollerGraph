# On a phone

An app on a phone can keep data in smollerGraph the way most apps keep theirs in SQLite: the
library runs in the app's process, the graph is a folder in the app's files, and there's no
server. `examples/android-friends` is an Android app like that, Friends, a list of Elena's friends
with the people she might know above it, the friends of her friends, with the most friends in common
first.

It fetches the library at a version, as any other project does, builds it with the Android NDK into
`libfriends.so`, beside a thin layer that Java calls through JNI, and makes the APK with the SDK's
tools, from CMake, without Gradle. [The README of the app](../examples/android-friends/README.md) says what it
needs, how to build it and run it on a phone or the emulator, and how to copy the graph off the phone
for `sg`. In short, with the SDK in `ANDROID_HOME` and the NDK in `ANDROID_NDK_HOME`:

```bash
cd examples/android-friends
cmake --preset android
cmake --build --preset android --target run     # builds the APK, installs it with adb, and opens it
```

CI builds the app on each change, with the SDK and the NDK that GitHub's Ubuntu runners have.
