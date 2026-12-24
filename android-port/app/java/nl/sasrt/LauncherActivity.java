package nl.sasrt;

import android.app.Activity;
import android.content.Intent;
import android.content.res.Configuration;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.provider.DocumentsContract;
import android.view.WindowManager;
import android.widget.Toast;
import android.window.OnBackInvokedDispatcher;
import java.io.IOException;
import java.util.Locale;

/**
 * The app's start, with the start screen (MenuView). It brings together what that screen can do: choosing and copying
 * the player's files (FileIntake), the app with the player's own icon (OwnAppMaker, TakeOver), the start of the game
 * (GameStarter) and the phone's test, the progress as a file (SaveTransfer), and new versions (UpdateOffer).
 */
public class LauncherActivity extends Activity implements MenuView.Host {
  // What another app or Android's settings were opened for.
  static final int CHOOSE_FOLDER = 1;
  static final int CHOOSE_FILE = 2;
  static final int ALLOW_INSTALLING = 3;
  static final int EXPORT_SAVE = 4;
  static final int IMPORT_SAVE = 5;

  /** Where Android's own screen for choosing files opens. */
  private static final Uri DOWNLOADS =
      DocumentsContract.buildDocumentUri("com.android.externalstorage.documents", "primary:Download");

  /** The test's race: one of the heaviest tracks, always the same, at the High level and as fast as the phone can. */
  private static final String TEST_RACE = "SART_AUTORACE=2,1 SART_AUTOHUD=1 SART_SEED=5 SART_SKIPINTRO=1 "
      + "SART_FRAMECAP=0 SASRT_FULLHZ=1 SASRT_SCENE=100 SASRT_SOUND=mute";
  private static final String IS_TESTING = "testing"; // (in the saved state)

  final Handler later = new Handler(Looper.getMainLooper());
  private final GameStarter gameStarter = new GameStarter(this);
  private final MenuMusic music = new MenuMusic(this);
  private final InstallPermission installPermission = new InstallPermission(this);
  private final FileIntake fileIntake = new FileIntake(this);
  private final OwnAppMaker ownAppMaker = new OwnAppMaker(this, installPermission);
  private final TakeOver takeOver = new TakeOver(this, fileIntake);
  private final SaveTransfer saveTransfer = new SaveTransfer(this, gameStarter);
  private final UpdateOffer updateOffer = new UpdateOffer(this, installPermission);

  private Options options;
  private GameFiles files;
  private MenuView menu; // null in the shared app when that has done its work
  private String menuMadeFor; // its language and screen
  private Release update; // a newer version of the app, or null
  private boolean isTesting;
  private boolean isResumed;

  // ---- for the classes around this one

  MenuView menu() {
    return menu;
  }

  GameFiles files() {
    return files;
  }

  MenuMusic music() {
    return music;
  }

  /** Whether the player is at the start screen now. */
  boolean isInFront() {
    return isResumed;
  }

  void keepScreenOn(boolean on) {
    if (on) {
      getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    } else {
      getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    }
  }

  /** Says something over whatever is on the screen, also over Android's own questions. */
  void showOverAll(String text) {
    Toast.makeText(getApplicationContext(), text, Toast.LENGTH_LONG).show();
  }

  void tell(String title, String text) {
    if (!isDestroyed()) {
      menu.ask(title, text, new String[] {say("OK")});
    }
  }

  /** Opens Android's own screen to choose a file or folder; the music goes on meanwhile. */
  void openChooser(Intent chooser, int request) {
    music.keepOnWhileChoosing();
    startActivityForResult(chooser.putExtra(DocumentsContract.EXTRA_INITIAL_URI, DOWNLOADS), request);
  }

  static Intent anyFile() {
    return new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*");
  }

  private static String say(String english, Object... with) {
    return Words.say(english, with);
  }

  // ---- coming and going

  @Override
  protected void onCreate(Bundle state) {
    super.onCreate(state);
    Lying.ask(this);
    HomePage.repeatEntrance();
    files = new GameFiles(this);
    boolean isOwn = Own.isRunning(this);
    if (!isOwn && !files.isReady() && Own.isInstalled(this, Own.MINE)) {
      ownAppMaker.handOver(); // the shared app has done its work
      return;
    }
    if (isOwn) {
      Ready.take(this, files.art);
    }
    makeMenu();
    if (Build.VERSION.SDK_INT >= 33) {
      getOnBackInvokedDispatcher().registerOnBackInvokedCallback(
          OnBackInvokedDispatcher.PRIORITY_DEFAULT, this::goBack);
    }
    SystemBars.hide(getWindow());
    if (state != null) {
      isTesting = state.getBoolean(IS_TESTING);
    }
    if (isOwn) {
      takeOver.takeWhatWasChosen();
    }
    if (files.isReady()) {
      afterFilesAreReady();
    } else if (menu.status.copying == null) {
      menu.show(MenuView.Page.FILES);
      if (files.isComplete()) {
        copyFiles(); // (an update makes some of it anew, out of what is here)
      }
    }
    lookQuietlyForUpdate();
  }

  private void lookQuietlyForUpdate() {
    Updater.look(getApplicationContext(), found -> later.post(() -> setUpdate(found)), none -> {});
  }

  void setUpdate(Release found) {
    update = found;
    menu.status.update = found;
    menu.invalidate();
  }

  /** At each start with the game's files there, and once they are copied. */
  void afterFilesAreReady() {
    takeOver.sendSharedAppAway();
    offerFirstTest();
  }

