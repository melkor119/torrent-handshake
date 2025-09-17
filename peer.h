#pragma once

#include <string>


class Peer
{
public:
	Peer(const std::string& ref, uint16_t& portid) : peerip(ref), portid(portid) {}
	

private:
	std::string peerip;
	uint16_t portid;


};

