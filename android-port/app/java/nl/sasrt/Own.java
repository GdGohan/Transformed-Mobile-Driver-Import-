package nl.sasrt;

import android.content.Context;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.content.pm.Signature;
import android.net.Uri;
import android.os.Bundle;
import android.util.Log;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.nio.file.Files;
import java.security.GeneralSecurityException;
import java.security.MessageDigest;
import java.util.HashMap;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;

/**
 * The app with the player's own icon. Android lets no app change its icon, so the app as it is shared makes a copy of
 * itself on the phone, with the icon of the player's own iOS version in it, signed with a key of this phone; that copy
 * then takes the player's files and is the one that stays. A new version of the app is made into such a copy too before
 * it is installed.
 */
final class Own {
  /** The packages of the app as it is shared, and of the player's own copy. */
  static final String SHARED = "nl.sasrt.app";
  static final String MINE = "nl.sasrt.mijn";

  /** What the shared app hands over to the copy, and to nothing else (OwnKey). */
  static final String PROVIDER = "content://" + SHARED + ".key";
  static final String KEY = "key";

  /** Whether the app that runs is the player's own copy. */
  static boolean isRunning(Context context) {
    return context.getPackageName().equals(MINE);
  }

  static boolean isInstalled(Context context, String packageName) {
    try {
      context.getPackageManager().getPackageInfo(packageName, 0);
      return true;
    } catch (PackageManager.NameNotFoundException e) {
      return false;
    }
  }

  /**
   * The key of this phone's copy: the shared app makes it, the copy gets it from there at its first start. Null when
   * there is none.
   */
  static synchronized ApkMaker.Key key(Context context) {
    File file = new File(context.getFilesDir(), "own.key");
    try {
      if (file.isFile()) {
        return ApkMaker.Key.of(Files.readAllBytes(file.toPath()));
      }
      byte[] data = isRunning(context) ? keyOfTheSharedApp(context) : ApkMaker.Key.fresh().whole();
      if (data == null) {
        return null;
      }
      ApkMaker.Key key = ApkMaker.Key.of(data);
      if (isRunning(context) && !isSignedWith(context, MINE, key)) {
        return null;
      }
      SafeFiles.write(file, data);
      return key;
    } catch (IOException | GeneralSecurityException | RuntimeException e) {
      Log.w("sasrt", "key: " + e);
      return null;
    }
  }

  private static byte[] keyOfTheSharedApp(Context context) {
    Bundle answer = context.getContentResolver().call(Uri.parse(PROVIDER), KEY, null, null);
    return answer == null ? null : answer.getByteArray(KEY);
  }

  /** Whether an app on the phone was signed with this key. */
  static boolean isSignedWith(Context context, String packageName, ApkMaker.Key key) {
    try {
      PackageInfo app =
          context.getPackageManager().getPackageInfo(packageName, PackageManager.GET_SIGNING_CERTIFICATES);
      Signature[] signers = app.signingInfo == null ? new Signature[0] : app.signingInfo.getApkContentsSigners();
      return signers.length == 1 && MessageDigest.isEqual(signers[0].toByteArray(), key.certificate);
    } catch (PackageManager.NameNotFoundException e) {
      return false;
    }
  }

  /** Makes the copy out of the shared app's package; without an icon it gets the one that the copy itself has now. */
  static void make(Context context, File shared, byte[] icon, File to) throws IOException, GeneralSecurityException {
    ApkMaker.Key key = key(context);
    if (key == null) {
      throw new IOException("key");
    }
    if (icon == null) {
      try (ZipFile installed = new ZipFile(context.getApplicationInfo().sourceDir)) {
        icon = read(installed, installed.getEntry(iconIn(installed)));
      }
    }
    HashMap<String, byte[]> replacements = new HashMap<>();
    try (ZipFile zip = new ZipFile(shared)) {
      replacements.put("AndroidManifest.xml", read(zip, zip.getEntry("assets/own_manifest.bin")));
      replacements.put(iconIn(zip), icon);
    }
    Files.write(to.toPath(), ApkMaker.make(Files.readAllBytes(shared.toPath()), replacements, key));
  }

  /** The name of the player's icon in a package: scripts/build_apk.py puts a small picture there. */
  private static String iconIn(ZipFile zip) throws IOException {
    return zip.stream()
        .map(ZipEntry::getName)
        .filter(name -> name.endsWith("/own_icon.png"))
        .findFirst()
        .orElseThrow(() -> new IOException("icon"));
  }

  private static byte[] read(ZipFile zip, ZipEntry entry) throws IOException {
    if (entry == null) {
      throw new IOException("manifest");
    }
    try (InputStream in = zip.getInputStream(entry)) {
      return Bytes.readAll(in);
    }
  }
}
