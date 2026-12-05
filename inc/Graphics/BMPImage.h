#pragma once

#include <vector>
#include <string>
#include <stdint.h>

#include "Color.h"

class BMPImage
{
public:
	BMPImage();
	bool Load(const std::string& path);
	void ReplaceNonBlackPixels(const Color& color);

	inline const std::vector<Color>& GetPixels() const { return mPixels; }
	inline uint32_t GetWidth() const { return mWidth; }
	inline uint32_t GetHeight() const { return mHeight; }

private:
	std::vector<Color> mPixels;
	uint32_t mWidth;
	uint32_t mHeight;

};