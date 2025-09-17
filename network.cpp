#include "network.h"



int Network::InitServer()
{
	WSAData wsadata;
	int wsaerr = WSAStartup(MAKEWORD(2, 2), &wsadata);
	if (wsaerr != 0)
	{
		std::cout << "WSAStartup failed with error: " << wsaerr << std::endl;
		return -1;
	}
	else
		std::cout << "WSAStartup succeeded" << std::endl;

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
	bind(serverSocket, &s_address, sizeof(s_address));



	WSACleanup();
}