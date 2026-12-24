package nl.sasrt.settings;

/** Estimates out of the phone's test how many frames a second each level gives, and which level suits the phone. */
public final class FrameRates {
  /** How much longer a phone that has become hot takes for a frame than one that runs the test cool. */
  private static final double HOT_GPU = 1.4;
  private static final double HOT_CPU = 1.2;
  /** The part of the video chip's work that does not go with the number of pixels. */
  private static final double FIXED = 0.28;

  private final Options options;

  FrameRates(Options options) {
    this.options = options;
  }

  /** At a level as it is set. */
  public int at(DeviceTest test, int level, boolean isHot) {
    int[] values = valuesOf(level);
    return rate(test, isHot, values[SettingList.RESOLUTION], values);
  }

  private int[] valuesOf(int level) {
    int[] values = new int[options.settings.length];
    for (int i = 0; i < values.length; i++) {
      values[i] = options.get(level, i);
    }
    return values;
  }

  private int rate(DeviceTest test, boolean isHot, int resolution, int[] values) {
    double gpu = test.gpu * share(resolution, values) * (isHot ? HOT_GPU : 1);
    double cpu = test.cpu * (isHot ? HOT_CPU : 1);
    return (int) Math.round(Math.min(values[SettingList.FRAME_RATE], 1000 / Math.max(gpu, cpu)));
  }

  /** How long the video chip needs for a frame, as a share of what it needs at the High level. */
  private double share(int resolution, int[] values) {
    double scale = resolution / 100.0;
    double whole = 1;
    for (int i = 0; i < values.length; i++) {
      Setting setting = options.settings[i];
      if (setting.cost != null) {
        whole += setting.cost[setting.indexOf(values[i])];
      }
    }
    return FIXED + (whole - FIXED) * scale * scale;
  }

  /**
   * The sharpest resolution for a level as it comes, up to its own, that by the test keeps to its frames a second on a
   * hot phone; where none does, the sharpest that is about as fast as the lowest.
   */
  int bestResolution(DeviceTest test, int level) {
    int[] values = options.defaults[level];
    int[] resolutions = options.settings[SettingList.RESOLUTION].values;
    int most = rate(test, true, resolutions[0], values);
    int wanted = Math.min(values[SettingList.FRAME_RATE] - 1, most - 1);
    for (int i = resolutions.length - 1; i > 0; i--) {
      if (resolutions[i] <= values[SettingList.RESOLUTION] && rate(test, true, resolutions[i], values) >= wanted) {
        return resolutions[i];
      }
    }
    return resolutions[0];
  }

  /**
   * The best level that keeps to its frames a second on a hot phone too; when none does, the best one, up to High, that
   * is about as fast as the lowest.
   */
  public int bestLevel(DeviceTest test) {
    int lowest = at(test, 0, true);
    for (int level = Options.LEVELS.length - 1; level > 0; level--) {
      int rate = at(test, level, true);
      boolean isFull = rate >= Math.min(options.get(level, SettingList.FRAME_RATE), 59);
      if (isFull || level <= Options.HIGH && rate >= lowest - 1) {
        return level;
      }
    }
    return 0;
  }

  /** Whether the processor holds the phone back at every level, so that a lower one would not be faster. */
  public boolean isProcessorBound(DeviceTest test) {
    int[] values = valuesOf(Options.HIGH);
    double gpu = test.gpu * share(values[SettingList.RESOLUTION], values) * HOT_GPU;
    double cpu = test.cpu * HOT_CPU;
    return cpu > 1000 / 59.0 && cpu >= gpu;
  }
}
