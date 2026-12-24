package nl.sasrt;

import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.HashMap;
import java.util.Map;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;

/**
 * Makes a new version of the shared app into the player's own one on the device, as the app does when it updates itself
 * (Own.make), with the icon and the key that are there.
 *
 * <p>usage: Remake (shared.apk) (installed own.apk) (own.key) (out.apk)
 */
final class Remake {
  private static String nameEndingIn(ZipFile zip, String end) {
    return zip.stream().map(ZipEntry::getName).filter(name -> name.endsWith(end)).findFirst().orElseThrow();
  }

  private static byte[] read(ZipFile zip, String end) throws IOException {
    return zip.getInputStream(zip.getEntry(nameEndingIn(zip, end))).readAllBytes();
  }

  public static void main(String[] arguments) throws Exception {
    Path shared = Path.of(arguments[0]);
    Path installed = Path.of(arguments[1]);
    Path key = Path.of(arguments[2]);
    Path out = Path.of(arguments[3]);

    Map<String, byte[]> replaced = new HashMap<>();
    try (ZipFile from = new ZipFile(shared.toFile());
        ZipFile old = new ZipFile(installed.toFile())) {
      replaced.put("AndroidManifest.xml", read(from, "assets/own_manifest.bin"));
      replaced.put(nameEndingIn(from, "/own_icon.png"), read(old, "/own_icon.png"));
    }
    ApkMaker.Key signingKey = ApkMaker.Key.of(Files.readAllBytes(key));
    Files.write(out, ApkMaker.make(Files.readAllBytes(shared), replaced, signingKey));
  }
}
