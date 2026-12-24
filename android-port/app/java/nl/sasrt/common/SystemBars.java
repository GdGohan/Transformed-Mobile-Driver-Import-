package nl.sasrt.common;

import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;

/** Android's own bars at the edges of the screen. */
public final class SystemBars {
  /** Hides them; a swipe from the edge shows them for a moment. */
  public static void hide(Window window) {
    window.setDecorFitsSystemWindows(false);
    WindowInsetsController bars = window.getInsetsController();
    if (bars == null) {
      return;
    }
    bars.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
    bars.hide(WindowInsets.Type.systemBars());
  }
}
