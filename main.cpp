#include "torrent.h"
#include "report.h"

#include <cstdint>
#include <exception>
#include <iostream>

// The single Logger instance used by the whole program
Logger* Logger::instanceptr = new Logger();

static void PrintSummary(Torrent& torrent)
{
	int64_t totalBytes = 0;
	for (const File& file : torrent.files)
		totalBytes += file.size;

	std::cout << "\nName:       " << torrent.name
		<< "\nInfo hash:  " << torrent.toHex(torrent.GetSHA1oIHash())
		<< "\nTotal size: " << totalBytes << " bytes"
		<< "\nTrackers:   " << torrent.trackers.size()
		<< "\nFiles:      " << torrent.files.size() << '\n';

	for (const File& file : torrent.files)
		std::cout << "  " << file.path << " (" << file.size << " bytes)\n";

	std::cout << std::endl;
}

static void run()
{
	Torrent torrent; // opens the file dialog and parses the chosen file
	PrintSummary(torrent);

	// Asks every HTTP tracker for peers and attempts a handshake with each one
	torrent.UpdateAllTrackers();

	std::cout << "\nPeers received: " << torrent.peers.size() << std::endl;

	std::cout << "Select where to save the report." << std::endl;
	if (auto path = AskReportPath())
	{
		if (WriteReport(*path, torrent))
			std::cout << "Report saved." << std::endl;
	}
}

int main()
{
	try
	{
		run();
		return 0;
	}
	catch (const std::exception& e)
	{
		std::cerr << "Error: " << e.what() << std::endl;
		return 1;
	}
}