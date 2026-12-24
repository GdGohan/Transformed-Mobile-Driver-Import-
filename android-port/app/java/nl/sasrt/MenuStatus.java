package nl.sasrt;

/** What goes on behind the start screen: LauncherActivity sets it, and the pages show it. */
final class MenuStatus {
  /** What is being copied now: a file, and after three spaces how far it is. Null when nothing is. */
  String copying;
  /** How far all of it is, from 0 to 1. */
  float copied;
  /** All is copied, and the app is replaced by the one with the icon of the player's iOS version (IconTaker). */
  boolean isTakingIcon;
  /** What the button for that does; null as long as it goes by itself. */
  Runnable install;
  /** Or an update that is being fetched. */
  boolean isFetchingUpdate;
  /** What to say while the app looks at what the player chose, else null. */
  String looking;
  /** What went wrong, or null. */
  String problem;
  /** A newer version of the app, or null. */
  Release update;

  static final String BEFORE_PROGRESS = "   ";

  /** The first part of what is being copied. */
  String copyingWhat() {
    int end = copying.indexOf(BEFORE_PROGRESS);
    return end < 0 ? copying : copying.substring(0, end);
  }

  /** The other part, or "". */
  String copyingProgress() {
    int end = copying.indexOf(BEFORE_PROGRESS);
    return end < 0 ? "" : copying.substring(end + BEFORE_PROGRESS.length());
  }
}
