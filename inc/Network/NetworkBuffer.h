#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

class PacketWriter
{
public:
	void WriteU8(uint8_t v)
	{
		mBuffer.push_back(v);
	}

	void WriteU16(uint16_t v)
	{
		mBuffer.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
		mBuffer.push_back(static_cast<uint8_t>(v & 0xFF));
	}

	void WriteI16(int16_t v)
	{
		WriteU16(static_cast<uint16_t>(v));
	}

	void WriteU32(uint32_t v)
	{
		mBuffer.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
		mBuffer.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
		mBuffer.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
		mBuffer.push_back(static_cast<uint8_t>(v & 0xFF));
	}

	void WriteBytes(const uint8_t* data, size_t count)
	{
		mBuffer.insert(mBuffer.end(), data, data + count);
	}

	const uint8_t* Data() const { return mBuffer.data(); }
	size_t Size() const { return mBuffer.size(); }

private:
	std::vector<uint8_t> mBuffer;
};

class PacketReader
{
public:
	PacketReader(const uint8_t* data, size_t size)
		: mData(data)
		, mSize(size)
		, mOffset(0)
	{
	}

	bool CanRead(size_t bytes) const { return (mOffset + bytes) <= mSize; }

	bool ReadU8(uint8_t& out)
	{
		if (!CanRead(1)) { return false; }
		out = mData[mOffset++];
		return true;
	}

	bool ReadU16(uint16_t& out)
	{
		if (!CanRead(2)) { return false; }
		out = static_cast<uint16_t>((static_cast<uint16_t>(mData[mOffset]) << 8) | mData[mOffset + 1]);
		mOffset += 2;
		return true;
	}

	bool ReadI16(int16_t& out)
	{
		uint16_t u = 0;
		if (!ReadU16(u)) { return false; }
		out = static_cast<int16_t>(u);
		return true;
	}

	bool ReadU32(uint32_t& out)
	{
		if (!CanRead(4)) { return false; }
		out = (static_cast<uint32_t>(mData[mOffset]) << 24)
			| (static_cast<uint32_t>(mData[mOffset + 1]) << 16)
			| (static_cast<uint32_t>(mData[mOffset + 2]) << 8)
			| static_cast<uint32_t>(mData[mOffset + 3]);
		mOffset += 4;
		return true;
	}

	bool ReadBytes(uint8_t* out, size_t count)
	{
		if (!CanRead(count)) { return false; }
		std::memcpy(out, mData + mOffset, count);
		mOffset += count;
		return true;
	}

private:
	const uint8_t* mData;
	size_t mSize;
	size_t mOffset;
};
