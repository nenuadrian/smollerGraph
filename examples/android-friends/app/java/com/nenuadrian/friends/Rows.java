package com.nenuadrian.friends;

import android.app.Activity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.TextView;

/** A row for a person: a circle with their initials, their name, and a line under it. */
final class Rows {
  // The circles' colours, one picked by each name, so a person keeps theirs.
  private static final int[] COLOURS = {
      0xFF2E7D32, 0xFF00838F, 0xFF5E35B1, 0xFFC62828, 0xFFEF6C00, 0xFF6D4C41, 0xFF1565C0};

  private Rows() {}

  static View add(Activity activity, ViewGroup list, String name, String detail) {
    View row = activity.getLayoutInflater().inflate(R.layout.row, list, false);
    paint(row.findViewById(R.id.avatar), name);
    ((TextView) row.findViewById(R.id.name)).setText(name);
    ((TextView) row.findViewById(R.id.detail)).setText(detail);
    list.addView(row);
    return row;
  }

  /** Gives a person's circle their initials and their colour. */
  static void paint(TextView avatar, String name) {
    avatar.setText(initials(name));
    avatar.getBackground().mutate().setTint(
        COLOURS[Math.floorMod(name.hashCode(), COLOURS.length)]);
  }

  private static String initials(String name) {
    StringBuilder initials = new StringBuilder();
    for (String word : name.split(" ")) {
      if (!word.isEmpty() && initials.length() < 2) {
        initials.append(word.charAt(0));
      }
    }
    return initials.toString();
  }
}
