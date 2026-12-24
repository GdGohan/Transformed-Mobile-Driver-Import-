package nl.sasrt.install;

import android.content.Context;
import android.util.Log;
import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.security.GeneralSecurityException;
import nl.sasrt.files.Art;

/**
 * The app with the icon of the player's own iOS version. Android lets no app change its icon, so the app replaces
 * itself, as with an update, by the same one with that icon in it (OwnPackage). The files, the progress and the
 * settings stay. Of a new version it makes such an app too, before it installs that.
 */
public final class Own {
  private static final String ICON_NAME = "own"; // (in res/mipmap-anydpi-v26)

  /** Whether the app that runs has the player's icon. */
  public static boolean isRunning(Context context) {
    int icon = context.getApplicationInfo().icon;
    return icon != 0 && context.getResources().getResourceEntryName(icon).equals(ICON_NAME);
  }

  /** Whether there is an icon of the player's iOS version here that this app knows. */
  public static boolean isPossible(Context context) {
    for (File icon : new Art(context).icons()) {
      try {
        if (icon.isFile() && knows(context, Files.readAllBytes(icon.toPath()))) {
          return true;
        }
      } catch (IOException e) {
        Log.w("sasrt", "icon", e);
      }
    }
    return false;
  }

  /** Whether this app has the signature that goes with the icon. */
  public static boolean knows(Context context, byte[] icon) {
    try {
      String signature = OwnPackage.signatureFor(icon).substring("assets/".length());
      context.getAssets().open(signature).close();
      return true;
    } catch (IOException | GeneralSecurityException e) {
      return false; // (it is not there)
    }
  }

  /**
   * Makes it out of the app as it is shared. False when there is no icon that this shared app knows: of an iOS version
   * that its maker did not have.
   */
  static boolean make(Context context, File shared, File to) throws IOException, GeneralSecurityException {
    byte[] apk = Files.readAllBytes(shared.toPath());
    for (File file : new Art(context).icons()) {
      if (!file.isFile()) {
        continue;
      }
      byte[] own = OwnPackage.make(apk, Files.readAllBytes(file.toPath()));
      if (own != null) {
        Files.write(to.toPath(), own);
        return true;
      }
    }
    Log.i("sasrt", "no icon that this version knows");
    return false;
  }
}
