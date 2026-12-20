#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// Everything a tracker needs to know about us
struct AnnounceRequest
{
	std::string infoHash; // 20 raw bytes
	std::string peerId;   // 20 bytes
	uint64_t downloaded = 0;
	uint64_t left = 0;
	uint64_t uploaded = 0;
	uint16_t port = 0;
	uint32_t maxPeers = 50;
};

struct PeerAddress
{
	std::string ip;
	uint16_t port = 0;
};

struct AnnounceResponse
{
	uint32_t interval = 0; // seconds to wait before the next announce
	uint32_t leechers = 0;
	uint32_t seeders = 0;
	std::vector<PeerAddress> peers;
};

// Talks to one UDP tracker (BEP 15). It knows nothing about Torrent or Tracker.
class UdpTracker
{
public:
	// url looks like "udp://host:port" or "udp://host:port/announce"
	explicit UdpTracker(const std::string& url);

	// Returns nothing if the tracker fails, the reason is printed to the console
	std::optional<AnnounceResponse> Announce(const AnnounceRequest& request);

private:
	bool ParseUrl();

	std::string url;
	std::string host;
	std::string port;
};
