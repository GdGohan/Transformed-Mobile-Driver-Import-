// Reads what the player's files may be packed in besides a zip: .rar, .7z, .tar with or without .gz or .xz, and the rarer kinds of .zip (app/java/nl/sasrt/Archive.java).
// The work is done by the reading parts of libarchive and liblzma (host/archive); it goes through a file from front to back.
#include <jni.h>
#include <archive.h>
#include <archive_entry.h>
#include <string>
#include <unistd.h>

namespace
{
	struct Reader { archive* a; int fd; archive_entry* now = nullptr; };
	Reader* Of(jlong h) { return reinterpret_cast<Reader*>(h); }
	void Free(Reader* r) { archive_read_free(r->a); close(r->fd); delete r; }
}
#define ARCHIVE(type, name) extern "C" JNIEXPORT type JNICALL Java_nl_sasrt_Archive_##name
// The file is the reader's from here on; 0 when it cannot be read.
ARCHIVE(jlong, open)(JNIEnv*, jclass, jint fd)
{
	Reader* r = new Reader{ archive_read_new(), fd }; archive* a = r->a; lseek64(fd, 0, SEEK_SET);
	for (auto f : { archive_read_support_filter_gzip, archive_read_support_filter_xz, archive_read_support_filter_lzma, archive_read_support_format_7zip, archive_read_support_format_rar, archive_read_support_format_rar5, archive_read_support_format_tar, archive_read_support_format_zip }) f(a);
	if (archive_read_open_fd(a, fd, 1 << 20) == ARCHIVE_OK) return reinterpret_cast<jlong>(r); Free(r); return 0;
}
// 1 for the next file, 0 after the last, -1 when it is damaged, -2 when it has a password.
ARCHIVE(jint, next)(JNIEnv*, jclass, jlong h)
{
	Reader* r = Of(h); const int k = archive_read_next_header(r->a, &r->now); if (k == ARCHIVE_EOF) return 0; if (k < ARCHIVE_WARN) return archive_read_has_encrypted_entries(r->a) > 0 ? -2 : -1; return archive_entry_is_encrypted(r->now) ? -2 : 1;
}
ARCHIVE(jbyteArray, name)(JNIEnv* e, jclass, jlong h) { const char* n = archive_entry_pathname_utf8(Of(h)->now); if (!n) n = archive_entry_pathname(Of(h)->now); const std::string s = n ? n : ""; jbyteArray b = e->NewByteArray(jsize(s.size())); e->SetByteArrayRegion(b, 0, jsize(s.size()), (const jbyte*)s.data()); return b; }
// Its size, or -1 for a folder and the like.
ARCHIVE(jlong, size)(JNIEnv*, jclass, jlong h) { return archive_entry_filetype(Of(h)->now) == AE_IFREG ? archive_entry_size(Of(h)->now) : -1; }
// How much came, 0 at its end, -1 when it is damaged.
ARCHIVE(jint, read)(JNIEnv* e, jclass, jlong h, jbyteArray to, jint at, jint n)
{
	static thread_local char b[1 << 16]; const la_ssize_t k = archive_read_data(Of(h)->a, b, size_t(n) < sizeof(b) ? size_t(n) : sizeof(b)); if (k > 0) e->SetByteArrayRegion(to, at, jsize(k), (const jbyte*)b); return k < 0 ? -1 : jint(k);
}
ARCHIVE(void, close)(JNIEnv*, jclass, jlong h) { if (h) Free(Of(h)); }
