#include <WinSock2.h>
#include <ws2tcpip.h>

#include "udp_tracker.h"

#include <chrono>
#include <cstring>
#include <iostream>
#include <random>

#pragma comment(lib, "Ws2_32.lib")

namespace
{
	constexpr uint64_t PROTOCOL_ID = 0x41727101980ULL; // fixed magic number from the specification
	constexpr uint32_t ACTION_CONNECT = 0;
	constexpr uint32_t ACTION_ANNOUNCE = 1;
	constexpr uint32_t ACTION_ERROR = 3;
	constexpr uint32_t EVENT_STARTED = 2;
	constexpr size_t PEER_SIZE = 6;                    // 4 bytes IP, 2 bytes port
	constexpr int WAIT_SECONDS[] = { 2, 4, 8 };        // one entry per try

	// Every number in these packets is big-endian (network byte order)
#pragma pack(push, 1)
	struct ConnectPacket
	{
		uint64_t protocolId;
		uint32_t action;
		uint32_t transactionId;
	};

	struct ConnectReply
	{
		uint32_t action;
		uint32_t transactionId;
		uint64_t connectionId;
	};

	struct AnnouncePacket
	{
		uint64_t connectionId;
		uint32_t action;
		uint32_t transactionId;
		char     infoHash[20];
		char     peerId[20];
		uint64_t downloaded;
		uint64_t left;
		uint64_t uploaded;
		uint32_t event;
		uint32_t ip;       // 0 = use the address the packet came from
		uint32_t key;
		uint32_t maxPeers;
		uint16_t port;
	};

	struct AnnounceReply // followed by PEER_SIZE bytes for each peer
	{
		uint32_t action;
		uint32_t transactionId;
		uint32_t interval;
		uint32_t leechers;
		uint32_t seeders;
	};
#pragma pack(pop)

	static_assert(sizeof(ConnectPacket) == 16, "ConnectPacket must be 16 bytes");
	static_assert(sizeof(ConnectReply) == 16, "ConnectReply must be 16 bytes");
	static_assert(sizeof(AnnouncePacket) == 98, "AnnouncePacket must be 98 bytes");
	static_assert(sizeof(AnnounceReply) == 20, "AnnounceReply must be 20 bytes");

	// Calls WSACleanup on every way out of a function
	class WinsockSession
	{
	public:
		WinsockSession()
		{
			WSAData data;
			started = WSAStartup(MAKEWORD(2, 2), &data) == 0;
		}
		~WinsockSession()
		{
			if (started)
				WSACleanup();
		}
		WinsockSession(const WinsockSession&) = delete;
		WinsockSession& operator=(const WinsockSession&) = delete;

		bool started = false;
	};

	// Closes the socket on every way out of a function
	class UdpSocket
	{
	public:
		UdpSocket() : handle(socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)) {}
		~UdpSocket()
		{
			if (handle != INVALID_SOCKET)
				closesocket(handle);
		}
		UdpSocket(const UdpSocket&) = delete;
		UdpSocket& operator=(const UdpSocket&) = delete;

		SOCKET handle;
	};

	uint32_t RandomNumber()
	{
		static std::random_device device;
		return device();
	}

	// After this the socket only sends to, and receives from, the tracker
	bool ConnectSocket(SOCKET handle, const std::string& host, const std::string& port)
	{
		addrinfo hints = {};
		hints.ai_family = AF_INET;
		hints.ai_socktype = SOCK_DGRAM;
		hints.ai_protocol = IPPROTO_UDP;

		addrinfo* result = nullptr;
		if (getaddrinfo(host.c_str(), port.c_str(), &hints, &result) != 0)
		{
			std::cout << "could not resolve the host name." << std::endl;
			return false;
		}

		const bool connected = connect(handle, result->ai_addr, static_cast<int>(result->ai_addrlen)) != SOCKET_ERROR;
		freeaddrinfo(result);
		if (!connected)
			std::cout << "connect() failed, error: " << WSAGetLastError() << std::endl;
		return connected;
	}

	bool WaitForData(SOCKET handle, std::chrono::microseconds time)
	{
		fd_set readable;
		FD_ZERO(&readable);
		FD_SET(handle, &readable);

		timeval timeout;
		timeout.tv_sec = static_cast<long>(time.count() / 1000000);
		timeout.tv_usec = static_cast<long>(time.count() % 1000000);
		return select(static_cast<int>(handle) + 1, &readable, NULL, NULL, &timeout) > 0;
	}

	// Sends a packet and waits for the reply that belongs to it, sending it again if nothing arrives.
	// Replies that are too short or carry another transaction ID are ignored.
	std::optional<std::vector<char>> Exchange(SOCKET handle, const void* packet, size_t packetSize,
		uint32_t action, uint32_t transactionId, size_t minReplySize)
	{
		using Clock = std::chrono::steady_clock;
		std::vector<char> buffer(65536); // larger than any UDP packet

		for (int seconds : WAIT_SECONDS)
		{
			if (send(handle, static_cast<const char*>(packet), static_cast<int>(packetSize), 0) == SOCKET_ERROR)
			{
				std::cout << "send() failed, error: " << WSAGetLastError() << std::endl;
				return std::nullopt;
			}

			const auto deadline = Clock::now() + std::chrono::seconds(seconds);
			while (true)
			{
				const auto remaining = std::chrono::duration_cast<std::chrono::microseconds>(deadline - Clock::now());
				if (remaining.count() <= 0 || !WaitForData(handle, remaining))
					break; // nothing arrived in time, try again

				const int received = static_cast<int>(recv(handle, buffer.data(), static_cast<int>(buffer.size()), 0));
				if (received == SOCKET_ERROR)
				{
					std::cout << "recv() failed, error: " << WSAGetLastError() << std::endl;
					return std::nullopt;
				}

				const size_t size = static_cast<size_t>(received);
				uint32_t header[2]; // action, transaction ID
				if (size < sizeof(header))
					continue;
				std::memcpy(header, buffer.data(), sizeof(header));

				if (ntohl(header[1]) != transactionId)
					continue;
				if (ntohl(header[0]) == ACTION_ERROR)
				{
					std::cout << "refused: " << std::string(buffer.data() + sizeof(header), size - sizeof(header)) << std::endl;
					return std::nullopt;
				}
				if (ntohl(header[0]) != action || size < minReplySize)
					continue;

				return std::vector<char>(buffer.begin(), buffer.begin() + size);
			}
		}

		std::cout << "no reply." << std::endl;
		return std::nullopt;
	}

	// Step 1: the tracker gives us a connection ID, which must be sent back in step 2
	std::optional<uint64_t> RequestConnectionId(SOCKET handle)
	{
		const uint32_t transactionId = RandomNumber();

		ConnectPacket packet = {};
		packet.protocolId = htonll(PROTOCOL_ID);
		packet.action = htonl(ACTION_CONNECT);
		packet.transactionId = htonl(transactionId);

		const auto data = Exchange(handle, &packet, sizeof(packet), ACTION_CONNECT, transactionId, sizeof(ConnectReply));
		if (!data)
			return std::nullopt;

		ConnectReply reply;
		std::memcpy(&reply, data->data(), sizeof(reply));
		return reply.connectionId; // sent back unchanged, so the byte order does not matter
	}
}

