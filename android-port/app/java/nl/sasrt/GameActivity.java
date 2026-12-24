package nl.sasrt;

import android.app.Activity;
import android.content.Intent;
import android.graphics.Rect;
import android.os.Bundle;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayList;

/** The game's window, in a process of its own (LauncherActivity starts it with the chosen settings as "options"). The game itself runs on its own threads in the native library; this gives it the surface, the fingers and the pads. */
public class GameActivity extends Activity implements SurfaceHolder.Callback {
  private static boolean started;
  private View view;
  private boolean turned;  // the screen stands upright, and the picture lies on it (Lying)
  private File folder;

  static { System.loadLibrary("sasrt"); }
  private static native void start(String game, String save, String cache, String image, String library, String options);
  private static native void surface(android.view.Surface surface, int width, int height, float refresh);
  private static native void active(boolean active);
  private static native void touch(int[] idXYFlags, int count);
  private static native void key(int code, boolean down);
  private static native void back();
  private static native void turned(int quarter);
  private static native boolean tilting();
  private static native void pad(int slot, int buttons, float lt, float rt, float lx, float ly, float rx, float ry);

  @Override protected void onCreate(Bundle state) {
    super.onCreate(state);
    Lying.ask(this);
    getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    folder = getExternalFilesDir(null);
    if (getIntent().hasExtra("options") && new GameFiles(this).ready()) { showGame(); return; }
    startActivity(new Intent(this, LauncherActivity.class));  // (started from elsewhere, such as an old icon: the start screen has the settings and asks for the files)
    finish();
  }

  private void showGame() {
    makeView();
    // newer Android versions no longer send the back button as a key, and would leave the game
    if (android.os.Build.VERSION.SDK_INT >= 33) getOnBackInvokedDispatcher().registerOnBackInvokedCallback(android.window.OnBackInvokedDispatcher.PRIORITY_DEFAULT, () -> { if (testing()) stopTest(); else back(); });
    hideBars();
    getSystemService(android.hardware.display.DisplayManager.class).registerDisplayListener(new android.hardware.display.DisplayManager.DisplayListener() {
      public void onDisplayAdded(int id) { } public void onDisplayRemoved(int id) { }
      public void onDisplayChanged(int id) { sayTurned(); }
    }, null);
    watchTilt();
  }
  /** Which way the picture lies on the device, for steering by tilting. */
  private void sayTurned() { android.view.Display d = getDisplay(); if (d != null) turned(d.getRotation() + (turned ? 1 : 0)); }
  /** Whoever steers by tilting the device does not want its screen to turn along. */
  private boolean held;
  private void watchTilt() {
    if (isDestroyed()) return;
    if (tilting() != held) { held = !held; if (held) setRequestedOrientation(android.content.pm.ActivityInfo.SCREEN_ORIENTATION_LOCKED); else Lying.ask(this); }
    getWindow().getDecorView().postDelayed(this::watchTilt, 1000);
  }
  private Rect window() { return getWindowManager().getCurrentWindowMetrics().getBounds(); }
  private boolean upright() { return Lying.large(this) && window().height() > window().width(); }
  private void makeView() {
    turned = upright();
    SurfaceView made = new SurfaceView(this); made.getHolder().addCallback(this); view = made;
    // a thumb that steers from the edge is not the back gesture
    view.addOnLayoutChangeListener((v, l, t, r, b, ol, ot, or, ob) -> v.setSystemGestureExclusionRects(java.util.Collections.singletonList(new Rect(0, 0, r - l, b - t))));
    view.setFocusable(true);
    view.setFocusableInTouchMode(true);
    setContentView(view);
    view.requestFocus();
    sayTurned();
  }

  private void hideBars() {
    getWindow().setDecorFitsSystemWindows(false);
    WindowInsetsController c = getWindow().getInsetsController();
    if (c == null) return;
    c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
    c.hide(WindowInsets.Type.systemBars());
  }

