#include <gtest/gtest.h>

#include <stb_image.h>

#include <chrono>
#include <filesystem>
#include <set>
#include <string>

// LD51 stores an 11x11 level in one PNG. Each pixel is a cell:
//   R = TileType, G = ItemType, B = TrapType.
// Values must match Hazelnut/LD51Project/assets/Scripts/Source/LevelReader.cs
// and HazelGame/LD51-main/Assets/Scripts/LevelReader.cs.

TEST(LevelImageTest, LetterLevelsUseOriginalHazelGameEncoding)
{
	const std::filesystem::path dir =
		std::filesystem::path(HAZEL_REPO_ROOT) / "Hazelnut/LD51Project/assets/Levels";

	const std::set<int> tiles = { 0, 1, 30, 60, 90, 120, 150, 180, 210 };
	const std::set<int> items = { 0, 30, 60, 150, 250 };
	const std::set<int> traps = { 0, 30, 80 };

	std::set<int> seenTiles;
	std::set<int> seenItems;
	std::set<int> seenTraps;

	stbi_set_flip_vertically_on_load(0);

	const auto start = std::chrono::steady_clock::now();
	for (char letter = 'A'; letter <= 'Z'; ++letter)
	{
		const std::filesystem::path path = dir / (std::string(1, letter) + ".png");
		ASSERT_TRUE(std::filesystem::exists(path)) << path.string();

		int width = 0;
		int height = 0;
		int channels = 0;
		stbi_uc* pixels = stbi_load(path.string().c_str(), &width, &height, &channels, 4);
		ASSERT_NE(pixels, nullptr) << path.string() << " " << stbi_failure_reason();
		EXPECT_EQ(width, 11);
		EXPECT_EQ(height, 11);

		for (int i = 0; i < width * height; ++i)
		{
			const int r = pixels[i * 4 + 0];
			const int g = pixels[i * 4 + 1];
			const int b = pixels[i * 4 + 2];
			EXPECT_TRUE(tiles.count(r) == 1) << path.string() << " R=" << r;
			EXPECT_TRUE(items.count(g) == 1) << path.string() << " G=" << g;
			EXPECT_TRUE(traps.count(b) == 1) << path.string() << " B=" << b;
			seenTiles.insert(r);
			seenItems.insert(g);
			seenTraps.insert(b);
		}

		stbi_image_free(pixels);
	}

	const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::steady_clock::now() - start).count();

	EXPECT_EQ(seenTiles, tiles);
	EXPECT_EQ(seenItems, items);
	EXPECT_EQ(seenTraps, traps);
	// 26 images, 121 pixels each. This guards against accidentally decoding full-size art.
	EXPECT_LT(elapsedMs, 500);
}
