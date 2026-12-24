// zlib, which the game calls like the C library: Android's own does the work.
#include "crt.h"
#include <zlib.h>

namespace
{
	// The game's z_stream, whose pointers and longs have 32 bits.
	struct GuestStream
	{
		u32 nextIn, availableIn, totalIn;
		u32 nextOut, availableOut, totalOut;
		u32 message;
		u32 state; // zlib's own business: here the address of the host's z_stream
		u32 allocate, release, opaque;
		i32 dataType;
		u32 checksum, reserved;
	};

	static_assert(sizeof(GuestStream) == 56, "as the game has it");

	z_stream* HostStream(const GuestStream& guest)
	{
		return H<z_stream>(guest.state);
	}

	void CopyToHost(const GuestStream& guest)
	{
		z_stream& host = *HostStream(guest);
		host.next_in = H<u8>(guest.nextIn);
		host.avail_in = guest.availableIn;
		host.total_in = guest.totalIn;
		host.next_out = H<u8>(guest.nextOut);
		host.avail_out = guest.availableOut;
		host.total_out = guest.totalOut;
	}

	void CopyToGuest(GuestStream& guest)
	{
		const z_stream& host = *HostStream(guest);
		guest.nextIn = G(host.next_in);
		guest.availableIn = host.avail_in;
		guest.totalIn = u32(host.total_in);
		guest.nextOut = G(host.next_out);
		guest.availableOut = host.avail_out;
		guest.totalOut = u32(host.total_out);
		guest.checksum = u32(host.adler);
		guest.message = host.msg ? G(low::String(host.msg)) : 0;
	}

	int C_inflateInit(GuestStream* guest, const char*, i32)
	{
		z_stream* const host = static_cast<z_stream*>(low::Alloc(sizeof(z_stream)));
		memset(host, 0, sizeof *host);
		guest->state = G(host);
		guest->totalIn = guest->totalOut = 0;
		CopyToHost(*guest);
		const int result = inflateInit(host);
		CopyToGuest(*guest);
		return result;
	}

	int C_inflate(GuestStream* guest, i32 flush)
	{
		if (!guest->state)
		{
			return Z_STREAM_ERROR;
		}
		CopyToHost(*guest);
		const int result = inflate(HostStream(*guest), flush);
		CopyToGuest(*guest);
		return result;
	}

	int C_inflateEnd(GuestStream* guest)
	{
		if (!guest->state)
		{
			return Z_STREAM_ERROR;
		}
		z_stream* const host = HostStream(*guest);
		const int result = inflateEnd(host);
		low::Free(host);
		guest->state = 0;
		return result;
	}

	int C_uncompress(u8* to, u32* toSize, const u8* from, u32 fromSize)
	{
		uLongf size = *toSize;
		const int result = uncompress(to, &size, from, fromSize);
		*toSize = u32(size);
		return result;
	}

	int C_compress2(u8* to, u32* toSize, const u8* from, u32 fromSize, i32 level)
	{
		uLongf size = *toSize;
		const int result = compress2(to, &size, from, fromSize, level);
		*toSize = u32(size);
		return result;
	}

	int C_compress(u8* to, u32* toSize, const u8* from, u32 fromSize)
	{
		return C_compress2(to, toSize, from, fromSize, Z_DEFAULT_COMPRESSION);
	}

	u32 C_compressBound(u32 size)
	{
		return u32(compressBound(size));
	}

	u32 C_crc32(u32 sum, const u8* data, u32 size)
	{
		return u32(crc32(sum, data, size));
	}

	const Export crtZlib[] = {
		{"_inflateInit_", (void*)&C_inflateInit}, // (inflateInit is a macro for this one)
		CRT_EXPORT(inflate),
		CRT_EXPORT(inflateEnd),
		CRT_EXPORT(uncompress),
		CRT_EXPORT(compress),
		CRT_EXPORT(compress2),
		CRT_EXPORT(compressBound),
		CRT_EXPORT(crc32),
	};
	EXPORTS(crtZlib);
} // namespace
