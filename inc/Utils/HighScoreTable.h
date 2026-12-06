#pragma once

#include <stdint.h>
#include <string>
#include <vector>

struct HighScoreEntry
{
	std::string name;
	uint32_t score = 0;
};

class HighScoreTable
{
public:
	static constexpr size_t MAX_ENTRIES = 10;

	bool Load(const std::string& filePath);
	bool Save(const std::string& filePath) const;

	bool IsHighScore(uint32_t score) const;
	size_t AddScore(const std::string& name, uint32_t score);

	uint32_t GetTopScore() const;
	const std::vector<HighScoreEntry>& GetEntries() const { return mEntries; }

private:
	std::vector<HighScoreEntry> mEntries;
};
