#include "pictures.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <zlib.h>
extern "C"
{
#include "windowsmediaphoto.h" // jxrlib
}
#undef min
#undef max

namespace art
{
	namespace
	{
		Sheet EmptySheet(int width, int height)
		{
			Sheet sheet;
			sheet.width = width;
			sheet.height = height;
			sheet.pixels.resize(size_t(width) * height * 4);
			return sheet;
		}

		// What the head of a JPEG XR file says, in tags like those of TIFF.
		struct JpegXrHead
		{
			bool isBgra = true;
			uint32_t width = 0, height = 0, offset = 0, size = 0;
		};

		JpegXrHead ReadJpegXrHead(const Bytes& data)
		{
			static const uint8_t kBgra[16] = {
				0x24, 0xc3, 0xdd, 0x6f, 0x03, 0x4e, 0xfe, 0x4b, 0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x0f};
			JpegXrHead head;
			const size_t directory = ReadU32(data, 4);
			const int tags = Read<uint16_t>(data, directory);
			for (int i = 0; i < tags; ++i)
			{
				const size_t entry = directory + 2 + 12ull * i;
				const uint32_t value = ReadU32(data, entry + 8);
				switch (Read<uint16_t>(data, entry))
				{
				case 0xbc01:
					head.isBgra = !memcmp(At(data, value, 16), kBgra, 16);
					break;
				case 0xbc80:
					head.width = value;
					break;
				case 0xbc81:
					head.height = value;
					break;
				case 0xbcc0:
					head.offset = value;
					break;
				case 0xbcc1:
					head.size = value;
					break;
				}
			}
			return head;
		}

		// The first colour of a block has 4 bits of blue, the second 5; see-through ones have fewer of everything.
		std::array<int, 4> PvrtcColour(uint32_t packed, bool isSecond)
		{
			const auto from4Bits = [](int value)
			{
				return value << 1 | value >> 3;
			};
			const auto from3Bits = [](int value)
			{
				return value << 2 | value >> 1;
			};
			if (packed >> 15 & 1)
			{
				return {int(packed >> 10 & 31), int(packed >> 5 & 31),
					isSecond ? int(packed & 31) : from4Bits(packed >> 1 & 15), 15};
			}
			return {from4Bits(packed >> 8 & 15), from4Bits(packed >> 4 & 15),
				isSecond ? from4Bits(packed & 15) : from3Bits(packed >> 1 & 7), int(packed >> 12 & 7) << 1};
		}

		// The blocks lie in the order of a Z: the bits of row and column take turns.
		size_t PvrtcBlock(int column, int row)
		{
			size_t place = 0;
			for (int i = 0; i < 12; ++i)
			{
				place |= size_t(row >> i & 1) << (2 * i) | size_t(column >> i & 1) << (2 * i + 1);
			}
			return place;
		}

		void DxtOpacities(const uint8_t* block, char kind, int opacity[16])
		{
			std::fill(opacity, opacity + 16, 255);
			if (kind == '3')
			{
				for (int i = 0; i < 16; ++i)
				{
					opacity[i] = (block[i / 2] >> (4 * (i & 1)) & 15) * 17;
				}
			}
			else if (kind == '5')
			{
				const int first = block[0], second = block[1];
				int table[8] = {first, second};
				for (int i = 0; i < 6; ++i)
				{
					if (first > second)
					{
						table[i + 2] = ((6 - i) * first + (i + 1) * second) / 7;
					}
					else
					{
						table[i + 2] = i < 4 ? ((4 - i) * first + (i + 1) * second) / 5 : i == 4 ? 0 : 255;
					}
				}
				uint64_t choices = 0;
				for (int i = 0; i < 6; ++i)
				{
					choices |= uint64_t(block[2 + i]) << (8 * i);
				}
				for (int i = 0; i < 16; ++i)
				{
					opacity[i] = table[choices >> (3 * i) & 7];
				}
			}
		}

