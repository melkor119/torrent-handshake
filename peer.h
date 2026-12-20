#pragma once

#include "logger.h"

#include "network.h"
#include <string>
#include <memory>
#include <thread>

class Torrent;

class Peer
{
public:
	
	Peer(const std::string& ref, uint16_t& portid, Torrent* torrent) : peerip(ref), portid(portid), torrentptr(torrent) 
	{
		if (torrent)
		{
			logger->log(Logger::LogType::INFO, "Initializing TCP connection with: " + peerip);
			ConnectToPeer();
		}
	}
	void ConnectToPeer();
	std::string GetAddress() const { return peerip + ":" + std::to_string(portid); }
	

private:

	Logger* logger = Logger::Get();
	std::string peerip;
	uint16_t portid;
	Torrent* torrentptr;

};

