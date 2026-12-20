#include "report.h"

#include <cstdint>
#include <fstream>
#include <iostream>

std::optional<std::filesystem::path> AskReportPath()
{
	wchar_t buff[MAX_PATH] = L"torrent_report.txt"; // suggested file name
	OPENFILENAMEW dialog = {};
	dialog.lStructSize = sizeof(dialog);
	dialog.lpstrFilter = L"Text Files (*.txt)\0*.txt\0";
	dialog.lpstrFile = buff;
	dialog.nMaxFile = MAX_PATH;
	dialog.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT;
	dialog.lpstrDefExt = L"txt";

	if (GetSaveFileNameW(&dialog))
		return std::filesystem::path(buff);

	const DWORD error = CommDlgExtendedError();
	if (error == 0)
		std::cout << "Save cancelled." << std::endl;
	else
		std::cout << "Save dialog failed, error: " << error << std::endl;
	return std::nullopt;
}

bool WriteReport(const std::filesystem::path& path, Torrent& torrent)
{
	std::ofstream out(path, std::ios::binary);
	if (!out)
	{
		std::cout << "Failed to create the report file." << std::endl;
		return false;
	}

	int64_t totalBytes = 0;
	for (const File& file : torrent.files)
		totalBytes += file.size;

	out << "\xEF\xBB\xBF"; // UTF-8 BOM, torrent names are UTF-8
	out << "Name:       " << torrent.name << "\r\n"
		<< "Info hash:  " << torrent.toHex(torrent.GetSHA1oIHash()) << "\r\n"
		<< "Total size: " << totalBytes << " bytes\r\n";

	out << "\r\nFiles (" << torrent.files.size() << "):\r\n";
	for (const File& file : torrent.files)
		out << "  " << file.path << " (" << file.size << " bytes)\r\n";

	out << "\r\nTrackers (" << torrent.trackers.size() << "):\r\n";
	for (const Tracker& tracker : torrent.trackers)
		out << "  " << tracker.GetAddress() << "\r\n";

	out << "\r\nPeers received (" << torrent.peers.size() << "):\r\n";
	for (const Peer& peer : torrent.peers)
		out << "  " << peer.GetAddress() << "\r\n";

	out.close();
	if (!out)
	{
		std::cout << "Failed to write the report file." << std::endl;
		return false;
	}
	return true;
}