		void DxtColours(const uint8_t* block, int colours[4][3])
		{
			for (int i = 0; i < 2; ++i)
			{
				const int packed = block[2 * i] | block[2 * i + 1] << 8;
				colours[i][0] = (packed >> 11) * 255 / 31;
				colours[i][1] = (packed >> 5 & 63) * 255 / 63;
				colours[i][2] = (packed & 31) * 255 / 31;
			}
			for (int i = 0; i < 3; ++i)
			{
				colours[2][i] = (2 * colours[0][i] + colours[1][i]) / 3;
				colours[3][i] = (colours[0][i] + 2 * colours[1][i]) / 3;
			}
		}

		// Twice as high, by the four nearest rows (Catmull-Rom), and with rows and columns changed places.
		Picture TwiceAsHighAndTurned(const Picture& from)
		{
			const int height = from.height;
			Picture result(2 * height, from.width);
			for (int y = 0; y < 2 * height; ++y)
			{
				const double place = (y + .5) / 2 - .5;
				const int row = int(floor(place));
				const double t = place - row;
				const double weights[4] = {-.5 * t + t * t - .5 * (t * t * t), 1 - 2.5 * t * t + 1.5 * (t * t * t),
					.5 * t + 2 * t * t - 1.5 * (t * t * t), -.5 * t * t + .5 * (t * t * t)};
				const auto near = [&](int step)
				{
					return std::max(0, std::min(height - 1, row + step));
				};
				for (int x = 0; x < from.width; ++x)
				{
					for (int c = 0; c < 4; ++c)
					{
						result.At(y, x)[c] = from.At(x, near(-1))[c] * weights[0] +
											 from.At(x, near(0))[c] * weights[1] + from.At(x, near(1))[c] * weights[2] +
											 from.At(x, near(2))[c] * weights[3];
					}
				}
			}
			return result;
		}

		void AddBigEndian(Bytes& to, uint32_t value)
		{
			for (int shift = 24; shift >= 0; shift -= 8)
			{
				to.push_back(uint8_t(value >> shift));
			}
		}

		void AddPngChunk(Bytes& to, const char* kind, const Bytes& data)
		{
			AddBigEndian(to, uint32_t(data.size()));
			const size_t start = to.size();
			to.insert(to.end(), kind, kind + 4);
			Append(to, data);
			AddBigEndian(to, uint32_t(crc32(0, &to[start], uInt(to.size() - start))));
		}
	} // namespace

	Sheet UnpackJpegXr(const Bytes& data, int width, int height)
	{
		const JpegXrHead head = ReadJpegXrHead(data);
		if (!head.isBgra || int(head.width) != width || int(head.height) != height || !head.offset)
		{
			Fail("a picture of the iOS version is of another kind");
		}
		const uint32_t there = uint32_t(data.size()) - std::min<uint32_t>(head.offset, uint32_t(data.size()));
		const uint32_t size = std::min(head.size, there);
		At(data, head.offset, size);

		WMPStream* stream = nullptr;
		if (CreateWS_Memory(&stream, const_cast<uint8_t*>(data.data() + head.offset), size) != WMP_errSuccess)
		{
			Fail("no memory");
		}
		Sheet sheet = EmptySheet(width, height);
		sheet.pixels.resize(sheet.pixels.size() + 256); // the decoder writes a little further
		CWMImageInfo info = {};
		CWMIStrCodecParam parameters = {};
		parameters.pWStream = stream;
		CTXSTRCODEC decoder = nullptr;
		bool good = ImageStrDecGetInfo(&info, &parameters) == ICERR_OK && int(info.cWidth) == width &&
					int(info.cHeight) == height;
		if (good)
		{
			info.oOrientation = O_NONE;
			info.cfColorFormat = CF_RGB;
			info.bdBitDepth = BD_8;
			info.cBitsPerUnit = 32;
			info.bRGB = 1;
			info.cROILeftX = info.cROITopY = 0;
			info.cROIWidth = info.cThumbnailWidth = width;
			info.cROIHeight = info.cThumbnailHeight = height;
			info.bSkipFlexbits = 0;
			info.cLeadingPadding = 0;
			info.fPaddedUserBuffer = 0;
			parameters.uAlphaMode = 2;
			parameters.sbSubband = SB_ALL;
			parameters.fMeasurePerf = 0;
			CWMImageBufferInfo buffer = {};
			buffer.pv = sheet.pixels.data();
			buffer.cLine = height;
			buffer.cbStride = size_t(width) * 4;
			good = ImageStrDecInit(&info, &parameters, &decoder) == ICERR_OK;
#ifdef REENTRANT_MODE
			for (unsigned row = 0; good && row <= unsigned(height + 15) / 16; ++row)
			{
				size_t lines = 0;
				buffer.uiFirstMBRow = buffer.uiLastMBRow = row;
				good = ImageStrDecDecode(decoder, &buffer, &lines) == ICERR_OK;
			}
#else
			good = good && ImageStrDecDecode(decoder, &buffer) == ICERR_OK;
#endif
			if (decoder)
			{
				ImageStrDecTerm(decoder);
			}
		}
		CloseWS_Memory(&stream);
		if (!good)
		{
			Fail("a picture of the iOS version cannot be read");
		}
		sheet.pixels.resize(size_t(width) * height * 4);
		return sheet;
	}

