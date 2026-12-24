package nl.sasrt;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import java.io.FileNotFoundException;

/**
 * Hands the key of the copy that the phone made (Own), and what is ready for its first screen (Ready), to that copy,
 * and to nothing else.
 */
public final class OwnKey extends ContentProvider {
  @Override
  public Bundle call(String method, String argument, Bundle extras) {
    ApkMaker.Key key = Own.KEY.equals(method) ? keyForTheCaller() : null;
    if (key == null) {
      throw new SecurityException();
    }
    Bundle answer = new Bundle();
    answer.putByteArray(Own.KEY, key.whole());
    return answer;
  }

  /** The key when it is that copy that asks, else null. */
  private ApkMaker.Key keyForTheCaller() {
    if (!Own.MINE.equals(getCallingPackage())) {
      return null;
    }
    ApkMaker.Key key = Own.key(getContext());
    return key != null && Own.isSignedWith(getContext(), Own.MINE, key) ? key : null;
  }

  @Override
  public ParcelFileDescriptor openFile(Uri file, String mode) throws FileNotFoundException {
    if (!"r".equals(mode) || !("/" + Ready.NAME).equals(file.getPath()) || keyForTheCaller() == null) {
      throw new SecurityException();
    }
    return ParcelFileDescriptor.open(Ready.file(getContext()), ParcelFileDescriptor.MODE_READ_ONLY);
  }

  @Override
  public boolean onCreate() {
    return true;
  }

  // A provider must have the rest as well; there is nothing to look up or to change here.

  @Override
  public Cursor query(Uri uri, String[] columns, String selection, String[] arguments, String order) {
    return null;
  }

  @Override
  public String getType(Uri uri) {
    return null;
  }

  @Override
  public Uri insert(Uri uri, ContentValues values) {
    return null;
  }

  @Override
  public int delete(Uri uri, String selection, String[] arguments) {
    return 0;
  }

  @Override
  public int update(Uri uri, ContentValues values, String selection, String[] arguments) {
    return 0;
  }
}
