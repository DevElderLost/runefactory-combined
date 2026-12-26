package com.elder.runefactory;

import android.app.Activity;
import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.DocumentsContract;
import android.provider.Settings;
import android.text.Editable;
import android.text.InputType;
import android.text.TextWatcher;
import android.util.TypedValue;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Switch;
import java.io.IOException;
import android.widget.TextView;
import java.io.File;

/** Satu layar untuk dua game: game ditentukan dari isi folder yang dipilih. */
public class MainActivity extends Activity {
  private static final int PICK = 1;
  private EditText path;
  private TextView info, out;
  private Button play, options, env;
  private Switch dxvk, low, wide;
  private boolean syncing;
  private String gameDir;  // folder yang berisi exe, atau null
  private String game;     // "rf3", "rf4" atau null

  @Override protected void onCreate(Bundle b) {
    super.onCreate(b);
    if (!isTaskRoot()) { finish(); return; }  // ikon ditekan saat game berjalan: kembali ke game
    int pad = (int) TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, 12, getResources().getDisplayMetrics());
    LinearLayout root = new LinearLayout(this);
    root.setOrientation(LinearLayout.VERTICAL);
    root.setPadding(pad, pad * 2, pad, pad);

    TextView title = new TextView(this);
    title.setText("Rune Factory 3 & 4 Special port");
    title.setTextSize(18);
    root.addView(title);

