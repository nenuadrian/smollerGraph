package com.nenuadrian.friends;

import java.io.IOException;

/**
 * A smollerGraph graph in a folder of the app's own, kept the way an app keeps an SQLite database
 * in a file: the library runs in the app's own process, from libfriends.so, and there's no server.
 * Each method calls the C++ library through JNI, in jni/friends.cc.
 */
final class Graph implements AutoCloseable {
  static {
    System.loadLibrary("friends");
  }

  private long handle;

  /** Opens the graph in {@code folder}, making it when it isn't there. */
  Graph(String folder) throws IOException {
    handle = open(folder);
  }

  /** Adds facts, written as Cypher patterns, one a line, and writes them to the graph's files. */
  void load(String facts) throws IOException {
    load(handle, facts);
  }

  /**
   * Runs a query in smollerGraph's Cypher, and returns its rows, each with a value for each column,
   * or null where Cypher's is.
   */
  String[][] query(String cypher) {
    return query(handle, cypher);
  }

  /**
   * Quotes a name for a query. smollerGraph's Cypher has no parameters, so a name goes into the
   * query's text, between quotes of the kind it doesn't have.
   */
  static String quote(String name) {
    return name.indexOf('\'') < 0 ? "'" + name + "'" : "\"" + name + "\"";
  }

  @Override
  public void close() {
    if (handle != 0) {
      close(handle);
      handle = 0;
    }
  }

  private static native long open(String folder) throws IOException;

  private static native void load(long handle, String facts) throws IOException;

  private static native String[][] query(long handle, String cypher);

  private static native void close(long handle);
}
