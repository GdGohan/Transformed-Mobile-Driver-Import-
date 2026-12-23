package nl.sasrt;

import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.BitmapShader;
import android.graphics.Canvas;
import android.graphics.Matrix;
import android.graphics.Paint;
import android.graphics.Shader;
import java.io.ByteArrayOutputStream;
import java.nio.ByteBuffer;
import java.util.zip.DataFormatException;
import java.util.zip.Inflater;

/** The icon of the player's own iOS version, for the app that the phone makes of it (Own). */
final class AppIcon {
  /** What to keep of a picture out of the .ipa: something Android can read, or null. */
  private static byte[] readable(byte[] d) {
    BitmapFactory.Options o = new BitmapFactory.Options(); o.inJustDecodeBounds = true;
    boolean apple = d.length > 16 && d[12] == 'C' && d[13] == 'g' && d[14] == 'B' && d[15] == 'I';
    if (!apple) { BitmapFactory.decodeByteArray(d, 0, d.length, o); return o.outWidth >= 48 && o.outWidth <= 4096 && o.outWidth == o.outHeight ? d : null; }
    try {
      ByteArrayOutputStream out = new ByteArrayOutputStream();
      return plain(d).compress(Bitmap.CompressFormat.PNG, 100, out) ? out.toByteArray() : null;
    } catch (DataFormatException | RuntimeException e) { return null; }
  }
  /** Apple's own kind of PNG: no zlib header, blue first. The icons are opaque. */
  private static Bitmap plain(byte[] d) throws DataFormatException {
    ByteBuffer b = ByteBuffer.wrap(d); int w = 0, h = 0, c = 4; ByteArrayOutputStream data = new ByteArrayOutputStream();
    for (int p = 8; p + 12 <= d.length; ) {
      int n = b.getInt(p), kind = b.getInt(p + 4);
      if (kind == 0x49484452) { w = b.getInt(p + 8); h = b.getInt(p + 12); if (d[p + 16] != 8 || d[p + 20] != 0) throw new DataFormatException(); c = d[p + 17] == 6 ? 4 : 3; }
      if (kind == 0x49444154) data.write(d, p + 8, n);
      p += 12 + n;
    }
    if (w < 48 || w != h || w > 2048) throw new DataFormatException();
    int row = w * c; byte[] raw = new byte[(row + 1) * h]; Inflater z = new Inflater(true); z.setInput(data.toByteArray());
    int got = 0; while (got < raw.length) { int n = z.inflate(raw, got, raw.length - got); if (n == 0) throw new DataFormatException(); got += n; }
    z.end();
    int[] out = new int[w * h];
    for (int y = 0; y < h; y++) {
      int at = y * (row + 1) + 1, f = raw[at - 1];
      for (int i = 0; i < row; i++) {
        int a = i >= c ? raw[at + i - c] & 255 : 0, u = y > 0 ? raw[at + i - row - 1] & 255 : 0, q = i >= c && y > 0 ? raw[at + i - row - 1 - c] & 255 : 0, e = a + u - q;
        int da = Math.abs(e - a), du = Math.abs(e - u), dq = Math.abs(e - q);
        raw[at + i] += f == 0 ? 0 : f == 1 ? a : f == 2 ? u : f == 3 ? (a + u) / 2 : da <= du && da <= dq ? a : du <= dq ? u : q;
      }
      for (int x = 0; x < w; x++) { int i = at + x * c; out[y * w + x] = 0xff000000 | (raw[i + 2] & 255) << 16 | (raw[i + 1] & 255) << 8 | raw[i] & 255; }
    }
    return Bitmap.createBitmap(out, w, h, Bitmap.Config.ARGB_8888);
  }

  /** As Android wants an app's icon: it cuts its own shape out of the middle two thirds; around that the picture's edge goes on. */
  static byte[] whole(byte[] d) {
    d = readable(d);
    Bitmap b = d == null ? null : BitmapFactory.decodeByteArray(d, 0, d.length);
    if (b == null) return null;
    int size = 432; float in = size * 2 / 3f;
    Bitmap whole = Bitmap.createBitmap(size, size, Bitmap.Config.ARGB_8888);
    BitmapShader s = new BitmapShader(b, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP);
    Matrix m = new Matrix(); m.setScale(in / b.getWidth(), in / b.getHeight()); m.postTranslate((size - in) / 2, (size - in) / 2); s.setLocalMatrix(m);
    Paint p = new Paint(Paint.FILTER_BITMAP_FLAG); p.setShader(s);
    new Canvas(whole).drawPaint(p);
    ByteArrayOutputStream out = new ByteArrayOutputStream(); whole.compress(Bitmap.CompressFormat.PNG, 100, out);
    return out.toByteArray();
  }
}