  @Override public void onWindowFocusChanged(boolean has) { super.onWindowFocusChanged(has); if (has && view != null) hideBars(); }
  @Override protected void onResume() { super.onResume(); active(true); }
  @Override protected void onPause() { active(false); super.onPause(); if (testing() && !isFinishing()) stopTest(); }  // (a test that was left has nothing to say)

  // ---- the picture
  @Override public void onConfigurationChanged(android.content.res.Configuration c) {
    super.onConfigurationChanged(c);
    if (!held) Lying.ask(this);
    if (view != null && turned != upright()) makeView();
  }
  @Override public void surfaceCreated(SurfaceHolder h) { }
  @Override public void surfaceChanged(SurfaceHolder h, int format, int width, int height) {
    if (turned != height > width) return;  // on its way to landscape, or (turned) not upright yet
    Surface on = h.getSurface();
    if (turned) { int w = width; width = height; height = w; }  // (DXVK sees the same, and has Android turn the picture)
    String asked = getIntent().getStringExtra("options");  // (SASRT_FULLHZ=1, for measuring: the screen's own rate)
    java.util.regex.Matcher cap = java.util.regex.Pattern.compile("SART_FRAMECAP=(\\d+)").matcher(asked == null ? "" : asked);
    if (asked == null || !asked.contains("SASRT_FULLHZ=1")) on.setFrameRate(cap.find() ? Math.max(60, Integer.parseInt(cap.group(1))) : 60, android.view.Surface.FRAME_RATE_COMPATIBILITY_DEFAULT, android.view.Surface.CHANGE_FRAME_RATE_ALWAYS);  // 60 a second goes evenly into 60 or 120 Hz, not into 144
    surface(on, width, height, getDisplay().getRefreshRate());
    if (started) return;
    started = true;
    try {
      File image = new File(getFilesDir(), "game.macho"), stamp = new File(getFilesDir(), "unpacked");
      long made = getPackageManager().getPackageInfo(getPackageName(), 0).lastUpdateTime;
      if (stamp.lastModified() != made || image.length() == 0) {  // once for each version of the app
        Image.make(this, new File(folder, GameFiles.PROGRAM), image);
        unpack("game.macho.map", new File(getFilesDir(), "game.macho.map"));
        new File(getFilesDir(), "shaders").mkdirs();
        for (String n : getAssets().list("own/shaders")) unpack("own/shaders/" + n, new File(getFilesDir(), "shaders/" + n));
        GameFiles.settle(image, new File(getFilesDir(), "game.macho.map"), new File(getFilesDir(), "shaders"));
        new FileOutputStream(stamp).close();
        stamp.setLastModified(made);
      }
      String options = getIntent().getStringExtra("options");  // the start screen's settings, or a test's: VAR=value pairs and arguments, as run_emu.sh takes them
      File save = new File(getFilesDir(), testing() ? "testsave" : "save");  // (the phone's test leaves the player's progress alone)
      save.mkdirs();
      File standing = new File(getExternalFilesDir(null), "options.txt");  // the same for every start, also one by the system
      if (standing.exists()) try { options = new String(java.nio.file.Files.readAllBytes(standing.toPath()), "UTF-8").trim() + " " + (options == null ? "" : options); } catch (java.io.IOException ignored) { }
      start(folder.getPath(), save.getPath(), getCacheDir().getPath(), image.getPath(), getApplicationInfo().nativeLibraryDir, options == null ? "" : options);
      watchPads();
    } catch (IOException | android.content.pm.PackageManager.NameNotFoundException e) { throw new RuntimeException(e); }
  }
  @Override public void surfaceDestroyed(SurfaceHolder h) { surface(null, 0, 0, 0); }

  private void unpack(String name, File to) throws IOException {
    try (InputStream in = getAssets().open(name); OutputStream out = new FileOutputStream(to)) {
      byte[] b = new byte[1 << 20];
      for (int n; (n = in.read(b)) > 0; ) out.write(b, 0, n);
    }
  }

