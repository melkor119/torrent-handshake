#define TYPE it->b_type
#define DATA it->b_data


#include "torrent.h"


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
		it->Update(*this, "76433642664923430920");
	}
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
					if (DATA.find("/announce") != std::string::npos)
					{
						if (DATA.find("http") != std::string::npos)
							trackers.push_back(Tracker(DATA, Tracker::Type::http));
						else if (DATA.find("udp") != std::string::npos)
							trackers.push_back(Tracker(DATA, Tracker::Type::udp));
						else
							trackers.push_back(Tracker(DATA, Tracker::Type::other));
					}
				}
				it--;
			}
			else if (DATA == "announce")
			{
				it++;
				if (DATA.find("http") != std::string::npos)
					trackers.push_back(Tracker(DATA, Tracker::Type::http));
				else if (DATA.find("udp") != std::string::npos)
					trackers.push_back(Tracker(DATA, Tracker::Type::udp));
				else
					trackers.push_back(Tracker(DATA, Tracker::Type::other));
			}			
		}			
	}

	for (auto it = m_data.begin(); it != m_data.end(); it++)
	{
		if (DATA == "length")
		{
			it++;
			std::string temp = DATA;
			std::advance(it, 3);
			if (DATA == "MD5")
			{
				it++; files.push_back(File(DATA, temp));
			}
			else
				files.push_back(File(DATA, temp));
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
		else
			this->name = "No name found";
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


void Tracker::GETRequest(std::string& URL)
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
		t_response = response.receivedData;
		std::cout << "Received response." << std::endl;
		Parser resp;
		resp.addString(t_response);
		CheckTrackerResponse(resp);
	}
	
	free(response.receivedData);
	curl_easy_cleanup(curl);
}

void Tracker::CheckTrackerResponse(Parser& parser)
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

				uint16_t portid = (peersInfo[i + 4] << 8) | peersInfo[i + 5];

				std::ostringstream oss;
				oss << (int)ip1 << "." << (int)ip2 << "."
					<< (int)ip3 << "." << (int)ip4;
				std::string peerip = oss.str();
				peers.push_back(Peer(peerip, portid));
			}
		}
	}
}

void Tracker::Update(Torrent& torrent, const std::string& id, std::string& port)
{
	std::string SHA1 = torrent.GetSHA1oIHash();
	char* URLSafeIHash = curl_easy_escape(NULL, SHA1.data(), SHA1.size());

	std::string URL = std::format("{0}?info_hash={1}&peer_id={2}&port={3}&uploaded={4}&downloaded={5}&left={6}&event={7}&compact=1",
		t_address, URLSafeIHash, id, port, torrent.uploaded, torrent.downloaded, torrent.left, GetEventName(t_event));
	if (t_type == Type::http)
		GETRequest(URL);
	else if (t_type == Type::udp)
		std::cout << "UDP connection is not implemented yet.." << std::endl;
	curl_free(URLSafeIHash);
}

void Tracker::Update(Torrent& torrent, const std::string& id)
{
	std::string SHA1 = torrent.GetSHA1oIHash();
	char* URLSafeIHash = curl_easy_escape(NULL, SHA1.data(), SHA1.size());

	std::string URL = std::format("{0}?info_hash={1}&peer_id={2}&port={3}&uploaded={4}&downloaded={5}&left={6}&event={7}&compact=1",
		t_address, URLSafeIHash, id, t_port, torrent.uploaded, torrent.downloaded, torrent.left, GetEventName(t_event));
	if (t_type == Type::http)
		GETRequest(URL);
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

