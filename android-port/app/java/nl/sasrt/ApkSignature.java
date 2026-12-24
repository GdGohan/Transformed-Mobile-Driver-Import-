package nl.sasrt;

import java.io.ByteArrayOutputStream;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.security.GeneralSecurityException;
import java.security.KeyFactory;
import java.security.MessageDigest;
import java.security.PrivateKey;
import java.security.spec.PKCS8EncodedKeySpec;

/** The signature of an app package, by Android's "APK Signature Scheme v2". */
final class ApkSignature {
  private static final int ECDSA_WITH_SHA256 = 0x0201;
  private static final int SCHEME_V2 = 0x7109871a;
  private static final String MAGIC = "APK Sig Block 42";
  private static final int PIECE_SIZE = 1 << 20;
  private static final byte PIECE = (byte) 0xa5;
  private static final byte ALL_PIECES = 0x5a;

  /**
   * The block with the signature of these three parts of a package. The end has to say that the list is where the block
   * comes: that is how Android looks at it.
   */
  static byte[] blockFor(ApkMaker.Key key, byte[] files, byte[] list, byte[] end) throws GeneralSecurityException {
    PrivateKey secret = KeyFactory.getInstance("EC").generatePrivate(new PKCS8EncodedKeySpec(key.secret));
    byte[] digests = sized(sized(number(ECDSA_WITH_SHA256), sized(digest(files, list, end))));
    byte[] certificates = sized(sized(key.certificate));
    byte[] attributes = sized();
    byte[] signedData = Certificate.join(digests, certificates, attributes);
    byte[] signatures = sized(sized(number(ECDSA_WITH_SHA256), sized(Certificate.sign(secret, signedData))));
    byte[] signer = Certificate.join(sized(signedData), signatures, sized(Certificate.publicKeyIn(key.certificate)));
    return block(sized(sized(signer)));
  }

  /** The block's size stands at its beginning (not counted in it) and at its end. */
  private static byte[] block(byte[] signers) {
    int size = 8 + 4 + signers.length + 8 + MAGIC.length();
    return ByteBuffer.allocate(size + 8)
        .order(ByteOrder.LITTLE_ENDIAN)
        .putLong(size)
        .putLong(4 + signers.length)
        .putInt(SCHEME_V2)
        .put(signers)
        .putLong(size)
        .put(MAGIC.getBytes(StandardCharsets.US_ASCII))
        .array();
  }

  /** The sum of the sums of the parts' pieces of 1 MB. */
  private static byte[] digest(byte[]... parts) throws GeneralSecurityException {
    MessageDigest sha256 = MessageDigest.getInstance("SHA-256");
    ByteArrayOutputStream sums = new ByteArrayOutputStream();
    int count = 0;
    for (byte[] part : parts) {
      for (int at = 0; at < part.length; at += PIECE_SIZE) {
        int size = Math.min(PIECE_SIZE, part.length - at);
        sha256.update(PIECE);
        sha256.update(number(size));
        sha256.update(part, at, size);
        byte[] sum = sha256.digest();
        sums.write(sum, 0, sum.length);
        count++;
      }
    }
    sha256.update(ALL_PIECES);
    sha256.update(number(count));
    return sha256.digest(sums.toByteArray());
  }

  private static byte[] number(int value) {
    return ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(value).array();
  }

  /** These parts with their length before them. */
  private static byte[] sized(byte[]... parts) {
    byte[] content = Certificate.join(parts);
    return Certificate.join(number(content.length), content);
  }
}
