// The badge that says how many shots an item has left, "x2" to "x9" (touch_ios.py makes the same pictures on a computer).
// A part of art.cpp, which includes it.
//
// The iOS version's own pictures are 30 x 22 pixels: a blue disc with a white edge and a white number. Here they are eight
// times as large, with the numbers out of the Windows version's files, which are the same ones.

const Id kBadgeNumbers[] = { 0x452f2a61, 0x51290439, 0x5eddfa73, 0xf7e2f11c, 0x37f4c378, 0x8f2b810e, 0x61b2ccc4, 0x7c3ef963 };
const Id kFirstBadge = 0x70550702; // the name of "x2"; the others follow

const int kBadgeScale = 8, kBadgeWidth = 30 * kBadgeScale, kBadgeHeight = 22 * kBadgeScale;
const double kBadgeEdge = 10.9, kBadgeFill = 8.75;       // how far the white edge and the blue go, in pixels of iOS's picture
const double kEdgeColour[4] = { 240, 242, 243, 243 };    // both already multiplied by their opacity
const double kFillColour[4] = { 23, 51, 78, 212 };
const double kNumberWidth = 13.8, kNumberMiddle = 11.4; // how wide the number is there, and how high its middle lies

// how much of a pixel lies within a distance of the middle: 3 x 3 places in it are looked at
double DiscShare(int x, int y, double radius)
{
	int inside = 0;
	for (int i = 0; i < 9; ++i)
	{
		const double across = (x * 3 + i % 3 + .5) / 3 / kBadgeScale - 15;
		const double down = (y * 3 + i / 3 + .5) / 3 / kBadgeScale - 11;
		inside += std::hypot(across, down) < radius;
	}
	return inside / 9.;
}

// a picture of the Windows version, with its colours multiplied by its opacity
Pic Multiplied(Pc& scene, Id name)
{
	Cut cut;
	const Sheet& sheet = scene.Picture(name, cut);
	Pic result(cut.w(), cut.h());
	for (int y = 0; y < result.h; ++y)
	{
		for (int x = 0; x < result.w; ++x)
		{
			const uint8_t* const from = &sheet.px[(size_t(cut.y0 + y) * sheet.w + cut.x0 + x) * 4];
			double* const to = result.at(x, y);
			for (int k = 0; k < 3; ++k)
			{
				to[k] = from[k] * (from[3] / 255.);
			}
			to[3] = from[3];
		}
	}
	return result;
}

// where the white of the number lies in its picture
struct Extent
{
	int left = INT_MAX, top = INT_MAX, right = 0, bottom = 0;

	explicit Extent(const Pic& number)
	{
		for (int y = 0; y < number.h; ++y)
		{
			for (int x = 0; x < number.w; ++x)
			{
				const double* const pixel = number.at(x, y);
				if (pixel[3] > 128 && pixel[0] > 120)
				{
					left = std::min(left, x);
					right = std::max(right, x + 1);
					top = std::min(top, y);
					bottom = std::max(bottom, y + 1);
				}
			}
		}
		if (right == 0)
		{
			Fail("a number is missing in the game's files");
		}
	}
};

// the colour between four pixels; nothing beside the picture
void Between(const Pic& from, double x, double y, double colour[4])
{
	const bool beside = !(x > 0 && x < from.w - 1 && y > 0 && y < from.h - 1);
	const int column = beside ? 0 : int(std::min(x, from.w - 1.01)), row = beside ? 0 : int(std::min(y, from.h - 1.01));
	const double right = std::min(x, from.w - 1.01) - column, down = std::min(y, from.h - 1.01) - row;
	for (int k = 0; k < 4; ++k)
	{
		if (beside)
		{
			colour[k] = 0;
			continue;
		}
		const double above = from.at(column, row)[k] * (1 - right) + from.at(column + 1, row)[k] * right;
		const double below = from.at(column, row + 1)[k] * (1 - right) + from.at(column + 1, row + 1)[k] * right;
		colour[k] = above * (1 - down) + below * down;
	}
}

Pic Badge(const Pic& number)
{
	const Extent extent(number);
	const double step = (extent.right - extent.left) / (kNumberWidth * kBadgeScale);
	Pic result(kBadgeWidth, kBadgeHeight);
	for (int y = 0; y < kBadgeHeight; ++y)
	{
		for (int x = 0; x < kBadgeWidth; ++x)
		{
			const double disc = DiscShare(x, y, kBadgeEdge), fill = DiscShare(x, y, kBadgeFill);
			double white[4];
			Between(number, (x + .5 - 15 * kBadgeScale) * step + (extent.left + extent.right) / 2. - .5,
				(y + .5 - kNumberMiddle * kBadgeScale) * step + (extent.top + extent.bottom) / 2. - .5, white);
			double* const to = result.at(x, y);
			for (int k = 0; k < 4; ++k)
			{
				const double back = (disc - fill) * kEdgeColour[k] + fill * kFillColour[k];
				to[k] = back * (1 - white[3] / 255) + white[k];
			}
		}
	}
	return result;
}

void Badges(const string& data, const Bytes& toc, Pics& pics)
{
	Pc scene(data, toc, "hud_elements/hud_elements_en");
	Id name = kFirstBadge;
	for (Id number : kBadgeNumbers)
	{
		pics.push_back({ name++, Badge(Multiplied(scene, number)) });
	}
}
