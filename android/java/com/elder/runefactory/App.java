package com.elder.runefactory;

import android.app.ActivityManager;
import android.app.Application;
import android.app.ApplicationExitInfo;
import android.os.Build;
import android.os.Environment;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.PrintWriter;
import java.io.RandomAccessFile;
import java.io.StringWriter;

/**
 * Laporan crash di folder Download. runefactory-java.txt ditulis saat ada exception Java (proses apa pun).
 * runefactory-report.txt ditulis tiap aplikasi dibuka lagi: alasan proses terakhir berhenti, logcat, dan log game.
 */
public class App extends Application {
  @Override public void onCreate() {
    super.onCreate();
    final Thread.UncaughtExceptionHandler old = Thread.getDefaultUncaughtExceptionHandler();
    Thread.setDefaultUncaughtExceptionHandler((t, e) -> {
      StringWriter s = new StringWriter();
      e.printStackTrace(new PrintWriter(s));
      save("runefactory-java.txt", new java.util.Date() + " " + getProcessName() + " thread " + t.getName() + "\n" + s);
      if (old != null) old.uncaughtException(t, e);
    });
    if (getProcessName().equals(getPackageName())) new Thread(() -> save("runefactory-report.txt", report())).start();
  }

  private String report() {
    StringBuilder r = new StringBuilder("Laporan " + new java.util.Date() + "\n" + Build.MANUFACTURER + " " + Build.MODEL + ", Android " + Build.VERSION.RELEASE + "\n");
    try {
      if (Build.VERSION.SDK_INT >= 30) {
        for (ApplicationExitInfo x : getSystemService(ActivityManager.class).getHistoricalProcessExitReasons(null, 0, 6)) {
          r.append("\n== berhenti: ").append(new java.util.Date(x.getTimestamp())).append(' ').append(x.getProcessName())
              .append(" reason=").append(x.getReason()).append(" status=").append(x.getStatus()).append(' ').append(x.getDescription()).append('\n');
          try (InputStream in = x.getTraceInputStream()) {
            if (in != null) r.append(text(read(in, 1 << 20)));
          }
        }
      }
      r.append("\n== logcat\n");
      Process p = new ProcessBuilder("logcat", "-d", "-b", "main,crash", "-t", "600").redirectErrorStream(true).start();
      try (InputStream in = p.getInputStream()) { r.append(new String(read(in, 1 << 20), "UTF-8")); }
    } catch (Exception e) { r.append("gagal mengumpulkan: ").append(e).append('\n'); }
    for (String n : new String[] {"log_rf3.txt", "log_rf4.txt"}) {
      File f = new File(getExternalFilesDir(null), n);
      try (RandomAccessFile a = new RandomAccessFile(f, "r")) {
        byte[] b = new byte[(int) Math.min(a.length(), 65536)];
        a.seek(a.length() - b.length);
        a.readFully(b);
        r.append("\n== ").append(n).append('\n').append(new String(b, "UTF-8"));
      } catch (IOException e) { r.append("\n== ").append(n).append(": belum ada\n"); }
    }
    return r.toString();
  }

  private static byte[] read(InputStream in, int max) throws IOException {
    ByteArrayOutputStream o = new ByteArrayOutputStream();
    byte[] b = new byte[8192];
    for (int n; o.size() < max && (n = in.read(b)) > 0; ) o.write(b, 0, n);
    return o.toByteArray();
  }

  /** Tombstone native berbentuk biner; cukup ambil potongan teksnya (nama library, fungsi, pesan). */
  private static String text(byte[] d) {
    StringBuilder o = new StringBuilder(), run = new StringBuilder();
    for (byte c : d) {
      if (c >= 32 && c < 127) { run.append((char) c); continue; }
      if (run.length() >= 4) o.append(run).append('\n');
      run.setLength(0);
    }
    if (run.length() >= 4) o.append(run).append('\n');
    return o.length() > 40000 ? o.substring(0, 40000) : o.toString();
  }

  private void save(String name, String body) {
    File[] dirs = {Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS), getExternalFilesDir(null)};
    for (File d : dirs) {
      try (FileOutputStream o = new FileOutputStream(new File(d, name))) {
        o.write(body.getBytes("UTF-8"));
        return;
      } catch (IOException e) { /* belum ada akses semua file: pakai folder aplikasi */ }
    }
  }
}
