package nl.sasrt;

import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.PackageInfo;
import android.content.pm.PackageInstaller;
import android.content.pm.PackageManager;
import android.content.pm.Signature;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.function.Consumer;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

/** New versions of the app: looks at its page of releases, fetches one when the player wants it, and hands it to Android, which asks before it installs.
 * Nothing about the player or the phone is sent; the player's files, progress and settings are not touched by an update. */
final class Updater {
  static final class Release { String version, notes, url, sum; long size; }
  interface Progress { void at(long bytes, long of); }
  private static final String STATUS = "nl.sasrt.UPDATE_STATUS";

  static String version(Context c) { try { return c.getPackageManager().getPackageInfo(c.getPackageName(), 0).versionName; } catch (PackageManager.NameNotFoundException e) { return "0"; } }
  /** Where the releases are (build_apk.py puts it in the manifest), or "". */
  private static String page(Context c) {
    try { android.os.Bundle b = c.getPackageManager().getApplicationInfo(c.getPackageName(), PackageManager.GET_META_DATA).metaData; String s = b == null ? null : b.getString("nl.sasrt.updates"); return s == null ? "" : s; } catch (PackageManager.NameNotFoundException e) { return ""; }
  }
  /** What a release says is new, in the language of the start screen: its text may have a piece for each language, under a heading with the language's name ("## Nederlands"). Else the English piece, else all of it. */
  static String notes(String body) {
    StringBuilder[] of = new StringBuilder[Words.CODES.length + 1];
    for (int i = 0; i < of.length; i++) of[i] = new StringBuilder();
    int at = of.length - 1;  // (what is under no language)
    for (String s : body.replace("\r", "").split("\n")) {
      if (s.startsWith("#")) { int n = Words.called(s.replaceAll("[#*:]", "").trim()); if (n >= 0) at = n; continue; }
      s = s.replaceAll("[*`>]", s.startsWith("* ") ? "-" : "").trim();
      if (!s.isEmpty()) of[at].append(s).append('\n');
    }
    StringBuilder t = of[Words.now()].length() > 0 ? of[Words.now()] : of[0].length() > 0 ? of[0] : of[of.length - 1];
    return t.toString().trim();
  }
  /** Whether version a is newer than b, such as 1.10 than 1.9. */
  static boolean newer(String a, String b) {
    String[] x = a.replaceFirst("^[vV]", "").split("\\."), y = b.split("\\.");
    try {
      for (int i = 0; i < Math.max(x.length, y.length); i++) { int d = (i < x.length ? Integer.parseInt(x[i]) : 0) - (i < y.length ? Integer.parseInt(y[i]) : 0); if (d != 0) return d > 0; }
    } catch (NumberFormatException e) { return false; }
    return false;
  }
  private static HttpURLConnection ask(String url) throws IOException {
    HttpURLConnection h = (HttpURLConnection) new URL(url).openConnection();
    h.setConnectTimeout(8000); h.setReadTimeout(20000); h.setRequestProperty("User-Agent", "SASRT"); h.setRequestProperty("Accept", "application/vnd.github+json, application/octet-stream");
    if (h.getResponseCode() != 200) { int code = h.getResponseCode(); h.disconnect(); throw new IOException("HTTP " + code); }
    return h;
  }
  /** Looks for a newer version, and tells it; or why there is none to tell: "" when this one is the newest. */
  static void look(Context c, Consumer<Release> found, Consumer<String> none) {
    String page = page(c), now = version(c);
    if (page.isEmpty()) { none.accept(Words.say("This version does not know yet where its updates are.")); return; }
    new Thread(() -> {
      try {
        HttpURLConnection h = ask(page);
        JSONObject o;
        try (InputStream in = h.getInputStream()) { o = new JSONObject(new String(in.readNBytes(1 << 20), StandardCharsets.UTF_8)); }
        Release r = new Release();
        r.version = o.getString("tag_name").replaceFirst("^[vV]", "");
        r.notes = o.optString("body", "");
        JSONArray a = o.getJSONArray("assets");
        for (int i = 0; i < a.length(); i++) {
          JSONObject f = a.getJSONObject(i);
          if (!f.getString("name").endsWith(".apk")) continue;
          r.url = f.getString("browser_download_url"); r.size = f.getLong("size");
          String d = f.optString("digest", "");
          if (d.startsWith("sha256:")) r.sum = d.substring(7);
        }
        if (r.url != null && r.url.startsWith(page.substring(0, page.indexOf(':') + 3)) && r.size > 0 && r.size < 1L << 30 && newer(r.version, now)) found.accept(r); else none.accept("");
      } catch (IOException | JSONException | RuntimeException e) { android.util.Log.i("sasrt", "updates: " + e); none.accept(Words.say("Could not look for updates. Is your device connected to the internet?")); }
    }).start();
  }

