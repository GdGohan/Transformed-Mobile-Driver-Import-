package nl.sasrt.settings;

import java.io.File;
import java.io.IOException;
import java.nio.file.Files;

/** What the phone's test measured: how long a frame takes, in milliseconds, at the High level. */
public final class DeviceTest {
  /** For the video chip, and for the processor. */
  final double gpu;
  final double cpu;

  private DeviceTest(double gpu, double cpu) {
    this.gpu = gpu;
    this.cpu = cpu;
  }

  /** Reads what the game wrote, "gpu=..." and "cpu=..."; null when there is no good result (yet). */
  static DeviceTest read(File file) {
    double gpu = 0;
    double cpu = 0;
    try {
      for (String line : Files.readAllLines(file.toPath())) {
        String[] parts = line.split("=");
        if (parts[0].equals("gpu")) {
          gpu = Double.parseDouble(parts[1]);
        }
        if (parts[0].equals("cpu")) {
          cpu = Double.parseDouble(parts[1]);
        }
      }
    } catch (IOException | RuntimeException e) {
      return null;
    }
    return gpu > 0 && cpu > 0 ? new DeviceTest(gpu, cpu) : null;
  }
}
