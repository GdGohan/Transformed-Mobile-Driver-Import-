package nl.sasrt;

import android.content.Context;
import android.net.Uri;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.LinkedHashMap;
import java.util.List;

/** The game's files, out of the player's own copies: the PC version, which is copied, and the iOS version, of which only the touch buttons and the race screen are taken. */
final class GameFiles {
  static final String PROGRAM = "ASN_App_PcDx9_Final.exe";  // (it has the sound's code books)
  private static final String[] NEEDED = {"Data/Frontend.M00", "Data/Frontend.toc", "Data/GameAssets.M00", "Data/GameAssets.M01", "Data/GameAssets.toc", "Data/GameData.M00", "Data/GameData.toc",
    "Data/sound/SoundBanks.pck", "Data/sound/StreamsEng.pck", "Data/sound/StreamsMulti.pck", PROGRAM};
  private static final String[] PACKS = {"Data/Frontend", "Data/GameAssets", "Data/GameData"};
  /** What the start screen itself needs comes first: its pictures, then its sound. */
  private static final List<String> FIRST = List.of("Data/Frontend.toc", "Data/Frontend.M00", PROGRAM, "Data/sound/SoundBanks.pck", "Data/sound/StreamsMulti.pck");
  interface Progress {
    void at(String file, long bytes, long of);  // (the file that is copied now, and how far all of them together are)
    void looks();                               // the start screen's pictures are there
    void sounds();                              // and its sound
  }
  private final Context context;
  final File folder;
  final Art art;
  private final ArrayList<Supply> open = new ArrayList<>();
  private LinkedHashMap<String, Supply.Entry> pc, ios;  // what was chosen and still has to be taken, by the name it gets here
  GameFiles(Context c) { context = c; folder = c.getExternalFilesDir(null); art = new Art(c); }

  /** The first of the PC version's files that is not there, or null. */
  String missing() {
    for (String n : NEEDED) if (!new File(folder, n).isFile()) return n;
    return null;
  }
  boolean ready() { return missing() == null && art.hasMenu() && art.hasTouch(); }
  /** Whether all of the player's files are here, though an update wants to make something of them again. */
  boolean complete() { return missing() == null && art.hasIos(); }
  boolean pcChosen() { return pc != null; }
  boolean iosChosen() { return ios != null; }
  boolean canStart() { return (pc != null || ios != null) && (pc != null || missing() == null) && (ios != null || art.hasIos()); }

  /** Whether the speech in a language is there (Options.GAME_LANGUAGES); the game can do with the English. */
  boolean speech(int language) { return new File(folder, "Data/sound/Streams" + new String[] {"Eng", "Fra", "Ger", "Ita", "Spa"}[language] + ".pck").isFile(); }

  // ---- what the player chose
  /** Looks for either version, or both, in a folder or a file; says what is wrong, or null. */
  String look(Uri chosen, boolean isFolder) {
    try {
      Supply s = isFolder ? Supply.folder(context, chosen) : Supply.file(context, chosen);
      open.add(s);
      LinkedHashMap<String, Supply.Entry> p = pcIn(s), i = iosIn(s);
      if (p == null || i == null) {
        try { s.openInner(); } catch (IOException e) { if (p == null && i == null) throw e; }
        if (p == null) p = pcIn(s);
        if (i == null) i = iosIn(s);
      }
      if (p == null && i == null) return Words.say("This is not the PC version or the iOS version of Sonic & All-Stars Racing Transformed.");
      String wrong = null, w;
      if (p != null) { if ((w = lacksPc(p)) == null) { if (p.get(PROGRAM).order >= 0 || Image.fits(context, p.get(PROGRAM).all(1 << 26))) pc = p; else wrong = other(); } else wrong = Words.say("This PC version is not complete: %s is missing or cut off.", w); }
      if (i != null) { if ((w = lacksIos(i)) == null) ios = i; else if (wrong == null) wrong = Words.say("This iOS version is not complete: %s is missing or cut off.", w); }
      if (pc == p && p != null || ios == i && i != null) { this.chosen.put(chosen, isFolder); prepared = false; }
      return wrong;
    } catch (IOException | RuntimeException e) { return Words.say("That did not work: %s", e.getMessage()); }
  }
  /** What the player chose that was good, and whether each is a folder: the copy that the phone makes goes on with it. */
  final LinkedHashMap<Uri, Boolean> chosen = new LinkedHashMap<>();
  /** The iOS version's icon, or null. */
  byte[] icon() { try { Supply.Entry e = ios == null ? null : ios.get("icon"); return e == null ? null : AppIcon.whole(e.all(1 << 23)); } catch (IOException | RuntimeException e) { android.util.Log.w("sasrt", "no icon", e); return null; } }
  void drop() { for (Supply s : open) s.close(); open.clear(); pc = ios = null; }

