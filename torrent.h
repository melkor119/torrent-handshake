#pragma once

#include "bencode.h"
#include "peer.h"
#include <curl/curl.h>
#include <regex>



struct File
{
	File(const std::string& path, const std::string& size) : path(path), size(stoll(size)) {}


	std::string path;
	int64_t size;
};


class Torrent;

class Tracker
{
public:
	enum class Event
	{
		Started,
		Paused,
		Stopped
	} t_event;

	enum class Type
	{
		udp,
		http,
		other
	} t_type;

	
	
	std::string t_port, t_response;
	std::vector<Peer> peers;
	bool t_status;
	float t_interval;


	Tracker(const std::string& address, Type type) : t_address(address), t_type(type), t_status(true)
	{ 
		t_event = Event::Started; 
		GetPort();
	}

	void Update(Torrent& torrent, const std::string& id, std::string& port);
	void Update(Torrent& torrent, const std::string& id);
	std::string GetEventName(Event e)
	{
		switch (e)
		{
		case Event::Started:
			return "started";
			break;
		case Event::Paused:
			return "paused";
			break;
		case Event::Stopped:
			return "stopped";
			break;
		}
	}

private:
	void GETRequest(std::string& URL);
	void CheckTrackerResponse(Parser& parser);
	void GetPort();
	std::string t_address;
};

class Torrent : public Parser
{
public:
	

	std::string name;
	bool isPrivate;
	std::vector<File> files; std::vector<Tracker> trackers;
	std::string downloadDirectory;
	std::string SHA1oIHash;

	int32_t blockSize, pieceSize, totalSize;
	size_t uploaded, downloaded, left;

	Torrent()
	{
		this->readFile(this->getPath());
		std::cout << "Parsing torrent file.." << std::endl;
		GetInfoFromTorrent();
		logger->log(Logger::LogType::INFO, std::format("Opened torrent file: {0}", this->name));
		uploaded = 0, downloaded = 0, left = 0;
	}

	~Torrent()
	{
		logger->log(Logger::LogType::INFO, "Closed torrent file.");
	}

	void UpdateAllTrackers();


private:
	void GetInfoFromTorrent();
	
};

