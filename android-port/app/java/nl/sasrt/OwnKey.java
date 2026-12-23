package nl.sasrt;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import java.io.FileNotFoundException;

/** Hands the key of the copy that the phone made (Own), and what is ready for its first screen (Ready), to that copy, and to nothing else. */
public final class OwnKey extends ContentProvider {
  @Override public Bundle call(String method, String arg, Bundle extras) {
    ApkMaker.Key k = "key".equals(method) ? mine() : null;
    if (k == null) throw new SecurityException();
    Bundle b = new Bundle(); b.putByteArray("key", k.whole()); return b;
  }
  /** The key, when it is that copy that asks. */
  private ApkMaker.Key mine() { ApkMaker.Key k = Own.MINE.equals(getCallingPackage()) ? Own.key(getContext()) : null; return k != null && Own.signedWith(getContext(), Own.MINE, k) ? k : null; }
  @Override public ParcelFileDescriptor openFile(Uri u, String mode) throws FileNotFoundException {
    if (!"r".equals(mode) || !("/" + Ready.NAME).equals(u.getPath()) || mine() == null) throw new SecurityException();
    return ParcelFileDescriptor.open(Ready.file(getContext()), ParcelFileDescriptor.MODE_READ_ONLY);
  }
  @Override public boolean onCreate() { return true; }
  @Override public Cursor query(Uri u, String[] p, String s, String[] a, String o) { return null; }
  @Override public String getType(Uri u) { return null; }
  @Override public Uri insert(Uri u, ContentValues v) { return null; }
  @Override public int delete(Uri u, String s, String[] a) { return 0; }
  @Override public int update(Uri u, ContentValues v, String s, String[] a) { return 0; }
}