  /** Fetches it, makes sure that it is whole and really this app's, and gives it to Android. The end of it is told later: null when Android is asking, else what went wrong. */
  static void get(Context c, Release r, Progress p, Consumer<String> end) {
    File apk = new File(c.getCacheDir(), "update.apk"), mine = new File(c.getCacheDir(), "mine.apk");
    try {
      apk.delete();
      if (c.getCacheDir().getUsableSpace() < r.size * 3) throw new IOException(Words.say("there is not enough free space on the device."));
      MessageDigest sum = MessageDigest.getInstance("SHA-256");
      HttpURLConnection h = ask(r.url);
      long done = 0;
      try (InputStream in = h.getInputStream(); OutputStream out = new FileOutputStream(apk)) {
        byte[] b = new byte[1 << 16];
        for (int n; (n = in.read(b)) > 0; ) { out.write(b, 0, n); sum.update(b, 0, n); done += n; if (done > r.size) break; p.at(done, r.size); }
      }
      StringBuilder s = new StringBuilder();
      for (byte b : sum.digest()) s.append(String.format("%02x", b));
      if (done != r.size || r.sum != null && !r.sum.equalsIgnoreCase(s.toString()) || !ours(c, apk)) throw new IOException(Words.say("this is not a good update"));
      if (Own.is(c)) Own.make(c, apk, null, mine);
      install(c, Own.is(c) ? mine : apk, c.getPackageName(), end);
    } catch (Exception e) { end.accept(Words.say("The update could not be fetched: %s", e.getMessage())); } finally { apk.delete(); mine.delete(); }
  }
  /** The shared app, newer, and signed by its maker. (Android looks at that itself too, but not when the phone makes its own copy of it.) */
  private static boolean ours(Context c, File apk) throws Exception {
    PackageManager m = c.getPackageManager();
    PackageInfo a = m.getPackageArchiveInfo(apk.getPath(), PackageManager.GET_SIGNING_CERTIFICATES), b = m.getPackageInfo(c.getPackageName(), 0);
    if (a == null || !a.packageName.equals(Own.SHARED) || a.getLongVersionCode() <= b.getLongVersionCode() || a.signingInfo == null) return false;
    Signature[] s = a.signingInfo.getApkContentsSigners();
    if (s == null || s.length != 1) return false;
    StringBuilder t = new StringBuilder();
    for (byte x : MessageDigest.getInstance("SHA-256").digest(s[0].toByteArray())) t.append(String.format("%02x", x));
    return t.toString().equals(m.getApplicationInfo(c.getPackageName(), PackageManager.GET_META_DATA).metaData.getString("nl.sasrt.maker"));
  }
  /** Makes the app with the player's own icon and gives it to Android. The end: null when Android is asking, "" when it is there, else what went wrong. */
  static void makeOwn(Context c, byte[] icon, Consumer<String> end) {
    File mine = new File(c.getCacheDir(), "mine.apk");
    try { Own.make(c, new File(c.getApplicationInfo().sourceDir), icon, mine); install(c, mine, Own.MINE, end); }
    catch (Exception e) { android.util.Log.w("sasrt", "own app", e); end.accept(Words.say("That did not work: %s", e.getMessage())); } finally { mine.delete(); }
  }
  private static void install(Context c, File apk, String name, Consumer<String> end) throws IOException {
    PackageInstaller m = c.getPackageManager().getPackageInstaller();
    PackageInstaller.SessionParams q = new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
    q.setAppPackageName(name); q.setSize(apk.length());
    int id = m.createSession(q);
    BroadcastReceiver told = new BroadcastReceiver() {
      @Override public void onReceive(Context x, Intent i) {
        int s = i.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
        if (s == PackageInstaller.STATUS_PENDING_USER_ACTION) {
          Intent ask = i.getParcelableExtra(Intent.EXTRA_INTENT);
          if (ask != null) { end.accept(null); c.startActivity(ask.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)); }
          return;
        }
        c.unregisterReceiver(this);
        end.accept(s == PackageInstaller.STATUS_SUCCESS ? "" : Words.say(name.equals(c.getPackageName()) ? "The update was not installed." : "The app was not installed."));
      }
    };
    if (android.os.Build.VERSION.SDK_INT >= 33) c.registerReceiver(told, new IntentFilter(STATUS), Context.RECEIVER_NOT_EXPORTED); else c.registerReceiver(told, new IntentFilter(STATUS));
    try (PackageInstaller.Session s = m.openSession(id)) {
      try (InputStream in = new FileInputStream(apk); OutputStream out = s.openWrite("app", 0, apk.length())) { byte[] b = new byte[1 << 16]; for (int n; (n = in.read(b)) > 0; ) out.write(b, 0, n); s.fsync(out); }
      s.commit(PendingIntent.getBroadcast(c, id, new Intent(STATUS).setPackage(c.getPackageName()), PendingIntent.FLAG_UPDATE_CURRENT | (android.os.Build.VERSION.SDK_INT >= 31 ? PendingIntent.FLAG_MUTABLE : 0)).getIntentSender());
    } catch (IOException | RuntimeException e) { try { m.abandonSession(id); } catch (RuntimeException ignored) { } throw e; }
  }
}
