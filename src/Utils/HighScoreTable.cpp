#include "Utils/HighScoreTable.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace
{
	std::string SanitizeName(const std::string& raw)
	{
		std::string result;
		for (char c : raw)
		{
			if (std::isalnum(static_cast<unsigned char>(c)))
			{
				result.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
				if (result.size() == 3)
				{
					break;
				}
			}
		}

		while (result.size() < 3)
		{
			result.push_back('A');
		}

		return result;
	}
}

bool HighScoreTable::Load(const std::string& filePath)
{
	mEntries.clear();

	std::ifstream inFile(filePath);
	if (!inFile.is_open())
	{
		return false;
	}

	std::string line;
	while (std::getline(inFile, line))
	{
		if (line.empty())
		{
			continue;
		}

		std::istringstream iss(line);
		std::string name;
		uint32_t score = 0;
		if (iss >> name >> score)
		{
			HighScoreEntry entry;
			entry.name = SanitizeName(name);
			entry.score = score;
			mEntries.push_back(std::move(entry));
		}
	}

	std::stable_sort(mEntries.begin(), mEntries.end(), [](const HighScoreEntry& a, const HighScoreEntry& b)
	{
		return a.score > b.score;
	});

	if (mEntries.size() > MAX_ENTRIES)
	{
		mEntries.resize(MAX_ENTRIES);
	}

	return true;
}

bool HighScoreTable::Save(const std::string& filePath) const
{
	std::error_code ec;
	fs::path path(filePath);
	if (path.has_parent_path())
	{
		fs::create_directories(path.parent_path(), ec);
	}

	std::ofstream outFile(filePath, std::ios::trunc);
	if (!outFile.is_open())
	{
		return false;
	}

	for (const auto& entry : mEntries)
	{
		outFile << entry.name << " " << entry.score << "\n";
	}

	return outFile.good();
}

bool HighScoreTable::IsHighScore(uint32_t score) const
{
	if (score == 0)
	{
		return false;
	}

	if (mEntries.size() < MAX_ENTRIES)
	{
		return true;
	}

	return score > mEntries.back().score;
}

size_t HighScoreTable::AddScore(const std::string& name, uint32_t score)
{
	HighScoreEntry entry;
	entry.name = SanitizeName(name);
	entry.score = score;

	auto insertPos = mEntries.begin();
	while (insertPos != mEntries.end() && insertPos->score >= score)
	{
		++insertPos;
	}

	size_t index = static_cast<size_t>(insertPos - mEntries.begin());
	mEntries.insert(insertPos, std::move(entry));

	if (mEntries.size() > MAX_ENTRIES)
	{
		mEntries.resize(MAX_ENTRIES);
	}

	return index;
}

uint32_t HighScoreTable::GetTopScore() const
{
	if (mEntries.empty())
	{
		return 0;
	}

	return mEntries.front().score;
}
