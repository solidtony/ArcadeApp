#include "Games/PacLoversConfig.h"

#include <filesystem>
#include <fstream>
#include <sstream>

#include "App/App.h"
#include "Network/MulticastSocket.h"

namespace fs = std::filesystem;

std::string PacLoversNetworkConfig::DefaultConfigPath()
{
	return App::Singleton().GetBasePath() + "config/paclovers_net.txt";
}

bool PacLoversNetworkConfig::Load(const std::string& filePath)
{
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
		std::string key;
		if (!(iss >> key))
		{
			continue;
		}
		if (key == "multicast_ip")
		{
			std::string ip;
			if ((iss >> ip) && MulticastSocket::IsValidMulticastIp(ip))
			{
				multicastIp = ip;
			}
		}
		else if (key == "port")
		{
			int p = 0;
			if ((iss >> p) && p >= 1024 && p <= 65535)
			{
				port = static_cast<uint16_t>(p);
			}
		}
		else if (key == "role")
		{
			int r = 0;
			if ((iss >> r) && r >= 0 && r <= 2)
			{
				preferredRole = static_cast<PacLoversRole>(r);
			}
		}
	}

	return true;
}

bool PacLoversNetworkConfig::Save(const std::string& filePath) const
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

	outFile << "multicast_ip " << multicastIp << "\n";
	outFile << "port " << port << "\n";
	outFile << "role " << static_cast<int>(preferredRole) << "\n";
	return outFile.good();
}