  private static LinkedHashMap<String, Supply.Entry> pcIn(Supply s) {
    String base = null;
    for (Supply.Entry e : s.files) if (e.path.matches("(?i)(.*/)?Frontend\\.toc")) { String b = e.path.substring(0, e.path.length() - 12); if (base == null || b.length() < base.length()) base = b; }
    if (base == null) return null;
    String above = base.replaceFirst("[^/]*/$", "");
    LinkedHashMap<String, Supply.Entry> r = new LinkedHashMap<>();
    for (Supply.Entry e : s.files) {
      if (e.path.equalsIgnoreCase(above + PROGRAM)) { r.putIfAbsent(PROGRAM, e); continue; }
      if (!e.path.startsWith(base)) continue;
      String n = "Data/" + e.path.substring(base.length());
      if (!n.matches("(?i)Data/\\w+\\.(M\\d\\d|toc)|Data/sound/(SoundBanks|Streams\\w+)\\.pck|Data/movies/\\w+\\.usm")) continue;
      for (String k : NEEDED) if (k.equalsIgnoreCase(n)) n = k;
      r.putIfAbsent(n.replaceFirst("(?i)^Data/sound/", "Data/sound/").replaceFirst("(?i)^Data/movies/", "Data/movies/"), e);
    }
    return r;
  }
  private static LinkedHashMap<String, Supply.Entry> iosIn(Supply s) {
    for (Supply.Entry e : s.files) if (e.path.matches("(?i)(.*/)?data/pack/data/common\\.toc")) {
      String base = e.path.substring(0, e.path.length() - 3);
      LinkedHashMap<String, Supply.Entry> r = new LinkedHashMap<>();
      for (Supply.Entry x : s.files) if (x.path.startsWith(base)) r.put("common." + x.path.substring(base.length()), x);
      Supply.Entry icon = null;  // the big picture for iTunes, else the largest of the app itself
      for (Supply.Entry x : s.files) if (x.size < 1 << 23 && (x.path.matches("(.*/)?iTunesArtwork(@2x)?") || x.path.matches("(.*/)?[^/]+\\.app/AppIcon[^/]*\\.png")) && (icon == null || rank(x) > rank(icon))) icon = x;
      if (icon != null) r.put("icon", icon);
      return r;
    }
    return null;
  }
  private static long rank(Supply.Entry e) { return e.size + (e.path.contains("iTunesArtwork") ? 1L << 32 : 0); }
  /** The first file that is not there or is too short, by what the packs' own lists say; or null. */
  private String lacksPc(LinkedHashMap<String, Supply.Entry> f) throws IOException {
    for (String n : NEEDED) if (!f.containsKey(n) || f.get(n).size == 0) return n;
    if (f.get(PROGRAM).order >= 0) return null;  // (to look into an archive's files all of it has to be unpacked: that is seen to while copying, by checked())
    for (String pack : PACKS) { String w = lacks(f, pack); if (w != null) return w; }
    return null;
  }
  private static String other() { return Words.say("%s is another one than the app needs. Let Steam verify the files of the game, and choose it again.", PROGRAM); }
  /** The same for a file that has just been copied, as far as it can be told by then: what is wrong, or null. What is wrong does not stay. */
  private String checked(String n) throws IOException {
    if (n.equals(PROGRAM)) { File f = new File(folder, n); if (Image.fits(context, Files.readAllBytes(f.toPath()))) return null; f.delete(); return other(); }
    for (String pack : PACKS) if (n.startsWith(pack + ".") && here(pack + ".toc")) {
      long[] sizes = Art.sizes(Files.readAllBytes(new File(folder, pack + ".toc").toPath()));
      if (sizes == null) { new File(folder, pack + ".toc").delete(); return cut(pack + ".toc"); }
      for (int i = 0; i < sizes.length; i++) { String m = String.format("%s.M%02d", pack, i); File f = new File(folder, m); if (sizes[i] > 0 && !left.contains(m) && f.length() < sizes[i]) { f.delete(); return cut(m); } }
    }
    return null;
  }
  private static String cut(String n) { return Words.say("This PC version is not complete: %s is missing or cut off.", n); }
  private static String lacks(LinkedHashMap<String, Supply.Entry> f, String pack) throws IOException {
    long[] sizes = Art.sizes(f.get(pack + ".toc").all(1 << 24));
    if (sizes == null) return pack + ".toc";
    for (int i = 0; i < sizes.length; i++) { String n = String.format("%s.M%02d", pack, i); Supply.Entry e = f.get(n); if (sizes[i] > 0 && (e == null || e.size < sizes[i])) return n; }
    return null;
  }
  private static String lacksIos(LinkedHashMap<String, Supply.Entry> f) throws IOException {
    String w = lacks(f, "common");
    if (w != null) return w;
    byte[] toc = f.get("common.toc").all(1 << 24);
    for (String n : Art.IOS) if (Art.find(toc, "ui/felores/" + n + ".sta.sip") == null) return n;
    return null;
  }