    path = new EditText(this);
    path.setSingleLine(true);
    path.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_URI);
    path.setHint("Folder game PC (RF3 atau RF4)");
    path.setText(getPreferences(MODE_PRIVATE).getString("dir", ""));
    root.addView(path);

    button(root, "Beri akses semua file", this::askAccess);
    button(root, "Pilih folder game", () -> startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), PICK));
    info = new TextView(this);
    root.addView(info);
    dxvk = new Switch(this);
    dxvk.setText("Vulkan / DXVK (eksperimen, hanya RF3)");
    dxvk.setOnCheckedChangeListener((v, on) -> { if (!syncing) setDxvk(on); });
    root.addView(dxvk);
    env = button(root, "Environment DXVK / Turnip", () -> { if (gameDir != null) EnvDialog.show(this, gameDir); });
    low = flag(root, "Resolusi render rendah 544p (mati = default)", "res960.txt");
    wide = flag(root, "Layar penuh / wide (mati = 16:9, hanya RF3)", "wide.txt");
    play = button(root, "Jalankan game", () -> open(true));
    options = button(root, "Pengaturan, cheat & save game", () -> open(false));
    button(root, "Lihat log", this::showLog);

    out = new TextView(this);
    out.setTypeface(android.graphics.Typeface.MONOSPACE);
    out.setTextSize(11);
    out.setTextIsSelectable(true);
    ScrollView sv = new ScrollView(this);
    sv.addView(out);
    root.addView(sv, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f));
    // layar landscape di ponsel pendek: seluruh halaman harus bisa digulir
    ScrollView all = new ScrollView(this);
    all.setFillViewport(true);
    all.addView(root);
    setContentView(all);
    path.addTextChangedListener(new TextWatcher() {
      @Override public void beforeTextChanged(CharSequence s, int a, int c, int d) {}
      @Override public void onTextChanged(CharSequence s, int a, int b, int c) {}
      @Override public void afterTextChanged(Editable s) { detect(); }
    });
  }

  private Button button(LinearLayout l, String text, Runnable r) {
    Button b = new Button(this);
    b.setText(text);
    b.setOnClickListener(v -> r.run());
    l.addView(b);
    return b;
  }

  @Override protected void onResume() {
    super.onResume();
    if (path != null) detect();
  }

  private static String gameIn(File dir) {
    if (new File(dir, "RF4S.exe").isFile()) return "rf4";
    if (new File(dir, "Rune Factory 3 Special.exe").isFile()) return "rf3";
    return null;
  }

  private void detect() {
    String dir = path.getText().toString().trim();
    gameDir = null;
    game = null;
    int found = 0;
    if (!dir.isEmpty() && hasAccess()) {
      File root = new File(dir);
      if (gameIn(root) != null) { gameDir = dir; game = gameIn(root); found = 1; }
      else {
        File[] sub = root.listFiles();
        if (sub != null) for (File f : sub) {
          String g = gameIn(f);
          if (g != null) { gameDir = f.getPath(); game = g; found++; }
        }
      }
    }
    if (found > 1) { gameDir = null; game = null; }  // jangan menebak
    info.setText(!hasAccess() ? "Akses file belum diberikan."
      : found > 1 ? "Ada lebih dari satu game di folder ini. Pilih folder salah satu game."
      : game == null ? "Game tidak ditemukan di folder ini."
      : "Terdeteksi: Rune Factory " + game.substring(2) + " Special  |  log: log_" + game + ".txt\n" + gameDir);
    play.setEnabled(game != null);
    options.setEnabled(game != null);
    boolean rf3 = "rf3".equals(game);
    syncing = true;
    dxvk.setChecked(rf3 && new File(gameDir, "dxvk.txt").exists());
    syncing = false;
    dxvk.setEnabled(rf3);
    env.setEnabled(rf3);
    syncing = true;
    low.setChecked(game != null && new File(gameDir, "res960.txt").exists());
    wide.setChecked(rf3 && new File(gameDir, "wide.txt").exists());
    syncing = false;
    low.setEnabled(game != null);
    wide.setEnabled(rf3);
    getPreferences(MODE_PRIVATE).edit().putString("dir", dir).apply();
  }

  /** Sakelar yang disimpan sebagai file di folder game, seperti gles.txt di komodo. */
  private Switch flag(LinearLayout root, String text, String name) {
    Switch s = new Switch(this);
    s.setText(text);
    s.setOnCheckedChangeListener((v, on) -> {
      if (syncing || gameDir == null) return;
      File f = new File(gameDir, name);
      try {
        if (on) f.createNewFile(); else f.delete();
      } catch (IOException e) { out.setText("Gagal menulis " + f + ": " + e.getMessage()); }
      detect();
    });
    root.addView(s);
    return s;
  }

  private void setDxvk(boolean on) {
    if (gameDir == null) return;
    File f = new File(gameDir, "dxvk.txt");
    try {
      if (on && !new File(gameDir, "dxvk/d3d11.dll").isFile()) out.setText("Taruh d3d11.dll dan dxgi.dll (DXVK x64) di folder dxvk di dalam folder game.");
      else if (on) f.createNewFile();
      if (!on) f.delete();
    } catch (IOException e) { out.setText("Gagal menulis " + f + ": " + e.getMessage()); }
    detect();
  }

  private void open(boolean autostart) {
    detect();
    if (game == null) return;
    Class<?> c = game.equals("rf3") ? com.rama.rf3s.LauncherActivity.class : com.rama.rf4s.LauncherActivity.class;
    startActivity(new Intent(this, c).putExtra("game", gameDir).putExtra("autostart", autostart));
  }

  private void showLog() {
    if (game == null) { out.setText("Pilih folder game dulu."); return; }
    File f = new File(getExternalFilesDir(null), "log_" + game + ".txt");
    try (java.io.RandomAccessFile r = new java.io.RandomAccessFile(f, "r")) {
      byte[] b = new byte[(int) Math.min(r.length(), 16384)];  // ujung log saja
      r.seek(r.length() - b.length);
      r.readFully(b);
      out.setText(f + "\n\n" + new String(b, "UTF-8"));
    } catch (java.io.IOException e) { out.setText("Belum ada log: " + f); }
  }

  private boolean hasAccess() {
    return Build.VERSION.SDK_INT < 30 || Environment.isExternalStorageManager();
  }

  private void askAccess() {
    if (Build.VERSION.SDK_INT >= 30) startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION, Uri.parse("package:" + getPackageName())));
    else requestPermissions(new String[] {android.Manifest.permission.READ_EXTERNAL_STORAGE}, 1);
  }

  @Override protected void onActivityResult(int req, int res, Intent d) {
    super.onActivityResult(req, res, d);
    if (req != PICK || res != RESULT_OK || d == null || d.getData() == null) return;
    Uri u = d.getData();
    if (!"com.android.externalstorage.documents".equals(u.getAuthority())) { out.setText("Folder harus ada di penyimpanan perangkat atau kartu SD."); return; }
    String[] id = DocumentsContract.getTreeDocumentId(u).split(":", 2);
    String home = Environment.getExternalStorageDirectory().getPath();
    String base = id[0].equals("primary") ? home : id[0].equals("home") ? home + "/Documents" : "/storage/" + id[0];
    path.setText(id.length > 1 && !id[1].isEmpty() ? base + "/" + id[1] : base);
  }
}
