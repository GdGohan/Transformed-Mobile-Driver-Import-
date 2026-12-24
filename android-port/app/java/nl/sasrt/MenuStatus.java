package nl.sasrt;

/** What goes on behind the start screen: LauncherActivity sets it, and the pages show it. */
final class MenuStatus {
  /** What is being copied now: a file, and after three spaces how far it is. Null when nothing is. */
  String copying;
  /** How far all of it is, from 0 to 1. */
  float copied;
  /** It is not the game's files, but the app with the player's own icon that is being made. */
  boolean isMakingOwnApp;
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