UdpTracker::UdpTracker(const std::string& url) : url(url)
{
}

bool UdpTracker::ParseUrl()
{
	const std::string prefix = "udp://";
	if (url.compare(0, prefix.size(), prefix) != 0)
		return false;

	// Keep only "host:port"
	const size_t end = url.find('/', prefix.size());
	const std::string address = url.substr(prefix.size(), end == std::string::npos ? end : end - prefix.size());

	const size_t colon = address.rfind(':');
	if (colon == std::string::npos || colon == 0)
		return false;

	host = address.substr(0, colon);
	port = address.substr(colon + 1);
	if (port.empty() || port.size() > 5 || port.find_first_not_of("0123456789") != std::string::npos)
		return false;

	const int number = std::stoi(port);
	return number > 0 && number <= 65535;
}

std::optional<AnnounceResponse> UdpTracker::Announce(const AnnounceRequest& request)
{
	// Printed first, so every error message below continues this line
	std::cout << "UDP tracker " << url << ": " << std::flush;

	if (!ParseUrl())
	{
		std::cout << "invalid address." << std::endl;
		return std::nullopt;
	}
	if (request.infoHash.size() != 20 || request.peerId.size() != 20)
	{
		std::cout << "info hash or peer id is not 20 bytes." << std::endl;
		return std::nullopt;
	}

	WinsockSession winsock; // created before the socket, so it is cleaned up after it
	if (!winsock.started)
	{
		std::cout << "WSAStartup failed." << std::endl;
		return std::nullopt;
	}

	UdpSocket udp;
	if (udp.handle == INVALID_SOCKET)
	{
		std::cout << "socket() failed, error: " << WSAGetLastError() << std::endl;
		return std::nullopt;
	}
	if (!ConnectSocket(udp.handle, host, port))
		return std::nullopt;

	const auto connectionId = RequestConnectionId(udp.handle);
	if (!connectionId)
		return std::nullopt;

	// Step 2: announce ourselves and receive the peers
	const uint32_t transactionId = RandomNumber();

	AnnouncePacket packet = {};
	packet.connectionId = *connectionId;
	packet.action = htonl(ACTION_ANNOUNCE);
	packet.transactionId = htonl(transactionId);
	std::memcpy(packet.infoHash, request.infoHash.data(), sizeof(packet.infoHash));
	std::memcpy(packet.peerId, request.peerId.data(), sizeof(packet.peerId));
	packet.downloaded = htonll(request.downloaded);
	packet.left = htonll(request.left);
	packet.uploaded = htonll(request.uploaded);
	packet.event = htonl(EVENT_STARTED);
	packet.key = htonl(RandomNumber());
	packet.maxPeers = htonl(request.maxPeers);
	packet.port = htons(request.port);

	const auto data = Exchange(udp.handle, &packet, sizeof(packet), ACTION_ANNOUNCE, transactionId, sizeof(AnnounceReply));
	if (!data)
		return std::nullopt;

	AnnounceReply reply;
	std::memcpy(&reply, data->data(), sizeof(reply));

	AnnounceResponse response;
	response.interval = ntohl(reply.interval);
	response.leechers = ntohl(reply.leechers);
	response.seeders = ntohl(reply.seeders);

	// A tracker may send more peers than we asked for, so the limit is checked here too
	for (size_t offset = sizeof(reply);
		offset + PEER_SIZE <= data->size() && response.peers.size() < request.maxPeers;
		offset += PEER_SIZE)
	{
		unsigned char bytes[PEER_SIZE];
		std::memcpy(bytes, data->data() + offset, PEER_SIZE);

		PeerAddress peer;
		peer.ip = std::to_string(bytes[0]) + "." + std::to_string(bytes[1]) + "."
			+ std::to_string(bytes[2]) + "." + std::to_string(bytes[3]);
		peer.port = static_cast<uint16_t>((bytes[4] << 8) | bytes[5]);
		if (peer.port != 0)
			response.peers.push_back(peer);
	}

	std::cout << response.peers.size() << " peers received (" << response.seeders << " seeders, "
		<< response.leechers << " leechers in total)." << std::endl;
	return response;
}
