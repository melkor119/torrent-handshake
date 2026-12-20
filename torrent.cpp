#define TYPE it->b_type
#define DATA it->b_data


#include "torrent.h"
#include "udp_tracker.h"


struct Response
{
	char* receivedData;
	size_t size;	
};

size_t WriteFunction(char* ptr, size_t size, size_t nmemb, void* userdata)
{
	size_t realsize = size * nmemb;
	Response* response = (Response*)userdata;
	char* pointer = (char*)realloc(response->receivedData, response->size + realsize + 1);
	if (!pointer)
		return CURL_WRITEFUNC_ERROR;

	response->receivedData = pointer;
	memcpy(&(response->receivedData[response->size]), ptr, realsize);
	response->size += realsize;
	response->receivedData[response->size] = 0;
	return realsize;
}

void Torrent::UpdateAllTrackers()
{
	for (auto it = trackers.begin(); it != trackers.end(); it++)
	{
		it->Update(*this, "-AZ2060-abcdefghijkl", "55555");
	}
}

// Adds a tracker unless the same address is already in the list
void Torrent::AddTracker(const std::string& address)
{
	for (const Tracker& tracker : trackers)
		if (tracker.GetAddress() == address)
			return;

	if (address.find("http") != std::string::npos)
		trackers.push_back(Tracker(address, Tracker::Type::http));
	else if (address.find("udp") != std::string::npos)
		trackers.push_back(Tracker(address, Tracker::Type::udp));
	else
		trackers.push_back(Tracker(address, Tracker::Type::other));
}

void Torrent::GetInfoFromTorrent()
{

	for (auto it = m_data.begin(); it != m_data.end(); it++)
	{
		if (TYPE == BData::Type::String)
		{
			if (DATA == "announce-list")
			{
				for (; it != m_data.end(); it++)
				{
					if (DATA.find("/announce") != std::string::npos || DATA.rfind("udp://", 0) == 0)
					{
						AddTracker(DATA);
					}
				}
				it--;
			}
			else if (DATA == "announce")
			{
				it++;
				AddTracker(DATA);
			}			
		}			
	}

	for (auto it = m_data.begin(); it != m_data.end(); it++)
	{
		if (DATA == "length")
		{
			it++;
			std::string temp = DATA;
			auto key = std::next(it);
			if (m_data.end() - key > 2 && key->b_data == "md5sum")
				key += 2; // skip the optional md5sum key and its value

			if (m_data.end() - key > 2 && key->b_data == "path")
			{
				// multi-file torrent: "path", list start, first path element
				it = key + 2;
				files.push_back(File(DATA, temp));
			}
			else if (m_data.end() - key > 1 && key->b_data == "name")
			{
				// single-file torrent: "name" holds the file name
				// "it" is not moved, so the "name" check below still runs
				files.push_back(File(std::next(key)->b_data, temp));
			}
		}	
		if (DATA == "pieces")
		{
			it++; 
			this->totalSize = it->b_data.size() / 20;
		}
		if (DATA == "name")
		{
			it++; this->name = DATA;
		}
		if (DATA == "private")
		{
			it++; this->isPrivate = stoi(DATA);
		}
		if (DATA == "piece length")
		{
			it++; this->pieceSize = std::stoll(DATA);
		}
	}



}

void Torrent::AddPeer(std::string& ip, uint16_t& portid, Torrent* torrent)
{
	peers.push_back(Peer(ip, portid, torrent));
}


void Tracker::GETRequest(std::string& URL, Torrent& torrent)
{
	CURL* curl = curl_easy_init();
	if (!curl)
		throw Exception("Curl initialization failed!");
	Response response;
	response.receivedData = (char*)malloc(1);
	response.size = 0;
    curl_easy_setopt(curl, CURLOPT_URL, URL.data());
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteFunction);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA,(void*) &response);

	CURLcode result = curl_easy_perform(curl);
	if (result != CURLE_OK)
	{
		std::cout << "Error: " << curl_easy_strerror(result) << std::endl;
		t_status = false;
		free(response.receivedData);
		return;
	}
	if (response.receivedData)
	{
		t_response.assign(response.receivedData, response.size);
		std::cout << "Received response." << std::endl;
		try
		{
			// A real reply is a bencoded dictionary, anything else is usually a web page
			if (t_response.empty() || t_response[0] != 'd')
				throw Exception("the reply is not bencoded.");

			Parser resp;
			resp.addString(t_response);
			CheckTrackerResponse(resp, torrent);
		}
		catch (const std::exception& e)
		{
			std::cout << "Bad reply from " << t_address << ": " << e.what() << std::endl;
			t_status = false;
		}
	}
	
	free(response.receivedData);
	curl_easy_cleanup(curl);
}