  // ---- the copying screen of the copy with the player's icon (Ready)
  private boolean prepared;
  /** In the shared app: makes that out of what was chosen. Not out of an archive that is only read from front to back: that would take as long as the copying itself. */
  void prepare(Progress p) {
    if (prepared) return;
    File work = new File(context.getCacheDir(), "work"), made = Ready.file(context);
    made.delete(); wipe(work);
    if (pc == null || pc.get(PROGRAM).order >= 0) return;
    try {
      long whole = pc.get(FIRST.get(0)).size + pc.get(FIRST.get(1)).size, done = 0;
      if (context.getCacheDir().getUsableSpace() < whole + (200L << 20)) return;
      Exception[] wrong = {null};
      Thread sound = new Thread(() -> {  // (at the same time: out of a .zip each takes some ten seconds)
        try { Sounds.make(pc.get(FIRST.get(3))::open, pc.get(FIRST.get(4))::open, pc.get(PROGRAM).all(1 << 26), Sounds.folder(work)); } catch (IOException | RuntimeException e) { wrong[0] = e; }
      });
      sound.start();
      try {
        for (String n : FIRST.subList(0, 2)) {
          File f = new File(work, n); f.getParentFile().mkdirs();
          try (InputStream in = pc.get(n).open(); OutputStream out = new FileOutputStream(f)) { for (int k; (k = in.read(block)) > 0; ) { out.write(block, 0, k); done += k; p.at(null, done, whole); } }
        }
        new Art(work).makeMenu(new File(work, "Data"));
      } finally { try { sound.join(); } catch (InterruptedException e) { throw new IOException(e); } }
      if (wrong[0] != null) throw new IOException(wrong[0]);
      Ready.pack(work, made);
      prepared = true;
    } catch (IOException | RuntimeException e) { android.util.Log.w("sasrt", "not ready", e); } finally { wipe(work); }  // (the copy can do it itself too)
  }
  private static void wipe(File f) { File[] in = f.listFiles(); if (in != null) for (File x : in) wipe(x); f.delete(); }

