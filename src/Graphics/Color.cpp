#include "Graphics/Color.h"
#include <SDL.h>

namespace
{
	const SDL_PixelFormat* gColorPixelFormat = nullptr;
}

void Color::InitColorFormat(const SDL_PixelFormat* format)
{
	gColorPixelFormat = format;
}

Color::Color(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
	SetRGBA(r, g, b, a);
}

void Color::SetRGBA(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
	if (gColorPixelFormat != nullptr)
	{
		mColor = SDL_MapRGBA(gColorPixelFormat, r, g, b, a);
	}
}

void Color::SetRed(uint8_t red)
{
	uint8_t r;
	uint8_t g;
	uint8_t b;
	uint8_t a;

	SDL_GetRGBA(mColor, gColorPixelFormat, &r, &g, &b, &a);
	SetRGBA(red, g, b, a);
}

void Color::SetGreen(uint8_t green)
{
	uint8_t r;
	uint8_t g;
	uint8_t b;
	uint8_t a;

	SDL_GetRGBA(mColor, gColorPixelFormat, &r, &g, &b, &a);
	SetRGBA(r, green, b, a);
}

void Color::SetBlue(uint8_t blue)
{
	uint8_t r;
	uint8_t g;
	uint8_t b;
	uint8_t a;

	SDL_GetRGBA(mColor, gColorPixelFormat, &r, &g, &b, &a);
	SetRGBA(r, g, blue , a);
}

void Color::SetAlpha(uint8_t alpha)
{
	uint8_t r;
	uint8_t g;
	uint8_t b;
	uint8_t a;

	SDL_GetRGBA(mColor, gColorPixelFormat, &r, &g, &b, &a);
	SetRGBA(r, g, b, alpha);
}

uint8_t Color::GetRed() const
{
	uint8_t r;
	uint8_t g;
	uint8_t b;
	uint8_t a;

	SDL_GetRGBA(mColor, gColorPixelFormat, &r, &g, &b, &a);
	return r;
}

uint8_t Color::GetGreen() const
{
	uint8_t r;
	uint8_t g;
	uint8_t b;
	uint8_t a;

	SDL_GetRGBA(mColor, gColorPixelFormat, &r, &g, &b, &a);
	return g;
}

uint8_t Color::GetBlue() const
{
	uint8_t r;
	uint8_t g;
	uint8_t b;
	uint8_t a;

	SDL_GetRGBA(mColor, gColorPixelFormat, &r, &g, &b, &a);
	return b;
}

uint8_t Color::GetAlpha() const
{
	uint8_t r;
	uint8_t g;
	uint8_t b;
	uint8_t a;

	SDL_GetRGBA(mColor, gColorPixelFormat, &r, &g, &b, &a);
	return a;
}

Color Color::Evaluate1MinuesSourceAlpha(const Color& source, const Color& destination)
{
	// SourceRGB * sourceAlpha + DestinationRGB * (1 - sourceAlpha)
	uint8_t sr, sg, sb, sa;
	SDL_GetRGBA(source.mColor, gColorPixelFormat, &sr, &sg, &sb, &sa);

	if (sa == 255)
	{
		return source;
	}

	if (sa == 0)
	{
		return destination;
	}

	uint8_t dr, dg, db, da;
	SDL_GetRGBA(destination.mColor, gColorPixelFormat, &dr, &dg, &db, &da);

	uint32_t invAlpha = 255u - sa;
	uint8_t r = static_cast<uint8_t>((static_cast<uint32_t>(sr) * sa + static_cast<uint32_t>(dr) * invAlpha) / 255u);
	uint8_t g = static_cast<uint8_t>((static_cast<uint32_t>(sg) * sa + static_cast<uint32_t>(dg) * invAlpha) / 255u);
	uint8_t b = static_cast<uint8_t>((static_cast<uint32_t>(sb) * sa + static_cast<uint32_t>(db) * invAlpha) / 255u);

	return Color(r, g, b, 255);
}