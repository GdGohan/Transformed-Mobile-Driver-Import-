package nl.sasrt;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.security.GeneralSecurityException;
import java.security.KeyFactory;
import java.security.KeyPair;
import java.security.KeyPairGenerator;
import java.security.MessageDigest;
import java.security.PrivateKey;
import java.security.Signature;
import java.security.spec.ECGenParameterSpec;
import java.security.spec.PKCS8EncodedKeySpec;
import java.util.Arrays;
import java.util.Map;
import java.util.zip.CRC32;

/** Makes an app package out of another one: with some of its files replaced, and signed with a key of this phone (APK Signature Scheme v2). */
final class ApkMaker {
  /** A key with its certificate. */
  static final class Key {
    final byte[] secret, certificate;
    Key(byte[] s, byte[] c) { secret = s; certificate = c; }
    byte[] whole() { return ByteBuffer.allocate(4 + secret.length + certificate.length).putInt(secret.length).put(secret).put(certificate).array(); }
    static Key of(byte[] w) { ByteBuffer b = ByteBuffer.wrap(w); int n = b.getInt(); if (n <= 0 || n >= w.length - 4) throw new IllegalArgumentException("key"); return new Key(Arrays.copyOfRange(w, 4, 4 + n), Arrays.copyOfRange(w, 4 + n, w.length)); }
    static Key fresh() throws GeneralSecurityException {
      KeyPairGenerator g = KeyPairGenerator.getInstance("EC"); g.initialize(new ECGenParameterSpec("secp256r1")); KeyPair p = g.generateKeyPair();
      byte[] how = der(0x30, der(6, new byte[] {0x2a, (byte) 0x86, 0x48, (byte) 0xce, 0x3d, 4, 3, 2}));  // ecdsa-with-SHA256
      byte[] name = der(0x30, der(0x31, der(0x30, der(6, new byte[] {0x55, 4, 3}), der(0x0c, "SASRT".getBytes(StandardCharsets.UTF_8)))));
      byte[] time = der(0x30, der(0x17, "200101000000Z".getBytes(StandardCharsets.US_ASCII)), der(0x18, "20900101000000Z".getBytes(StandardCharsets.US_ASCII)));
      byte[] what = der(0x30, der(2, new byte[] {1}), how, name, time, name, p.getPublic().getEncoded());
      return new Key(p.getPrivate().getEncoded(), der(0x30, what, how, der(3, new byte[] {0}, sign(p.getPrivate(), what))));
    }
    /** The public key, as it stands in the certificate made above. */
    private byte[] open() {
      int[] at = inside(certificate, inside(certificate, new int[] {0, certificate.length}));
      for (int i = 0; i < 5; i++) at = after(certificate, at);
      int[] in = inside(certificate, at); return Arrays.copyOfRange(certificate, at[0], in[1]);
    }
  }
  private static byte[] sign(PrivateKey k, byte[] d) throws GeneralSecurityException { Signature s = Signature.getInstance("SHA256withECDSA"); s.initSign(k); s.update(d); return s.sign(); }
  private static byte[] der(int tag, byte[]... in) {
    byte[] d = join(in); int n = d.length;
    byte[] head = n < 128 ? new byte[] {(byte) tag, (byte) n} : n < 256 ? new byte[] {(byte) tag, (byte) 0x81, (byte) n} : new byte[] {(byte) tag, (byte) 0x82, (byte) (n >> 8), (byte) n};
    return join(head, d);
  }
  /** What is in the DER element at a place, from and to; and the same for the element after it. */
  private static int[] inside(byte[] d, int[] at) { int n = d[at[0] + 1] & 255, p = at[0] + 2; if (n > 128) { int k = n - 128; n = 0; while (k-- > 0) n = n << 8 | d[p++] & 255; } return new int[] {p, p + n}; }
  private static int[] after(byte[] d, int[] at) { return new int[] {inside(d, at)[1], at[1]}; }
  private static byte[] join(byte[]... a) { ByteArrayOutputStream o = new ByteArrayOutputStream(); for (byte[] b : a) o.write(b, 0, b.length); return o.toByteArray(); }