  // ---- taking it
  private Progress to;
  private ArrayList<String> left;  // still to be copied
  private boolean frontCopied, looked, sounded;
  private long all, of, shown;
  /** Copies what was chosen, and makes the look of the start screen and the race screen out of it as soon as it can; says what went wrong, or null. Also for after an update, when nothing was chosen. */
  String take(Progress p) {
    try {
      to = p; left = new ArrayList<>(); frontCopied = looked = false; sounded = Sounds.there(sound()); all = of = shown = 0;
      if (pc != null) for (String n : pc.keySet()) { File f = new File(folder, n); new File(folder, n + ".part").delete(); if (!f.isFile() || f.length() != pc.get(n).size) { left.add(n); of += pc.get(n).size; } }
      if (folder.getUsableSpace() < of + (200L << 20)) throw new IOException(Words.say("there is not enough free space on the device."));
      left.sort(Comparator.comparingInt(n -> pc.get(n).order >= 0 ? pc.get(n).order : FIRST.contains(n) ? FIRST.indexOf(n) - 100 : -1));  // (an archive has its own order)
      boolean together = ios != null && pc != null && !left.isEmpty() && ios.get("common.toc").order >= 0 && pc.get(left.get(0)).order >= 0;  // (both from one archive: one after the other)
      make(!together);
      while (!left.isEmpty()) { String n = left.get(0); copy(n, pc.get(n)); left.remove(0); String wrong = checked(n); if (wrong != null) { drop(); return wrong; } if (n.startsWith("Data/Frontend")) frontCopied = true; make(!together); }
      make(true);
      drop();
      String lost = missing();
      return lost == null ? null : cut(lost);
    } catch (IOException | RuntimeException e) { return Words.say("Copying failed: %s", e.getMessage()); }
  }
  private File sound() { return Sounds.folder(context.getFilesDir()); }
  private boolean here(String n) { return !left.contains(n) && new File(folder, n).isFile(); }
  private void make(boolean iosToo) throws IOException {
    File data = new File(folder, "Data");
    if (here(FIRST.get(0)) && here(FIRST.get(1))) {
      if (!looked) {
        if (!art.hasMenu() || frontCopied && !art.wasGiven()) { to.at(Words.say("Unpacking the pictures"), all, of); art.makeMenu(data); }
        if (frontCopied) art.forgetTouch();
        looked = true; to.looks();
      }
      if (iosToo && ios != null) { to.at(Words.say("Reading the iOS version"), all, of); art.forgetTouch(); keepIos(); ios = null; }
      if (ios == null && art.hasIos() && !art.hasTouch()) { to.at(Words.say("Making the touch buttons"), all, of); art.makeTouch(data); }
    }
    if (!sounded && here(FIRST.get(2)) && here(FIRST.get(3)) && here(FIRST.get(4))) {
      if (pc != null) Sounds.make(Sounds.file(new File(folder, FIRST.get(3))), Sounds.file(new File(folder, FIRST.get(4))), Files.readAllBytes(new File(folder, PROGRAM).toPath()), sound());
      sounded = true; to.sounds();
    }
  }
  /** Keeps the few files of the iOS version that the app uses; together some 20 MB. */
  private void keepIos() throws IOException {
    byte[] toc = ios.get("common.toc").all(1 << 24);
    ArrayList<long[]> places = new ArrayList<>();
    for (int i = 0; i < Art.IOS.length; i++) { long[] f = Art.find(toc, "ui/felores/" + Art.IOS[i] + ".sta.sip"); if (f == null || f[2] > 1 << 26) throw new IOException(Art.IOS[i]); places.add(new long[] {f[0], f[1], f[2], i}); }
    places.sort(Comparator.<long[]>comparingLong(f -> f[0]).thenComparingLong(f -> f[1]));
    InputStream in = null; long pack = -1, at = 0; byte[] b = new byte[1 << 18];
    try {
      for (long[] f : places) {
        if (in == null || f[0] != pack) { if (in != null) in.close(); in = ios.get(String.format("common.M%02d", f[0])).open(); pack = f[0]; at = 0; }
        while (at < f[1]) { int n = in.read(b, 0, (int) Math.min(b.length, f[1] - at)); if (n <= 0) throw new IOException(Words.say("the file is damaged")); at += n; }
        byte[] d = in.readNBytes((int) f[2]);
        if (d.length != f[2]) throw new IOException(Words.say("the file is damaged"));
        at += d.length;
        write(art.ios(Art.IOS[(int) f[3]]), d);
      }
    } finally { if (in != null) in.close(); }
  }
  /** Waits until these files (or what is in these folders) are really on the disk: a phone that goes out just after must not leave empty files behind a mark that says they are there. */
  static void settle(File... files) throws IOException {
    for (File f : files) if (f.isDirectory()) settle(f.listFiles()); else if (f.isFile()) try (java.io.FileInputStream in = new java.io.FileInputStream(f)) { in.getFD().sync(); }
  }
  static void write(File to, byte[] d) throws IOException {
    File part = new File(to.getPath() + ".part");
    to.getParentFile().mkdirs();
    try (OutputStream out = new FileOutputStream(part)) { out.write(d); }
    settle(part);
    if (!part.renameTo(to)) throw new IOException(to.getName());
  }
  private final byte[] block = new byte[1 << 20];
  private void copy(String n, Supply.Entry e) throws IOException {
    File f = new File(folder, n), part = new File(folder, n + ".part");
    f.getParentFile().mkdirs();
    to.at(n, all, of);
    long got = 0;
    try (InputStream in = e.open(); OutputStream out = new FileOutputStream(part)) {
      for (int k; (k = in.read(block)) > 0; ) { out.write(block, 0, k); all += k; got += k; if (all - shown >= 8 << 20) { shown = all; to.at(n, all, of); } }
    }
    if (got != e.size) { part.delete(); throw new IOException(n); }
    settle(part);
    if (!part.renameTo(f)) throw new IOException(n);
    to.at(n, all, of);
  }
}
