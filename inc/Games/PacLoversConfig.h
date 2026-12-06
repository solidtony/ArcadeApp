#pragma once

#include <cstdint>
#include <string>

enum class PacLoversRole : uint8_t
{
	AUTO = 0,
	PACMAN = 1,
	MS_PACMAN = 2
};

struct PacLoversNetworkConfig
{
	std::string multicastIp = "239.255.0.42";
	uint16_t port = 41234;
	PacLoversRole preferredRole = PacLoversRole::AUTO;

	bool Load(const std::string& filePath);
	bool Save(const std::string& filePath) const;

	static std::string DefaultConfigPath();
};
