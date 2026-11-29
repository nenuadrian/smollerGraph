package com.nenuadrian.friends;

import android.app.Application;
import android.content.Context;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;

/**
 * The app's process, which opens the graph as it starts, for its screens to share: a folder,
 * friends.sg, in the app's own files, which no other app can read. The first time, it's made from
 * the people in assets/friends.txt.
 */
public final class FriendsApp extends Application {
  /** Elena, whose phone it is. */
  static final String ME = "Elena Marin";

  private Graph graph;

  @Override
  public void onCreate() {
    super.onCreate();
    File folder = new File(getFilesDir(), "friends.sg");
    boolean first = !folder.exists();
    try {
      graph = new Graph(folder.getPath());
      if (first) {
        graph.load(asset("friends.txt"));
      }
    } catch (IOException e) {
      throw new IllegalStateException("can't open " + folder, e);
    }
  }

  /**
   * The graph, which the screens query on the main thread, as each query takes well under a
   * millisecond.
   */
  static Graph graph(Context context) {
    return ((FriendsApp) context.getApplicationContext()).graph;
  }

  private String asset(String name) throws IOException {
    try (InputStream in = getAssets().open(name)) {
      ByteArrayOutputStream bytes = new ByteArrayOutputStream();
      byte[] buffer = new byte[16384];
      for (int read; (read = in.read(buffer)) > 0;) {
        bytes.write(buffer, 0, read);
      }
      return bytes.toString(StandardCharsets.UTF_8.name());
    }
  }
}