  /** Makes the start screen, in the chosen language. */
  void makeMenu() {
    Options.chooseWords(this);
    options = new Options(this, Lying.screen(this));
    menuMadeFor = languageAndScreen();
    try {
      menu = new MenuView(this, this, options, files);
    } catch (IOException e) {
      throw new RuntimeException(e);
    }
    menu.status.update = update;
    setContentView(menu);
    menu.requestFocus();
  }

  private String languageAndScreen() {
    return Locale.getDefault() + Lying.size(this);
  }

  @Override
  public void languageChanged() {
    boolean usesPad = menu.usesPad();
    makeMenu();
    menu.showLanguages(usesPad);
  }

  /** The phone's language may be another one now, or the screen: one that was folded open, for instance. */
  @Override
  public void onConfigurationChanged(Configuration configuration) {
    super.onConfigurationChanged(configuration);
    Lying.ask(this);
    if (menuMadeFor.equals(languageAndScreen())) {
      return; // (only turned)
    }
    if (menu.status.copying != null || menu.status.looking != null || menu.isAsking()) {
      return;
    }
    MenuView.Page page = menu.page();
    makeMenu();
    menu.show(page);
  }

  @Override
  protected void onSaveInstanceState(Bundle state) {
    super.onSaveInstanceState(state);
    state.putBoolean(IS_TESTING, isTesting);
  }

  @Override
  public void onWindowFocusChanged(boolean hasFocus) {
    super.onWindowFocusChanged(hasFocus);
    if (hasFocus) {
      SystemBars.hide(getWindow());
    }
  }

  private void goBack() {
    if (!menu.goBack()) {
      finish();
    }
  }

  @Override
  public void onBackPressed() {
    goBack();
  }

  @Override
  public void leave() {
    finish();
  }

  @Override
  protected void onPause() {
    super.onPause();
    isResumed = false;
    music.onPause();
  }

  @Override
  protected void onResume() {
    super.onResume();
    isResumed = true;
    if (ownAppMaker.handOverIfReady()) {
      return;
    }
    music.onResume();
    menu.invalidate();
    if (isTesting && !gameStarter.isStarting()) {
      isTesting = false;
      showTestResult();
    }
  }

  @Override
  public void turnMusic() {
    music.turn();
  }

  @Override
  protected void onActivityResult(int request, int result, Intent data) {
    super.onActivityResult(request, result, data);
    if (request == ALLOW_INSTALLING) {
      installPermission.onAnswer();
      return;
    }
    Uri chosen = result == RESULT_OK && data != null ? data.getData() : null;
    if (chosen == null) {
      return;
    }
    if (request == EXPORT_SAVE) {
      saveTransfer.exportTo(chosen);
    } else if (request == IMPORT_SAVE) {
      saveTransfer.importFrom(chosen);
    } else {
      fileIntake.look(chosen, request == CHOOSE_FOLDER);
    }
  }

  // ---- the game and the phone's test

  @Override
  public void play() {
    if (files.isReady()) {
      gameStarter.start(options.environment(options.chosenLevel()));
    } else {
      menu.show(MenuView.Page.FILES);
    }
  }

  /** Once, at the first start with the game's files there. */
  private void offerFirstTest() {
    if (options.wasTestOffered() || options.test() != null) {
      return;
    }
    options.setTestOffered();
    menu.ask(say("WHICH LEVEL FITS?"),
        say("Let your device drive a race for about a minute. After that you see which level fits it. You can also do this later, at Settings."),
        new String[] {say("START TEST"), say("LATER")}, this::startTest);
  }

  @Override
  public void offerTest() {
    if (!files.isReady()) {
      menu.show(MenuView.Page.FILES);
      return;
    }
    menu.ask(say("DEVICE TEST"),
        say("The device now drives by itself for about a minute. Leave it alone for a moment. The back button stops the test."),
        new String[] {say("START"), say("BACK")}, this::startTest);
  }

  private void startTest() {
    isTesting = true;
    options.testResultFile().delete();
    gameStarter.start(options.environmentAsItComes(Options.HIGH) + " " + TEST_RACE + " " + GameActivity.TEST_RESULT
        + options.testResultFile().getPath());
  }

  private void showTestResult() {
    DeviceTest test = options.test();
    menu.show(MenuView.Page.TEST);
    if (test == null) {
      menu.ask(say("NO RESULT"), say("The test stopped before it was done."), new String[] {say("AGAIN"), say("LATER")},
          this::startTest);
      return;
    }
    int best = options.frameRates.bestLevel(test);
    if (best == options.chosenLevel()) {
      return;
    }
    String name = Options.levelName(best);
    menu.ask(say("TEST DONE"), say("%s fits this device best. You can still change every level afterwards.", name),
        new String[] {say("CHOOSE %s", name), say("SEE RESULT")}, () -> {
          options.choose(best);
          menu.invalidate();
        });
  }

  // ---- the files, the progress and new versions

  @Override
  public void chooseFolder() {
    openChooser(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), CHOOSE_FOLDER);
  }

  @Override
  public void chooseFile() {
    openChooser(anyFile(), CHOOSE_FILE);
  }

  /** In the shared app: first makes the one with the player's own icon, which then does the copying. */
  @Override
  public void copyFiles() {
    if (menu.status.copying != null) {
      return;
    }
    if (!Own.isRunning(this) && files.isIosChosen() && !files.isReady()) {
      ownAppMaker.start(fileIntake::copy);
    } else {
      fileIntake.copy();
    }
  }

  @Override
  public void exportSave() {
    saveTransfer.offerExport();
  }

  @Override
  public void importSave() {
    saveTransfer.offerImport();
  }

  @Override
  public void lookForUpdate() {
    updateOffer.look();
  }
}
