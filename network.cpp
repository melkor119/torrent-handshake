	#include "network.h"
#include <sstream>
#include <iomanip>
#include <iostream>	

int Network::InitServer()
{
	WSAData wsadata;
	int wsaerr = WSAStartup(MAKEWORD(2, 2), &wsadata);
	if (wsaerr != 0)
	{
		std::cout << "WSAStartup failed with error: " << wsaerr << std::endl;
		return -1;
	}

	SOCKET serverSocket = INVALID_SOCKET;
	serverSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);	
	if (serverSocket == INVALID_SOCKET)
	{
		std::cout << "Error occurred socket(): " << WSAGetLastError() << std::endl;
		WSACleanup();
		return -1;
	}
	
	
	sockaddr_in s_address;
	s_address.sin_family = AF_INET;
	InetPton(AF_INET, "127.0.0.1", &s_address.sin_addr);
	s_address.sin_port = htons(55555);
	if (bind(serverSocket, (sockaddr*)&s_address, sizeof(s_address)) == SOCKET_ERROR)
	{
		std::cout << "Error occurred binding the socket: " << WSAGetLastError() << std::endl;
		closesocket(serverSocket);	
		WSACleanup();
		return -1;
	}

	if (listen(serverSocket, 1) == SOCKET_ERROR)
		std::cout << "listen() failed with error code: " << WSAGetLastError() << std::endl;
	else
		std::cout << "listen() is OK." << std::endl;
	SOCKET acceptSocket;
	acceptSocket = accept(serverSocket, NULL, NULL);
	if (acceptSocket == INVALID_SOCKET)
	{
		std::cout << "accept() failed " << WSAGetLastError() << std::endl;
		WSACleanup();
		return -1;
	}

	char receiveBuffer[200] = "";
	int byteCount = recv(acceptSocket, receiveBuffer, 200, 0);
	if (byteCount < 0)
	{
		std::cout << "Client error: " << WSAGetLastError() << std::endl;
		return -1;
	}

	if (byteCount == 68)
	{

		std::ostringstream oss;
		for (unsigned char c : receiveBuffer)
			oss << std::hex << std::setw(2) << std::setfill('0') << std::uppercase << static_cast<int>(c);
	std::cout << oss.str();
	}

	WSACleanup();
	return 0;
}

// Like connect(), but gives up after the given number of seconds.
// Returns 0 on success, otherwise the Winsock error code.
static int ConnectWithTimeout(SOCKET socket, const sockaddr_in& address, long seconds)
{
	u_long nonBlocking = 1;
	if (ioctlsocket(socket, FIONBIO, &nonBlocking) == SOCKET_ERROR)
		return WSAGetLastError();

	if (connect(socket, (const sockaddr*)&address, sizeof(address)) == SOCKET_ERROR)
	{
		const int error = WSAGetLastError();
		if (error != WSAEWOULDBLOCK) // WSAEWOULDBLOCK = still connecting
			return error;

		fd_set connected, failed;
		FD_ZERO(&connected);
		FD_SET(socket, &connected);
		FD_ZERO(&failed);
		FD_SET(socket, &failed); // Windows reports a failed connection here

		timeval timeout = { seconds, 0 };
		const int ready = select(static_cast<int>(socket) + 1, NULL, &connected, &failed, &timeout);
		if (ready == 0)
			return WSAETIMEDOUT;
		if (ready == SOCKET_ERROR)
			return WSAGetLastError();

		int result = 0;
		socklen_t size = sizeof(result);
		if (getsockopt(socket, SOL_SOCKET, SO_ERROR, (char*)&result, &size) == SOCKET_ERROR)
			return WSAGetLastError();
		if (result != 0)
			return result;
	}

	nonBlocking = 0; // send() and recv() should wait as before
	if (ioctlsocket(socket, FIONBIO, &nonBlocking) == SOCKET_ERROR)
		return WSAGetLastError();
	return 0;
}

