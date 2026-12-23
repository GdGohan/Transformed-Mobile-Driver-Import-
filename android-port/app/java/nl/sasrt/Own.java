package nl.sasrt;

import android.content.Context;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.content.pm.Signature;
import android.os.Bundle;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.nio.file.Files;
import java.security.GeneralSecurityException;
import java.security.MessageDigest;
import java.util.HashMap;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;

/** The app with the player's own icon. Android lets no app change its icon, so the app as it is shared makes a copy of itself on the phone, with the icon of the player's own iOS version
 * in it, signed with a key of this phone; that copy then takes the player's files and is the one that stays. A new version of the app is made into such a copy too before it is installed. */
final class Own {
  static final String SHARED = "nl.sasrt.app", MINE = "nl.sasrt.mijn";
  static boolean is(Context c) { return c.getPackageName().equals(MINE); }
  static boolean installed(Context c, String name) { try { c.getPackageManager().getPackageInfo(name, 0); return true; } catch (PackageManager.NameNotFoundException e) { return false; } }

  private static File file(Context c) { return new File(c.getFilesDir(), "own.key"); }
  /** The key of this phone's copy: the shared app makes it, the copy gets it from there at its first start. Null when there is none. */
  static synchronized ApkMaker.Key key(Context c) {
    File f = file(c);
    try {
      if (f.isFile()) return ApkMaker.Key.of(Files.readAllBytes(f.toPath()));
      byte[] d;
      if (is(c)) { Bundle b = c.getContentResolver().call(android.net.Uri.parse("content://" + SHARED + ".key"), "key", null, null); d = b == null ? null : b.getByteArray("key"); if (d == null) return null; }
      else d = ApkMaker.Key.fresh().whole();
      ApkMaker.Key k = ApkMaker.Key.of(d);
      if (is(c) && !signedWith(c, MINE, k)) return null;
      GameFiles.write(f, d);
      return k;
    } catch (IOException | GeneralSecurityException | RuntimeException e) { android.util.Log.w("sasrt", "key: " + e); return null; }
  }
  /** Whether an app on the phone was signed with this key. */
  static boolean signedWith(Context c, String name, ApkMaker.Key k) {
    try {
      PackageInfo p = c.getPackageManager().getPackageInfo(name, PackageManager.GET_SIGNING_CERTIFICATES);
      Signature[] s = p.signingInfo == null ? new Signature[0] : p.signingInfo.getApkContentsSigners();
      return s.length == 1 && MessageDigest.isEqual(s[0].toByteArray(), k.certificate);
    } catch (PackageManager.NameNotFoundException e) { return false; }
  }

  /** Makes the copy out of the shared app's package; without an icon it gets the one that the copy itself has now. */
  static void make(Context c, File from, byte[] icon, File to) throws IOException, GeneralSecurityException {
    ApkMaker.Key k = key(c);
    if (k == null) throw new IOException("key");
    HashMap<String, byte[]> other = new HashMap<>();
    if (icon == null) try (ZipFile z = new ZipFile(c.getApplicationInfo().sourceDir)) { icon = read(z, z.getEntry(icon(z))); }
    try (ZipFile z = new ZipFile(from)) { other.put("AndroidManifest.xml", read(z, z.getEntry("assets/own_manifest.bin"))); other.put(icon(z), icon); }
    Files.write(to.toPath(), ApkMaker.make(Files.readAllBytes(from.toPath()), other, k));
  }
  private static String icon(ZipFile z) throws IOException { return z.stream().map(ZipEntry::getName).filter(n -> n.endsWith("/own_icon.png")).findFirst().orElseThrow(() -> new IOException("icon")); }
  private static byte[] read(ZipFile z, ZipEntry e) throws IOException { if (e == null) throw new IOException("manifest"); try (InputStream in = z.getInputStream(e)) { return in.readAllBytes(); } }
}
