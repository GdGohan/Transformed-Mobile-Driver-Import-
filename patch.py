"""Aplica o Turnip (driver importável) e usa -mcpu=generic (sem LSE). Rodar na raiz do repositório: python patch.py"""
import argparse
import pathlib
import re
import subprocess
import sys

MANIFEST = pathlib.Path('android-port/app/AndroidManifest.xml')
# The package of the built app. Change it here, or with: python patch.py --package nl.sasrt.app
PACKAGE = 'nl.sasrt.vkt'

PATCH = r'''diff --git a/android-port/app/AndroidManifest.xml b/android-port/app/AndroidManifest.xml
index cf8f37d..76dc159 100644
--- a/android-port/app/AndroidManifest.xml
+++ b/android-port/app/AndroidManifest.xml
@@ -9,7 +9,7 @@
   <uses-permission android:name="android.permission.REQUEST_INSTALL_PACKAGES"/>
   <uses-permission android:name="android.permission.UPDATE_PACKAGES_WITHOUT_USER_ACTION"/>
   <application android:label="Sonic Transformed" android:icon="@mipmap/icon" android:theme="@style/Game" android:appCategory="game" android:allowBackup="false"
-               android:hasCode="true" android:extractNativeLibs="false" android:largeHeap="false" android:resizeableActivity="false">
+               android:hasCode="true" android:extractNativeLibs="true" android:largeHeap="false" android:resizeableActivity="false">
     <meta-data android:name="android.game_mode_config" android:resource="@xml/game_mode_config"/>
     <meta-data android:name="nl.sasrt.updates" android:value="@string/updates"/>
     <meta-data android:name="nl.sasrt.reports" android:value="@string/reports"/>
@@ -22,5 +22,14 @@
     </activity>
     <activity android:name="nl.sasrt.game.GameActivity" android:process=":game" android:exported="true" android:launchMode="singleTask" android:screenOrientation="sensorLandscape"
               android:configChanges="orientation|screenSize|smallestScreenSize|screenLayout|keyboard|keyboardHidden|navigation|uiMode|density|fontScale|locale|layoutDirection|colorMode"/>
+    <activity android:name="nl.sasrt.DriverActivity" android:exported="true" android:label="Driver Sonic">
+      <intent-filter><action android:name="android.intent.action.MAIN"/><category android:name="android.intent.category.LAUNCHER"/></intent-filter>
+    </activity>
+      <activity android:name="nl.sasrt.ModsActivity" android:exported="true" android:label="Mods Sonic">
+      <intent-filter>
+        <action android:name="android.intent.action.MAIN"/>
+        <category android:name="android.intent.category.LAUNCHER"/>
+      </intent-filter>
+    </activity>
   </application>
 </manifest>
diff --git a/android-port/app/java/nl/sasrt/DriverActivity.java b/android-port/app/java/nl/sasrt/DriverActivity.java
new file mode 100644
index 0000000..58ebd78
--- /dev/null
+++ b/android-port/app/java/nl/sasrt/DriverActivity.java
@@ -0,0 +1,224 @@
+package nl.sasrt;
+
+import android.app.Activity;
+import android.app.ActivityManager;
+import android.app.AlertDialog;
+import android.content.DialogInterface;
+import android.content.Intent;
+import android.net.Uri;
+import android.os.Bundle;
+import android.os.Process;
+import android.widget.Toast;
+import java.io.File;
+import java.io.FileInputStream;
+import java.io.FileOutputStream;
+import java.io.IOException;
+import java.io.InputStream;
+import java.io.OutputStream;
+import java.nio.charset.Charset;
+import java.util.Locale;
+import java.util.zip.ZipEntry;
+import java.util.zip.ZipInputStream;
+import org.json.JSONObject;
+
+/**
+ * Chooses the graphics driver that libvkturn.so gives (host/turnip), also one out of a .zip as made for AdrenoTools
+ * (meta.json and the libraries). It has an icon of its own and never loads Vulkan, so it still opens when a driver
+ * makes the app crash.
+ */
+public final class DriverActivity extends Activity {
+  private static final int CHOOSE_ZIP = 1;
+  private static final long LARGEST = 256L << 20;
+  private static final Charset UTF8 = Charset.forName("UTF-8");
+  private static final String[] MODES = {"auto", "system", "turnip", "custom"};
+
+  @Override
+  protected void onCreate(Bundle state) {
+    super.onCreate(state);
+    if (state == null) {
+      ask();
+    }
+  }
+
+  private static String say(String english, String portuguese) {
+    return Locale.getDefault().getLanguage().equals("pt") ? portuguese : english;
+  }
+
+  private File folder() {
+    File folder = new File(getFilesDir(), "driver");
+    folder.mkdirs();
+    return folder;
+  }
+
+  private String imported() {
+    String name = read(new File(folder(), "name"));
+    return new File(folder(), "custom/main").isFile() ? name : null;
+  }
+
+  private void ask() {
+    String chosen = read(new File(folder(), "mode"));
+    int now = 0;
+    for (int i = 1; i < MODES.length; i++) {
+      if (MODES[i].equals(chosen)) {
+        now = i;
+      }
+    }
+    final String custom = imported();
+    String[] names = {say("Automatic", "Automático"), say("Device's own driver", "Driver do aparelho"),
+        say("Built-in Turnip", "Turnip embutido"),
+        custom == null ? say("Imported: none yet", "Importado: nenhum") : say("Imported: ", "Importado: ") + custom};
+    new AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert)
+        .setTitle(say("Graphics driver (Adreno / Mali)", "Driver de vídeo (Adreno / Mali)"))
+        .setSingleChoiceItems(names, now, new DialogInterface.OnClickListener() {
+          @Override
+          public void onClick(DialogInterface dialog, int which) {
+            if (which == 3 && custom == null) {
+              dialog.dismiss();
+              chooseZip();
+            } else {
+              dialog.dismiss();
+              use(MODES[which]);
+            }
+          }
+        })
+        .setPositiveButton(say("Import .zip", "Importar .zip"), new DialogInterface.OnClickListener() {
+          @Override
+          public void onClick(DialogInterface dialog, int which) {
+            chooseZip();
+          }
+        })
+        .setNegativeButton(say("Close", "Fechar"), new DialogInterface.OnClickListener() {
+          @Override
+          public void onClick(DialogInterface dialog, int which) {
+            finish();
+          }
+        })
+        .setOnCancelListener(new DialogInterface.OnCancelListener() {
+          @Override
+          public void onCancel(DialogInterface dialog) {
+            finish();
+          }
+        })
+        .show();
+  }
+
+  private void chooseZip() {
+    startActivityForResult(
+        new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), CHOOSE_ZIP);
+  }
+
+  @Override
+  protected void onActivityResult(int request, int result, Intent data) {
+    if (request != CHOOSE_ZIP || result != RESULT_OK || data == null || data.getData() == null) {
+      ask();
+      return;
+    }
+    try {
+      importZip(data.getData());
+      use("custom");
+    } catch (Exception e) {
+      Toast.makeText(this, say("Not imported: ", "Não importado: ") + e.getMessage(), Toast.LENGTH_LONG).show();
+      ask();
+    }
+  }
+
+  /** Takes it apart next to the old one, which stays when this one is no good. */
+  private void importZip(Uri uri) throws Exception {
+    File fresh = new File(folder(), "new");
+    delete(fresh);
+    fresh.mkdirs();
+    long total = 0;
+    byte[] buffer = new byte[1 << 16];
+    try (InputStream in = getContentResolver().openInputStream(uri); ZipInputStream zip = new ZipInputStream(in)) {
+      for (ZipEntry entry = zip.getNextEntry(); entry != null; entry = zip.getNextEntry()) {
+        String name = new File(entry.getName()).getName(); // (no folders, so nothing lands outside)
+        if (entry.isDirectory() || name.isEmpty() || name.startsWith(".")) {
+          continue;
+        }
+        try (OutputStream out = new FileOutputStream(new File(fresh, name))) {
+          for (int n = zip.read(buffer); n > 0; n = zip.read(buffer)) {
+            total += n;
+            if (total > LARGEST) {
+              throw new IOException(say("too large", "grande demais"));
+            }
+            out.write(buffer, 0, n);
+          }
+        }
+      }
+    }
+    File meta = new File(fresh, "meta.json");
+    if (!meta.isFile()) {
+      throw new IOException(say("there is no meta.json in it", "o zip não tem meta.json"));
+    }
+    JSONObject about = new JSONObject(read(meta));
+    String library = about.getString("libraryName");
+    File driver = new File(fresh, library);
+    if (!library.equals(driver.getName()) || !isArm64(driver)) {
+      throw new IOException(say("no 64 bit driver in it", "não tem um driver ARM64"));
+    }
+    write(new File(fresh, "main"), library);
+    String name = about.optString("name", library);
+    File custom = new File(folder(), "custom");
+    delete(custom);
+    if (!fresh.renameTo(custom)) {
+      throw new IOException(say("could not be saved", "não foi possível salvar"));
+    }
+    write(new File(folder(), "name"), name);
+  }
+
+  private static boolean isArm64(File file) throws IOException {
+    byte[] head = new byte[20];
+    try (InputStream in = new FileInputStream(file)) {
+      return in.read(head) == head.length && head[0] == 0x7f && head[1] == 'E' && head[2] == 'L' && head[3] == 'F'
+          && head[4] == 2 && (head[18] & 0xff) == 183;
+    }
+  }
+
+  /** The app is ended, as a process keeps the driver it began with. */
+  private void use(String mode) {
+    try {
+      write(new File(folder(), "mode"), mode);
+    } catch (IOException e) {
+      Toast.makeText(this, e.getMessage(), Toast.LENGTH_LONG).show();
+      finish();
+      return;
+    }
+    Toast.makeText(getApplicationContext(), say("Saved. Open the game again.", "Salvo. Abra o jogo de novo."),
+        Toast.LENGTH_LONG).show();
+    finishAffinity();
+    ActivityManager manager = (ActivityManager) getSystemService(ACTIVITY_SERVICE);
+    for (ActivityManager.RunningAppProcessInfo process : manager.getRunningAppProcesses()) {
+      if (process.pid != Process.myPid() && process.uid == Process.myUid()) {
+        Process.killProcess(process.pid);
+      }
+    }
+    Process.killProcess(Process.myPid());
+  }
+
+  private static String read(File file) {
+    try (InputStream in = new FileInputStream(file)) {
+      byte[] bytes = new byte[(int) Math.min(file.length(), 1 << 16)];
+      int length = 0;
+      for (int n = 0; length < bytes.length && (n = in.read(bytes, length, bytes.length - length)) > 0; length += n) {}
+      return new String(bytes, 0, length, UTF8).trim();
+    } catch (IOException e) {
+      return "";
+    }
+  }
+
+  private static void write(File file, String text) throws IOException {
+    try (OutputStream out = new FileOutputStream(file)) {
+      out.write(text.getBytes(UTF8));
+    }
+  }
+
+  private static void delete(File file) {
+    File[] inside = file.listFiles();
+    if (inside != null) {
+      for (File each : inside) {
+        delete(each);
+      }
+    }
+    file.delete();
+  }
+}
diff --git a/android-port/app/java/nl/sasrt/ModPacks.java b/android-port/app/java/nl/sasrt/ModPacks.java
new file mode 100644
index 0000000..6ea1734
--- /dev/null
+++ b/android-port/app/java/nl/sasrt/ModPacks.java
@@ -0,0 +1,264 @@
+package nl.sasrt;
+
+import java.io.*;
+import java.nio.*;
+import java.nio.file.*;
+import java.util.*;
+
+/** Builds the folder the game reads before its own files. Mods replace files, also files inside a pack (.toc + .Mxx). */
+public final class ModPacks {
+  private static final class Pack {
+    File toc;
+    ByteBuffer table;
+    final Map<Integer, File> changed = new TreeMap<>(); // entry (byte offset in the table) -> new data
+  }
+
+  static String say(String english, String portuguese) {
+    return Locale.getDefault().getLanguage().equals("pt") ? portuguese : english;
+  }
+
+  // The graphics settings of the enabled mods, after the chosen level's: a later value wins.
+  public static String options(File game, String chosen) {
+    try {
+      File active = new File(game, "mods/graphics.active");
+      return active.isFile() ? chosen + " " + new String(Files.readAllBytes(active.toPath()), "UTF-8") : chosen;
+    } catch (IOException e) {
+      return chosen;
+    }
+  }
+
+  static void unmunge(byte[] data) {
+    for (int i = 0; i < data.length; i++) {
+      int key = PackKey.at(i & 1023);
+      data[i] ^= (byte) (key << 4 | key >> 4);
+    }
+  }
+
+  static ByteBuffer table(File toc) throws IOException {
+    byte[] data = Files.readAllBytes(toc.toPath());
+    boolean munged = data.length >= 28;
+    int[] mark = {136, 186, 0, 126, 105, 70, 218, 208, 254, 151, 1, 166, 150, 187, 91, 26};
+    for (int i = 0; munged && i < 16; i++) munged = (data[i] & 255) == mark[i];
+    if (munged) unmunge(data);
+    return ByteBuffer.wrap(data).order(ByteOrder.LITTLE_ENDIAN);
+  }
+
+  private static int hash(String name) {
+    if (name.startsWith("#")) return (int) Long.parseLong(name.substring(1));
+    int hash = 0x811C9DC5;
+    for (char c : name.toLowerCase(Locale.ROOT).toCharArray()) hash = hash * 0x01000193 ^ (byte) c;
+    return hash;
+  }
+
+  private static int entry(ByteBuffer t, int index) {
+    return t.getInt(20) + index * 24;
+  }
+
+  /** The entry of a file inside a pack, or -1. */
+  static int find(ByteBuffer t, List<String> parts) {
+    int at = entry(t, 0);
+    for (String part : parts) {
+      if ((t.get(at + 4) & 1) == 0) return -1;
+      int wanted;
+      try {
+        wanted = hash(part);
+      } catch (NumberFormatException e) {
+        return -1;
+      }
+      int first = t.getInt(at + 12), count = t.getInt(at + 16), found = -1;
+      for (int i = 0; i < count && found < 0; i++) {
+        if (t.getInt(entry(t, first + i)) == wanted) found = entry(t, first + i);
+      }
+      if (found < 0) return -1;
+      at = found;
+    }
+    return (t.get(at + 4) & 1) == 0 ? at : -1;
+  }
+
+  private static File child(File folder, String name) {
+    String[] names = folder.list();
+    if (names != null) {
+      for (String n : names) if (n.equalsIgnoreCase(name)) return new File(folder, n);
+    }
+    return null;
+  }
+
+  static File packData(File toc, int index) {
+    String name = toc.getName().substring(0, toc.getName().length() - 4);
+    return child(toc.getParentFile(), String.format(Locale.ROOT, "%s.M%02d", name, index));
+  }
+
+  private static void files(File folder, String prefix, Map<String, File> into) {
+    File[] all = folder.listFiles();
+    if (all == null) return;
+    for (File f : all) {
+      if (f.isDirectory()) files(f, prefix + f.getName() + "/", into);
+      else into.put((prefix + f.getName()).toLowerCase(Locale.ROOT), f);
+    }
+  }
+
+  private static String relative(File game, File file) {
+    return file.getPath().substring(game.getPath().length() + 1);
+  }
+
+  /** mods: the highest priority first. Returns what was done, for the screen. */
+  static String apply(File game, List<File> mods, File overlay) throws IOException {
+    List<Map.Entry<String, File>> wanted = new ArrayList<>();
+    for (File mod : mods) { // the highest first: it claims a target before the others
+      Map<String, File> own = new TreeMap<>();
+      files(mod, "", own);
+      wanted.addAll(own.entrySet());
+    }
+    Set<String> claimed = new HashSet<>();
+    File next = new File(game, overlay.getName() + ".new");
+    delete(next);
+    Map<File, Pack> packs = new HashMap<>();
+    int loose = 0, inside = 0;
+    Map<String, String> graphics = new TreeMap<>();
+    List<String> unknown = new ArrayList<>();
+    for (Map.Entry<String, File> one : wanted) {
+      List<String> parts = Arrays.asList(one.getKey().split("/"));
+      if (parts.get(parts.size() - 1).equals("graphics.txt") && !parts.contains("data")) {
+        for (String line : Files.readAllLines(one.getValue().toPath())) {
+          String[] pair = line.trim().split("=");
+          // the highest mod came first, so it keeps its value
+          if (pair.length == 2 && pair[0].matches("SART_[A-Z]+") && pair[1].matches("-?\\d+")) graphics.putIfAbsent(pair[0], pair[1]);
+        }
+        continue;
+      }
+      int data = parts.indexOf("data"); // whatever folder wraps the mod is left out
+      File at = game;
+      boolean done = false;
+      for (int i = data; i >= 0 && i < parts.size() && !done; i++) {
+        String part = parts.get(i);
+        File here = child(at, part);
+        boolean last = i == parts.size() - 1;
+        if (here != null && last && here.isFile()) {
+          if (claimed.add(here.getPath())) {
+            copy(one.getValue(), new File(next, relative(game, here)));
+            loose++;
+          }
+          done = true;
+        } else if (here != null && here.isDirectory()) {
+          at = here;
+        } else {
+          File toc = child(at, part.endsWith(".toc") ? part : part + ".toc");
+          if (toc == null || last) break;
+          Pack pack = packs.get(toc);
+          if (pack == null) {
+            pack = new Pack();
+            pack.toc = toc;
+            pack.table = table(toc);
+            packs.put(toc, pack);
+          }
+          int found = find(pack.table, parts.subList(i + 1, parts.size()));
+          if (found < 0) break;
+          if (claimed.add(toc.getPath() + "|" + found)) {
+            pack.changed.put(found, one.getValue());
+            inside++;
+          }
+          done = true;
+        }
+      }
+      if (!done) unknown.add(one.getKey());
+    }
+    for (Pack pack : packs.values()) write(game, pack, next);
+    File active = new File(game, "mods/graphics.active");
+    active.delete();
+    if (!graphics.isEmpty()) {
+      String text = "";
+      for (Map.Entry<String, String> one : graphics.entrySet()) text += one.getKey() + "=" + one.getValue() + " ";
+      active.getParentFile().mkdirs();
+      Files.write(active.toPath(), text.getBytes("UTF-8"));
+    }
+    delete(overlay);
+    if (loose + inside > 0 && !next.renameTo(overlay)) throw new IOException(say("could not rename ", "não consegui renomear ") + next);
+    String text = say("Loose files: ", "Arquivos soltos: ") + loose + say("\nInside packs: ", "\nDentro de pacotes: ") + inside
+        + say("\nGraphics settings: ", "\nAjustes gráficos: ") + graphics.size() + say("\nIgnored: ", "\nIgnorados: ") + unknown.size();
+    for (int i = 0; i < unknown.size() && i < 8; i++) text += "\n  " + unknown.get(i);
+    return text;
+  }
+
+  // The new data goes at the end of a copy of its pack, so that packs loaded whole into memory work too.
+  private static void write(File game, Pack pack, File next) throws IOException {
+    ByteBuffer t = pack.table;
+    for (Map.Entry<Integer, File> one : pack.changed.entrySet()) {
+      int at = one.getKey();
+      File original = packData(pack.toc, t.getInt(at + 8));
+      if (original == null) throw new IOException(say("missing pack data for ", "falta o pacote de ") + pack.toc.getName());
+      File copy = new File(next, relative(game, original));
+      if (!copy.isFile()) copy(original, copy);
+      try (RandomAccessFile out = new RandomAccessFile(copy, "rw"); InputStream in = new FileInputStream(one.getValue())) {
+        long start = (out.length() + 2047) & ~2047L;
+        if (start + one.getValue().length() > 0xFFFFFFFFL) throw new IOException(say("pack would exceed 4 GB", "pacote passaria de 4 GB"));
+        out.seek(start);
+        pump(in, out::write);
+        t.putInt(at + 12, (int) start);
+        t.putInt(at + 16, (int) one.getValue().length());
+      }
+    }
+    File toc = new File(next, relative(game, pack.toc));
+    toc.getParentFile().mkdirs();
+    Files.write(toc.toPath(), t.array());
+  }
+
+  /** Writes a pack out as folders, ready to be edited and put into a mod. */
+  static int extract(File toc, File into) throws IOException {
+    return extract(toc, table(toc), 0, into, 0);
+  }
+
+  private static int extract(File toc, ByteBuffer t, int index, File into, int depth) throws IOException {
+    int at = entry(t, index), count = 0;
+    if ((t.get(at + 4) & 1) != 0) {
+      if (depth > 32) throw new IOException(say("invalid pack", "pacote inválido"));
+      into.mkdirs();
+      for (int i = 0; i < t.getInt(at + 16); i++) {
+        int child = t.getInt(at + 12) + i, c = entry(t, child);
+        String name = "#" + (t.getInt(c) & 0xFFFFFFFFL);
+        if (t.getInt(24) != 0) {
+          int start = t.getInt(24) + t.getInt(c + 20), end = start;
+          while (t.get(end) != 0) end++;
+          name = new String(t.array(), start, end - start, "UTF-8");
+          if (name.contains("/") || name.contains("\\") || name.startsWith(".")) continue;
+        }
+        count += extract(toc, t, child, new File(into, name), depth + 1);
+      }
+      return count;
+    }
+    File data = packData(toc, t.getInt(at + 8));
+    if (data == null) throw new IOException(say("missing pack data for ", "falta o pacote de ") + toc.getName());
+    try (RandomAccessFile in = new RandomAccessFile(data, "r"); OutputStream out = new FileOutputStream(into)) {
+      in.seek(t.getInt(at + 12) & 0xFFFFFFFFL);
+      byte[] buffer = new byte[1 << 16];
+      for (long left = t.getInt(at + 16) & 0xFFFFFFFFL; left > 0; ) {
+        int n = in.read(buffer, 0, (int) Math.min(left, buffer.length));
+        if (n < 0) throw new IOException(say("truncated pack", "pacote cortado"));
+        out.write(buffer, 0, n);
+        left -= n;
+      }
+    }
+    return 1;
+  }
+
+  interface Sink {
+    void write(byte[] data, int from, int length) throws IOException;
+  }
+
+  static void pump(InputStream in, Sink out) throws IOException {
+    byte[] buffer = new byte[1 << 16];
+    for (int n; (n = in.read(buffer)) > 0; ) out.write(buffer, 0, n);
+  }
+
+  static void copy(File from, File to) throws IOException {
+    to.getParentFile().mkdirs();
+    try (InputStream in = new FileInputStream(from); OutputStream out = new FileOutputStream(to)) {
+      pump(in, out::write);
+    }
+  }
+
+  static void delete(File file) {
+    File[] all = file.listFiles();
+    if (all != null) for (File f : all) delete(f);
+    file.delete();
+  }
+}
diff --git a/android-port/app/java/nl/sasrt/ModsActivity.java b/android-port/app/java/nl/sasrt/ModsActivity.java
new file mode 100644
index 0000000..1c05879
--- /dev/null
+++ b/android-port/app/java/nl/sasrt/ModsActivity.java
@@ -0,0 +1,258 @@
+package nl.sasrt;
+
+import android.app.Activity;
+import android.app.ActivityManager;
+import android.app.AlertDialog;
+import android.content.Intent;
+import android.database.Cursor;
+import android.net.Uri;
+import android.os.Bundle;
+import android.os.Process;
+import android.provider.DocumentsContract;
+import android.provider.DocumentsContract.Document;
+import android.provider.OpenableColumns;
+import android.widget.Button;
+import android.widget.CheckBox;
+import android.widget.LinearLayout;
+import android.widget.ScrollView;
+import android.widget.TextView;
+import java.io.*;
+import java.nio.file.Files;
+import java.util.*;
+import java.util.zip.ZipEntry;
+import java.util.zip.ZipInputStream;
+
+/** The mods screen: import, order by priority, apply. */
+public final class ModsActivity extends Activity {
+  private static final int ZIP = 1, FOLDER = 2;
+
+  private interface Job {
+    String run() throws Exception;
+  }
+
+  private File game, mods;
+  private final List<String> order = new ArrayList<>(); // "+name" or "-name", the highest priority first
+  private LinearLayout page;
+  private boolean busy;
+
+  @Override
+  protected void onCreate(Bundle state) {
+    super.onCreate(state);
+    game = getExternalFilesDir(null);
+    mods = new File(game, "mods");
+    mods.mkdirs();
+    page = new LinearLayout(this);
+    page.setOrientation(LinearLayout.VERTICAL);
+    page.setPadding(32, 32, 32, 32);
+    ScrollView scroll = new ScrollView(this);
+    scroll.setFitsSystemWindows(true);
+    scroll.addView(page);
+    setContentView(scroll);
+    load();
+  }
+
+  private void load() {
+    order.clear();
+    try {
+      File list = new File(mods, "order.txt");
+      if (list.isFile()) order.addAll(Files.readAllLines(list.toPath()));
+    } catch (IOException e) {
+      say(e.toString());
+    }
+    order.removeIf(line -> line.length() < 2 || !new File(mods, line.substring(1)).isDirectory());
+    File[] found = mods.listFiles(File::isDirectory); // folders copied by hand count too
+    if (found != null) {
+      for (File f : found) {
+        if (!order.contains("+" + f.getName()) && !order.contains("-" + f.getName())) order.add(0, "+" + f.getName());
+      }
+    }
+    show();
+  }
+
+  private void save() {
+    try {
+      Files.write(new File(mods, "order.txt").toPath(), order);
+    } catch (IOException e) {
+      say(e.toString());
+    }
+  }
+
+  private Button button(String text, Runnable then) {
+    Button b = new Button(this);
+    b.setText(text);
+    b.setOnClickListener(v -> then.run());
+    return b;
+  }
+
+  private void show() {
+    page.removeAllViews();
+    TextView help = new TextView(this);
+    help.setText(say("Mods: the top one has priority. After any change, tap Apply.\nLayout: Data/... (inside a pack: Data/<pack>/path)",
+        "Mods: o de cima tem prioridade. Depois de mudar, toque em Aplicar.\nEstrutura: Data/... (dentro de um pacote: Data/<pacote>/caminho)"));
+    page.addView(help);
+    page.addView(button(say("Import .zip", "Importar .zip"), () -> pick(ZIP)));
+    page.addView(button(say("Import folder", "Importar pasta"), () -> pick(FOLDER)));
+    for (int i = 0; i < order.size(); i++) {
+      final int at = i;
+      String line = order.get(i), name = line.substring(1);
+      LinearLayout row = new LinearLayout(this);
+      CheckBox on = new CheckBox(this);
+      on.setText(name);
+      on.setChecked(line.startsWith("+"));
+      on.setOnCheckedChangeListener((v, is) -> {
+        order.set(at, (is ? "+" : "-") + name);
+        save();
+      });
+      row.addView(on, new LinearLayout.LayoutParams(0, -2, 1));
+      row.addView(button("↑", () -> move(at, -1)), new LinearLayout.LayoutParams(130, -2));
+      row.addView(button("↓", () -> move(at, 1)), new LinearLayout.LayoutParams(130, -2));
+      row.addView(button("X", () -> new AlertDialog.Builder(this).setMessage(say("Delete ", "Apagar ") + name + "?")
+          .setPositiveButton(say("Delete", "Apagar"), (d, w) -> run(() -> {
+            ModPacks.delete(new File(mods, name));
+            return say("Deleted. Tap Apply.", "Apagado. Toque em Aplicar.");
+          })).setNegativeButton(say("Cancel", "Cancelar"), null).show()), new LinearLayout.LayoutParams(130, -2));
+      page.addView(row);
+    }
+    page.addView(button(say("Apply", "Aplicar"), () -> run(() -> {
+      List<File> enabled = new ArrayList<>();
+      for (String line : order) if (line.startsWith("+")) enabled.add(new File(mods, line.substring(1)));
+      return ModPacks.apply(game, enabled, new File(game, "mods_overlay"));
+    })));
+    page.addView(button(say("Extract a pack", "Extrair um pacote"), this::choosePack));
+  }
+
+  private void move(int at, int by) {
+    if (at + by < 0 || at + by >= order.size()) return;
+    Collections.swap(order, at, at + by);
+    save();
+    show();
+  }
+
+  private void choosePack() {
+    List<String> packs = new ArrayList<>();
+    findPacks(new File(game, "Data"), packs);
+    Collections.sort(packs);
+    new AlertDialog.Builder(this).setTitle(say("Pack", "Pacote")).setItems(packs.toArray(new String[0]), (d, i) -> run(() -> {
+      String path = packs.get(i);
+      File into = new File(game, "extraidos/" + path.substring(0, path.length() - 4));
+      return ModPacks.extract(new File(game, path), into) + " "  + say("files in", "arquivos em") + " " + into;
+    })).show();
+  }
+
+  private void findPacks(File folder, List<String> into) {
+    File[] all = folder.listFiles();
+    if (all == null) return;
+    for (File f : all) {
+      if (f.isDirectory()) findPacks(f, into);
+      else if (f.getName().toLowerCase(Locale.ROOT).endsWith(".toc")) into.add(f.getPath().substring(game.getPath().length() + 1));
+    }
+  }
+
+  private static String say(String english, String portuguese) {
+    return ModPacks.say(english, portuguese);
+  }
+
+  private void say(String text) {
+    new AlertDialog.Builder(this).setMessage(text).setPositiveButton("OK", null).show();
+  }
+
+  /** Long work, away from the screen. The game must not be running while its files change. */
+  private void run(Job job) {
+    if (busy) return;
+    busy = true;
+    ActivityManager manager = getSystemService(ActivityManager.class);
+    for (ActivityManager.RunningAppProcessInfo p : manager.getRunningAppProcesses()) {
+      if (p.processName.endsWith(":game")) Process.killProcess(p.pid);
+    }
+    AlertDialog wait = new AlertDialog.Builder(this).setMessage(say("Working... do not close.", "Trabalhando... não feche.")).setCancelable(false).show();
+    getWindow().addFlags(128); // keep the screen on
+    new Thread(() -> {
+      String result;
+      try {
+        result = job.run();
+      } catch (Exception e) {
+        result = say("Failed: ", "Falhou: ") + e.getMessage();
+      }
+      String text = result;
+      runOnUiThread(() -> {
+        busy = false;
+        if (isDestroyed()) return;
+        wait.dismiss();
+        load();
+        say(text);
+      });
+    }).start();
+  }
+
+  private void pick(int what) {
+    Intent intent = new Intent(what == ZIP ? Intent.ACTION_OPEN_DOCUMENT : Intent.ACTION_OPEN_DOCUMENT_TREE);
+    if (what == ZIP) intent.addCategory(Intent.CATEGORY_OPENABLE).setType("*/*");
+    startActivityForResult(intent, what);
+  }
+
+  private String nameOf(Uri uri) {
+    try (Cursor c = getContentResolver().query(uri, new String[] {OpenableColumns.DISPLAY_NAME}, null, null, null)) {
+      if (c != null && c.moveToFirst()) return c.getString(0).replaceAll("(?i)\\.zip$", "").replaceAll("[/\\\\\\n]", "_");
+    }
+    return "mod";
+  }
+
+  @Override
+  protected void onActivityResult(int what, int result, Intent data) {
+    if (result != RESULT_OK || data == null) return;
+    Uri uri = data.getData();
+    run(() -> {
+      Uri root = what == FOLDER ? DocumentsContract.buildDocumentUriUsingTree(uri, DocumentsContract.getTreeDocumentId(uri)) : uri;
+      String name = nameOf(root).replaceFirst("^\\.+", "");
+      File into = new File(mods, name.isEmpty() ? "mod" : name);
+      if (into.exists()) throw new IOException(say("a mod with this name already exists", "já existe um mod com esse nome"));
+      File part = new File(game, "mod.part");
+      ModPacks.delete(part);
+      part.mkdirs();
+      if (what == FOLDER) {
+        tree(uri, DocumentsContract.getTreeDocumentId(uri), part);
+      } else {
+        try (ZipInputStream zip = new ZipInputStream(getContentResolver().openInputStream(uri))) {
+          for (ZipEntry e; (e = zip.getNextEntry()) != null; ) {
+            File out = new File(part, e.getName().replace('\\', '/'));
+            if (!out.getCanonicalPath().startsWith(part.getCanonicalPath() + "/")) throw new IOException(say("invalid zip", "zip inválido"));
+            if (e.isDirectory()) continue;
+            out.getParentFile().mkdirs();
+            try (OutputStream o = new FileOutputStream(out)) {
+              ModPacks.pump(zip, o::write);
+            }
+          }
+        }
+      }
+      // a folder that is itself "Data" keeps that name inside the mod
+      if (name.equalsIgnoreCase("Data")) {
+        into.mkdirs();
+        if (!part.renameTo(new File(into, "Data"))) throw new IOException(say("could not save", "não consegui salvar"));
+      } else if (!part.renameTo(into)) {
+        throw new IOException(say("could not save", "não consegui salvar"));
+      }
+      return say("Imported: ", "Importado: ") + into.getName() + say(". Tap Apply.", ". Toque em Aplicar.");
+    });
+  }
+
+  private void tree(Uri uri, String id, File into) throws IOException {
+    Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(uri, id);
+    String[] columns = {Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME, Document.COLUMN_MIME_TYPE};
+    try (Cursor c = getContentResolver().query(children, columns, null, null, null)) {
+      while (c != null && c.moveToNext()) {
+        String name = c.getString(1);
+        if (name.contains("/") || name.equals("..") || name.equals(".")) continue;
+        File out = new File(into, name);
+        if (Document.MIME_TYPE_DIR.equals(c.getString(2))) {
+          out.mkdirs();
+          tree(uri, c.getString(0), out);
+        } else {
+          try (InputStream in = getContentResolver().openInputStream(DocumentsContract.buildDocumentUriUsingTree(uri, c.getString(0)));
+              OutputStream o = new FileOutputStream(out)) {
+            ModPacks.pump(in, o::write);
+          }
+        }
+      }
+    }
+  }
+}
diff --git a/android-port/app/java/nl/sasrt/VideoDriver.java b/android-port/app/java/nl/sasrt/VideoDriver.java
index 88e50bf..ab67cd9 100644
--- a/android-port/app/java/nl/sasrt/VideoDriver.java
+++ b/android-port/app/java/nl/sasrt/VideoDriver.java
@@ -3,10 +3,10 @@ package nl.sasrt;
 import android.content.Context;
 import android.content.pm.PackageManager;
 
-/** Whether the device's graphics driver has the Vulkan that the game draws with (DXVK asks for 1.3). */
+/** Whether the device's graphics driver has the Vulkan that the game draws with (DXVK asks for 1.1). */
 final class VideoDriver {
-  /** As Vulkan writes its versions: 1.3.0. */
-  private static final int NEEDED = 1 << 22 | 3 << 12;
+  /** As Vulkan writes its versions: 1.1.0. */
+  private static final int NEEDED = 1 << 22 | 1 << 12;
 
   static {
     System.loadLibrary("sasrt");
diff --git a/android-port/app/java/nl/sasrt/game/GameActivity.java b/android-port/app/java/nl/sasrt/game/GameActivity.java
index ae3c3fa..0dad51a 100644
--- a/android-port/app/java/nl/sasrt/game/GameActivity.java
+++ b/android-port/app/java/nl/sasrt/game/GameActivity.java
@@ -427,7 +427,7 @@ public class GameActivity extends Activity implements SurfaceHolder.Callback {
       File save = saveFolder();
       new RunLogs(gameFolder).keepLast(TEST_RESULT);
       start(gameFolder.getPath(), save.getPath(), getCacheDir().getPath(), image.getPath(),
-          getApplicationInfo().nativeLibraryDir, allOptions());
+          getApplicationInfo().nativeLibraryDir, nl.sasrt.ModPacks.options(gameFolder, allOptions()));
       pads.watch(this);
     } catch (IOException | PackageManager.NameNotFoundException e) {
       throw new RuntimeException(e);
diff --git a/android-port/build.py b/android-port/build.py
index 8043a4d..7f5d133 100644
--- a/android-port/build.py
+++ b/android-port/build.py
@@ -84,6 +84,7 @@ def build():
     script('shaders listed', 'shader_variants.py')
     script('shaders made', 'make_shaders.py', 'local')
     script('graphics layer (DXVK)', 'build_dxvk.py', '-i')
+    script('Turnip and its loader', 'build_turnip.py')
     script('Android side', 'build_host.py')
     print(script('the app', 'build_apk.py').strip())
     print(script('nothing of the game in it', 'check_apk.py').splitlines()[0])
diff --git a/android-port/host/app/vulkan_version.cpp b/android-port/host/app/vulkan_version.cpp
index 9c4ba7e..05054db 100644
--- a/android-port/host/app/vulkan_version.cpp
+++ b/android-port/host/app/vulkan_version.cpp
@@ -10,7 +10,7 @@ namespace
 	// 0 when there is no driver, or when it does not answer.
 	uint32_t DriverVersion()
 	{
-		void* const library = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
+		void* const library = dlopen("libvkturn.so", RTLD_NOW | RTLD_LOCAL);
 		if (!library)
 			return 0;
 		const auto find = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(library, "vkGetInstanceProcAddr"));
diff --git a/android-port/host/turnip/CMakeLists.txt b/android-port/host/turnip/CMakeLists.txt
new file mode 100644
index 0000000..f7dc350
--- /dev/null
+++ b/android-port/host/turnip/CMakeLists.txt
@@ -0,0 +1,7 @@
+cmake_minimum_required(VERSION 3.22)
+project(vkturn C CXX)
+set(CMAKE_CXX_STANDARD 20)
+set(BUILD_SHARED_LIBS OFF)
+add_subdirectory(${ADRENOTOOLS} adrenotools)
+add_library(vkturn SHARED vkturn.cpp)
+target_link_libraries(vkturn adrenotools log dl)
diff --git a/android-port/host/turnip/LICENSE-Mesa.txt b/android-port/host/turnip/LICENSE-Mesa.txt
new file mode 100644
index 0000000..a0efaa9
--- /dev/null
+++ b/android-port/host/turnip/LICENSE-Mesa.txt
@@ -0,0 +1,17 @@
+Turnip is part of Mesa (https://gitlab.freedesktop.org/mesa/mesa), under the MIT license.
+This binary was built by K11MCH1 (https://github.com/K11MCH1/AdrenoToolsDrivers, release v26.0.0-rc08).
+
+Copyright (c) the Mesa contributors
+
+Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation
+files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy,
+modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the
+Software is furnished to do so, subject to the following conditions:
+
+The above copyright notice and this permission notice shall be included in all copies or substantial portions of the
+Software.
+
+THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
+WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
+COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
+OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
diff --git a/android-port/host/turnip/README.md b/android-port/host/turnip/README.md
new file mode 100644
index 0000000..fde7077
--- /dev/null
+++ b/android-port/host/turnip/README.md
@@ -0,0 +1,16 @@
+# Turnip for Adreno chips with an old driver
+
+The game needs Vulkan 1.3. Many Adreno phones stop at 1.1 with their own driver; Mesa's Turnip gives them 1.3 or newer.
+
+`libvkturn.so` stands where `libvulkan.so` was asked for (by DXVK and by `app/vulkan_version.cpp`). It gives the device's
+own driver when that has 1.3. Otherwise, on an Adreno (`/dev/kgsl-3d0`), it loads Turnip through
+[libadrenotools](https://github.com/bylaws/libadrenotools) (BSD 2-Clause), and gives it when Turnip has 1.3 for the chip.
+The icon "Driver" (`app/java/nl/sasrt/DriverActivity.java`) chooses: automatic, the device's own, the built-in Turnip, or
+a driver imported from a .zip in AdrenoTools' form (`meta.json` with `libraryName`, and the libraries). An imported driver
+that does not load falls back to automatic; one that crashes can be changed there, as that screen loads no Vulkan.
+The log tag is `vkturn`.
+
+The libraries have to be unpacked at install (`extractNativeLibs="true"`), as libadrenotools loads them by folder.
+On a Mali with the kbase driver (`/dev/mali0`) an imported PanVK (.zip for adrenotools, for instance from
+zenithblue-oss/panvk-kbase-android) can be chosen; without one the device's own driver is used. Xclipse and PowerVR are
+not touched.
diff --git a/android-port/host/turnip/vkturn.cpp b/android-port/host/turnip/vkturn.cpp
new file mode 100644
index 0000000..7091b5c
--- /dev/null
+++ b/android-port/host/turnip/vkturn.cpp
@@ -0,0 +1,443 @@
+// SPDX-License-Identifier: GPL-3.0-or-later
+// libvkturn.so: Vulkan driver selector with persistent diagnostics.
+#include <dlfcn.h>
+#include <fcntl.h>
+#include <pthread.h>
+#include <stdio.h>
+#include <stdlib.h>
+#include <string.h>
+#include <unistd.h>
+#include <stdarg.h>
+#include <time.h>
+#include <errno.h>
+#include <sys/stat.h>
+#include <android/log.h>
+#include <adrenotools/driver.h>
+#define VK_NO_PROTOTYPES
+#include <vulkan/vulkan.h>
+
+namespace
+{
+	PFN_vkGetInstanceProcAddr chosen;
+	void* selectedLibrary = nullptr;
+	bool imported = false; // a driver from a .zip is in use
+	pthread_once_t once = PTHREAD_ONCE_INIT;
+	pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;
+
+	// Writes to Logcat and to Android/data/<package>/files/driver/vkturn.log.
+	void LOG(const char* format, ...)
+	{
+		char message[2048];
+		va_list args;
+		va_start(args, format);
+		vsnprintf(message, sizeof(message), format, args);
+		va_end(args);
+
+		__android_log_print(ANDROID_LOG_INFO, "vkturn", "%s", message);
+		pthread_mutex_lock(&log_mutex);
+
+		char package[256] = {};
+		int cmdline = open("/proc/self/cmdline", O_RDONLY | O_CLOEXEC);
+		if (cmdline >= 0)
+		{
+			ssize_t length = read(cmdline, package, sizeof(package) - 1);
+			close(cmdline);
+			if (length > 0)
+			{
+				if (char* colon = strchr(package, ':'))
+					*colon = 0;
+
+				char directory[768];
+				snprintf(directory, sizeof(directory), "/storage/emulated/%u/Android/data/%s/files/driver",
+					getuid() / 100000, package);
+
+				if (mkdir(directory, 0700) == 0 || errno == EEXIST)
+				{
+					char path[832];
+					snprintf(path, sizeof(path), "%s/vkturn.log", directory);
+					int file = open(path, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
+					if (file >= 0)
+					{
+						struct timespec now;
+						struct tm local;
+						char timestamp[64];
+						if (clock_gettime(CLOCK_REALTIME, &now) == 0 &&
+							localtime_r(&now.tv_sec, &local) &&
+							strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", &local) > 0)
+						{
+							char line[2304];
+							int size = snprintf(line, sizeof(line), "[%s.%03ld] %s\n",
+								timestamp, now.tv_nsec / 1000000, message);
+							if (size > 0)
+							{
+								size_t remaining = (size_t)size < sizeof(line) ? (size_t)size : sizeof(line) - 1;
+								const char* cursor = line;
+								while (remaining)
+								{
+									ssize_t written = write(file, cursor, remaining);
+									if (written < 0 && errno == EINTR)
+										continue;
+									if (written <= 0)
+										break;
+									cursor += written;
+									remaining -= (size_t)written;
+								}
+								fsync(file);
+							}
+						}
+						close(file);
+					}
+				}
+			}
+		}
+		pthread_mutex_unlock(&log_mutex);
+	}
+
+	// Safely probes the system driver using Vulkan 1.0 core entry points.
+	uint32_t Version(PFN_vkGetInstanceProcAddr find)
+	{
+		if (!find)
+		{
+			LOG("ERROR: vkGetInstanceProcAddr is null");
+			return 0;
+		}
+		const auto enumerateInstanceVersion = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(
+			find(nullptr, "vkEnumerateInstanceVersion"));
+		uint32_t loaderVersion = VK_API_VERSION_1_0;
+		if (enumerateInstanceVersion)
+		{
+			const VkResult loaderResult = enumerateInstanceVersion(&loaderVersion);
+			LOG("Vulkan loader API: %u.%u.%u (VkResult=%d)", VK_VERSION_MAJOR(loaderVersion),
+				VK_VERSION_MINOR(loaderVersion), VK_VERSION_PATCH(loaderVersion), loaderResult);
+		}
+		else
+			LOG("vkEnumerateInstanceVersion unavailable; assuming Vulkan 1.0 loader interface");
+		const auto create = reinterpret_cast<PFN_vkCreateInstance>(find(nullptr, "vkCreateInstance"));
+		if (!create)
+		{
+			LOG("ERROR: vkCreateInstance symbol not found");
+			return 0;
+		}
+
+		VkApplicationInfo application{};
+		application.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
+		// Probe with Vulkan 1.0 so the instance request itself does not impose the 1.3 gate.
+		// This probe is used only to decide whether the system driver is suitable.
+		application.apiVersion = VK_API_VERSION_1_0;
+		VkInstanceCreateInfo info{};
+		info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
+		info.pApplicationInfo = &application;
+
+		VkInstance instance = VK_NULL_HANDLE;
+		VkResult result = create(&info, nullptr, &instance);
+		if (result != VK_SUCCESS)
+		{
+			LOG("ERROR: vkCreateInstance failed: VkResult=%d", result);
+			return 0;
+		}
+		LOG("Vulkan instance created for driver-version probe");
+
+		const auto list = reinterpret_cast<PFN_vkEnumeratePhysicalDevices>(find(instance, "vkEnumeratePhysicalDevices"));
+		const auto ask = reinterpret_cast<PFN_vkGetPhysicalDeviceProperties>(find(instance, "vkGetPhysicalDeviceProperties"));
+		const auto destroy = reinterpret_cast<PFN_vkDestroyInstance>(find(instance, "vkDestroyInstance"));
+		if (!list || !ask || !destroy)
+		{
+			LOG("ERROR: required Vulkan instance functions are missing (enumerate=%d properties=%d destroy=%d)",
+				list != nullptr, ask != nullptr, destroy != nullptr);
+			if (destroy)
+				destroy(instance, nullptr);
+			return 0;
+		}
+
+		VkPhysicalDevice chips[4] = {};
+		uint32_t count = 4;
+		uint32_t version = 0;
+		result = list(instance, &count, chips);
+		if (result != VK_SUCCESS && result != VK_INCOMPLETE)
+		{
+			LOG("ERROR: vkEnumeratePhysicalDevices failed: VkResult=%d", result);
+			count = 0;
+		}
+		if (count > 4)
+			count = 4;
+
+		for (uint32_t i = 0; i < count; i++)
+		{
+			VkPhysicalDeviceProperties properties{};
+			ask(chips[i], &properties);
+			LOG("GPU: %s", properties.deviceName);
+			LOG("GPU Vulkan API: %u.%u.%u",
+				VK_VERSION_MAJOR(properties.apiVersion),
+				VK_VERSION_MINOR(properties.apiVersion),
+				VK_VERSION_PATCH(properties.apiVersion));
+			LOG("GPU vendorID=0x%04x deviceID=0x%04x driverVersion=%u",
+				properties.vendorID, properties.deviceID, properties.driverVersion);
+			if (properties.apiVersion > version)
+				version = properties.apiVersion;
+		}
+		destroy(instance, nullptr);
+		LOG("Detected maximum physical-device Vulkan API: %u.%u.%u",
+			VK_VERSION_MAJOR(version), VK_VERSION_MINOR(version), VK_VERSION_PATCH(version));
+		return version;
+	}
+
+	// Reads a setting from the app's files/driver folder.
+	void Setting(const char* name, char (&path)[512], char (&text)[256])
+	{
+		text[0] = 0;
+		char package[256] = {};
+		int file = open("/proc/self/cmdline", O_RDONLY | O_CLOEXEC);
+		if (file < 0)
+		{
+			LOG("ERROR: cannot open /proc/self/cmdline: errno=%d", errno);
+			return;
+		}
+		ssize_t length = read(file, package, sizeof(package) - 1);
+		close(file);
+		if (length <= 0)
+		{
+			LOG("ERROR: cannot read process package name");
+			return;
+		}
+		if (char* const colon = strchr(package, ':'))
+			*colon = 0;
+
+		snprintf(path, sizeof(path), "/data/user/%u/%s/files/driver/%s",
+			getuid() / 100000, package, name);
+		file = open(path, O_RDONLY | O_CLOEXEC);
+		if (file < 0)
+		{
+			LOG("Setting not found: %s (errno=%d)", name, errno);
+			return;
+		}
+		length = read(file, text, sizeof(text) - 1);
+		close(file);
+		text[length > 0 ? length : 0] = 0;
+		text[strcspn(text, "\r\n")] = 0;
+		LOG("Setting %s = %s", name, text[0] ? text : "(empty)");
+	}
+
+	// Loads an alternate driver without consulting the system driver's Vulkan version.
+	// The selected driver's real capabilities are left untouched; DXVK will validate them.
+	PFN_vkGetInstanceProcAddr Load(const char* hooks, const char* folder, const char* name)
+	{
+		LOG("Loading alternate Vulkan driver: folder=%s library=%s", folder, name);
+		void* const library = adrenotools_open_libvulkan(RTLD_NOW | RTLD_LOCAL,
+			ADRENOTOOLS_DRIVER_CUSTOM, nullptr, hooks, folder, name, nullptr, nullptr);
+		if (!library)
+		{
+			LOG("ERROR: adrenotools_open_libvulkan failed for %s", name);
+			return nullptr;
+		}
+		const auto find = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(library, "vkGetInstanceProcAddr"));
+		if (!find)
+		{
+			LOG("ERROR: vkGetInstanceProcAddr not found in %s: %s", name, dlerror());
+			return nullptr;
+		}
+		selectedLibrary = library; // Keep the module alive for every function pointer it returns.
+		LOG("Alternate driver %s loaded; host Vulkan version is not used as a gate", name);
+		return find;
+	}
+
+	// Folder containing this app's native libraries.
+	bool Libraries(char (&folder)[512])
+	{
+		Dl_info self{};
+		if (!dladdr(reinterpret_cast<const void*>(&Libraries), &self) || !self.dli_fname)
+		{
+			LOG("ERROR: dladdr could not locate libvkturn.so");
+			return false;
+		}
+		snprintf(folder, sizeof(folder), "%s", self.dli_fname);
+		char* const slash = strrchr(folder, '/');
+		if (!slash)
+		{
+			LOG("ERROR: invalid native library path: %s", folder);
+			return false;
+		}
+		slash[1] = 0;
+		LOG("Native driver directory: %s", folder);
+		return true;
+	}
+
+	void Choose()
+	{
+		// Mesa reports only Vulkan 1.0 on Adreno without hardware multiview (605 to 612) unless told otherwise.
+		// Must be set before Turnip creates its first instance. An existing TU_DEBUG is kept.
+		setenv("TU_DEBUG", "noconform", 0);
+		LOG("========== Vulkan driver initialization ==========");
+		void* const library = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
+		if (library)
+		{
+			chosen = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(library, "vkGetInstanceProcAddr"));
+			LOG("System Vulkan loader opened");
+			if (!chosen)
+				LOG("ERROR: system vkGetInstanceProcAddr not found: %s", dlerror());
+		}
+		else
+			LOG("ERROR: cannot open system libvulkan.so: %s", dlerror());
+
+		char path[512] = {};
+		char mode[256] = {};
+		char name[256] = {};
+		Setting("mode", path, mode);
+		LOG("Selected mode: %s", mode[0] ? mode : "auto");
+
+		char libraries[512] = {};
+		const bool kgsl = access("/dev/kgsl-3d0", F_OK) == 0;
+		const bool mali = access("/dev/mali0", F_OK) == 0; // Mali on kbase: an imported PanVK only
+		LOG("KGSL device: %s", kgsl ? "available" : "unavailable");
+		LOG("Mali kbase device: %s", mali ? "available" : "unavailable");
+
+		if (!strcmp(mode, "system") || (!kgsl && !mali) || !Libraries(libraries))
+		{
+			LOG("Selected system Vulkan driver (Turnip bypassed)");
+			return;
+		}
+		if (!strcmp(mode, "custom"))
+		{
+			Setting("custom/main", path, name);
+			char* const slash = strrchr(path, '/');
+			if (name[0] && slash)
+			{
+				slash[1] = 0;
+				if (const auto custom = Load(libraries, path, name))
+				{
+					chosen = custom;
+					imported = true;
+					LOG("Selected imported driver: %s", name);
+					return;
+				}
+			}
+			LOG("Imported driver unavailable or incompatible; continuing with automatic selection");
+		}
+		else if (strcmp(mode, "turnip") != 0 && chosen)
+		{
+			const uint32_t systemVersion = Version(chosen);
+			if (systemVersion >= VK_API_VERSION_1_3)
+			{
+				LOG("Selected system Vulkan driver (supports Vulkan 1.3)");
+				return;
+			}
+			LOG("System Vulkan driver does not expose Vulkan 1.3; trying Turnip");
+		}
+
+		if (!kgsl) // Turnip is for Adreno only
+		{
+			LOG("Selected system Vulkan driver");
+			return;
+		}
+
+		if (const auto turnip = Load(libraries, libraries, "libvulkan_turnip.so"))
+		{
+			chosen = turnip;
+			LOG("Selected built-in Turnip");
+		}
+		else
+			LOG("ERROR: built-in Turnip unavailable; retaining system driver");
+		LOG("========== Vulkan driver initialization finished ==========");
+	}
+
+	// Imported drivers only: tells DXVK that there is Vulkan 1.3. This changes the number, not what the driver can do.
+	PFN_vkGetPhysicalDeviceProperties realProperties = nullptr;
+	PFN_vkGetPhysicalDeviceProperties2 realProperties2 = nullptr;
+
+	void Raise(VkPhysicalDeviceProperties& properties)
+	{
+		if (properties.apiVersion >= VK_API_VERSION_1_3)
+			return;
+		LOG("FORCED Vulkan 1.3: %s really reports %u.%u.%u", properties.deviceName,
+			VK_VERSION_MAJOR(properties.apiVersion), VK_VERSION_MINOR(properties.apiVersion),
+			VK_VERSION_PATCH(properties.apiVersion));
+		properties.apiVersion = VK_API_VERSION_1_3;
+	}
+
+	void VKAPI_CALL ForcedProperties(VkPhysicalDevice physicalDevice, VkPhysicalDeviceProperties* properties)
+	{
+		realProperties(physicalDevice, properties);
+		Raise(*properties);
+	}
+
+	void VKAPI_CALL ForcedProperties2(VkPhysicalDevice physicalDevice, VkPhysicalDeviceProperties2* properties)
+	{
+		realProperties2(physicalDevice, properties);
+		Raise(properties->properties);
+	}
+
+	VkInstance lastInstance = VK_NULL_HANDLE;
+
+	VkResult VKAPI_CALL TraceCreateInstance(const VkInstanceCreateInfo* info,
+		const VkAllocationCallbacks* allocator, VkInstance* instance)
+	{
+		const auto real = chosen ? reinterpret_cast<PFN_vkCreateInstance>(chosen(nullptr, "vkCreateInstance")) : nullptr;
+		if (!real)
+		{
+			LOG("FATAL: vkCreateInstance dispatch pointer is NULL");
+			return VK_ERROR_INITIALIZATION_FAILED;
+		}
+		const uint32_t api = info && info->pApplicationInfo ? info->pApplicationInfo->apiVersion : VK_API_VERSION_1_0;
+		LOG("CALL vkCreateInstance: requestedAPI=%u.%u.%u layers=%u extensions=%u",
+			VK_VERSION_MAJOR(api), VK_VERSION_MINOR(api), VK_VERSION_PATCH(api),
+			info ? info->enabledLayerCount : 0, info ? info->enabledExtensionCount : 0);
+		const VkResult result = real(info, allocator, instance);
+		if (result == VK_SUCCESS && instance)
+			lastInstance = *instance;
+		LOG("RETURN vkCreateInstance: VkResult=%d instance=%p", result,
+			(result == VK_SUCCESS && instance) ? reinterpret_cast<void*>(*instance) : nullptr);
+		return result;
+	}
+
+	VkResult VKAPI_CALL TraceCreateDevice(VkPhysicalDevice physicalDevice, const VkDeviceCreateInfo* info,
+		const VkAllocationCallbacks* allocator, VkDevice* device)
+	{
+		const auto real = chosen && lastInstance
+			? reinterpret_cast<PFN_vkCreateDevice>(chosen(lastInstance, "vkCreateDevice")) : nullptr;
+		if (!real)
+		{
+			LOG("FATAL: vkCreateDevice dispatch pointer is NULL (instance=%p)", lastInstance);
+			return VK_ERROR_INITIALIZATION_FAILED;
+		}
+		LOG("CALL vkCreateDevice: physicalDevice=%p queues=%u extensions=%u",
+			reinterpret_cast<void*>(physicalDevice), info ? info->queueCreateInfoCount : 0,
+			info ? info->enabledExtensionCount : 0);
+		const VkResult result = real(physicalDevice, info, allocator, device);
+		LOG("RETURN vkCreateDevice: VkResult=%d device=%p", result,
+			(result == VK_SUCCESS && device) ? reinterpret_cast<void*>(*device) : nullptr);
+		return result;
+	}
+
+} // namespace
+
+extern "C" __attribute__((visibility("default"))) PFN_vkVoidFunction vkGetInstanceProcAddr(
+	VkInstance instance, const char* name)
+{
+	pthread_once(&once, Choose);
+	if (!chosen || !name)
+	{
+		LOG("GIPA request rejected: chosen=%d name=%s", chosen != nullptr, name ? name : "(null)");
+		return nullptr;
+	}
+	if (strcmp(name, "vkCreateInstance") == 0)
+		return reinterpret_cast<PFN_vkVoidFunction>(&TraceCreateInstance);
+	if (strcmp(name, "vkCreateDevice") == 0)
+		return reinterpret_cast<PFN_vkVoidFunction>(&TraceCreateDevice);
+	const PFN_vkVoidFunction function = chosen(instance, name);
+	if (!function)
+		LOG("GIPA returned NULL: instance=%p symbol=%s", instance, name);
+	if (function && imported)
+	{
+		if (strcmp(name, "vkGetPhysicalDeviceProperties") == 0)
+		{
+			realProperties = reinterpret_cast<PFN_vkGetPhysicalDeviceProperties>(function);
+			return reinterpret_cast<PFN_vkVoidFunction>(&ForcedProperties);
+		}
+		if (strcmp(name, "vkGetPhysicalDeviceProperties2") == 0 ||
+			strcmp(name, "vkGetPhysicalDeviceProperties2KHR") == 0)
+		{
+			realProperties2 = reinterpret_cast<PFN_vkGetPhysicalDeviceProperties2>(function);
+			return reinterpret_cast<PFN_vkVoidFunction>(&ForcedProperties2);
+		}
+	}
+	return function;
+}
diff --git a/android-port/host/windows/host_path.cpp b/android-port/host/windows/host_path.cpp
index 9a18358..9cdcb51 100644
--- a/android-port/host/windows/host_path.cpp
+++ b/android-port/host/windows/host_path.cpp
@@ -114,7 +114,7 @@ void ForgetFolderOf(const std::string& path)
 	g_folders.erase(path.substr(0, path.rfind('/')));
 }
 
-std::string HostPath(const char* windowsPath, bool /* create */)
+std::string HostPath(const char* windowsPath, bool create)
 {
 	std::string path = WithoutWindows(windowsPath);
 	if (IsPortsOwn(path))
@@ -129,5 +129,15 @@ std::string HostPath(const char* windowsPath, bool /* create */)
 	{
 		path = g_gameFolder + "/" + path;
 	}
-	return IsThere(path) ? path : Respelled(path);
+	std::string found = IsThere(path) ? path : Respelled(path);
+	// Mods: what ModPacks built is read in place of the game's own file. Writing goes to the game's own.
+	if (!create && !found.compare(0, g_gameFolder.size() + 1, g_gameFolder + "/"))
+	{
+		const std::string modded = g_gameFolder + "/mods_overlay" + found.substr(g_gameFolder.size());
+		if (!access(modded.c_str(), R_OK))
+		{
+			return modded;
+		}
+	}
+	return found;
 }
diff --git a/android-port/patches/dxvk.patch b/android-port/patches/dxvk.patch
index 7d1a166..0882469 100644
--- a/android-port/patches/dxvk.patch
+++ b/android-port/patches/dxvk.patch
@@ -2914,7 +2914,7 @@ index 9de9003..f5e86b0 100644
      args.srcOffset = srcRect.offset;
      args.srcExtent = srcRect.extent;
 diff --git a/src/vulkan/vulkan_loader.cpp b/src/vulkan/vulkan_loader.cpp
-index a9d8ffb..a234195 100644
+index a9d8ffb..e1a1145 100644
 --- a/src/vulkan/vulkan_loader.cpp
 +++ b/src/vulkan/vulkan_loader.cpp
 @@ -7,6 +7,10 @@
@@ -2928,7 +2928,16 @@ index a9d8ffb..a234195 100644
  namespace dxvk::vk {
  
    static std::pair<HMODULE, PFN_vkGetInstanceProcAddr> loadVulkanLibrary() {
-@@ -83,7 +87,11 @@ namespace dxvk::vk {
+@@ -17,6 +21,8 @@ namespace dxvk::vk {
+ #elif defined(__APPLE__)
+       "libvulkan.1.dylib",
+       "libvulkan.dylib",
++#elif defined(__ANDROID__)
++      "libvkturn.so", // the device's own driver, or Turnip (host/turnip)
+ #else
+       "libvulkan.so",
+       "libvulkan.so.1",
+@@ -83,7 +89,11 @@ namespace dxvk::vk {
    
    
    PFN_vkVoidFunction DeviceLoader::sym(const char* name) const {
diff --git a/android-port/scripts/build_apk.py b/android-port/scripts/build_apk.py
index b1b69e8..bd7bc05 100644
--- a/android-port/scripts/build_apk.py
+++ b/android-port/scripts/build_apk.py
@@ -18,6 +18,7 @@ import typing
 import zipfile
 import zlib
 
+import build_turnip
 import own_package
 import take_out
 from common import ADB, BUILD, PORT, RE_TRANSFORMED, SDK, TOOLCHAIN, run
@@ -159,6 +160,8 @@ def licenses():
     parts = {
         game: RE_TRANSFORMED / 'LICENSE.txt',
         'DXVK': PORT / 'third_party/dxvk/LICENSE',
+        'libadrenotools': build_turnip.ADRENOTOOLS / 'LICENSE',
+        'Mesa (Turnip)': PORT / 'host/turnip/LICENSE-Mesa.txt',
         'jxrlib': PORT / 'host/libraries/jxr/LICENSE',
         'libarchive': PORT / 'host/libraries/libarchive/COPYING',
         'liblzma': PORT / 'host/libraries/liblzma/COPYING.0BSD',
@@ -168,7 +171,7 @@ def licenses():
 
 
 def add_contents(apk, own_manifest_data):
-    """The code, the game's image and the port's own files. The libraries aren't packed: the system maps them as they are."""
+    """The code, the game's image and the port's own files. The libraries are unpacked at install: libadrenotools loads Turnip by folder (host/turnip)."""
     with zipfile.ZipFile(apk, 'a') as archive:
         def packed(path, name):
             archive.write(path, name, zipfile.ZIP_DEFLATED)
@@ -178,6 +181,8 @@ def add_contents(apk, own_manifest_data):
             stripped = WORK / library.name
             must(TOOLCHAIN / 'bin/llvm-strip.exe', '--strip-unneeded', '-o', stripped, library)
             archive.write(stripped, f'lib/arm64-v8a/{library.name}', zipfile.ZIP_STORED)
+        for name in build_turnip.LIBRARIES:
+            archive.write(build_turnip.OUT / name, f'lib/arm64-v8a/{name}', zipfile.ZIP_DEFLATED)
         archive.writestr('assets/own_manifest.bin', own_manifest_data, zipfile.ZIP_DEFLATED)
         packed(APP / 'assets/credits.txt', 'assets/credits.txt')
         archive.writestr('assets/licenses.txt', licenses(), zipfile.ZIP_DEFLATED)
diff --git a/android-port/scripts/build_guest.py b/android-port/scripts/build_guest.py
index 31b8b24..c8a030a 100644
--- a/android-port/scripts/build_guest.py
+++ b/android-port/scripts/build_guest.py
@@ -33,7 +33,7 @@ SYSTEM_HEADERS = include(
     option='-isystem')
 FLAGS = [
     # The one target of clang that gives ARM64 code with 4-byte pointers; the game's data and save files count on those.
-    '--target=arm64_32-apple-watchos9', '-mcpu=generic+lse', '-mno-outline',
+    '--target=arm64_32-apple-watchos9', '-mcpu=generic', '-mno-outline',
     '-std=c++17', '-O2', '-g0', '-DNDEBUG',
     # as Microsoft's compiler does it
     '-fms-extensions', '-fms-volatile', '-fshort-wchar', '-fdelayed-template-parsing', '-fno-exceptions',
diff --git a/android-port/scripts/build_turnip.py b/android-port/scripts/build_turnip.py
new file mode 100644
index 0000000..2e8545f
--- /dev/null
+++ b/android-port/scripts/build_turnip.py
@@ -0,0 +1,57 @@
+"""Builds build/turnip: libvkturn.so and libadrenotools' hooks, and fetches Mesa's Turnip (host/turnip/README.md).
+Needs git and the SDK's CMake package (which brings ninja).
+
+usage: python scripts/build_turnip.py
+"""
+import hashlib
+import shutil
+import sys
+import urllib.request
+import zipfile
+
+from common import BUILD, NDK, PORT, SDK, TOOLCHAIN, run
+
+ADRENOTOOLS = PORT / 'third_party/libadrenotools'
+ADRENOTOOLS_COMMIT = '8fae8ce254dfc1344527e05301e43f37dea2df80'
+DRIVER = 'https://github.com/StevenMXZ/Adreno-Tools-Drivers/releases/download/v26.1.0-R5/Turnip_v26.1.0_R5.zip'
+DRIVER_SHA256 = 'dd6cb64b1242ee26a23a9b6eaa628edad5c0615cd58677bb2ca09a922a5dbf4a'
+IN_ZIP = 'vulkan.ad07XX.so'
+OUT = BUILD / 'turnip'
+LIBRARIES = ('libvkturn.so', 'libhook_impl.so', 'libmain_hook.so', 'libfile_redirect_hook.so', 'libgsl_alloc_hook.so',
+             'libvulkan_turnip.so')
+
+
+def must(*command):
+    result = run(*command)
+    if result.returncode:
+        sys.exit(f'{command[0]}: {result.stdout[-3000:]}{result.stderr[-3000:]}')
+
+
+def main():
+    if not ADRENOTOOLS.exists():
+        must('git', 'clone', 'https://github.com/bylaws/libadrenotools', ADRENOTOOLS)
+        must('git', '-C', ADRENOTOOLS, 'checkout', ADRENOTOOLS_COMMIT)
+        must('git', '-C', ADRENOTOOLS, 'submodule', 'update', '--init')
+    cmake = sorted((SDK / 'cmake').iterdir())[-1] / 'bin'
+    work = OUT / 'cmake'
+    must(cmake / 'cmake.exe', '-S', PORT / 'host/turnip', '-B', work, '-G', 'Ninja',
+         f'-DCMAKE_MAKE_PROGRAM={cmake / "ninja.exe"}',
+         f'-DCMAKE_TOOLCHAIN_FILE={NDK / "build/cmake/android.toolchain.cmake"}', '-DANDROID_ABI=arm64-v8a',
+         '-DANDROID_PLATFORM=android-30', '-DANDROID_STL=c++_static', '-DCMAKE_BUILD_TYPE=Release',
+         f'-DADRENOTOOLS={ADRENOTOOLS.as_posix()}')
+    must(cmake / 'cmake.exe', '--build', work)
+    for name in LIBRARIES[:-1]:
+        built = next(work.rglob(name))
+        must(TOOLCHAIN / 'bin/llvm-strip.exe', '--strip-unneeded', '-o', OUT / name, built)
+    package = OUT / 'turnip.zip'
+    if not package.exists():
+        urllib.request.urlretrieve(DRIVER, package)
+    if hashlib.sha256(package.read_bytes()).hexdigest() != DRIVER_SHA256:
+        sys.exit(f'{package} is not the expected driver')
+    with zipfile.ZipFile(package) as archive, archive.open(IN_ZIP) as source, open(OUT / LIBRARIES[-1], 'wb') as target:
+        shutil.copyfileobj(source, target)
+    print('Turnip and its loader ok')
+
+
+if __name__ == '__main__':
+    main()
diff --git a/android-port/scripts/check_apk.py b/android-port/scripts/check_apk.py
index e90fcc7..11c7d8c 100644
--- a/android-port/scripts/check_apk.py
+++ b/android-port/scripts/check_apk.py
@@ -21,7 +21,7 @@ from common import BUILD
 BELONGS = re.compile(
     r'AndroidManifest\.xml|classes\.dex|resources\.arsc|META-INF/[\w./-]+'
     r'|res/(xml|drawable|mipmap-anydpi-v26)/[\w-]+\.xml|res/drawable-nodpi-v4/own_icon\.png'
-    r'|lib/arm64-v8a/(libsasrt|libdxvk_d3d9)\.so'
+    r'|lib/arm64-v8a/(libsasrt|libdxvk_d3d9|libvkturn|libhook_impl|libmain_hook|libfile_redirect_hook|libgsl_alloc_hook|libvulkan_turnip)\.so'
     r'|assets/(own_manifest\.bin|licenses\.txt|credits\.txt|game\.macho|game\.macho\.map|holes\.bin|signatures/[0-9a-f]{64}|own/shaders/[0-9a-f]{16}\.cso)')
 MADE_BY_THE_APP = ('touch_ios.tex', 'hud_ios.bin', 'intro_ios.bin', 'pause_ios.bin', 'music/Data/sound/SoundBanks.pck',
                    'music/Data/sound/StreamsMulti.pck', 'music/Data/sound/books.bin')
'''


