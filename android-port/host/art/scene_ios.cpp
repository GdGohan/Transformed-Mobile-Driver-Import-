// A screen of the iOS version (a .sip file): several zlib streams, with JPEG XR and PowerVR pictures apart from the
// rest.
#include "scene.h"
#include <algorithm>
#include <cmath>
#include <unistd.h>

namespace art
{
	namespace
	{
		const int kDeepest = 30;
		const uint32_t kJpegXr = 7;

		std::string KeptName(const std::string& name)
		{
			return name.substr(name.find('/') + 1) + ".sip"; // (Art.java)
		}

		// The streams lie three at a time through each other, in turns of 32 KB; when one is complete, the next takes
		// its place.
		std::vector<Bytes> SplitStreams(const Bytes& file)
		{
			const size_t kTurn = 32768;
			std::vector<uint32_t> sizes;
			for (size_t at = 48; ReadU32(file, at); at += 4)
			{
				sizes.push_back(ReadU32(file, at));
			}
			std::vector<Bytes> streams(sizes.size());
			size_t at = ReadU32(file, 8), next = 3;
			std::vector<size_t> inTurn = {0, 1, 2};
			for (bool isDone = false; !isDone;)
			{
				isDone = true;
				for (size_t& stream : inTurn)
				{
					if (stream >= streams.size())
					{
						continue;
					}
					const size_t size = std::min(kTurn, sizes[stream] - streams[stream].size());
					Append(streams[stream], At(file, at, size), size);
					at += size;
					if (streams[stream].size() == sizes[stream])
					{
						stream = next++;
					}
					isDone = false;
				}
			}
			return streams;
		}
	} // namespace

	bool IosScene::IsKept(const std::string& folder, const std::string& name)
	{
		return access((folder + "/" + KeptName(name)).c_str(), R_OK) == 0;
	}

	IosScene::IosScene(const std::string& folder, const std::string& name)
	{
		const Bytes file = ReadFile(folder + "/" + KeptName(name));
		const std::vector<Bytes> streams = SplitStreams(file);
		const size_t ofScene = *At(file, 28, 1),
					 ofPictures = *At(file, 36, 1); // the rest are the places of the addresses
		if (ofScene + ofPictures > streams.size())
		{
			Fail("a file of the iOS version is damaged");
		}
		Bytes scene, places;
		for (size_t i = 0; i < streams.size(); ++i)
		{
			Bytes& to = i < ofScene ? scene : i < ofScene + ofPictures ? m_sheetData : places;
			Append(to, Inflate(streams[i].data(), streams[i].size()));
		}
		ReadRelocations(places);
		ReadChunks(scene);

		const Bytes& pictures = chunks["PTEX"];
		const uint32_t sheets = ReadU32(pictures, 0), count = ReadU32(pictures, 4);
		for (uint32_t i = 0; i < sheets; ++i)
		{
			m_sheetParts.push_back(Read<Part>(pictures, 12 + 32ull * i));
		}
		for (uint32_t i = 0; i < count; ++i)
		{
			const size_t record = 8 + 32ull * sheets + 56ull * i;
			PlaceOnSheet onSheet;
			for (int k = 0; k < 8; ++k)
			{
				onSheet.corners[k] = ReadFloat(pictures, record + 4 + 4 * k);
			}
			onSheet.sheet = ReadU32(pictures, record + 36);
			m_places[ReadU32(pictures, record)] = onSheet;
		}
	}

	void IosScene::ReadRelocations(const Bytes& data)
	{
		size_t at = 0;
		while (at + 20 <= data.size())
		{
			const uint32_t size = ReadU32(data, at + 4), used = ReadU32(data, at + 8);
			if (size < 16 || used < 4)
			{
				break;
			}
			const uint8_t* const ofChunk = At(data, at + 16, used); // the chunk's name, then the places
			relocations[std::string(ofChunk, ofChunk + 4)].assign(ofChunk + 4, ofChunk + used);
			at += size;
		}
	}

	Sheet IosScene::UnpackSheet(uint32_t number) const
	{
		if (number >= m_sheetParts.size())
		{
			Fail("a sheet is missing in the iOS version");
		}
		const Part& part = m_sheetParts[number];
		if (part.width < 16 || part.height < 16 || part.width > 4096 || part.height > 4096)
		{
			Fail("a sheet of the iOS version has an odd size");
		}
		const uint8_t* const start = At(m_sheetData, part.offset, part.size);
		const Bytes data(start, start + part.size);
		return part.kind == kJpegXr ? UnpackJpegXr(data, part.width, part.height)
									: UnpackPvrtc4(data, part.width, part.height);
	}

