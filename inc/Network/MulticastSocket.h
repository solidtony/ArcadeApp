#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

class MulticastSocket
{
public:
	MulticastSocket();
	~MulticastSocket();

	bool Open(const std::string& multicastIp, uint16_t port);
	void Close();

	bool Send(const void* data, size_t size) const;
	int Receive(void* buffer, size_t maxSize) const;

	bool IsOpen() const { return mIsOpen; }
	const std::string& GetMulticastIp() const { return mMulticastIp; }
	uint16_t GetPort() const { return mPort; }

	static bool IsValidMulticastIp(const std::string& ip);

private:
	MulticastSocket(const MulticastSocket&) = delete;
	MulticastSocket& operator=(const MulticastSocket&) = delete;

	intptr_t mSocket;
	bool mIsOpen;
	std::string mMulticastIp;
	uint16_t mPort;
	uint32_t mDestAddrNetworkOrder;
	uint32_t mInterfaceAddrNetworkOrder;
};