	Sheet UnpackPvrtc4(const Bytes& data, int width, int height)
	{
		struct Block
		{
			uint32_t choices;
			bool hasHoles; // of the four choices, one is see-through
			std::array<int, 4> first, second;
		};

		const int columns = width / 4, rows = height / 4;
		At(data, 0, size_t(columns) * rows * 8);
		std::vector<Block> blocks(columns * rows);
		for (int row = 0; row < rows; ++row)
		{
			for (int column = 0; column < columns; ++column)
			{
				const size_t at = PvrtcBlock(column, row) * 8;
				const uint32_t colours = ReadU32(data, at + 4);
				blocks[row * columns + column] = {ReadU32(data, at), bool(colours & 1),
					PvrtcColour(colours & 0xffff, false), PvrtcColour(colours >> 16, true)};
			}
		}

		static const int kShares[4] = {0, 3, 5, 8},
						 kSharesWithHoles[4] = {0, 4, 4, 8}; // of the second colour, in eighths
		Sheet sheet = EmptySheet(width, height);
		for (int y = 0; y < height; ++y)
		{
			for (int x = 0; x < width; ++x)
			{
				// both colours run smoothly from the middle of a block to that of the next; the picture's edges meet
				const int right = (x - 2) & 3, down = (y - 2) & 3;
				const int column = (((x - 2) >> 2) + columns) % columns, row = (((y - 2) >> 2) + rows) % rows;
				const int nextColumn = (column + 1) % columns, nextRow = (row + 1) % rows;
				const auto between = [&](std::array<int, 4> Block::* colour, int c)
				{
					const auto value = [&](int atRow, int atColumn)
					{
						return (blocks[atRow * columns + atColumn].*colour)[c];
					};
					const int above = value(row, column) * (4 - right) + value(row, nextColumn) * right;
					const int below = value(nextRow, column) * (4 - right) + value(nextRow, nextColumn) * right;
					const int sum = above * (4 - down) + below * down;
					return c < 3 ? (sum >> 1) + (sum >> 6) : sum + (sum >> 4);
				};
				const Block& block = blocks[(y >> 2) * columns + (x >> 2)];
				const int choice = block.choices >> (((y & 3) * 4 + (x & 3)) * 2) & 3;
				const int share = block.hasHoles ? kSharesWithHoles[choice] : kShares[choice];
				uint8_t* const pixel = sheet.At(x, y);
				for (int c = 0; c < 4; ++c)
				{
					pixel[c] =
						uint8_t((between(&Block::first, c) * (8 - share) + between(&Block::second, c) * share) >> 3);
				}
				if (block.hasHoles && choice == 2)
				{
					pixel[3] = 0;
				}
			}
		}
		return sheet;
	}

