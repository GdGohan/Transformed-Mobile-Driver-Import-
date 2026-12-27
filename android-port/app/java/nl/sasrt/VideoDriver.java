package nl.sasrt;

import android.content.Context;
import android.content.pm.PackageManager;

/** Whether the device's graphics driver has the Vulkan that the game draws with (DXVK asks for 1.3). */
final class VideoDriver {
  /** As Vulkan writes its versions: 1.3.0. */
  private static final int NEEDED = 1 << 22 | 3 << 12;

  static {
    System.loadLibrary("sasrt");
  }

  private VideoDriver() {}

  private static native int version();

  /**
   * Null when the game can draw here; otherwise the version that is there, such as "1.1", or "" when there is none. What
   * Android says is enough for a yes. For a no the driver itself is asked, as nobody can play after it.
   */
  static String tooOld(Context context) {
    PackageManager says = context.getPackageManager();
    if (says.hasSystemFeature(PackageManager.FEATURE_VULKAN_HARDWARE_VERSION, NEEDED)) {
      return null;
    }
    int version = version();
    if (version >= NEEDED) {
      return null;
    }
    if (version == 0) {
      return says.hasSystemFeature(PackageManager.FEATURE_VULKAN_HARDWARE_VERSION) ? null : ""; // (null: not sure)
    }
    return (version >> 22) + "." + (version >> 12 & 0x3ff);
  }
}
