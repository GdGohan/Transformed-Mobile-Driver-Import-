package nl.sasrt.game;

import android.app.Activity;
import android.content.Intent;
import android.content.pm.ActivityInfo;
import android.content.pm.PackageManager;
import android.content.res.Configuration;
import android.graphics.Rect;
import android.hardware.display.DisplayManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Process;
import android.util.Log;
import android.view.Display;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.WindowManager;
import android.widget.FrameLayout;
import android.window.OnBackInvokedDispatcher;
import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.Collections;
import java.util.regex.Matcher;
import java.util.regex.Pattern;
import nl.sasrt.LauncherActivity;
import nl.sasrt.common.Lying;
import nl.sasrt.common.SystemBars;
import nl.sasrt.files.Art;
import nl.sasrt.files.GameFiles;
import nl.sasrt.files.RunLogs;
import nl.sasrt.files.SaveFile;
import nl.sasrt.menu.ButtonEditor;
import nl.sasrt.menu.ExitButton;
import nl.sasrt.menu.RoundButtons;
import nl.sasrt.menu.TestBar;
import nl.sasrt.menu.TestPause;
import nl.sasrt.settings.ButtonPlaces;
import nl.sasrt.settings.Options;

/**
 * The game's window, in a process of its own (LauncherActivity starts it with the chosen settings as OPTIONS). The
 * game itself runs on its own threads in the native library (host/app/game_screen.cpp); this gives it the surface, the
 * fingers and the pads.
 */
public class GameActivity extends Activity implements SurfaceHolder.Callback {
  /** The settings: VAR=value pairs and arguments. */
  public static final String OPTIONS = "options";
  /** Among the options of the phone's test: the file for what it measures. */
  public static final String TEST_RESULT = "SASRT_TEST=";
  /** Among them when the player moves the touch buttons (ButtonEditor); in the game a race stands still meanwhile. */
  public static final String EDITS_BUTTONS = "SASRT_EDITBUTTONS=1";
  /** Another one, for measuring: the screen at its own rate. */
  private static final String FULL_RATE = "SASRT_FULLHZ=1";
  private static final Pattern RESULT_FILE = Pattern.compile(TEST_RESULT + "(\\S+)");
  private static final Pattern FRAME_CAP = Pattern.compile("SART_FRAMECAP=(\\d+)");
  private static final int USUAL_FRAME_RATE = 60;

  private static final int MOST_FINGERS = 10;
  // Windows' flags of a touch.
  private static final int MOVE = 1;
  private static final int DOWN = 2;
  private static final int UP = 4;
  private static final int IN_RANGE = 8;

  /** Whether the game runs: that is once for this process. */
  private static boolean isStarted;

  private View view;
  private boolean isTurned; // the screen stands upright, and the picture lies on it (Lying)
  private boolean isHeld; // the screen may not turn along, as the player steers by tilting the device
  private File gameFolder;
  private final GamePads pads = new GamePads();
  private TestPause testPause; // only in the device's test
  private boolean isTestPaused;
  /** For each finger: its number, x, y and flags. */
  private final int[] fingers = new int[MOST_FINGERS * 4];

  static {
    System.loadLibrary("sasrt");
  }

  private static native void start(
      String game, String save, String cache, String image, String library, String options);

  private static native void surface(Surface surface, int width, int height, float refresh);

  private static native void active(boolean active);

  private static native void touch(int[] fingers, int count);

  private static native void key(int code, boolean down);

  private static native void back();

  private static native void turned(int quarter);

  private static native boolean tilting();

  /** How many the game has drawn since its start. */
  private static native int frames();

  /** Of the device's test: which level is drawn (-1: the race has not begun), and how far it is, from 0 to 1. */
  private static native int testLevel();

  private static native float testProgress();

  /** The game stands still meanwhile. */
  private static native void pauseTest(boolean isPaused);

  /** Buttons are -1 for a pad that went away. */
  static native void pad(int slot, int buttons, float leftTrigger, float rightTrigger, float leftX, float leftY,
      float rightX, float rightY);

  /** Which of the pad's buttons does what in a race (PadChoice.forGame). */
  static native void padButtons(int slot, int[] buttons);