void Tracker::UDPRequest(Torrent& torrent, const std::string& id, const std::string& port)
{
	AnnounceRequest request;
	request.infoHash = torrent.GetSHA1oIHash();
	request.peerId = id;
	request.downloaded = torrent.downloaded;
	request.left = torrent.left;
	request.uploaded = torrent.uploaded;
	request.port = static_cast<uint16_t>(std::stoi(port));

	UdpTracker tracker(t_address);
	auto response = tracker.Announce(request);
	if (!response)
	{
		t_status = false;
		return;
	}

	t_interval = static_cast<float>(response->interval);
	for (PeerAddress& peer : response->peers)
		torrent.AddPeer(peer.ip, peer.port, &torrent);
}

void Tracker::CheckTrackerResponse(Parser& parser, Torrent& torrent)
{
	auto vec = parser.GetDataContainer();
	for (auto it = vec->begin(); it != vec->end(); it++)
	{
		if (it->b_data == "interval")
		{
			it++;
			t_interval = stoi(it->b_data);
		}
		if (it->b_data == "peers")
		{
			it++;
			std::string peersInfo = it->b_data;
			for (size_t i = 0; i < peersInfo.size() && peersInfo.size() - i >= 6; i += 6)
			{
				uint8_t ip1 = (uint8_t)peersInfo[i];
				uint8_t ip2 = (uint8_t)peersInfo[i+1];
				uint8_t ip3 = (uint8_t)peersInfo[i+2];
				uint8_t ip4 = (uint8_t)peersInfo[i+3];

				uint16_t portid = static_cast<uint16_t>(((uint8_t)peersInfo[i + 4] << 8) | (uint8_t)peersInfo[i + 5]);

				std::ostringstream oss;
				oss << (int)ip1 << "." << (int)ip2 << "."
					<< (int)ip3 << "." << (int)ip4;
				std::string peerip = oss.str();
				torrent.AddPeer(peerip, portid, &torrent);
			}
		}
	}
}

void Tracker::Update(Torrent& torrent, const std::string& id, const std::string& port)
{
	std::string SHA1 = torrent.GetSHA1oIHash();
	char* URLSafeIHash = curl_easy_escape(NULL, SHA1.data(), SHA1.size());
	
	std::string URL = std::format("{0}?info_hash={1}&peer_id={2}&port={3}&uploaded={4}&downloaded={5}&left={6}&event={7}&compact=1",
		t_address, URLSafeIHash, id, port, torrent.uploaded, torrent.downloaded, torrent.left, GetEventName(t_event));
	if (t_type == Type::http)
		GETRequest(URL, torrent);
	else if (t_type == Type::udp)
		UDPRequest(torrent, id, port);
	curl_free(URLSafeIHash);
}

void Tracker::Update(Torrent& torrent, const std::string& id)
{
	std::string SHA1 = torrent.GetSHA1oIHash();
	char* URLSafeIHash = curl_easy_escape(NULL, SHA1.data(), SHA1.size());

	std::string URL = std::format("{0}?info_hash={1}&peer_id={2}&port={3}&uploaded={4}&downloaded={5}&left={6}&event={7}&compact=1",
		t_address, URLSafeIHash, id, t_port, torrent.uploaded, torrent.downloaded, torrent.left, GetEventName(t_event));
	if (t_type == Type::http)
		GETRequest(URL, torrent);
	else if (t_type == Type::udp)
		std::cout << "UDP connection is not implemented yet.." << std::endl;
	curl_free(URLSafeIHash);
}

void Tracker::GetPort()
{
	std::regex pattern("[:](\\d+)");
	std::smatch match;

	std::sregex_iterator it(t_address.begin(), t_address.end(), pattern);
	std::sregex_iterator end;
	while (it != end)
	{
		match = *it;
		t_port = match[1];
		it++;	
	}

}





