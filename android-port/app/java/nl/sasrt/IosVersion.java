package nl.sasrt;

import java.io.IOException;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/** The iOS version in what the player chose: only its pack "common" is used, and the app's icon. */
final class IosVersion {
  static final String PACK = "common";
  static final String LIST = PACK + Packs.LIST;
  private static final String ICON = "icon";

  private static final int LARGEST_ICON = 1 << 23;
  private static final int LARGEST_FILE = 1 << 26;
  private static final String IS_LIST = "(?i)(.*/)?data/pack/data/common\\.toc";
  /** The big picture for iTunes, and the pictures of the app itself. */
  private static final String IS_ITUNES_ICON = "(.*/)?iTunesArtwork(@2x)?";
  private static final String IS_APP_ICON = "(.*/)?[^/]+\\.app/AppIcon[^/]*\\.png";

  /** Its files, by names such as common.toc; or null when it isn't among these. */
  static Map<String, SuppliedFile> find(List<SuppliedFile> files) {
    for (SuppliedFile list : files) {
      if (list.path.matches(IS_LIST)) {
        String packPath = list.path.substring(0, list.path.length() - "toc".length());
        Map<String, SuppliedFile> found = new LinkedHashMap<>();
        for (SuppliedFile file : files) {
          if (file.path.startsWith(packPath)) {
            found.put(PACK + "." + file.path.substring(packPath.length()), file);
          }
        }
        SuppliedFile icon = findIcon(files);
        if (icon != null) {
          found.put(ICON, icon);
        }
        return found;
      }
    }
    return null;
  }

  /** The one for iTunes, else the largest of the app itself. */
  private static SuppliedFile findIcon(List<SuppliedFile> files) {
    SuppliedFile best = null;
    for (SuppliedFile file : files) {
      boolean isIcon =
          file.size < LARGEST_ICON && (file.path.matches(IS_ITUNES_ICON) || file.path.matches(IS_APP_ICON));
      if (isIcon && (best == null || iconRank(file) > iconRank(best))) {
        best = file;
      }
    }
    return best;
  }

  private static long iconRank(SuppliedFile icon) {
    return icon.size + (icon.path.contains("iTunesArtwork") ? 1L << 32 : 0);
  }

  /** The icon as Android wants it, or null. */
  static byte[] icon(Map<String, SuppliedFile> files) throws IOException {
    SuppliedFile icon = files.get(ICON);
    return icon == null ? null : AppIcon.whole(icon.readAll(LARGEST_ICON));
  }

  private static String nameInPack(String name) {
    return "ui/felores/" + name + ".sta.sip";
  }

  /** What is wrong with the files that were found, for the player to read; or null. */
  static String problem(Map<String, SuppliedFile> files) throws IOException {
    String lacking = lacking(files);
    return lacking == null ? null : Words.say("This iOS version is not complete: %s is missing or cut off.", lacking);
  }

  private static String lacking(Map<String, SuppliedFile> files) throws IOException {
    String part = Packs.lacking(files, PACK);
    if (part != null) {
      return part;
    }
    byte[] list = Packs.readList(files, PACK);
    for (String name : Art.IOS) {
      if (Art.find(list, nameInPack(name)) == null) {
        return name;
      }
    }
    return null;
  }

  /** Where one of the files to keep is in the pack. */
  private static final class Place {
    final String name;
    final int part;
    final long start;
    final long size;

    /** Found is what Art.find gives. */
    Place(String name, long[] found) {
      this.name = name;
      part = (int) found[0];
      start = found[1];
      size = found[2];
    }
  }

  /** Keeps the few files that the app uses; together some 20 MB. */
  static void keep(Map<String, SuppliedFile> files, Art art) throws IOException {
    InputStream in = null;
    int openPart = -1;
    long at = 0;
    try {
      for (Place place : placesInOrder(files)) {
        if (place.part != openPart) {
          if (in != null) {
            in.close();
          }
          in = files.get(Packs.partName(PACK, place.part)).open();
          openPart = place.part;
          at = 0;
        }
        skip(in, place.start - at);
        byte[] data = Bytes.read(in, (int) place.size);
        if (data.length != place.size) {
          throw damaged();
        }
        at = Math.max(at, place.start) + data.length;
        SafeFiles.write(art.ios(place.name), data);
      }
    } finally {
      if (in != null) {
        in.close();
      }
    }
  }

  /** In the order in which they lie: a packed file can only be read from front to back. */
  private static List<Place> placesInOrder(Map<String, SuppliedFile> files) throws IOException {
    byte[] list = Packs.readList(files, PACK);
    List<Place> places = new ArrayList<>();
    for (String name : Art.IOS) {
      long[] found = Art.find(list, nameInPack(name));
      if (found == null || found[2] > LARGEST_FILE) {
        throw new IOException(name);
      }
      places.add(new Place(name, found));
    }
    places.sort(Comparator.<Place>comparingInt(place -> place.part).thenComparingLong(place -> place.start));
    return places;
  }

  private static void skip(InputStream in, long count) throws IOException {
    byte[] block = new byte[1 << 18];
    long left = count;
    while (left > 0) {
      int got = in.read(block, 0, (int) Math.min(block.length, left));
      if (got <= 0) {
        throw damaged();
      }
      left -= got;
    }
  }

  private static IOException damaged() {
    return new IOException(Words.say("the file is damaged"));
  }
}