  /** Of a touch button (ButtonPlaces): moves it, and tells where it is, as parts of the picture. */
  private static native void editButton(int button, float across, float down, float size);

  private static native boolean buttonArea(int button, float[] leftTopRightBottom);

  /** Waits until a pad is to shake in another way: slot << 16 | heavy motor << 8 | light motor, up to 255. */
  static native int nextShake();

  // ---- coming and going

  @Override
  protected void onCreate(Bundle state) {
    super.onCreate(state);
    Lying.ask(this);
    getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    gameFolder = getExternalFilesDir(null);
    if (getIntent().hasExtra(OPTIONS) && new GameFiles(this).isReady()) {
      showGame();
      return;
    }
    // started from elsewhere, such as an old icon: the start screen has the settings and asks for the files
    startActivity(new Intent(this, LauncherActivity.class));
    finish();
  }

  private void showGame() {
    makeView();
    // newer Android versions no longer send the back button as a key, and would leave the game
    if (Build.VERSION.SDK_INT >= 33) {
      getOnBackInvokedDispatcher().registerOnBackInvokedCallback(
          OnBackInvokedDispatcher.PRIORITY_DEFAULT, this::goBack);
    }
    SystemBars.hide(getWindow());
    watchDisplay();
    watchTilt();
  }

  private void goBack() {
    if (isTest()) {
      pauseTestOrGoOn(false);
    } else if (editsButtons()) {
      leave();
    } else {
      back();
    }
  }

  @Override
  public void onWindowFocusChanged(boolean hasFocus) {
    super.onWindowFocusChanged(hasFocus);
    if (hasFocus && view != null) {
      SystemBars.hide(getWindow());
    }
  }

  @Override
  protected void onResume() {
    super.onResume();
    active(true);
  }

  @Override
  protected void onPause() {
    active(false);
    super.onPause();
    if (isTest() && !isFinishing()) {
      stopTest(); // (a test that was left has nothing to say)
    }
  }

  /** The device's test (LauncherActivity): the game drives by itself, and the player can only pause it and quit. */
  private boolean isTest() {
    String options = getIntent().getStringExtra(OPTIONS);
    return options != null && options.contains(TEST_RESULT);
  }

  private boolean editsButtons() {
    String options = getIntent().getStringExtra(OPTIONS);
    return options != null && options.contains(EDITS_BUTTONS);
  }

  /** The player doesn't drive now, so no finger, key or pad is for the game. */
  private boolean isForShow() {
    return isTest() || editsButtons();
  }

  private void pauseTestOrGoOn(boolean withKeys) {
    if (testPause == null) {
      return; // (its pictures are still being made)
    }
    isTestPaused = !isTestPaused;
    pauseTest(isTestPaused);
    testPause.show(isTestPaused, withKeys);
  }

  private void stopTest() {
    pauseTest(true); // (so that nothing more is written)
    Matcher result = RESULT_FILE.matcher(allOptions());
    if (result.find()) {
      try {
        Files.write(Paths.get(result.group(1)), new byte[0]); // (Options.wasTestStopped)
      } catch (IOException e) {
        Log.w("sasrt", "the test's result: " + e);
      }
    }
    leave();
  }

  /** Back to the start screen; the game ends. */
  private void leave() {
    finish();
    view.postDelayed(() -> Process.killProcess(Process.myPid()), 300);
  }

  // ---- which way the picture lies

  private void watchDisplay() {
    getSystemService(DisplayManager.class).registerDisplayListener(new DisplayManager.DisplayListener() {
      @Override
      public void onDisplayAdded(int display) {
      }

      @Override
      public void onDisplayRemoved(int display) {
      }

      @Override
      public void onDisplayChanged(int display) {
        tellTurned();
      }
    }, null);
  }

  /** Which way the picture lies on the device, for steering by tilting. */
  private void tellTurned() {
    Display display = getDisplay();
    if (display != null) {
      turned(display.getRotation() + (isTurned ? 1 : 0));
    }
  }

