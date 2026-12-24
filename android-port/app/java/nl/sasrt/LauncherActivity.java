package nl.sasrt;

import android.app.Activity;
import android.app.ActivityManager;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.provider.DocumentsContract;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import java.io.IOException;
import java.util.Locale;

/** The app's start: choosing how the game looks and runs, the phone's test, the player's files, and the start of the game itself. */
public class LauncherActivity extends Activity implements MenuView.Host {
  /** The test's race: one of the heaviest tracks, always the same, at the High level and as fast as the phone can. */
  private static final String TEST = "SART_AUTORACE=2,1 SART_AUTOHUD=1 SART_SEED=5 SART_SKIPINTRO=1 SART_FRAMECAP=0 SASRT_FULLHZ=1 SASRT_SCENE=100 SASRT_SOUND=mute SASRT_TEST=";
  private final Handler later = new Handler(Looper.getMainLooper());
  private Options options;
  private GameFiles files;
  private MenuView menu;
  private boolean testing;

  @Override protected void onCreate(Bundle state) {
    super.onCreate(state);
    Lying.ask(this);
    MenuView.spun = 0;
    files = new GameFiles(this);
    if (!Own.is(this) && !files.ready() && Own.installed(this, Own.MINE)) { handOver(); return; }  // (the shared app has done its work)
    if (Own.is(this)) Ready.take(this, files.art);
    build();
    if (android.os.Build.VERSION.SDK_INT >= 33) getOnBackInvokedDispatcher().registerOnBackInvokedCallback(android.window.OnBackInvokedDispatcher.PRIORITY_DEFAULT, this::back);
    hideBars();
    if (state != null) testing = state.getBoolean("testing");
    if (Own.is(this)) takeOver();
    if (files.ready()) sendAway(); else if (menu.copying == null) { menu.show(MenuView.FILES); if (files.complete()) take(); }  // (an update makes some of it anew, out of what is here)
    Updater.look(getApplicationContext(), r -> later.post(() -> { update = r; menu.update = r; menu.invalidate(); }), none -> { });
  }
  private Updater.Release update;
  private String built;  // the language and the screen that the menu was made for
  /** Makes the screen, in the chosen language. */
  private void build() {
    Options.chooseWords(this);
    options = new Options(this, Lying.screen(this)); built = Locale.getDefault() + Lying.size(this);
    try { menu = new MenuView(this, this, options, files); } catch (IOException e) { throw new RuntimeException(e); }
    menu.update = update;
    setContentView(menu);
    menu.requestFocus();
  }
  @Override public void languageChanged() { boolean pad = menu.pad(); build(); menu.showLanguages(pad); }
  @Override public void onConfigurationChanged(android.content.res.Configuration c) {  // (the phone's language may be another one now)
    super.onConfigurationChanged(c);
    Lying.ask(this);
    if (built.equals(Locale.getDefault() + Lying.size(this))) return;  // (only turned)
    if (menu.copying != null || menu.looking != null || menu.asking()) return;
    int page = menu.page();
    build();
    menu.show(page);
  }
  @Override protected void onSaveInstanceState(Bundle state) { super.onSaveInstanceState(state); state.putBoolean("testing", testing); }
  private static String say(String english, Object... with) { return Words.say(english, with); }
  private void back() { if (!menu.goBack()) finish(); }
  @Override public void onBackPressed() { back(); }
  @Override public void leave() { finish(); }

  private void hideBars() {
    getWindow().setDecorFitsSystemWindows(false);
    WindowInsetsController c = getWindow().getInsetsController();
    if (c == null) return;
    c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
    c.hide(WindowInsets.Type.systemBars());
  }
  @Override public void onWindowFocusChanged(boolean has) { super.onWindowFocusChanged(has); if (has) hideBars(); }