  /** The package with other files in it, by their names; one that is not there is an error. */
  static byte[] make(byte[] apk, Map<String, byte[]> other, Key key) throws IOException, GeneralSecurityException {
    ByteBuffer in = ByteBuffer.wrap(apk).order(ByteOrder.LITTLE_ENDIAN);
    int end = apk.length - 22; while (end >= 0 && in.getInt(end) != 0x06054b50) end--;
    if (end < 0) throw new IOException("zip");
    int count = in.getShort(end + 10) & 0xffff, p = in.getInt(end + 16), files = 0, replaced = 0;
    ByteArrayOutputStream out = new ByteArrayOutputStream(apk.length + (1 << 18)), list = new ByteArrayOutputStream();
    for (int i = 0; i < count; i++) {
      if (in.getInt(p) != 0x02014b50) throw new IOException("zip");
      int how = in.getShort(p + 10), crc = in.getInt(p + 16), packed = in.getInt(p + 20), size = in.getInt(p + 24), nameSize = in.getShort(p + 28) & 0xffff, from = in.getInt(p + 42), flags = in.getShort(p + 8) & ~8;
      byte[] nameBytes = Arrays.copyOfRange(apk, p + 46, p + 46 + nameSize); String name = new String(nameBytes, StandardCharsets.UTF_8);
      p += 46 + nameSize + (in.getShort(p + 30) & 0xffff) + (in.getShort(p + 32) & 0xffff);
      if (name.matches("META-INF/([^/]+\\.(SF|RSA|DSA|EC)|MANIFEST\\.MF)")) continue;
      byte[] d = apk; int at = from + 30 + (in.getShort(from + 26) & 0xffff) + (in.getShort(from + 28) & 0xffff);
      byte[] mine = other.get(name);
      if (mine != null) { replaced++; d = mine; at = 0; how = 0; packed = size = mine.length; CRC32 c = new CRC32(); c.update(mine); crc = (int) c.getValue(); }
      int start = out.size(), extra = 0;
      if (how == 0) { int step = name.endsWith(".so") ? 16384 : 4; extra = 6; extra += (step - (start + 30 + nameSize + extra) % step) % step; }  // (Android reads these where they lie)
      ByteBuffer h = ByteBuffer.allocate(30 + nameSize + extra).order(ByteOrder.LITTLE_ENDIAN);
      h.putInt(0x04034b50).putShort((short) 20).putShort((short) flags).putShort((short) how).putInt(0x00210000).putInt(crc).putInt(packed).putInt(size).putShort((short) nameSize).putShort((short) extra).put(nameBytes);
      if (extra > 0) h.putShort((short) 0xd935).putShort((short) (extra - 4)).putShort((short) (name.endsWith(".so") ? 16384 : 4));
      out.write(h.array(), 0, h.capacity()); out.write(d, at, packed);
      ByteBuffer c = ByteBuffer.allocate(46 + nameSize).order(ByteOrder.LITTLE_ENDIAN);
      c.putInt(0x02014b50).putShort((short) 20).putShort((short) 20).putShort((short) flags).putShort((short) how).putInt(0x00210000).putInt(crc).putInt(packed).putInt(size).putShort((short) nameSize).putShort((short) 0).putShort((short) 0).putShort((short) 0).putShort((short) 0).putInt(0).putInt(start).put(nameBytes);
      list.write(c.array(), 0, c.capacity()); files++;
    }
    if (replaced != other.size()) throw new IOException("files");
    byte[] body = out.toByteArray(), names = list.toByteArray(), last = ByteBuffer.allocate(22).order(ByteOrder.LITTLE_ENDIAN).putInt(0x06054b50).putShort((short) 0).putShort((short) 0).putShort((short) files).putShort((short) files).putInt(names.length).putInt(body.length).putShort((short) 0).array();
    byte[] block = block(key, digest(body, names, last));
    ByteBuffer.wrap(last).order(ByteOrder.LITTLE_ENDIAN).putInt(16, body.length + block.length);
    return join(body, block, names, last);
  }
  private static byte[] number(int n) { return ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(n).array(); }
  private static byte[] sized(byte[]... a) { byte[] d = join(a); return join(number(d.length), d); }
  /** The digest of the parts' pieces of 1 MB. */
  private static byte[] digest(byte[]... parts) throws GeneralSecurityException {
    MessageDigest m = MessageDigest.getInstance("SHA-256"); ByteArrayOutputStream all = new ByteArrayOutputStream(); int n = 0;
    for (byte[] d : parts) for (int at = 0; at < d.length; at += 1 << 20, n++) { int k = Math.min(1 << 20, d.length - at); m.update((byte) 0xa5); m.update(number(k)); m.update(d, at, k); byte[] one = m.digest(); all.write(one, 0, one.length); }
    m.update((byte) 0x5a); m.update(number(n)); return m.digest(all.toByteArray());
  }
  private static final int ECDSA_SHA256 = 0x0201;
  private static byte[] block(Key key, byte[] digest) throws GeneralSecurityException {
    PrivateKey secret = KeyFactory.getInstance("EC").generatePrivate(new PKCS8EncodedKeySpec(key.secret));
    byte[] signed = join(sized(sized(number(ECDSA_SHA256), sized(digest))), sized(sized(key.certificate)), sized());
    byte[] signer = join(sized(signed), sized(sized(number(ECDSA_SHA256), sized(sign(secret, signed)))), sized(key.open())), value = sized(sized(signer));
    long whole = 8 + 4 + value.length + 8 + 16;
    return ByteBuffer.allocate((int) whole + 8).order(ByteOrder.LITTLE_ENDIAN).putLong(whole).putLong(4 + value.length).putInt(0x7109871a).put(value).putLong(whole).put("APK Sig Block 42".getBytes(StandardCharsets.US_ASCII)).array();
  }
}
