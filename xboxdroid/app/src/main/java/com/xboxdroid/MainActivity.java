package com.xboxdroid;

import android.app.Activity;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.graphics.Typeface;
import android.os.Build;
import android.os.Bundle;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

public class MainActivity extends Activity {
    static { System.loadLibrary("xboxdroid"); }
    static native String runDiagnostics();

    private String report = "";

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        Button copy = new Button(this);
        copy.setText("Copy report");
        TextView tv = new TextView(this);
        tv.setTypeface(Typeface.MONOSPACE);
        tv.setTextSize(11f);
        tv.setTextIsSelectable(true);
        tv.setPadding(16, 16, 16, 16);
        tv.setText("Running diagnostics...");
        ScrollView sv = new ScrollView(this);
        sv.addView(tv);
        root.addView(copy);
        root.addView(sv);
        setContentView(root);

        copy.setOnClickListener(v -> {
            ClipboardManager cm = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
            cm.setPrimaryClip(ClipData.newPlainText("xboxdroid", report));
            Toast.makeText(this, "Copied", Toast.LENGTH_SHORT).show();
        });

        new Thread(() -> {
            String r;
            try { r = runDiagnostics(); }
            catch (Throwable t) { r = "Diagnostics crashed: " + t; }
            final String head = "Device: " + Build.MANUFACTURER + " " + Build.MODEL
                + "\nBoard/SoC: " + Build.BOARD + " / " + Build.HARDWARE
                + "\nAndroid " + Build.VERSION.RELEASE + " (API " + Build.VERSION.SDK_INT + ")"
                + "\nABIs: " + String.join(",", Build.SUPPORTED_ABIS) + "\n\n";
            report = head + r;
            runOnUiThread(() -> tv.setText(report));
        }).start();
    }
}