int Network::InitClient(const std::string& serverip, uint16_t& portid, const std::string& infohash, const std::string& peerid) 
	{
		if (infohash.size() != 20 || peerid.size() != 20)
		{
			std::cout << "Infohash or peer id is not 20 bytes.." << std::endl;
			return -1;
		}

		Sleep(1000);

		WSAData wsadata;
		int wsaerr = WSAStartup(MAKEWORD(2, 2), &wsadata);
		if (wsaerr != 0)
		{
			std::cout << "WSA Startup failed with error: " << WSAGetLastError() << std::endl;
			WSACleanup();
			return -1;
		}

		SOCKET clientSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
		if (clientSocket == INVALID_SOCKET)
		{
			std::cout << "Error occurred socket(): " << WSAGetLastError() << std::endl;
			WSACleanup();
			return -1;
		}

		sockaddr_in clientService;
		clientService.sin_family = AF_INET;
		InetPton(AF_INET, serverip.data(), &clientService.sin_addr);
		// InetPton(AF_INET, "127.0.0.1", &clientService.sin_addr);
		clientService.sin_port = htons(portid);
		// clientService.sin_port = htons(55555);
		const int connectError = ConnectWithTimeout(clientSocket, clientService, 5);
		if (connectError != 0)
		{
			std::cout << "Client connect failed, error: " << connectError << std::endl;
			closesocket(clientSocket);
			WSACleanup();
			return -1;
		}
		else
		{
			std::cout << "Client connect is OK." << std::endl <<
				"Client can start sending and receiving data" << std::endl;
		}

		// Do not wait forever for a peer that connects but never answers
		DWORD receiveTimeout = 5000; // milliseconds
		setsockopt(clientSocket, SOL_SOCKET, SO_RCVTIMEO, (const char*)&receiveTimeout, sizeof(receiveTimeout));

		byte* buff = (byte*)malloc(68);
		if (!buff)
		{
			std::cout << "Failed to allocate memory" << std::endl;
			closesocket(clientSocket);
			WSACleanup();
			return -1;
		}
		buff[0] = (byte)19;
		byte reserved[8] = { 0 };
		memcpy_s(buff + 1, 19, "BitTorrent protocol", 19);
		memcpy_s(buff + 20, 8, reserved, 8);
		memcpy_s(buff + 28, 20, infohash.data(), 20);
		memcpy_s(buff + 48, 20, peerid.data(), 20);

		Sleep(100);

		int sbytecount = send(clientSocket, (const char*)buff, 68, 0);
		if (sbytecount == SOCKET_ERROR)
		{
			std::cout << "Client send error " << WSAGetLastError() << std::endl;
			closesocket(clientSocket);
			WSACleanup();
			free(buff);
			return -1;
		}
		char buffer[200];
		int receivedBytes = 0;
		while (receivedBytes < 68)
		{
			int rbytecount = recv(clientSocket, buffer + receivedBytes, 68-receivedBytes, 0);
			if (rbytecount == SOCKET_ERROR)
			{
				std::cout << "Receive error occurred: " << WSAGetLastError() << std::endl;
				closesocket(clientSocket);
				WSACleanup();
				free(buff);
				return -1;
			}
			if (rbytecount == 0)
			{
				std::cout << "Peer closed the connection before completing the handshake." << std::endl;
				closesocket(clientSocket);
				WSACleanup();
				free(buff);
				return -1;
			}

			receivedBytes += rbytecount;
		}

		// Handshake layout: [0] = 19, [1..19] protocol string, [20..27] reserved, [28..47] info hash, [48..67] peer id
		if (buffer[0] != 19 || memcmp(buffer + 1, "BitTorrent protocol", 19) != 0)
		{
			std::cout << "Handshake failed: peer does not speak the BitTorrent protocol." << std::endl;
			closesocket(clientSocket);
			WSACleanup();
			free(buff);
			return -1;
		}
		if (memcmp(buffer + 28, infohash.data(), 20) != 0)
		{
			std::cout << "Handshake failed: peer sent a different info hash." << std::endl;
			closesocket(clientSocket);
			WSACleanup();
			free(buff);
			return -1;
		}
		std::cout << "Handshake verified." << std::endl;

		closesocket(clientSocket);
		WSACleanup();
		free(buff);
		return 0;
	}

