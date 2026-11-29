package com.nenuadrian.friends;

import android.app.Activity;
import android.os.Bundle;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.util.Arrays;
import java.util.Comparator;

/** The app's first screen: Elena's friends, by name, with the city each lives in. */
public final class FriendsActivity extends Activity {
  @Override
  protected void onCreate(Bundle state) {
    super.onCreate(state);
    setContentView(R.layout.friends);
  }

  @Override
  protected void onResume() {
    super.onResume();
    String[][] friends = FriendsApp.graph(this).query("MATCH (me {name: "
        + Graph.quote(FriendsApp.ME) + "})-[:KNOWS]-(friend) RETURN friend.name, friend.city");
    // Our Cypher has no ORDER BY, so the rows are sorted here.
    Arrays.sort(friends, Comparator.comparing((String[] row) -> row[0]));

    ((TextView) findViewById(R.id.summary))
        .setText(getResources().getQuantityString(
            R.plurals.summary, friends.length, FriendsApp.ME, friends.length));
    LinearLayout list = findViewById(R.id.friends);
    list.removeAllViews();
    for (String[] friend : friends) {
      Rows.add(this, list, friend[0], friend[1]);
    }
  }
}