  /** Whoever steers by tilting the device does not want its screen to turn along. */
  private void watchTilt() {
    if (isDestroyed()) {
      return;
    }
    if (tilting() != isHeld) {
      isHeld = !isHeld;
      if (isHeld) {
        setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_LOCKED);
      } else {
        Lying.ask(this);
      }
    }
    getWindow().getDecorView().postDelayed(this::watchTilt, 1000);
  }

  private boolean mustTurn() {
    if (!Lying.isLarge(this)) {
      return false;
    }
    Rect window = getWindowManager().getCurrentWindowMetrics().getBounds();
    return window.height() > window.width();
  }

  @Override
  public void onConfigurationChanged(Configuration configuration) {
    super.onConfigurationChanged(configuration);
    if (!isHeld) {
      Lying.ask(this);
    }
    if (view != null && isTurned != mustTurn()) {
      makeView();
    }
  }

  // ---- the picture

  private void makeView() {
    isTurned = mustTurn();
    SurfaceView surfaceView = new SurfaceView(this);
    surfaceView.getHolder().addCallback(this);
    view = surfaceView;
    // a thumb that steers from the edge is not the back gesture
    view.addOnLayoutChangeListener((changed, left, top, right, bottom, oldLeft, oldTop, oldRight, oldBottom) -> {
      Rect whole = new Rect(0, 0, right - left, bottom - top);
      changed.setSystemGestureExclusionRects(Collections.singletonList(whole));
    });
    view.setFocusable(true);
    view.setFocusableInTouchMode(true);
    FrameLayout picture = new FrameLayout(this);
    picture.addView(view);
    try {
      if (isTest()) {
        addTestBar(picture);
      } else if (editsButtons()) {
        addButtonEditor(picture);
      } else if (allOptions().contains(Options.SHOWS_RATE)) {
        addFrameCounter(picture);
      }
    } catch (IOException e) {
      throw new RuntimeException(e);
    }
    setContentView(picture);
    view.requestFocus();
    tellTurned();
  }

  private void addFrameCounter(FrameLayout picture) throws IOException {
    FrameCounter counter = new FrameCounter(this, GameActivity::frames, pictureHeight(), isTurned);
    picture.addView(counter, counter.place());
  }

  private void addButtonEditor(FrameLayout picture) throws IOException {
    Options.chooseWords(this);
    boolean isWindows = allOptions().contains(Options.WINDOWS_CONTROLS);
    picture.addView(new ButtonEditor(this, new ButtonPlaces(this, isWindows), new ButtonEditor.Game() {
      @Override
      public boolean area(int button, float[] area) {
        return buttonArea(button, area);
      }

      @Override
      public void edit(int button, float across, float down, float size) {
        editButton(button, across, down, size);
      }
    }, this::leave));
  }

  private void addTestBar(FrameLayout picture) throws IOException {
    Options.chooseWords(this);
    TestBar bar = new TestBar(this, new TestBar.Source() {
      @Override
      public int level() {
        return testLevel();
      }

      @Override
      public float progress() {
        return testProgress();
      }
    }, pictureHeight(), isTurned);
    picture.addView(bar, bar.place());
    new Thread(() -> {
      File made = roundButtons();
      runOnUiThread(() -> addTestPause(picture, bar, made));
    }).start();
  }

  private File roundButtons() {
    try {
      return new Art(this).testButtons();
    } catch (IOException e) {
      return null; // (it goes without)
    }
  }

  private void addTestPause(FrameLayout picture, TestBar bar, File made) {
    try {
      RoundButtons buttons = new RoundButtons(bar, made);
      ExitButton button = new ExitButton(this, buttons, pictureHeight(), isTurned, () -> pauseTestOrGoOn(false));
      picture.addView(button, button.place());
      testPause = new TestPause(this, bar, buttons, () -> pauseTestOrGoOn(false), this::stopTest);
      testPause.show(isTestPaused, false);
      picture.addView(testPause);
    } catch (IOException e) {
      throw new RuntimeException(e);
    }
  }

  private int pictureHeight() {
    Rect window = getWindowManager().getCurrentWindowMetrics().getBounds();
    return Math.min(window.width(), window.height());
  }

  @Override
  public void surfaceCreated(SurfaceHolder holder) {
  }

  @Override
  public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
    boolean isUpright = height > width;
    if (isTurned != isUpright) {
      return; // on its way to landscape, or (turned) not upright yet
    }
    Surface surface = holder.getSurface();
    setFrameRate(surface);
    // (DXVK sees the same size when it is turned, and has Android turn the picture)
    surface(surface, Math.max(width, height), Math.min(width, height), getDisplay().getRefreshRate());
    if (!isStarted) {
      isStarted = true;
      startGame();
    }
  }

  @Override
  public void surfaceDestroyed(SurfaceHolder holder) {
    surface(null, 0, 0, 0);
  }

  /** The screen goes along with the game's limit: 60 a second goes evenly into 60 or 120 Hz, not into 144. */
  private void setFrameRate(Surface surface) {
    String options = getIntent().getStringExtra(OPTIONS);
    if (options != null && options.contains(FULL_RATE)) {
      return;
    }
    Matcher cap = FRAME_CAP.matcher(options == null ? "" : options);
    int rate = cap.find() ? Math.max(USUAL_FRAME_RATE, Integer.parseInt(cap.group(1))) : USUAL_FRAME_RATE;
    if (Build.VERSION.SDK_INT >= 31) {
      surface.setFrameRate(rate, Surface.FRAME_RATE_COMPATIBILITY_DEFAULT, Surface.CHANGE_FRAME_RATE_ALWAYS);
    } else {
      surface.setFrameRate(rate, Surface.FRAME_RATE_COMPATIBILITY_DEFAULT);
    }
    holdScreenRate(rate);
  }

  /**
   * Has the window ask for a screen rate that the game's goes evenly into. The surface's own wish is not enough: when a
   * notification slides in, Android turns the screen up, and at 144 Hz it holds a game of 60 a second to 48.
   */
  private void holdScreenRate(int rate) {
    Display.Mode now = getDisplay().getMode();
    Display.Mode best = null;
    for (Display.Mode mode : getDisplay().getSupportedModes()) {
      boolean isSameSize =
          mode.getPhysicalWidth() == now.getPhysicalWidth() && mode.getPhysicalHeight() == now.getPhysicalHeight();
      int hertz = Math.round(mode.getRefreshRate());
      if (isSameSize && hertz % rate == 0 && (best == null || mode.getRefreshRate() < best.getRefreshRate())) {
        best = mode;
      }
    }
    WindowManager.LayoutParams window = getWindow().getAttributes();
    if (best != null && window.preferredDisplayModeId != best.getModeId()) {
      window.preferredDisplayModeId = best.getModeId();
      getWindow().setAttributes(window);
    }
  }

  private void startGame() {
    try {
      File image = GameParts.unpack(this, gameFolder);
      File save = saveFolder();
      new RunLogs(gameFolder).keepLast(TEST_RESULT);
      start(gameFolder.getPath(), save.getPath(), getCacheDir().getPath(), image.getPath(),
          getApplicationInfo().nativeLibraryDir, allOptions());
      pads.watch(this);
    } catch (IOException | PackageManager.NameNotFoundException e) {
      throw new RuntimeException(e);
    }
  }

  /** The player's own, or one that leaves it alone: when nobody drives, and with everything unlocked. */
  private File saveFolder() throws IOException {
    File own = new File(getFilesDir(), "save");
    if (isForShow()) {
      return made(new File(getFilesDir(), "testsave"));
    }
    String options = getIntent().getStringExtra(OPTIONS);
    if (options == null || !options.contains(Options.ALL_UNLOCKED)) {
      return made(own);
    }
    File unlocked = made(new File(getFilesDir(), "save_unlocked"));
    SaveFile.copyIfNew(own, unlocked); // (with the player's controls, volumes and times)
    return unlocked;
  }

  private static File made(File folder) {
    folder.mkdirs();
    return folder;
  }

  /** The start screen's settings or the test's, after those of options.txt, which are the same for every start. */
  private String allOptions() {
    String options = getIntent().getStringExtra(OPTIONS);
    String chosen = options == null ? "" : options;
    File standing = new File(getExternalFilesDir(null), "options.txt");
    if (!standing.exists()) {
      return chosen;
    }
    try {
      return new String(Files.readAllBytes(standing.toPath()), StandardCharsets.UTF_8).trim() + " " + chosen;
    } catch (IOException e) {
      return chosen;
    }
  }

  // ---- fingers

  @Override
  public boolean onTouchEvent(MotionEvent event) {
    if (view == null || isForShow()) {
      return super.onTouchEvent(event);
    }
    int action = event.getActionMasked();
    if (action == MotionEvent.ACTION_DOWN) {
      // every movement at once: Android saves them up for the screen's beat, which made the stick hitch
      view.requestUnbufferedDispatch(event);
    }
    int count = Math.min(event.getPointerCount(), MOST_FINGERS);
    for (int i = 0; i < count; i++) {
      float x = isTurned ? event.getY(i) : event.getX(i);
      float y = isTurned ? view.getWidth() - event.getX(i) : event.getY(i);
      fingers[i * 4] = event.getPointerId(i) + 1;
      fingers[i * 4 + 1] = Math.round(x);
      fingers[i * 4 + 2] = Math.round(y);
      fingers[i * 4 + 3] = touchFlags(action, i == event.getActionIndex());
    }
    touch(fingers, count);
    return true;
  }

  /** For one finger; the action is about only one of them, except when all of it is called off. */
  private static int touchFlags(int action, boolean isItsAction) {
    if (isItsAction && (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN)) {
      return DOWN | IN_RANGE;
    }
    if (action == MotionEvent.ACTION_CANCEL
        || isItsAction && (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP)) {
      return UP;
    }
    return MOVE | IN_RANGE;
  }

  // ---- pads and keys

  @Override
  public boolean dispatchKeyEvent(KeyEvent event) {
    if (view == null) {
      return super.dispatchKeyEvent(event);
    }
    int code = event.getKeyCode();
    if (isTest()) {
      if (code == KeyEvent.KEYCODE_VOLUME_UP || code == KeyEvent.KEYCODE_VOLUME_DOWN) {
        return super.dispatchKeyEvent(event);
      }
      if (event.getAction() == KeyEvent.ACTION_DOWN && event.getRepeatCount() == 0) {
        onKeyInTest(code);
      }
      return true;
    }
    if (editsButtons()) {
      if (code == KeyEvent.KEYCODE_BACK && event.getAction() == KeyEvent.ACTION_UP) {
        goBack();
      }
      return code == KeyEvent.KEYCODE_BACK || super.dispatchKeyEvent(event);
    }
    if (pads.onKey(event)) {
      return true;
    }
    boolean isDown = event.getAction() == KeyEvent.ACTION_DOWN;
    boolean isRepeated = event.getRepeatCount() != 0;
    if (code == KeyEvent.KEYCODE_BACK) {
      if (isDown && !isRepeated) {
        back();
      }
      return true;
    }
    int windowsKey = windowsKey(code);
    if (windowsKey == 0) {
      return super.dispatchKeyEvent(event);
    }
    if (!isRepeated) {
      key(windowsKey, isDown);
    }
    return true;
  }

  private void onKeyInTest(int code) {
    if (isTestPaused) {
      testPause.onKey(code);
    } else if (code == KeyEvent.KEYCODE_BACK || code == KeyEvent.KEYCODE_ESCAPE || code == KeyEvent.KEYCODE_BUTTON_B
        || code == KeyEvent.KEYCODE_BUTTON_START) {
      pauseTestOrGoOn(true);
    }
  }

  /** The key's number in Windows' DirectInput, or 0. */
  private static int windowsKey(int code) {
    switch (code) {
      case KeyEvent.KEYCODE_ESCAPE:
        return 0x01;
      case KeyEvent.KEYCODE_ENTER:
        return 0x1C;
      case KeyEvent.KEYCODE_SPACE:
        return 0x39;
      case KeyEvent.KEYCODE_DPAD_UP:
        return 0xC8;
      case KeyEvent.KEYCODE_DPAD_DOWN:
        return 0xD0;
      case KeyEvent.KEYCODE_DPAD_LEFT:
        return 0xCB;
      case KeyEvent.KEYCODE_DPAD_RIGHT:
        return 0xCD;
      default:
        return 0;
    }
  }

  @Override
  public boolean onGenericMotionEvent(MotionEvent event) {
    boolean isPad = (event.getSource() & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK;
    if (!isPad || view == null || isForShow()) {
      return super.onGenericMotionEvent(event);
    }
    pads.onMotion(event);
    return true;
  }
}