  /** The phone's test (LauncherActivity): the game drives by itself, and going back stops it. */
  private boolean testing() { String o = getIntent().getStringExtra("options"); return o != null && o.contains("SASRT_TEST="); }
  private void stopTest() { finish(); view.postDelayed(() -> android.os.Process.killProcess(android.os.Process.myPid()), 300); }

  // ---- fingers: id, x, y, flags (the Windows touch flags: 1 move, 2 down, 4 up, 8 in range)
  private final int[] fingers = new int[40];
  @Override public boolean onTouchEvent(MotionEvent e) {
    if (view == null || testing()) return super.onTouchEvent(e);
    int action = e.getActionMasked(), which = e.getActionIndex(), n = Math.min(e.getPointerCount(), 10);
    if (action == MotionEvent.ACTION_DOWN) view.requestUnbufferedDispatch(e);  // every movement at once: Android saves them up for the screen's beat, which made the stick hitch
    boolean cancel = action == MotionEvent.ACTION_CANCEL;
    for (int i = 0; i < n; i++) {
      boolean down = (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN) && i == which;
      boolean up = cancel || (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP) && i == which;
      fingers[i * 4] = e.getPointerId(i) + 1;
      fingers[i * 4 + 1] = Math.round(turned ? e.getY(i) : e.getX(i));
      fingers[i * 4 + 2] = Math.round(turned ? view.getWidth() - e.getX(i) : e.getY(i));
      fingers[i * 4 + 3] = down ? 2 | 8 : up ? 4 : 1 | 8;
    }
    touch(fingers, n);
    return true;
  }