	IosScene::State IosScene::StateOf(Id name, double moment) const
	{
		const Object& object = ObjectOf(name);
		const Movement movement = MovementOf(object);
		const KeyFrame *before = nullptr, *after = nullptr;
		for (const KeyFrame& frame : movement.frames)
		{
			if (frame.time <= moment)
			{
				before = &frame;
			}
			else if (!after)
			{
				after = &frame;
			}
		}
		if (!before)
		{
			Fail("a movement of the iOS version is damaged");
		}
		if (!after)
		{
			after = before;
		}
		const double share = after != before ? (moment - before->time) / (double(after->time) - before->time) : 0;
		const auto between = [&](double KeyFrame::* value)
		{
			return before->*value + (after->*value - before->*value) * share;
		};

		State state;
		state.width = movement.width;
		state.height = movement.height;
		const size_t origin = object.offset + LayoutOf(object.kind).origin;
		state.originX = ReadFloat(ObjectData(), origin);
		state.originY = ReadFloat(ObjectData(), origin + 4);
		state.x = between(&KeyFrame::x);
		state.y = between(&KeyFrame::y);
		state.scaleX = between(&KeyFrame::scaleX);
		state.scaleY = between(&KeyFrame::scaleY);
		state.rotation = between(&KeyFrame::rotation);
		state.opacity = before->colour[3] + (double(after->colour[3]) - before->colour[3]) * share;
		std::copy(before->colour, before->colour + 3, state.colour);
		return state;
	}

	void DrawnPicture::Middle(double& x, double& y) const
	{
		x = transform[0] * width / 2 + transform[1] * height / 2 + transform[4];
		y = transform[2] * width / 2 + transform[3] * height / 2 + transform[5];
	}

	void IosScene::Draw(Id object, const Moments& moments, std::vector<DrawnPicture>& to) const
	{
		DrawUnder(object, moments, {1, 0, 0, 1, 0, 0}, 0, to);
	}

	void IosScene::DrawUnder(Id name, const Moments& moments, const std::array<double, 6>& around, int depth,
		std::vector<DrawnPicture>& to) const
	{
		const auto found = objects.find(name);
		if (found == objects.end() || depth > kDeepest)
		{
			return;
		}
		const Object& object = found->second;
		const bool isPicture = object.kind == "TXTR";
		if (!isPicture && object.kind != "GROP")
		{
			return;
		}
		const auto moment = moments.find(name);
		const State state = StateOf(name, moment == moments.end() ? 0 : moment->second);

		// it turns and grows around its origin; across, everything is a part of the width
		const double originX = state.originX * kSceneAspect, originY = state.originY;
		const double cosine = cos(state.rotation), sine = sin(state.rotation);
		const double own[4] = {cosine * state.scaleX, -sine * state.scaleY, sine * state.scaleX, cosine * state.scaleY};
		const double ownX = state.x * kSceneAspect + originX - (own[0] * originX + own[1] * originY);
		const double ownY = state.y + originY - (own[2] * originX + own[3] * originY);
		const std::array<double, 6> transform = {
			around[0] * own[0] + around[1] * own[2],
			around[0] * own[1] + around[1] * own[3],
			around[2] * own[0] + around[3] * own[2],
			around[2] * own[1] + around[3] * own[3],
			around[0] * ownX + around[1] * ownY + around[4],
			around[2] * ownX + around[3] * ownY + around[5],
		};

		if (isPicture)
		{
			DrawnPicture drawn;
			drawn.layer = ReadU32(ObjectData(), object.offset + kPictureLayer);
			drawn.object = name;
			drawn.picture = ReadU32(ObjectData(), object.offset);
			drawn.width = state.width * kSceneAspect;
			drawn.height = state.height;
			drawn.transform = transform;
			drawn.opacity = state.opacity;
			std::copy(state.colour, state.colour + 3, drawn.colour);
			to.push_back(drawn);
		}
		else if (state.opacity != 0)
		{
			for (Id child : ChildrenOf(object))
			{
				DrawUnder(child, moments, transform, depth + 1, to);
			}
		}
	}
} // namespace art
