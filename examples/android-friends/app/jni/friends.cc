// The app's way into smollerGraph: a graph in a folder of the app's own,
// which Java opens, gives facts to and asks questions in Cypher, through the
// library's C++ API. Each function is a native method of
// com.nenuadrian.friends.Graph, named the way JNI looks it up, and each logs
// how long it took, which logcat shows under the tag Friends.
#include <android/log.h>
#include <jni.h>

#include <chrono>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "smollergraph/facts.h"
#include "smollergraph/graph.h"
#include "smollergraph/plan.h"

namespace {

using Clock = std::chrono::steady_clock;

constexpr char kTag[] = "Friends";

double MillisecondsSince(Clock::time_point begin) {
  return std::chrono::duration<double, std::milli>(Clock::now() - begin)
      .count();
}

// Java's strings come out as modified UTF-8, which is UTF-8 for every
// character but the nul and those outside the Basic Multilingual Plane, such
// as emoji. Our names have neither.
std::string Utf8(JNIEnv* env, jstring text) {
  const char* chars = env->GetStringUTFChars(text, nullptr);
  std::string utf8(chars);
  env->ReleaseStringUTFChars(text, chars);
  return utf8;
}

// Throws a Java exception of `type` with the status's message, which Java
// sees once the native method returns.
void Throw(JNIEnv* env, const char* type, const absl::Status& status) {
  env->ThrowNew(env->FindClass(type), std::string(status.message()).c_str());
}

smollergraph::Graph& GraphAt(jlong handle) {
  return *reinterpret_cast<smollergraph::Graph*>(handle);
}

}  // namespace

// Opens the graph in `folder`, making it when it isn't there, and returns it
// to Java as a number, which the other functions take back.
extern "C" JNIEXPORT jlong JNICALL
Java_com_nenuadrian_friends_Graph_open(JNIEnv* env, jclass, jstring folder) {
  std::string path = Utf8(env, folder);
  Clock::time_point begin = Clock::now();
  auto graph = std::make_unique<smollergraph::Graph>();
  if (absl::Status status = graph->Open(path); !status.ok()) {
    Throw(env, "java/io/IOException", status);
    return 0;
  }
  __android_log_print(ANDROID_LOG_INFO, kTag,
                      "opened %s in %.2f ms: %zu nodes, %zu relationships",
                      path.c_str(), MillisecondsSince(begin),
                      graph->node_count(), graph->relationship_count());
  return reinterpret_cast<jlong>(graph.release());
}

// Adds facts, written as Cypher patterns, one a line, and writes the pages
// they changed to the graph's files, so they're there if the app is stopped
// next.
extern "C" JNIEXPORT void JNICALL Java_com_nenuadrian_friends_Graph_load(
    JNIEnv* env, jclass, jlong handle, jstring facts) {
  smollergraph::Graph& graph = GraphAt(handle);
  std::istringstream in(Utf8(env, facts));
  Clock::time_point begin = Clock::now();
  if (absl::Status status = smollergraph::LoadFacts(in, graph); !status.ok()) {
    Throw(env, "java/io/IOException", status);
    return;
  }
  graph.Flush();
  __android_log_print(ANDROID_LOG_INFO, kTag,
                      "loaded facts in %.2f ms: %zu nodes, %zu relationships",
                      MillisecondsSince(begin), graph.node_count(),
                      graph.relationship_count());
}

// Runs a query in smollerGraph's Cypher, and returns its rows to Java, each
// an array of strings, one for each column, with null for Cypher's null.
extern "C" JNIEXPORT jobjectArray JNICALL
Java_com_nenuadrian_friends_Graph_query(JNIEnv* env, jclass, jlong handle,
                                        jstring cypher) {
  std::string text = Utf8(env, cypher);
  Clock::time_point begin = Clock::now();
  absl::StatusOr<smollergraph::Result> result =
      smollergraph::Execute(GraphAt(handle), text);
  double took = MillisecondsSince(begin);
  if (!result.ok()) {
    Throw(env, "java/lang/IllegalArgumentException", result.status());
    return nullptr;
  }
  __android_log_print(ANDROID_LOG_INFO, kTag, "%zu rows in %.2f ms: %s",
                      result->rows.size(), took, text.c_str());

  jclass string_class = env->FindClass("java/lang/String");
  jclass row_class = env->FindClass("[Ljava/lang/String;");
  jobjectArray rows = env->NewObjectArray(
      static_cast<jsize>(result->rows.size()), row_class, nullptr);
  for (size_t r = 0; r < result->rows.size(); ++r) {
    const std::vector<smollergraph::Cell>& cells = result->rows[r];
    jobjectArray row = env->NewObjectArray(static_cast<jsize>(cells.size()),
                                           string_class, nullptr);
    for (size_t c = 0; c < cells.size(); ++c) {
      if (!cells[c].value) continue;
      jstring value =
          env->NewStringUTF(smollergraph::ValueText(*cells[c].value).c_str());
      env->SetObjectArrayElement(row, static_cast<jsize>(c), value);
      // JNI promises a native method 16 local references, and a query can
      // return more values than that, so each goes once it's in its row.
      env->DeleteLocalRef(value);
    }
    env->SetObjectArrayElement(rows, static_cast<jsize>(r), row);
    env->DeleteLocalRef(row);
  }
  return rows;
}

// Closes the graph, which writes its changed pages to its files.
extern "C" JNIEXPORT void JNICALL
Java_com_nenuadrian_friends_Graph_close(JNIEnv*, jclass, jlong handle) {
  delete &GraphAt(handle);
}
