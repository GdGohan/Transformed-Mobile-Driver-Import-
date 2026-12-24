package nl.sasrt;

import java.io.ByteArrayOutputStream;
import java.nio.charset.StandardCharsets;
import java.security.GeneralSecurityException;
import java.security.KeyPair;
import java.security.PrivateKey;
import java.security.Signature;
import java.util.Arrays;

/**
 * The certificate that Android wants with the key of an app: a small X.509 one that the key signs itself, and that is
 * valid from 2020 to 2090. It is made of DER elements: a tag, the length, and what is in it, often other elements.
 */
final class Certificate {
  private static final int INTEGER = 0x02;
  private static final int BIT_STRING = 0x03;
  private static final int OBJECT_ID = 0x06;
  private static final int TEXT = 0x0c;
  private static final int SHORT_TIME = 0x17;
  private static final int LONG_TIME = 0x18;
  private static final int SEQUENCE = 0x30;
  private static final int SET = 0x31;

  private static final byte[] ECDSA_WITH_SHA256 = {0x2a, (byte) 0x86, 0x48, (byte) 0xce, 0x3d, 4, 3, 2};
  private static final byte[] COMMON_NAME = {0x55, 4, 3};
  /** What stands before the public key: serial number, algorithm, who made it, how long it is valid, whose it is. */
  private static final int ELEMENTS_BEFORE_THE_KEY = 5;

  /** A stretch of a certificate. */
  private static final class Range {
    final int from;
    final int to;

    Range(int from, int to) {
      this.from = from;
      this.to = to;
    }
  }

  static byte[] of(KeyPair pair) throws GeneralSecurityException {
    byte[] algorithm = element(SEQUENCE, element(OBJECT_ID, ECDSA_WITH_SHA256));
    byte[] commonName =
        element(SEQUENCE, element(OBJECT_ID, COMMON_NAME), element(TEXT, "SASRT".getBytes(StandardCharsets.UTF_8)));
    byte[] name = element(SEQUENCE, element(SET, commonName));
    byte[] valid = element(SEQUENCE, element(SHORT_TIME, "200101000000Z".getBytes(StandardCharsets.US_ASCII)),
        element(LONG_TIME, "20900101000000Z".getBytes(StandardCharsets.US_ASCII)));
    byte[] serialNumber = element(INTEGER, new byte[] {1});
    byte[] content = element(SEQUENCE, serialNumber, algorithm, name, valid, name, pair.getPublic().getEncoded());
    byte[] signature = element(BIT_STRING, new byte[] {0}, sign(pair.getPrivate(), content));
    return element(SEQUENCE, content, algorithm, signature);
  }

  static byte[] sign(PrivateKey key, byte[] data) throws GeneralSecurityException {
    Signature signature = Signature.getInstance("SHA256withECDSA");
    signature.initSign(key);
    signature.update(data);
    return signature.sign();
  }

  /** The public key in a certificate that was made here. */
  static byte[] publicKeyIn(byte[] certificate) {
    Range content = inside(certificate, inside(certificate, new Range(0, certificate.length)));
    for (int i = 0; i < ELEMENTS_BEFORE_THE_KEY; i++) {
      content = after(certificate, content);
    }
    return Arrays.copyOfRange(certificate, content.from, inside(certificate, content).to);
  }

  private static byte[] element(int tag, byte[]... parts) {
    byte[] content = join(parts);
    int size = content.length;
    byte[] head;
    if (size < 128) {
      head = new byte[] {(byte) tag, (byte) size};
    } else if (size < 256) {
      head = new byte[] {(byte) tag, (byte) 0x81, (byte) size};
    } else {
      head = new byte[] {(byte) tag, (byte) 0x82, (byte) (size >> 8), (byte) size};
    }
    return join(head, content);
  }

  /** What is in the element that a stretch begins with. */
  private static Range inside(byte[] data, Range at) {
    int size = data[at.from + 1] & 0xff;
    int start = at.from + 2;
    if (size > 128) { // so many bytes with the length follow
      int lengthBytes = size - 128;
      size = 0;
      for (int i = 0; i < lengthBytes; i++) {
        size = size << 8 | data[start++] & 0xff;
      }
    }
    return new Range(start, start + size);
  }

  /** The stretch without the element that it begins with. */
  private static Range after(byte[] data, Range at) {
    return new Range(inside(data, at).to, at.to);
  }

  static byte[] join(byte[]... parts) {
    ByteArrayOutputStream whole = new ByteArrayOutputStream();
    for (byte[] part : parts) {
      whole.write(part, 0, part.length);
    }
    return whole.toByteArray();
  }
}
