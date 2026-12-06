#include "Network/MulticastSocket.h"

#include <cstring>
#include <iostream>
#include <sstream>

#if defined(_WIN32)
	#ifndef WIN32_LEAN_AND_MEAN
		#define WIN32_LEAN_AND_MEAN
	#endif
	#include <winsock2.h>
	#include <ws2tcpip.h>
	using NativeSocket = SOCKET;
	static const NativeSocket kInvalidSocket = INVALID_SOCKET;
#else
	#include <arpa/inet.h>
	#include <cerrno>
	#include <fcntl.h>
	#include <netinet/in.h>
	#include <sys/socket.h>
	#include <unistd.h>
	using NativeSocket = int;
	static const NativeSocket kInvalidSocket = -1;
#endif

namespace
{
#if defined(_WIN32)
	int gWsaRefCount = 0;

	bool AcquireWsa()
	{
		if (gWsaRefCount == 0)
		{
			WSADATA wsaData{};
			if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
			{
				return false;
			}
		}
		++gWsaRefCount;
		return true;
	}

	void ReleaseWsa()
	{
		if (gWsaRefCount > 0)
		{
			--gWsaRefCount;
			if (gWsaRefCount == 0)
			{
				WSACleanup();
			}
		}
	}
#endif

	void CloseNativeSocket(NativeSocket s)
	{
#if defined(_WIN32)
		closesocket(s);
#else
		close(s);
#endif
	}
}

MulticastSocket::MulticastSocket()
	: mSocket(static_cast<intptr_t>(kInvalidSocket))
	, mIsOpen(false)
	, mPort(0)
	, mDestAddrNetworkOrder(0)
	, mInterfaceAddrNetworkOrder(0)
{
}

MulticastSocket::~MulticastSocket()
{
	Close();
}

bool MulticastSocket::IsValidMulticastIp(const std::string& ip)
{
	std::istringstream iss(ip);
	std::string part;
	int octets[4] = { 0, 0, 0, 0 };
	int count = 0;

	while (std::getline(iss, part, '.'))
	{
		if (count >= 4 || part.empty() || part.size() > 3)
		{
			return false;
		}
		for (char c : part)
		{
			if (c < '0' || c > '9')
			{
				return false;
			}
		}
		int val = std::stoi(part);
		if (val < 0 || val > 255)
		{
			return false;
		}
		octets[count++] = val;
	}

	return (count == 4) && (octets[0] >= 224 && octets[0] <= 239);
}