  private Runnable allowed;
  /** Android lets an app install only after the player has turned that on in its settings, once for each app: explained here first. */
  private void allow(String title, Runnable yes) {
    if (getPackageManager().canRequestPackageInstalls()) { yes.run(); return; }
    menu.ask(title, say("Android first has to allow this app to install something. Turn on the switch and go back."), new String[] {say("GO ON"), say("LATER")},
      () -> { allowed = yes; startActivityForResult(new Intent(android.provider.Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, Uri.parse("package:" + getPackageName())), 3); });
  }
  // ---- the app with the player's own icon (Own): made without a question of ours, only what Android itself asks
  /** Straight to Android's switch when it is still off; what to do there is said over it. */
  private void own() {
    if (getPackageManager().canRequestPackageInstalls()) { makeOwn(); return; }
    allowed = this::makeOwn;
    startActivityForResult(new Intent(android.provider.Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, Uri.parse("package:" + getPackageName())), 3);
    android.widget.Toast.makeText(getApplicationContext(), say("Turn on the switch and go back."), android.widget.Toast.LENGTH_LONG).show();
  }
  /** In the shared app, before anything is copied: the phone makes the copy with the player's icon, which then does the rest. */
  private void makeOwn() {
    menu.problem = null; menu.copied = 0; menu.making = true; menu.copying = say("Getting ready...");
    menu.show(MenuView.FILES);
    awake(true);
    new Thread(() -> {
      byte[] icon = files.icon();
      if (icon == null) { later.post(() -> { menu.making = false; menu.copying = null; copy(); }); return; }
      files.prepare(new GameFiles.Progress() {  // (its first screen)
        private int shown;
        public void at(String file, long bytes, long of) { int k = (int) (bytes * 60 / of); if (k == shown) return; shown = k; later.post(() -> { menu.copied = k / 100f; menu.invalidate(); }); }
        public void looks() { }
        public void sounds() { }
      });
      later.post(() -> { menu.copied = .8f; menu.invalidate(); });
      Updater.makeOwn(getApplicationContext(), icon, end -> later.post(() -> made(end)));
    }).start();
  }
  private void made(String end) {
    if (isDestroyed()) return;
    if (end == null) { menu.copied = 1; menu.copying = say("Android is asking..."); menu.invalidate(); return; }
    awake(false);
    if (end.isEmpty()) { menu.copying = say("Getting ready..."); menu.invalidate(); ready = true; if (resumed) handOver(); return; }
    menu.making = false; menu.copying = null; menu.invalidate();
    menu.problem = end;  // (the button to start is still there)
  }
  private boolean ready, resumed;
  /** The copy goes on with what the player chose here. */
  private void handOver() {
    ready = false;
    files.drop();
    Intent i = new Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER).setClassName(Own.MINE, LauncherActivity.class.getName()).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_NO_ANIMATION);  // (just as its icon starts it: that then comes back to this screen, and does not open another)
    try {
      java.util.ArrayList<Uri> what = new java.util.ArrayList<>(files.chosen.keySet()); boolean[] folders = new boolean[what.size()]; android.content.ClipData clip = null;
      for (int k = 0; k < folders.length; k++) {
        Uri u = what.get(k); folders[k] = files.chosen.get(u);
        grantUriPermission(Own.MINE, u, Intent.FLAG_GRANT_READ_URI_PERMISSION | (folders[k] ? Intent.FLAG_GRANT_PREFIX_URI_PERMISSION : 0));  // (all that is in a folder)
        if (clip == null) clip = android.content.ClipData.newRawUri("", u); else clip.addItem(new android.content.ClipData.Item(u));
      }
      if (clip != null) i.putExtra("folders", folders).setClipData(clip);
    } catch (SecurityException e) { android.util.Log.w("sasrt", "hand over", e); }  // (the player then chooses them again there)
    startActivity(i);
    if (menu == null) finishAndRemoveTask(); else later.postDelayed(this::finishAndRemoveTask, 2000);  // (it stays behind the new one while that comes up)
  }
  /** In the copy, at its first start: takes what was chosen in the shared app. */
  private void takeOver() {
    Own.key(this);  // (kept for the updates, as long as the shared app is there)
    boolean[] folders = getIntent().getBooleanArrayExtra("folders"); android.content.ClipData clip = getIntent().getClipData();
    if (folders == null || clip == null || clip.getItemCount() != folders.length || files.ready()) return;
    menu.copied = 0; menu.copying = say("Getting ready...");  // (the copying screen at once)
    menu.showCopying(false);
    awake(true);
    new Thread(() -> {
      String wrong = null;
      for (int k = 0; k < folders.length; k++) { String w = files.look(clip.getItemAt(k).getUri(), folders[k]); if (w != null) wrong = w; }
      String end = wrong;
      later.post(() -> { if (end == null && files.canStart()) { copy(); return; } awake(false); menu.copying = null; menu.problem = end; menu.show(MenuView.FILES); });
    }).start();
  }
  /** In the copy: the app that it was made of goes. Only Android asks about it, once at each start until it is gone. */
  private void sendAway() {
    if (!Own.is(this) || !Own.installed(this, Own.SHARED) || Own.key(this) == null) { offerTest(); return; }
    startActivity(new Intent(Intent.ACTION_DELETE, Uri.parse("package:" + Own.SHARED)));
    // (both have the same name: without this it looks as if the new one goes)
    android.widget.Toast.makeText(getApplicationContext(), say("This is the old app. The new one stays."), android.widget.Toast.LENGTH_LONG).show();
    offerTest();
  }
  /** Once, at the first start with the game's files there. */
  private void offerTest() {
    if (options.asked() || options.test() != null) return;
    options.setAsked();
    menu.ask(say("WHICH LEVEL FITS?"), say("Let your device drive a race for about a minute. After that you see which level fits it. You can also do this later, at Settings."),
      new String[] {say("START TEST"), say("LATER")}, this::startTest);
  }

  // ---- the game
  private boolean starting;
  private void run(String settings) {
    if (starting) return;
    starting = true;
    stopped(() -> { startActivity(new Intent(this, GameActivity.class).putExtra("options", settings)); later.postDelayed(() -> starting = false, 1500); });  // (a game that still runs has its old settings)
  }
  /** Does this once the game does not run any more. */
  private void stopped(Runnable then) {
    ActivityManager m = getSystemService(ActivityManager.class);
    int[] tries = {0};
    Runnable[] go = {null};
    go[0] = () -> {
      boolean there = false;
      if (m.getRunningAppProcesses() != null) for (ActivityManager.RunningAppProcessInfo p : m.getRunningAppProcesses()) if (p.processName.endsWith(":game")) { there = true; if (tries[0] == 0) android.os.Process.killProcess(p.pid); }
      if (there && tries[0]++ < 40) { later.postDelayed(go[0], 50); return; }
      then.run();
    };
    go[0].run();
  }
  @Override public void play() { if (!files.ready()) menu.show(MenuView.FILES); else run(options.environment(options.chosen)); }
  @Override public void test() {
    if (!files.ready()) { menu.show(MenuView.FILES); return; }
    menu.ask(say("DEVICE TEST"), say("The device now drives by itself for about a minute. Leave it alone for a moment. The back button stops the test."), new String[] {say("START"), say("BACK")}, this::startTest);
  }
  private void startTest() {
    testing = true;
    options.resultFile().delete();
    run(options.environment(Options.HIGH, true) + " " + TEST + options.resultFile().getPath());
  }
  private boolean choosing;  // the phone's own screen to choose a folder is in front
  @Override protected void onPause() { super.onPause(); resumed = false; if (choosing) watch(); else Sound.off(); }
  /** The music goes on while the player chooses a folder, but not any longer than that screen is to be seen. */
  private void watch() {
    if (!choosing) return;
    if (shown()) later.postDelayed(this::watch, 250); else { choosing = false; Sound.off(); }
  }
  /** Whether this app's task is in front, with the screen for the folder on top of it (Android tells it only in the task's description; without that: no). */
  private boolean shown() {
    if (!getSystemService(android.os.PowerManager.class).isInteractive()) return false;
    for (ActivityManager.AppTask t : getSystemService(ActivityManager.class).getAppTasks()) {
      ActivityManager.RecentTaskInfo i = t.getTaskInfo();
      if (i.taskId == getTaskId()) return i.toString().contains(" isVisible=true ");
    }
    return false;
  }
  /** The music of where the player is: the game's whole loading music while the files are copied, the music of its options at Settings and Files and as long as the files are not there. */
  private String music() { return menu.copying != null ? Sound.COPYING : menu.page() == MenuView.SETTINGS || menu.page() == MenuView.FILES || !files.ready() ? Sound.OPTIONS : Sound.MENU; }
  @Override public void turnMusic() { Sound.turn(music()); }
  @Override protected void onResume() {
    super.onResume();
    resumed = true;
    if (ready) { handOver(); return; }
    choosing = false;
    Sound.on(getFilesDir(), files.folder, music());
    menu.invalidate();
    if (!testing || starting) return;
    testing = false;
    Options.Test t = options.test();
    menu.show(MenuView.TEST);
    if (t == null) { menu.ask(say("NO RESULT"), say("The test stopped before it was done."), new String[] {say("AGAIN"), say("LATER")}, this::startTest); return; }
    int best = options.advised(t);
    if (best != options.chosen) menu.ask(say("TEST DONE"), say("%s fits this device best. You can still change every level afterwards.", Options.name(best)),
      new String[] {say("CHOOSE %s", Options.name(best)), say("SEE RESULT")}, () -> { options.choose(best); menu.invalidate(); });
  }

  // ---- the files
  private static final Uri DOWNLOADS = DocumentsContract.buildDocumentUri("com.android.externalstorage.documents", "primary:Download");  // (where the phone's own screen for it opens)
  @Override public void chooseFolder() { choosing = true; startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE).putExtra(DocumentsContract.EXTRA_INITIAL_URI, DOWNLOADS), 1); }
  @Override public void chooseFile() { choosing = true; startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*").putExtra(DocumentsContract.EXTRA_INITIAL_URI, DOWNLOADS), 2); }
  @Override protected void onActivityResult(int request, int result, Intent data) {
    super.onActivityResult(request, result, data);
    if (request == 4 || request == 5) { if (result == RESULT_OK && data != null && data.getData() != null) { if (request == 4) exported(data.getData()); else imported(data.getData()); } return; }
    if (request == 3) {
      Runnable go = allowed; allowed = null;
      if (getPackageManager().canRequestPackageInstalls()) { if (go != null) go.run(); }
      else if (menu.page() == MenuView.FILES) { menu.problem = say("Android first has to allow this app to install something. Turn on the switch and go back."); menu.invalidate(); }
      return;
    }
    if (result != RESULT_OK || data == null || data.getData() == null || menu.copying != null || menu.looking != null) return;
    Uri chosen = data.getData();
    menu.problem = null; menu.looking = say("Looking at what you chose...");
    menu.show(MenuView.FILES);
    awake(true);
    new Thread(() -> { String wrong = files.look(chosen, request == 1); later.post(() -> { awake(false); menu.looking = null; menu.problem = wrong; menu.invalidate(); }); }).start();
  }
  private void awake(boolean on) { if (on) getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON); else getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON); }
  @Override public void take() {
    if (menu.copying != null) return;
    if (!Own.is(this) && files.iosChosen() && !files.ready()) own(); else copy();
  }
  private void copy() {
    menu.problem = null; menu.copied = 0; menu.copying = say("Getting ready...");
    menu.show(MenuView.FILES);
    awake(true);
    new Thread(() -> {
      String wrong = files.take(new GameFiles.Progress() {
        public void at(String file, long bytes, long of) { later.post(() -> { menu.copying = of > 0 ? say("%s   %s of %s MB", file, bytes >> 20, of >> 20) : file; menu.copied = of > 0 ? (float) bytes / of : 1; menu.invalidate(); }); }
        public void looks() { later.post(LauncherActivity.this::dress); }
        public void sounds() { later.post(() -> { if (hasWindowFocus()) Sound.on(getFilesDir(), files.folder, music()); }); }
      });
      later.post(() -> done(wrong));
    }).start();
  }
  /** The game's own pictures and letters are there: the same screen again, now with those. */
  private void dress() {
    if (!menu.plain || isDestroyed()) return;
    String now = menu.copying; float copied = menu.copied; boolean pad = menu.pad();
    build();
    menu.copying = now; menu.copied = copied; menu.showCopying(pad);
  }
  private void done(String wrong) {
    if (menu.slot != null && menu.slot.busy() && !isDestroyed()) { later.postDelayed(() -> done(wrong), 50); return; }  // (the last coin gets its turn)
    awake(false);
    menu.copying = null; menu.fetching = false; menu.problem = wrong; if (menu.slot != null) menu.slot.leave(); menu.rest();
    if (wrong == null) { build(); menu.rest(); menu.show(MenuView.HOME); sendAway(); } else menu.show(MenuView.FILES);
  }

  // ---- the player's progress, as a file (SaveFile)
  private void tell(String title, String text) { if (!isDestroyed()) menu.ask(title, text, new String[] {say("OK")}); }
  @Override public void exportSave() {
    if (!new SaveFile(this).there()) { tell(say("EXPORT SAVE"), say("There is no progress on this device yet.")); return; }
    choosing = true;
    startActivityForResult(new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("application/octet-stream").putExtra(Intent.EXTRA_TITLE, SaveFile.NAME).putExtra(DocumentsContract.EXTRA_INITIAL_URI, DOWNLOADS), 4);
  }
  private void exported(Uri to) {
    new Thread(() -> {
      String wrong = null;
      try { new SaveFile(this).export(this, to); } catch (IOException | RuntimeException e) { wrong = say("That did not work: %s", e.getMessage()); }
      String end = wrong != null ? wrong : say("Your progress is in the file. Load it on another device with LOAD SAVE.");
      later.post(() -> tell(say("EXPORT SAVE"), end));
    }).start();
  }
  @Override public void importSave() {
    if (!new SaveFile(this).kept()) { chooseSave(); return; }
    menu.ask(say("LOAD SAVE"), say("Choose a file, or go back to the progress you had before you last loaded one."), new String[] {say("CHOOSE FILE"), say("GET PREVIOUS ONE BACK"), say("BACK")}, this::chooseSave, () -> replace(null));
  }
  private void chooseSave() {
    choosing = true;
    startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*").putExtra(DocumentsContract.EXTRA_INITIAL_URI, DOWNLOADS), 5);
  }
  private void imported(Uri from) {
    new Thread(() -> {
      byte[] d = null; String wrong = null;
      try { d = SaveFile.read(this, from); if (d == null) wrong = say("This file is not a save of this game, or it is damaged. A save is called %s.", SaveFile.NAME); } catch (IOException | RuntimeException e) { wrong = say("That did not work: %s", e.getMessage()); }
      byte[] got = d; String end = wrong;
      later.post(() -> {
        if (isDestroyed()) return;
        if (end != null) { tell(say("LOAD SAVE"), end); return; }
        if (!new SaveFile(this).there()) { replace(got); return; }
        menu.ask(say("LOAD SAVE"), say("This takes the place of the progress on this device. You can get that back later with the same button."), new String[] {say("LOAD"), say("BACK")}, () -> replace(got));
      });
    }).start();
  }
  /** This save, or without one the kept one. The game must not run then: it would write its own over it. */
  private void replace(byte[] d) {
    stopped(() -> new Thread(() -> {
      String wrong = null;
      try { SaveFile s = new SaveFile(this); if (d == null) s.back(); else s.take(d); } catch (IOException | RuntimeException e) { wrong = say("That did not work: %s", e.getMessage()); }
      String end = wrong != null ? wrong : say("Your progress is loaded. It is there when you start the game.");
      later.post(() -> tell(say("LOAD SAVE"), end));
    }).start());
  }

  // ---- a new version of the app
  /** The player asks for it: looks again, and says what comes of it. */
  @Override public void update() {
    Object[] looking = {menu.ask(say("UPDATES"), say("Looking for a new version..."), new String[] {say("BACK")})};
    long since = android.os.SystemClock.uptimeMillis();
    java.util.function.Consumer<Runnable> then = r -> later.postAtTime(() -> { if (!isDestroyed() && menu.asks(looking[0])) r.run(); }, Math.max(android.os.SystemClock.uptimeMillis(), since + 700));  // (not a flash; and not when the player went back)
    Updater.look(getApplicationContext(), r -> then.accept(() -> { update = r; menu.update = r; offer(r); }),
      none -> then.accept(() -> menu.ask(say("UPDATES"), none.isEmpty() ? say("You have the newest version: %s.", Updater.version(this)) : none, new String[] {say("OK")})));
  }
  private void offer(Updater.Release r) {
    String notes = Updater.notes(r.notes);
    if (notes.length() > 220) notes = notes.substring(0, 220).trim() + "...";
    menu.ask(say("NEW VERSION %s", r.version), (notes.isEmpty() ? "" : say("What is new") + ":\n" + notes + "\n\n") + say("Your files, progress and settings stay. Android asks whether it may be installed; open the app again afterwards."), new String[] {say("UPDATE"), say("LATER")}, () -> allow(say("UPDATE"), () -> fetch(r)));
  }
  private void fetch(Updater.Release r) {
    menu.problem = null; menu.copied = 0; menu.fetching = true; menu.copying = say("Version %s", r.version);
    menu.show(MenuView.FILES);
    awake(true);
    long[] shown = {0};
    new Thread(() -> Updater.get(getApplicationContext(), r, (bytes, of) -> { if (bytes - shown[0] < 1 << 18 && bytes != of) return; shown[0] = bytes; later.post(() -> { menu.copying = say("%s   %s of %s MB", say("Version %s", r.version), bytes >> 20, of >> 20); menu.copied = (float) bytes / of; menu.invalidate(); }); },
      wrong -> later.post(() -> fetched(wrong)))).start();
  }
  private void fetched(String wrong) {
    if (menu.copying != null) { awake(false); menu.copying = null; menu.fetching = false; menu.slot.leave(); menu.rest(); menu.show(MenuView.HOME); }
    if (wrong != null && !wrong.isEmpty()) menu.ask(say("UPDATE"), wrong, new String[] {say("BACK")});
  }
}
