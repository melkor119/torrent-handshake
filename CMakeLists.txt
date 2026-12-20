# CMakeList.txt : CMake project for torrent-handshake, include source and define
# project specific logic here.
#
cmake_minimum_required (VERSION 3.8)

# Enable Hot Reload for MSVC compilers if supported.
if (POLICY CMP0141)
  cmake_policy(SET CMP0141 NEW)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>")
endif()

project ("torrent-handshake")

find_package(cryptopp CONFIG REQUIRED)
find_package(CURL CONFIG REQUIRED)


# Add source to this project's executable.
add_executable (torrent-handshake "main.cpp" "bencode.cpp" "bencode.h" "torrent.h" "torrent.cpp"  "logger.h" "peer.h" "peer.cpp" "network.h" "network.cpp" "report.h" "report.cpp" "udp_tracker.h" "udp_tracker.cpp")

target_link_libraries(torrent-handshake PRIVATE cryptopp::cryptopp)
target_link_libraries(torrent-handshake PRIVATE CURL::libcurl)

if (CMAKE_VERSION VERSION_GREATER 3.12)
  set_property(TARGET torrent-handshake PROPERTY CXX_STANDARD 20)
endif()

# TODO: Add tests and install targets if needed.
