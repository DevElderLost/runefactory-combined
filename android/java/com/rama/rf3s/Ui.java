package com.rama.rf3s;

import android.content.Context;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;

final class Ui {
    static final int TEXT = 0xfff6efe8, DIM = 0xffbdb0a9, GREEN = 0xffb0562f, PANEL = 0xff2c2530;

    static int dp(Context c, float v) { return Math.round(v * c.getResources().getDisplayMetrics().density); }

    static TextView text(Context c, String s, float size, int color) {
        TextView t = new TextView(c);
        t.setText(s); t.setTextSize(size); t.setTextColor(color);
        return t;
    }
    static Button button(Context c, String s, boolean strong, View.OnClickListener l) {
        Button b = new Button(c);
        b.setText(s); b.setAllCaps(false);
        b.setOnClickListener(l);
        b.setLayoutParams(new LinearLayout.LayoutParams(-1, -2));
        return b;
    }
}
