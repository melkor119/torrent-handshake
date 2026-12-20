#pragma once

#include "torrent.h"

#include <filesystem>
#include <optional>

// Opens a "Save As" dialog, returns nothing if the user cancels
std::optional<std::filesystem::path> AskReportPath();

bool WriteReport(const std::filesystem::path& path, Torrent& torrent);
