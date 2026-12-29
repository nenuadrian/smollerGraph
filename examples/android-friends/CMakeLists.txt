# Friends, an Android app whose people and friendships are kept in
# smollerGraph, in a folder of the app's own, as another app would keep its
# data in SQLite. Its native part is smollerGraph's library, fetched at a
# version, and a thin layer that Java calls through JNI, built here with the
# Android NDK: cmake --preset android && cmake --build --preset android.
cmake_minimum_required(VERSION 3.28)
project(friends VERSION 1.0.0 LANGUAGES CXX)

if(NOT ANDROID)
  message(FATAL_ERROR
    "Friends runs on Android: configure it with the NDK's toolchain, as "
    "cmake --preset android does")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# With Clang, CMake looks for C++20 modules, which we don't use.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
# libfriends.so exports the functions Java calls and nothing else, so the
# linker leaves out whatever of smollerGraph's, Abseil's and the C++ standard
# library's they don't reach. What's compiled here hides its names, as below
# does for the libraries that come compiled, such as the NDK's libc++.
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

include(FetchContent)
FetchContent_Declare(
  smollergraph
  URL https://github.com/smollerGraph/smollerGraph/archive/refs/tags/v0.24.0.tar.gz
)
FetchContent_MakeAvailable(smollergraph)

# libfriends.so, which Java loads with System.loadLibrary("friends"): the
# JNI layer, with smollerGraph, Abseil and the C++ standard library linked
# into it, and Android's log library.
add_library(friends SHARED app/jni/friends.cc)
target_link_libraries(friends PRIVATE smollergraph::smollergraph log)
target_link_options(friends PRIVATE -Wl,--exclude-libs,ALL)

# The APK, put together with the Android SDK's own tools, as Gradle would
# call them: aapt2 compiles the resources and links them with the manifest
# and the assets, javac compiles the Java, d8 turns it into Dalvik's
# bytecode, which Android runs, and the library goes in beside it. zipalign
# lines the library up with the phone's pages, and apksigner signs the lot.
#
# The SDK is the folder the NDK is in, unless ANDROID_HOME says otherwise,
# with its newest build tools, and the platform the app is compiled against.
set(ANDROID_COMPILE_SDK 36)
if(DEFINED ENV{ANDROID_HOME})
  set(sdk "$ENV{ANDROID_HOME}")
else()
  cmake_path(GET ANDROID_NDK PARENT_PATH ndks)
  cmake_path(GET ndks PARENT_PATH sdk)
endif()
set(ANDROID_SDK "${sdk}" CACHE PATH "The Android SDK")
file(GLOB build_tools LIST_DIRECTORIES true "${ANDROID_SDK}/build-tools/*")
list(SORT build_tools COMPARE NATURAL ORDER DESCENDING)
list(GET build_tools 0 build_tools)
set(ANDROID_BUILD_TOOLS "${build_tools}" CACHE PATH "The SDK's build tools")
set(android_jar
    "${ANDROID_SDK}/platforms/android-${ANDROID_COMPILE_SDK}/android.jar")
if(NOT EXISTS "${android_jar}")
  message(FATAL_ERROR "No Android ${ANDROID_COMPILE_SDK} in ${ANDROID_SDK}: "
                      "sdkmanager \"platforms;android-${ANDROID_COMPILE_SDK}\"")
endif()
find_program(AAPT2 aapt2 HINTS "${ANDROID_BUILD_TOOLS}" REQUIRED)
find_program(ZIPALIGN zipalign HINTS "${ANDROID_BUILD_TOOLS}" REQUIRED)
find_program(ZIP zip REQUIRED)
find_program(ADB adb HINTS "${ANDROID_SDK}/platform-tools")
# Java 17 or newer, for javac, jar and keytool, and for d8 and apksigner,
# which are Java programs.
find_package(Java 17 REQUIRED COMPONENTS Development)
cmake_path(GET Java_JAVA_EXECUTABLE PARENT_PATH java_bin)
find_program(KEYTOOL keytool HINTS "${java_bin}" REQUIRED)

