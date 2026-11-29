package com.nenuadrian.friends;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.view.View;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Comparator;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;

/**
 * The app's first screen: the people Elena might know, who are friends of her friends, with the
 * most friends in common first, then her friends, by name.
 */
public final class FriendsActivity extends Activity {
  private static final int SUGGESTIONS = 5;

  @Override
  protected void onCreate(Bundle state) {
    super.onCreate(state);
    setContentView(R.layout.friends);
  }

  // The lists are made again each time the screen shows, as a friend added on a person's screen
  // changes both.
  @Override
  protected void onResume() {
    super.onResume();
    Graph graph = FriendsApp.graph(this);
    String me = Graph.quote(FriendsApp.ME);
    String[][] friends = graph.query(
        "MATCH (me {name: " + me + "})-[:KNOWS]-(friend) RETURN friend.name, friend.city");
    // Our Cypher has no ORDER BY, so the rows are sorted here.
    Arrays.sort(friends, Comparator.comparing((String[] row) -> row[0]));
    Set<String> known = new HashSet<>();
    for (String[] friend : friends) {
      known.add(friend[0]);
    }

    // Two hops out along KNOWS, either way, are the friends of Elena's friends: a row for each
    // friend they have in common with her. Our Cypher can't count them yet, nor leave out the
    // people she knows already, so that's done here.
    String[][] reached = graph.query("MATCH (me {name: " + me
        + "})-[:KNOWS]-(friend)-[:KNOWS]-(other) WHERE other.name <> " + me
        + " RETURN other.name, friend.name");
    Map<String, Integer> mutual = new HashMap<>();
    for (String[] row : reached) {
      if (!known.contains(row[0])) {
        mutual.merge(row[0], 1, Integer::sum);
      }
    }
    List<Map.Entry<String, Integer>> suggestions = new ArrayList<>(mutual.entrySet());
    suggestions.sort(Map.Entry.<String, Integer>comparingByValue().reversed().thenComparing(
        Map.Entry.comparingByKey()));

    ((TextView) findViewById(R.id.summary))
        .setText(getResources().getQuantityString(
            R.plurals.summary, friends.length, FriendsApp.ME, friends.length));
    LinearLayout list = findViewById(R.id.suggestions);
    list.removeAllViews();
    for (Map.Entry<String, Integer> suggestion :
        suggestions.subList(0, Math.min(SUGGESTIONS, suggestions.size()))) {
      int count = suggestion.getValue();
      String detail = getResources().getQuantityString(R.plurals.mutual, count, count);
      open(Rows.add(this, list, suggestion.getKey(), detail), suggestion.getKey());
    }
    list = findViewById(R.id.friends);
    list.removeAllViews();
    for (String[] friend : friends) {
      open(Rows.add(this, list, friend[0], friend[1]), friend[0]);
    }
  }

  private void open(View row, String name) {
    row.setOnClickListener(
        view -> startActivity(new Intent(this, PersonActivity.class).putExtra("name", name)));
  }
}
