package nl.sasrt.install;

import nl.sasrt.common.Words;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

/** A version of the app that can be fetched, as GitHub's page of releases tells of it. */
public final class Release {
  private static final String SHA256 = "sha256:";

  public final String version;
  private final String notes;
  /** Where the package is, or null when the release has none; its size, and its checksum when that is told. */
  String url;
  String sha256;
  long size;

  Release(JSONObject page) throws JSONException {
    version = page.getString("tag_name").replaceFirst("^[vV]", "");
    notes = page.optString("body", "");
    JSONArray files = page.getJSONArray("assets");
    for (int i = 0; i < files.length(); i++) {
      JSONObject file = files.getJSONObject(i);
      if (!file.getString("name").endsWith(".apk")) {
        continue;
      }
      url = file.getString("browser_download_url");
      size = file.getLong("size");
      String digest = file.optString("digest", "");
      if (digest.startsWith(SHA256)) {
        sha256 = digest.substring(SHA256.length());
      }
    }
  }

  /** Whether this version is newer than another, such as 1.10 than 1.9. */
  boolean isNewerThan(String other) {
    return isNewer(version, other);
  }

  static boolean isNewer(String version, String other) {
    String[] parts = version.replaceFirst("^[vV]", "").split("\\.");
    String[] otherParts = other.split("\\.");
    try {
      for (int i = 0; i < Math.max(parts.length, otherParts.length); i++) {
        int difference = numberAt(parts, i) - numberAt(otherParts, i);
        if (difference != 0) {
          return difference > 0;
        }
      }
    } catch (NumberFormatException e) {
      return false;
    }
    return false;
  }

  private static int numberAt(String[] parts, int index) {
    return index < parts.length ? Integer.parseInt(parts[index]) : 0;
  }

  public String whatIsNew() {
    return whatIsNew(notes);
  }

  /**
   * What a release says is new, in the language of the start screen: its text may have a piece for each language,
   * under a heading with the language's name ("## Nederlands"). Else the English piece, else all of it.
   */
  static String whatIsNew(String notes) {
    int noLanguage = Words.CODES.length;
    StringBuilder[] pieces = new StringBuilder[noLanguage + 1];
    for (int i = 0; i < pieces.length; i++) {
      pieces[i] = new StringBuilder();
    }
    int current = noLanguage;
    for (String line : notes.replace("\r", "").split("\n")) {
      if (line.startsWith("#")) {
        int language = Words.called(line.replaceAll("[#*:]", "").trim());
        if (language >= 0) {
          current = language;
        }
        continue;
      }
      String signsBecome = line.startsWith("* ") ? "-" : "";
      String text = line.replaceAll("[*`>]", signsBecome).trim();
      if (!text.isEmpty()) {
        pieces[current].append(text).append('\n');
      }
    }
    for (int language : new int[] {Words.now(), Words.ENGLISH}) {
      if (pieces[language].length() > 0) {
        return pieces[language].toString().trim();
      }
    }
    return pieces[noLanguage].toString().trim();
  }
}