set(app ${PROJECT_SOURCE_DIR}/app)
set(out ${PROJECT_BINARY_DIR}/apk)
set(min_sdk ${ANDROID_PLATFORM_LEVEL})
file(GLOB_RECURSE resources CONFIGURE_DEPENDS ${app}/res/*)
file(GLOB_RECURSE java_sources CONFIGURE_DEPENDS ${app}/java/*.java)
file(GLOB_RECURSE assets CONFIGURE_DEPENDS ${app}/assets/*)

# The resources, compiled, then linked with the manifest and the assets into
# the APK's first part, which has no code yet. aapt2 writes R.java too, which
# gives each resource the number the code finds it by. --debug-mode marks the
# app as one a debugger can attach to, and whose files run-as can read.
add_custom_command(
  OUTPUT ${out}/resources.zip
  COMMAND ${AAPT2} compile --dir ${app}/res -o ${out}/resources.zip
  DEPENDS ${resources}
  COMMENT "Compiling the resources")
add_custom_command(
  OUTPUT ${out}/base.apk ${out}/gen/com/nenuadrian/friends/R.java
  COMMAND ${AAPT2} link ${out}/resources.zip -o ${out}/base.apk
          -I ${android_jar} --manifest ${app}/AndroidManifest.xml
          -A ${app}/assets --java ${out}/gen
          --min-sdk-version ${min_sdk}
          --target-sdk-version ${ANDROID_COMPILE_SDK}
          --version-code 1 --version-name ${PROJECT_VERSION} --debug-mode
  DEPENDS ${out}/resources.zip ${app}/AndroidManifest.xml ${assets}
  COMMENT "Linking the resources, the manifest and the assets")

# The Java, compiled against the platform's android.jar, which has the
# classes the phone has, then turned into classes.dex by d8.
add_custom_command(
  OUTPUT ${out}/classes.jar
  COMMAND ${CMAKE_COMMAND} -E rm -rf ${out}/classes
  COMMAND ${Java_JAVAC_EXECUTABLE} --release 17 -Xlint:-options
          -classpath ${android_jar} -d ${out}/classes
          ${java_sources} ${out}/gen/com/nenuadrian/friends/R.java
  COMMAND ${Java_JAR_EXECUTABLE} cf ${out}/classes.jar -C ${out}/classes .
  DEPENDS ${java_sources} ${out}/gen/com/nenuadrian/friends/R.java
  COMMENT "Compiling the Java")
add_custom_command(
  OUTPUT ${out}/files/classes.dex
  COMMAND ${Java_JAVA_EXECUTABLE} -cp ${ANDROID_BUILD_TOOLS}/lib/d8.jar
          com.android.tools.r8.D8 --release --min-api ${min_sdk}
          --lib ${android_jar} --output ${out}/files ${out}/classes.jar
  DEPENDS ${out}/classes.jar
  COMMENT "Turning the Java into Dalvik bytecode")

# The library, without its symbols, which the phone doesn't need, in the
# APK's folder for its processor. The one in the build keeps them, for a
# crash's stack to be read with.
set(library ${out}/files/lib/${ANDROID_ABI}/libfriends.so)
add_custom_command(
  OUTPUT ${library}
  COMMAND ${CMAKE_COMMAND} -E make_directory ${out}/files/lib/${ANDROID_ABI}
  COMMAND ${CMAKE_STRIP} --strip-unneeded -o ${library} $<TARGET_FILE:friends>
  DEPENDS friends
  COMMENT "Stripping libfriends.so")

# The code and the library go into the APK, the library stored as it is,
# without compression, which the system needs to map it from the APK. Then
# zipalign starts it on a 16 KiB boundary, as phones from Android 15 on can
# have pages of 16 KiB, and apksigner signs the APK with the debug key.
set(keystore "$ENV{HOME}/.android/debug.keystore")
if(NOT EXISTS "${keystore}")
  set(keystore ${PROJECT_BINARY_DIR}/debug.keystore)
  add_custom_command(
    OUTPUT ${keystore}
    COMMAND ${KEYTOOL} -genkeypair -keystore ${keystore} -storepass android
            -alias androiddebugkey -keypass android -keyalg RSA
            -validity 10000 -dname "CN=Android Debug,O=Android,C=US"
    COMMENT "Making a debug key")
endif()
add_custom_command(
  OUTPUT ${PROJECT_BINARY_DIR}/friends.apk
  COMMAND ${CMAKE_COMMAND} -E copy ${out}/base.apk ${out}/unaligned.apk
  COMMAND ${ZIP} -q ${out}/unaligned.apk classes.dex
  COMMAND ${ZIP} -q -0 ${out}/unaligned.apk lib/${ANDROID_ABI}/libfriends.so
  COMMAND ${ZIPALIGN} -f -P 16 4 ${out}/unaligned.apk ${out}/aligned.apk
  COMMAND ${Java_JAVA_EXECUTABLE} -jar ${ANDROID_BUILD_TOOLS}/lib/apksigner.jar
          sign --ks ${keystore} --ks-pass pass:android
          --ks-key-alias androiddebugkey --key-pass pass:android
          --out ${PROJECT_BINARY_DIR}/friends.apk ${out}/aligned.apk
  WORKING_DIRECTORY ${out}/files
  DEPENDS ${out}/base.apk ${out}/files/classes.dex ${library} ${keystore}
  COMMENT "Packing and signing friends.apk")
add_custom_target(apk ALL DEPENDS ${PROJECT_BINARY_DIR}/friends.apk)

# cmake --build --preset android --target run installs the APK on the phone
# or the emulator adb finds, and opens the app.
if(ADB)
  add_custom_target(run
    COMMAND ${ADB} install -r ${PROJECT_BINARY_DIR}/friends.apk
    COMMAND ${ADB} shell am start -n
            com.nenuadrian.friends/.FriendsActivity
    DEPENDS apk
    USES_TERMINAL)
endif()
