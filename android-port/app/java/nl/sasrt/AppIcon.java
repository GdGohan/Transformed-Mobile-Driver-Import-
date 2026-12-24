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
  /** How large Android wants it: 108 dp on the sharpest screens. */
  private static final int SIZE = 432;
  private static final int SMALLEST = 48;
  private static final int LARGEST = 4096;
  private static final int LARGEST_APPLE = 2048;

  private static final int PNG_HEAD_SIZE = 8;
  private static final int CHUNK_HEAD = 0x49484452; // IHDR
  private static final int CHUNK_DATA = 0x49444154; // IDAT
  private static final int COLOUR_WITH_ALPHA = 6;

  /**
   * As Android wants an app's icon: it cuts its own shape out of the middle two thirds; around that the picture's edge
   * goes on. Null when this is no picture that can be read.
   */
  static byte[] whole(byte[] file) {
    byte[] readable = readable(file);
    Bitmap icon = readable == null ? null : BitmapFactory.decodeByteArray(readable, 0, readable.length);
    if (icon == null) {
      return null;
    }
    float middle = SIZE * 2 / 3f;
    Matrix place = new Matrix();
    place.setScale(middle / icon.getWidth(), middle / icon.getHeight());
    place.postTranslate((SIZE - middle) / 2, (SIZE - middle) / 2);
    BitmapShader shader = new BitmapShader(icon, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP);
    shader.setLocalMatrix(place);
    Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG);
    paint.setShader(shader);
    Bitmap whole = Bitmap.createBitmap(SIZE, SIZE, Bitmap.Config.ARGB_8888);
    new Canvas(whole).drawPaint(paint);
    ByteArrayOutputStream out = new ByteArrayOutputStream();
    whole.compress(Bitmap.CompressFormat.PNG, 100, out);
    return out.toByteArray();
  }

  /** What to keep of a picture out of the .ipa: something Android can read, or null. */
  private static byte[] readable(byte[] file) {
    if (!isApples(file)) {
      BitmapFactory.Options found = new BitmapFactory.Options();
      found.inJustDecodeBounds = true;
      BitmapFactory.decodeByteArray(file, 0, file.length, found);
      boolean isIcon = found.outWidth >= SMALLEST && found.outWidth <= LARGEST && found.outWidth == found.outHeight;
      return isIcon ? file : null;
    }
    try {
      ByteArrayOutputStream out = new ByteArrayOutputStream();
      return decodeApples(file).compress(Bitmap.CompressFormat.PNG, 100, out) ? out.toByteArray() : null;
    } catch (DataFormatException | RuntimeException e) {
      return null;
    }
  }

  /** Whether it is Apple's own kind of PNG: that begins with a piece called CgBI. */
  private static boolean isApples(byte[] file) {
    return file.length > 16 && file[12] == 'C' && file[13] == 'g' && file[14] == 'B' && file[15] == 'I';
  }

  /** Reads Apple's own kind of PNG: no zlib header, blue first. The icons are opaque. */
  private static Bitmap decodeApples(byte[] file) throws DataFormatException {
    ByteBuffer in = ByteBuffer.wrap(file);
    int width = 0;
    int height = 0;
    int channels = 4;
    ByteArrayOutputStream packed = new ByteArrayOutputStream();
    int place = PNG_HEAD_SIZE;
    while (place + 12 <= file.length) {
      int size = in.getInt(place);
      int kind = in.getInt(place + 4);
      int content = place + 8;
      if (kind == CHUNK_HEAD) {
        width = in.getInt(content);
        height = in.getInt(content + 4);
        int bits = file[content + 8];
        boolean isInterlaced = file[content + 12] != 0;
        if (bits != 8 || isInterlaced) {
          throw new DataFormatException();
        }
        channels = file[content + 9] == COLOUR_WITH_ALPHA ? 4 : 3;
      }
      if (kind == CHUNK_DATA) {
        packed.write(file, content, size);
      }
      place += 12 + size;
    }
    if (width < SMALLEST || width != height || width > LARGEST_APPLE) {
      throw new DataFormatException();
    }
    int rowSize = width * channels;
    byte[] rows = inflate(packed.toByteArray(), (rowSize + 1) * height); // each row has its filter before it
    for (int row = 0; row < height; row++) {
      undoFilter(rows, row, rowSize, channels);
    }
    return Bitmap.createBitmap(colours(rows, width, height, channels), width, height, Bitmap.Config.ARGB_8888);
  }

  private static byte[] inflate(byte[] packed, int size) throws DataFormatException {
    byte[] unpacked = new byte[size];
    Inflater inflater = new Inflater(true);
    inflater.setInput(packed);
    int done = 0;
    while (done < size) {
      int count = inflater.inflate(unpacked, done, size - done);
      if (count == 0) {
        throw new DataFormatException();
      }
      done += count;
    }
    inflater.end();
    return unpacked;
  }

  /** Every byte of a PNG is stored as the difference with what the row's filter expects from the bytes around it. */
  private static void undoFilter(byte[] rows, int row, int rowSize, int channels) {
    int start = row * (rowSize + 1) + 1;
    int filter = rows[start - 1];
    for (int i = 0; i < rowSize; i++) {
      int place = start + i;
      int above = place - rowSize - 1;
      int left = i >= channels ? rows[place - channels] & 0xff : 0;
      int up = row > 0 ? rows[above] & 0xff : 0;
      int upLeft = i >= channels && row > 0 ? rows[above - channels] & 0xff : 0;
      rows[place] += (byte) expected(filter, left, up, upLeft);
    }
  }

  private static int expected(int filter, int left, int up, int upLeft) {
    switch (filter) {
      case 0:
        return 0;
      case 1:
        return left;
      case 2:
        return up;
      case 3:
        return (left + up) / 2;
      default:
        return nearest(left + up - upLeft, left, up, upLeft);
    }
  }

  /** Whichever of the three is nearest to the estimate, the first one when it is a tie ("Paeth"). */
  private static int nearest(int estimate, int left, int up, int upLeft) {
    int toLeft = Math.abs(estimate - left);
    int toUp = Math.abs(estimate - up);
    int toUpLeft = Math.abs(estimate - upLeft);
    if (toLeft <= toUp && toLeft <= toUpLeft) {
      return left;
    }
    return toUp <= toUpLeft ? up : upLeft;
  }

  private static int[] colours(byte[] rows, int width, int height, int channels) {
    int[] colours = new int[width * height];
    for (int y = 0; y < height; y++) {
      int start = y * (width * channels + 1) + 1;
      for (int x = 0; x < width; x++) {
        int place = start + x * channels;
        int blue = rows[place] & 0xff;
        int green = rows[place + 1] & 0xff;
        int red = rows[place + 2] & 0xff;
        colours[y * width + x] = 0xff000000 | red << 16 | green << 8 | blue;
      }
    }
    return colours;
  }
}
