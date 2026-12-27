package nl.sasrt.settings;

/** Estimates out of the phone's test how many frames a second each level gives, and which level suits the phone. */
public final class FrameRates {
  /** How much longer a phone that has become hot takes for a frame than one that runs the test cool. */
  private static final double HOT_GPU = 1.4;
  private static final double HOT_CPU = 1.2;
  /** The part of the video chip's work that does not go with the number of pixels. */
  private static final double FIXED = 0.28;
  /** The same on a slow chip, where the pixels are nearly all of it: measured on a Mali-G52, which took 417 ms. */
  private static final double FIXED_WHEN_SLOW = 0.03;
  private static final double SLOW = 100; // ms
  /** Up to the Very low level, no level gets a resolution under this one by itself. */
  private static final int LEAST_RESOLUTION = 50;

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
    double gpu = test.gpu * share(test, resolution, values) * (isHot ? HOT_GPU : 1);
    double cpu = test.cpu * (isHot ? HOT_CPU : 1);
    return (int) Math.round(Math.min(values[SettingList.FRAME_RATE], 1000 / Math.max(gpu, cpu)));
  }

  /** How long the video chip needs for a frame, as a share of what it needs at the High level. */
  private double share(DeviceTest test, int resolution, int[] values) {
    double fixed = test.gpu > SLOW ? FIXED_WHEN_SLOW : FIXED;
    double scale = resolution / 100.0;
    double whole = 1;
    for (int i = 0; i < values.length; i++) {
      Setting setting = options.settings[i];
      if (setting.cost != null) {
        whole += setting.cost[setting.indexOf(values[i])];
      }
    }
    return fixed + (whole - fixed) * scale * scale;
  }

  /**
   * The sharpest resolution for a level as it comes, up to its own, that by the test keeps to its frames a second on a
   * hot phone; where none does, the sharpest that is about as fast as the lowest.
   */
  int bestResolution(DeviceTest test, int level) {
    int[] values = options.defaults[level];
    int[] resolutions = options.settings[SettingList.RESOLUTION].values;
    int least = level == Options.VERY_LOW ? 0 : options.settings[SettingList.RESOLUTION].indexOf(LEAST_RESOLUTION);
    int most = rate(test, true, resolutions[least], values);
    int wanted = Math.min(values[SettingList.FRAME_RATE] - 1, most - 1);
    for (int i = resolutions.length - 1; i > least; i--) {
      if (resolutions[i] <= values[SettingList.RESOLUTION] && rate(test, true, resolutions[i], values) >= wanted) {
        return resolutions[i];
      }
    }
    return resolutions[least];
  }

  /**
   * The best level that keeps to its frames a second on a hot phone too; when none does, the best one, up to High, that
   * is about as fast as Low. Never Very low: that one is only the player's own choice.
   */
  public int bestLevel(DeviceTest test) {
    int lowest = at(test, Options.LOW, true);
    for (int level = Options.LEVELS.length - 1; level > Options.LOW; level--) {
      int rate = at(test, level, true);
      boolean isFull = rate >= Math.min(options.get(level, SettingList.FRAME_RATE), 59);
      if (isFull || level <= Options.HIGH && rate >= lowest - 1) {
        return level;
      }
    }
    return Options.LOW;
  }

  /** Whether the processor holds the phone back at every level, so that a lower one would not be faster. */
  public boolean isProcessorBound(DeviceTest test) {
    int[] values = valuesOf(Options.HIGH);
    double gpu = test.gpu * share(test, values[SettingList.RESOLUTION], values) * HOT_GPU;
    double cpu = test.cpu * HOT_CPU;
    return cpu > 1000 / 59.0 && cpu >= gpu;
  }
}