  // ---- pads and keys
  private static final int[] PAD_KEYS = {KeyEvent.KEYCODE_DPAD_UP, KeyEvent.KEYCODE_DPAD_DOWN, KeyEvent.KEYCODE_DPAD_LEFT, KeyEvent.KEYCODE_DPAD_RIGHT, KeyEvent.KEYCODE_BUTTON_START, KeyEvent.KEYCODE_BUTTON_SELECT,
    KeyEvent.KEYCODE_BUTTON_THUMBL, KeyEvent.KEYCODE_BUTTON_THUMBR, KeyEvent.KEYCODE_BUTTON_L1, KeyEvent.KEYCODE_BUTTON_R1, 0, 0, KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_BUTTON_B, KeyEvent.KEYCODE_BUTTON_X, KeyEvent.KEYCODE_BUTTON_Y};
  private static class Pad { String name; int device, keys, hat; float lt, rt, lx, ly, rx, ry; }
  private final ArrayList<Pad> pads = new ArrayList<>();
  private Pad padOf(int device) {
    for (Pad p : pads) if (p.device == device) return p;
    InputDevice d = InputDevice.getDevice(device);
    String name = d == null ? "" : d.getDescriptor();
    for (Pad p : pads) if (p.device == -1 && p.name.equals(name)) { p.device = device; return p; }  // the same one again
    for (Pad p : pads) if (p.device == -1) { p.device = device; p.name = name; return p; }
    if (pads.size() == 4) return pads.get(0);
    Pad p = new Pad(); p.device = device; p.name = name; pads.add(p); return p;
  }
  private void padAdded(int device) {
    InputDevice d = InputDevice.getDevice(device);
    if (d != null && !d.isVirtual() && d.supportsSource(InputDevice.SOURCE_GAMEPAD) && d.supportsSource(InputDevice.SOURCE_JOYSTICK)) send(padOf(device));
  }
  private void watchPads() {
    android.hardware.input.InputManager m = getSystemService(android.hardware.input.InputManager.class);
    m.registerInputDeviceListener(new android.hardware.input.InputManager.InputDeviceListener() {
      public void onInputDeviceAdded(int device) { padAdded(device); }
      public void onInputDeviceChanged(int device) { }
      public void onInputDeviceRemoved(int device) {
        for (Pad p : pads) if (p.device == device) { p.device = -1; p.keys = p.hat = 0; p.lt = p.rt = p.lx = p.ly = p.rx = p.ry = 0; pad(pads.indexOf(p), -1, 0, 0, 0, 0, 0, 0); }
      }
    }, null);
    for (int device : m.getInputDeviceIds()) padAdded(device);
  }
  private void send(Pad p) { pad(pads.indexOf(p), p.keys | p.hat, p.lt, p.rt, p.lx, p.ly, p.rx, p.ry); }
  @Override public boolean dispatchKeyEvent(KeyEvent e) {
    if (view == null) return super.dispatchKeyEvent(e);
    int code = e.getKeyCode();
    if (testing()) { if (code == KeyEvent.KEYCODE_BACK || code == KeyEvent.KEYCODE_BUTTON_B) stopTest(); return true; }
    boolean down = e.getAction() == KeyEvent.ACTION_DOWN;
    if ((e.getSource() & (InputDevice.SOURCE_GAMEPAD | InputDevice.SOURCE_DPAD)) != 0 && (e.getSource() & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD) {
      for (int i = 0; i < 16; i++) if (PAD_KEYS[i] != 0 && PAD_KEYS[i] == code) { Pad p = padOf(e.getDeviceId()); p.keys = down ? p.keys | 1 << i : p.keys & ~(1 << i); send(p); return true; }
    }
    if (code == KeyEvent.KEYCODE_BACK) {
      if (down && e.getRepeatCount() == 0) back();
      return true;
    }
    int scan = 0;
    switch (code) {  // DirectInput's numbers
      case KeyEvent.KEYCODE_ESCAPE: scan = 0x01; break;
      case KeyEvent.KEYCODE_ENTER: scan = 0x1C; break;
      case KeyEvent.KEYCODE_SPACE: scan = 0x39; break;
      case KeyEvent.KEYCODE_DPAD_UP: scan = 0xC8; break;
      case KeyEvent.KEYCODE_DPAD_DOWN: scan = 0xD0; break;
      case KeyEvent.KEYCODE_DPAD_LEFT: scan = 0xCB; break;
      case KeyEvent.KEYCODE_DPAD_RIGHT: scan = 0xCD; break;
      default: break;
    }
    if (scan == 0) return super.dispatchKeyEvent(e);
    if (e.getRepeatCount() == 0) key(scan, down);
    return true;
  }
  @Override public boolean onGenericMotionEvent(MotionEvent e) {
    if ((e.getSource() & InputDevice.SOURCE_JOYSTICK) != InputDevice.SOURCE_JOYSTICK || view == null || testing()) return super.onGenericMotionEvent(e);
    Pad p = padOf(e.getDeviceId());
    p.lx = e.getAxisValue(MotionEvent.AXIS_X); p.ly = -e.getAxisValue(MotionEvent.AXIS_Y);
    p.rx = e.getAxisValue(MotionEvent.AXIS_Z); p.ry = -e.getAxisValue(MotionEvent.AXIS_RZ);
    p.lt = Math.max(e.getAxisValue(MotionEvent.AXIS_LTRIGGER), e.getAxisValue(MotionEvent.AXIS_BRAKE));
    p.rt = Math.max(e.getAxisValue(MotionEvent.AXIS_RTRIGGER), e.getAxisValue(MotionEvent.AXIS_GAS));
    float hx = e.getAxisValue(MotionEvent.AXIS_HAT_X), hy = e.getAxisValue(MotionEvent.AXIS_HAT_Y);
    p.hat = (hy < -0.5f ? 1 : 0) | (hy > 0.5f ? 2 : 0) | (hx < -0.5f ? 4 : 0) | (hx > 0.5f ? 8 : 0);
    send(p);
    return true;
  }
}
