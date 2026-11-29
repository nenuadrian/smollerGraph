package com.nenuadrian.friends;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.io.IOException;
import java.util.Arrays;
import java.util.Comparator;

/**
 * A person's screen: where they live, how to write to them, the friends they have in common with
 * Elena, and a button that makes them her friend, if they aren't yet.
 */
public final class PersonActivity extends Activity {
  private String name;

  @Override
  protected void onCreate(Bundle state) {
    super.onCreate(state);
    setContentView(R.layout.person);
    name = getIntent().getStringExtra("name");
    findViewById(R.id.add).setOnClickListener(view -> addFriend());
  }

  @Override
  protected void onResume() {
    super.onResume();
    show();
  }

  private void show() {
    Graph graph = FriendsApp.graph(this);
    String me = Graph.quote(FriendsApp.ME);
    String person = Graph.quote(name);
    String[] details = graph.query("MATCH (p {name: " + person + "}) RETURN p.city, p.email")[0];
    int friends = graph.query("MATCH (p {name: " + person + "})-[:KNOWS]-(f) RETURN f.name").length;
    boolean known = graph
                        .query("MATCH (me {name: " + me + "})-[:KNOWS]-(p {name: " + person
                            + "}) RETURN p.name")
                        .length
        > 0;
    String[][] mutual =
        graph.query("MATCH (me {name: " + me + "})-[:KNOWS]-(friend)-[:KNOWS]-(p {name: " + person
            + "}) RETURN friend.name, friend.city");
    Arrays.sort(mutual, Comparator.comparing((String[] row) -> row[0]));

    TextView avatar = findViewById(R.id.avatar);
    Rows.paint(avatar, name);
    ((TextView) findViewById(R.id.name)).setText(name);
    ((TextView) findViewById(R.id.city)).setText(details[0]);
    ((TextView) findViewById(R.id.email)).setText(details[1]);
    ((TextView) findViewById(R.id.friends))
        .setText(getResources().getQuantityString(R.plurals.friends, friends, friends));
    Button add = findViewById(R.id.add);
    add.setEnabled(!known);
    add.setText(known ? R.string.friends_already : R.string.add_friend);
    ((TextView) findViewById(R.id.mutual))
        .setText(getResources().getQuantityString(R.plurals.mutual, mutual.length, mutual.length));
    LinearLayout list = findViewById(R.id.mutual_friends);
    list.removeAllViews();
    for (String[] friend : mutual) {
      View row = Rows.add(this, list, friend[0], friend[1]);
      row.setOnClickListener(view
          -> startActivity(new Intent(this, PersonActivity.class).putExtra("name", friend[0])));
    }
  }

  // A friendship is a fact, as the people in assets/friends.txt are, which the graph writes to its
  // files before load returns.
  private void addFriend() {
    try {
      FriendsApp.graph(this).load("(" + FriendsApp.ME + ")-[:KNOWS]->(" + name + ")");
    } catch (IOException e) {
      throw new IllegalStateException("can't add " + name, e);
    }
    show();
  }
}