def git_apply(*options):
    data = PATCH.replace('\r\n', '\n').encode('utf-8')
    return subprocess.run(['git', 'apply', '--whitespace=nowarn', *options, '-'], input=data, capture_output=True)


def set_package(package):
    """Renames the app in the source manifest, so that the build makes own_manifest.bin and the icon signature for it."""
    if not re.fullmatch(r'[A-Za-z]\w*(\.[A-Za-z]\w*)+', package):
        sys.exit(f'nome de pacote inválido: {package}')
    text = MANIFEST.read_bytes()
    text, count = re.subn(rb'(<manifest\b[^>]*?\spackage=")[^"]*(")', lambda m: m[1] + package.encode() + m[2], text)
    if count != 1:
        sys.exit('não achei o package no AndroidManifest.xml')
    MANIFEST.write_bytes(text)
    print('pacote:', package)


def write_pack_key():
    """The key of the game's tables of contents, taken from the game's source, as a Java class for the mods."""
    source = pathlib.Path('Re-Transformed/recon/ATG/SumoLibraries/Sdk/SlFile/Common/SlFileSystemPackFile.cpp')
    found = re.search(r'g_random\[1024\]\s*=\s*\{(.*?)\};', source.read_text(errors='replace'), re.S)
    numbers = bytes(int(n) for n in re.findall(r'\d+', found[1])) if found else b''
    if len(numbers) != 1024:
        sys.exit('não achei a chave dos pacotes em ' + str(source))
    pathlib.Path('android-port/app/java/nl/sasrt/PackKey.java').write_text(
        'package nl.sasrt;\n\nfinal class PackKey {\n  private static final String KEY = "' + numbers.hex() + '";\n\n'
        '  static int at(int i) {\n    return Integer.parseInt(KEY.substring(i * 2, i * 2 + 2), 16);\n  }\n}\n')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--package', default=PACKAGE)
    arguments = parser.parse_args()
    if git_apply('--reverse', '--check').returncode == 0:
        print('patch já estava aplicado')
    else:
        result = git_apply()
        if result.returncode:
            sys.exit('o patch não aplicou:\n' + result.stderr.decode(errors='replace'))
        print('patch aplicado')
    set_package(arguments.package)
    write_pack_key()


if __name__ == '__main__':
    main()
