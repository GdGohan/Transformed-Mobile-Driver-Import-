package nl.sasrt.files;

import java.io.IOException;
import java.util.Locale;
import java.util.Map;

/**
 * The packs that both versions of the game keep their files in: a list (.toc) and one or more parts (.M00, .M01, ...).
 */
final class Packs {
  static final String LIST = ".toc";
  private static final int LARGEST_LIST = 1 << 24;

  static String partName(String pack, int number) {
    return String.format(Locale.ROOT, "%s.M%02d", pack, number);
  }

  static byte[] readList(Map<String, SuppliedFile> files, String pack) throws IOException {
    return files.get(pack + LIST).readAll(LARGEST_LIST);
  }

  /** The first part of a pack that is not there or is too short, by what its list says; or null. */
  static String lacking(Map<String, SuppliedFile> files, String pack) throws IOException {
    long[] sizes = Art.sizes(readList(files, pack));
    if (sizes == null) {
      return pack + LIST;
    }
    for (int i = 0; i < sizes.length; i++) {
      SuppliedFile part = files.get(partName(pack, i));
      if (sizes[i] > 0 && (part == null || part.size < sizes[i])) {
        return partName(pack, i);
      }
    }
    return null;
  }
}