bool MulticastSocket::Open(const std::string& multicastIp, uint16_t port)
{
	Close();

	if (!IsValidMulticastIp(multicastIp) || port == 0)
	{
		std::cout << "Invalid multicast address or port: " << multicastIp << ":" << port << std::endl;
		return false;
	}

#if defined(_WIN32)
	if (!AcquireWsa())
	{
		std::cout << "WSAStartup failed" << std::endl;
		return false;
	}
#endif

	NativeSocket sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (sock == kInvalidSocket)
	{
		std::cout << "Failed to create UDP socket" << std::endl;
#if defined(_WIN32)
		ReleaseWsa();
#endif
		return false;
	}

	int reuse = 1;
	setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#if defined(SO_REUSEPORT) && !defined(_WIN32)
	setsockopt(sock, SOL_SOCKET, SO_REUSEPORT, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#endif

	sockaddr_in bindAddr{};
	bindAddr.sin_family = AF_INET;
	bindAddr.sin_addr.s_addr = htonl(INADDR_ANY);
	bindAddr.sin_port = htons(port);

	if (bind(sock, reinterpret_cast<const sockaddr*>(&bindAddr), sizeof(bindAddr)) < 0)
	{
		std::cout << "Failed to bind multicast socket on port " << port << std::endl;
		CloseNativeSocket(sock);
#if defined(_WIN32)
		ReleaseWsa();
#endif
		return false;
	}

	in_addr multiAddr{};
	if (inet_pton(AF_INET, multicastIp.c_str(), &multiAddr) != 1)
	{
		CloseNativeSocket(sock);
#if defined(_WIN32)
		ReleaseWsa();
#endif
		return false;
	}

	ip_mreq mreq{};
	mreq.imr_multiaddr = multiAddr;
	mreq.imr_interface.s_addr = htonl(INADDR_ANY);
	uint32_t joinedInterface = htonl(INADDR_ANY);

	if (setsockopt(sock, IPPROTO_IP, IP_ADD_MEMBERSHIP, reinterpret_cast<const char*>(&mreq), sizeof(mreq)) < 0)
	{
		// Fallback to loopback when no default network route is active (e.g., offline local play)
		mreq.imr_interface.s_addr = htonl(INADDR_LOOPBACK);
		if (setsockopt(sock, IPPROTO_IP, IP_ADD_MEMBERSHIP, reinterpret_cast<const char*>(&mreq), sizeof(mreq)) < 0)
		{
			std::cout << "Failed to join multicast group " << multicastIp << std::endl;
			CloseNativeSocket(sock);
#if defined(_WIN32)
			ReleaseWsa();
#endif
			return false;
		}
		joinedInterface = htonl(INADDR_LOOPBACK);
		in_addr loopIf{};
		loopIf.s_addr = joinedInterface;
		setsockopt(sock, IPPROTO_IP, IP_MULTICAST_IF, reinterpret_cast<const char*>(&loopIf), sizeof(loopIf));
	}

#if defined(_WIN32)
	DWORD ttl = 2;
	DWORD loop = 1;
	setsockopt(sock, IPPROTO_IP, IP_MULTICAST_TTL, reinterpret_cast<const char*>(&ttl), sizeof(ttl));
	setsockopt(sock, IPPROTO_IP, IP_MULTICAST_LOOP, reinterpret_cast<const char*>(&loop), sizeof(loop));

	u_long nonBlocking = 1;
	ioctlsocket(sock, FIONBIO, &nonBlocking);
#else
	unsigned char ttl = 2;
	unsigned char loop = 1;
	setsockopt(sock, IPPROTO_IP, IP_MULTICAST_TTL, &ttl, sizeof(ttl));
	setsockopt(sock, IPPROTO_IP, IP_MULTICAST_LOOP, &loop, sizeof(loop));

	int flags = fcntl(sock, F_GETFL, 0);
	if (flags >= 0)
	{
		fcntl(sock, F_SETFL, flags | O_NONBLOCK);
	}
#endif

	mSocket = static_cast<intptr_t>(sock);
	mIsOpen = true;
	mMulticastIp = multicastIp;
	mPort = port;
	mDestAddrNetworkOrder = multiAddr.s_addr;
	mInterfaceAddrNetworkOrder = joinedInterface;
	return true;
}

void MulticastSocket::Close()
{
	if (mIsOpen)
	{
		NativeSocket sock = static_cast<NativeSocket>(mSocket);
		ip_mreq mreq{};
		mreq.imr_multiaddr.s_addr = mDestAddrNetworkOrder;
		mreq.imr_interface.s_addr = mInterfaceAddrNetworkOrder;
		setsockopt(sock, IPPROTO_IP, IP_DROP_MEMBERSHIP, reinterpret_cast<const char*>(&mreq), sizeof(mreq));

		CloseNativeSocket(sock);
		mSocket = static_cast<intptr_t>(kInvalidSocket);
		mIsOpen = false;
		mPort = 0;
		mDestAddrNetworkOrder = 0;
		mInterfaceAddrNetworkOrder = 0;
#if defined(_WIN32)
		ReleaseWsa();
#endif
	}
}

bool MulticastSocket::Send(const void* data, size_t size) const
{
	if (!mIsOpen || data == nullptr || size == 0)
	{
		return false;
	}

	sockaddr_in destAddr{};
	destAddr.sin_family = AF_INET;
	destAddr.sin_addr.s_addr = mDestAddrNetworkOrder;
	destAddr.sin_port = htons(mPort);

	NativeSocket sock = static_cast<NativeSocket>(mSocket);
#if defined(_WIN32)
	int sent = sendto(sock, static_cast<const char*>(data), static_cast<int>(size), 0,
		reinterpret_cast<const sockaddr*>(&destAddr), sizeof(destAddr));
	return sent == static_cast<int>(size);
#else
	ssize_t sent = sendto(sock, data, size, 0,
		reinterpret_cast<const sockaddr*>(&destAddr), sizeof(destAddr));
	return sent == static_cast<ssize_t>(size);
#endif
}

int MulticastSocket::Receive(void* buffer, size_t maxSize) const
{
	if (!mIsOpen || buffer == nullptr || maxSize == 0)
	{
		return -1;
	}

	NativeSocket sock = static_cast<NativeSocket>(mSocket);
	sockaddr_in fromAddr{};
#if defined(_WIN32)
	int fromLen = sizeof(fromAddr);
	int received = recvfrom(sock, static_cast<char*>(buffer), static_cast<int>(maxSize), 0,
		reinterpret_cast<sockaddr*>(&fromAddr), &fromLen);
	if (received == SOCKET_ERROR)
	{
		int err = WSAGetLastError();
		if (err == WSAEWOULDBLOCK)
		{
			return 0;
		}
		return -1;
	}
	return received;
#else
	socklen_t fromLen = sizeof(fromAddr);
	ssize_t received = recvfrom(sock, buffer, maxSize, 0,
		reinterpret_cast<sockaddr*>(&fromAddr), &fromLen);
	if (received < 0)
	{
		if (errno == EAGAIN || errno == EWOULDBLOCK)
		{
			return 0;
		}
		return -1;
	}
	return static_cast<int>(received);
#endif
}
