#include "peer.h"
#include <curl/curl.h>
#include "torrent.h"
 


void Peer::ConnectToPeer()
{
	
	Network network;
	std::string SHA1 = Peer::torrentptr->GetSHA1oIHash();
	network.InitClient(this->peerip, this->portid, SHA1, "-AZ2060-abcdefghijkl");
}