	Sheet UnpackDds(const Bytes& data)
	{
		const size_t kHead = 128;
		const int height = int(ReadU32(data, 12)), width = int(ReadU32(data, 16));
		if (width < 1 || height < 1 || width > 8192 || height > 8192)
		{
			Fail("a picture of the PC version has an odd size");
		}
		Sheet sheet = EmptySheet(width, height);
		if (memcmp(At(data, 84, 3), "DXT", 3))
		{
			const uint8_t* const from = At(data, kHead, sheet.pixels.size());
			for (size_t i = 0; i < sheet.pixels.size(); i += 4)
			{
				sheet.pixels[i] = from[i + 2];
				sheet.pixels[i + 1] = from[i + 1];
				sheet.pixels[i + 2] = from[i];
				sheet.pixels[i + 3] = from[i + 3];
			}
			return sheet;
		}

		const char kind = char(data[87]);
		const size_t blockSize = kind == '1' ? 8 : 16;
		const int columns = width / 4, rows = height / 4;
		const uint8_t* block = At(data, kHead, size_t(columns) * rows * blockSize);
		for (int row = 0; row < rows; ++row)
		{
			for (int column = 0; column < columns; ++column, block += blockSize)
			{
				const uint8_t* const colourPart = block + blockSize - 8;
				int opacity[16], colours[4][3];
				DxtOpacities(block, kind, opacity);
				DxtColours(colourPart, colours);
				for (int i = 0; i < 16; ++i)
				{
					const int* const colour = colours[colourPart[4 + i / 4] >> (2 * (i % 4)) & 3];
					uint8_t* const pixel = sheet.At(column * 4 + i % 4, row * 4 + i / 4);
					pixel[0] = uint8_t(colour[0]);
					pixel[1] = uint8_t(colour[1]);
					pixel[2] = uint8_t(colour[2]);
					pixel[3] = uint8_t(opacity[i]);
				}
			}
		}
		return sheet;
	}

	Cut CutOf(const Sheet& sheet, const Corners& corners)
	{
		double left = corners[0], right = left, top = corners[1], bottom = top;
		for (int i = 0; i < 8; i += 2)
		{
			left = std::min(left, corners[i]);
			right = std::max(right, corners[i]);
			top = std::min(top, corners[i + 1]);
			bottom = std::max(bottom, corners[i + 1]);
		}
		const auto pixel = [](double part, int size)
		{
			return std::max(0, std::min(size, int(nearbyint(part * size))));
		};
		return {
			pixel(left, sheet.width), pixel(top, sheet.height), pixel(right, sheet.width), pixel(bottom, sheet.height)};
	}

	Picture Multiplied(const Sheet& sheet, const Cut& cut)
	{
		Picture result(cut.Width(), cut.Height());
		for (int y = 0; y < result.height; ++y)
		{
			for (int x = 0; x < result.width; ++x)
			{
				const uint8_t* const from = sheet.At(cut.left + x, cut.top + y);
				double* const to = result.At(x, y);
				for (int c = 0; c < 3; ++c)
				{
					to[c] = from[c] * (from[3] / 255.0);
				}
				to[3] = from[3];
			}
		}
		return result;
	}

	Picture TwiceAsLarge(const Picture& picture)
	{
		Picture result = TwiceAsHighAndTurned(TwiceAsHighAndTurned(picture));
		for (size_t i = 0; i < result.values.size(); i += 4)
		{
			double* const pixel = &result.values[i];
			for (int c = 0; c < 4; ++c)
			{
				pixel[c] = std::max(0.0, std::min(255.0, pixel[c]));
			}
			for (int c = 0; c < 3; ++c)
			{
				pixel[c] = std::min(pixel[c], pixel[3]);
			}
		}
		return result;
	}

	void SavePng(const std::string& path, int width, int height, int channels, const Bytes& pixels)
	{
		const size_t row = size_t(width) * channels;
		Bytes rows;
		rows.reserve((row + 1) * height);
		for (int y = 0; y < height; ++y)
		{
			rows.push_back(0); // not predicted from its neighbours
			Append(rows, &pixels[y * row], row);
		}
		uLongf packedSize = compressBound(rows.size());
		Bytes packed(packedSize);
		if (compress2(packed.data(), &packedSize, rows.data(), rows.size(), 6) != Z_OK)
		{
			Fail("no memory");
		}
		packed.resize(packedSize);

		Bytes head;
		AddBigEndian(head, uint32_t(width));
		AddBigEndian(head, uint32_t(height));
		const uint8_t kindOfPicture = channels == 4 ? 6 : 2;
		head.insert(head.end(), {8, kindOfPicture, 0, 0, 0});
		Bytes file = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
		AddPngChunk(file, "IHDR", head);
		AddPngChunk(file, "IDAT", packed);
		AddPngChunk(file, "IEND", {});
		SaveFile(path, file);
	}
} // namespace art
