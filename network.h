#pragma once


#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include <format>


#pragma comment(lib, "Ws2_32.lib")


class Network
{
public:

	int InitServer();
	int InitClient(const std::string& serverip, uint16_t& portid, const std::string& infohash, const std::string& peerid);

private:



};