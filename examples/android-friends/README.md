# Friends, an Android app on smollerGraph

Friends is a small contacts app whose people and friendships are kept in smollerGraph, in a folder
of the app's own, the way another app would keep them in SQLite. The first screen lists Elena's
friends, and above them the people she might know: the friends of her friends whom she doesn't know
yet, with the most friends in common first. A person's screen has where they live, their email, the
friends they have in common with her, and a button that makes them her friend. The people are made
up by `people.py`, and every email is at example.com.

## How it's built

- **The library** is fetched with CMake's FetchContent at a version, as any other project fetches
  it, and built with the Android NDK. Fetched that way, smollerGraph adds the library alone, with
  Abseil, and not `sg` or cpp-httplib.
- **`app/jni/friends.cc`** is a thin layer that Java calls through JNI, with four functions. `open`
  opens the graph in a folder, `load` adds facts and writes them to the graph's files, `query` runs
  a query and returns its rows as strings, and `close` closes the graph. Each one logs how long it
  took, under the tag `Friends`. It's linked with the library into `libfriends.so`, which exports
  those four functions and hides every other name, so the linker leaves out what they don't reach.
- **The Java** is in `app/java`. `Graph` is the other side of that layer, `FriendsApp` opens the
  graph as the app starts, and `FriendsActivity` and `PersonActivity` are the two screens. They're
  Android's own activities and views, in its Material theme, without AndroidX.
- **The graph** is `files/friends.sg` in the app's own storage, which no other app can read. It's
  made from `app/assets/friends.txt` the first time the app runs. A friend added in the app is a
  fact, which the graph writes to its files before `load` returns, as Android can stop an app at any
  moment.
- **The APK** is made by CMake too, with the SDK's own tools, the steps Gradle would take. `aapt2`
  compiles the resources and links them with the manifest and the assets, and `javac` and `d8` turn
  the Java into Dalvik's bytecode. The library goes in beside it, stored without compression, as the
  system maps it straight from the APK. `zipalign` starts it on a 16 KiB boundary, for phones whose
  pages are 16 KiB, and `apksigner` signs the APK with the debug key, or with one it makes in the
  build folder where there's none.

smollerGraph's Cypher has no `count()`, `ORDER BY` or `NOT` yet, so the app counts the friends in
common, leaves out the people Elena knows and sorts them in Java. It has no parameters either, so a
name goes into a query's text, between quotes of a kind the name doesn't have.

Why it's built this way, and what else was weighed, is in
[decision record 29](../../docs/decisions/0029-an-android-app-that-embeds-the-library.md).

## What it needs

- The Android SDK, with `platforms;android-36` and `build-tools` 35 or newer, in `ANDROID_HOME`, and
  an NDK from r28 on, in `ANDROID_NDK_HOME`. Android Studio installs them, and so does the SDK's
  `sdkmanager`.
- A JDK 17 or newer, CMake 3.28 or newer, Ninja and `zip`.
- A phone with Android 8 or newer and a 64-bit Arm processor, or the emulator on a Mac with Apple
  silicon. For another processor, such as the emulator's on an Intel Mac, set `ANDROID_ABI` to
  `x86_64`.

## Building and running it

```bash
export ANDROID_HOME=~/Library/Android/sdk                 # where Android Studio puts it on a Mac
export ANDROID_NDK_HOME=$ANDROID_HOME/ndk/30.0.14904198
cmake --preset android
cmake --build --preset android                            # build/friends.apk
cmake --build --preset android --target run               # installs it with adb, and opens it
adb logcat -s Friends                                     # how long each call took
```

The preset builds the smollerGraph of the checkout it's in, two folders up, in place of the tag's
download, as CI does for `tests/consumer`. A copy of this folder anywhere else needs that line,
`FETCHCONTENT_SOURCE_DIR_SMOLLERGRAPH`, taken out of `CMakePresets.json`, and then it fetches the
tag.

## The graph, off the phone

The APK is built for debugging, so `run-as` can read the app's files, and `sg` on a computer opens
the same graph. Its files are the same on any 64-bit processor that stores the low byte of a number
first, as phones and computers do:

```bash
adb exec-out run-as com.nenuadrian.friends tar c -C files friends.sg | tar x
sg query friends.sg "MATCH (me {name: 'Elena Marin'})-[:KNOWS]-(f)-[:KNOWS]-(other) RETURN other.name, f.name"
```
