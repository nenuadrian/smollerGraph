# 29. An Android app that keeps data in smollerGraph, through JNI, built without Gradle { #29-an-android-app-that-keeps-its-data-in-smollergraph-through-jni-built-without-gradle }

## Status

Accepted

## Context

smollerGraph is a library with a program beside it ([0002](0002-an-embedded-library-and-sg.md)),
which other projects fetch at a version ([0028](0028-the-library-alone-unless-a-project-asks-for-sg.md)).
In episode 24 the question was how it could be deployed with an ordinary app on a phone, the way
most apps keep their data in SQLite: in the app's process, in a file of the app, without a
server. Nothing of smollerGraph had been built for a phone. The explorer runs in a browser
([0023](0023-the-explorer-in-a-browser.md)), but it builds the graph each time it opens, in memory,
and keeps nothing.

## Decision

- `examples/android-friends` is an Android app, Friends, whose people and friendships are kept in
  smollerGraph. It fetches the library at a version, as any other project does, and builds it with
  the NDK for 64-bit Arm, from Android 8 (API 26) on.
- Java reaches the library through four JNI functions in `app/jni/friends.cc`: `open`, `load`,
  `query` and `close`. A query's rows come back as arrays of strings. Writes are facts, as the
  graph's first load is, and `load` flushes the graph before it returns, as Android can stop an
  app at any moment.
- The graph is a folder in the app's files, `files/friends.sg`, made the first time the app
  runs from `assets/friends.txt`. The queries run on the main thread, as each takes a fraction of
  a millisecond on this graph.
- `libfriends.so` exports the four functions and hides every other name, ours with
  `CMAKE_CXX_VISIBILITY_PRESET` and the compiled libraries', libc++ among them, with
  `-Wl,--exclude-libs,ALL`, so the linker leaves out what the four don't reach.
- CMake makes the APK too, with the SDK's tools, the steps Gradle would take: `aapt2` for the
  resources and the manifest, `javac` and `d8` for the code, the stripped library stored without
  compression and aligned to 16 KiB by `zipalign -P 16`, for phones with pages of 16 KiB, and
  `apksigner` with the debug key. CI builds it on GitHub's Ubuntu runner, which has the SDK and
  the NDK.

## Alternatives considered

- Gradle, with the Android Gradle plugin and `externalNativeBuild`, which is what Android Studio
  makes. It downloads Gradle, the plugin and their dependencies, each version of the plugin wants
  particular versions of Gradle, the JDK and the SDK's tools, and the steps that make an APK happen
  out of sight. The example shows those steps instead. An app built with Gradle can build the same
  native library from this `CMakeLists.txt`.
- The explorer's WebAssembly build in a WebView, which needs no NDK. The graph lives in the page's
  memory, so it would keep nothing between runs, and an app's data is what it keeps.
- `sg serve` on a server, which the app asks over HTTP. That's the way for data people share, and
  it needs a network and a server, which an embedded database is there to avoid.
- Kotlin, or Java with AndroidX. AndroidX comes from Google's Maven, through Gradle. Two screens
  need nothing that Android's `Activity` and views don't have.
- SQLite, which Android has, with the friendships in a table. Friends of friends are two
  self-joins of that table, with `NOT IN` and `GROUP BY`. SQLite would answer them well at this size,
  and the example isn't a claim that it couldn't. Not measured.

## Consequences

- The library adds 484 KB to the APK, stripped, of 525 KB in all, and the app opens the graph in about
  0.4 ms. It's 1.45 MB with every name exported. These are from the emulator, which
  runs on the Mac's processor, an M4 Pro, not on a phone: there, `sg bench` answers the
  friends-of-friends query in about 0.13 ms, where the Mac takes about 0.11 ms.
- smollerGraph has no log or journal yet, so a phone that loses power in the middle of a flush can
  leave a page half written, which SQLite's journal is there to prevent.
- The app counts the friends in common, leaves out the people Elena knows and sorts in Java, as our
  Cypher has no `count()`, `NOT` or `ORDER BY`, and it puts names into a query's text, between
  quotes they don't have, as there are no parameters.
- An APK holds the library for one processor. Another, such as the emulator's on an Intel Mac,
  needs `ANDROID_ABI` and a second library in the APK, which Gradle would build for each.
- The first run found two things on the way. The pager made the temporary files in `/tmp`, which
  Android doesn't have, and now makes them where `TMPDIR` says. The short read's death test
  expected glibc's words for an input/output error, where Android's C library has others.
