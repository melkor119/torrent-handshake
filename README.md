# torrent-handshake

A BitTorrent metadata parser and peer handshake client for Windows, written in C++20.

It opens a `.torrent` file, calculates its info hash, asks the HTTP and UDP trackers for peers, and performs the BitTorrent handshake with each peer over raw TCP sockets. It does not download files yet.

## Features

- Bencode parser written from scratch as a state machine
- Info hash calculation (SHA-1 of the `info` dictionary)
- HTTP tracker requests with compact peer lists
- UDP tracker protocol (BEP 15) with retries and reply validation
- BitTorrent handshake over Winsock, checking the protocol name and info hash of the reply
- Text report with the files, trackers and peers

The handshake has been tested against qBittorrent.

## Example output

```
Parsing torrent file..

Name:       ubuntu.iso
Info hash:  D08C3354226EFB49EEC6A5ED40918FAB7F39D79E
Total size: 1234 bytes
Trackers:   1
Files:      1
  ubuntu.iso (1234 bytes)

Received response.
Client connect is OK.
Client can start sending and receiving data
Handshake verified.

Peers received: 1
```

(Output for a small test file, not a real Ubuntu image.)

## Dependencies

| Library | Used for |
|---|---|
| [libcurl](https://curl.se/libcurl/) | HTTP and HTTPS tracker requests |
| [Crypto++](https://cryptopp.com/) | SHA-1 for the info hash |

Both are installed by vcpkg from `vcpkg.json`. The program also uses Windows libraries that come with the system: Winsock (`Ws2_32`) for TCP and UDP, and the common dialogs (`Comdlg32`) for opening a torrent and saving the report.

## Building

Requirements: Windows, Visual Studio 2022 with the C++ CMake tools, and [vcpkg](https://github.com/microsoft/vcpkg).

1. Set the `VCPKG_ROOT` environment variable to your vcpkg folder.
2. Open the project folder in Visual Studio.
3. Select the `vcpkg` configure preset, then build and run `torrent-handshake.exe`.

vcpkg installs the libraries listed in `vcpkg.json`.

## Project structure

| File | Purpose |
|---|---|
| `main.cpp` | Program flow and error handling |
| `bencode` | Bencode parser and info hash |
| `torrent` | Torrent information and tracker requests |
| `udp_tracker` | UDP tracker protocol |
| `peer`, `network` | Peer connections and the handshake |
| `report` | Save dialog and text report |
| `logger.h` | Writes `torrent-handshake.log` |

## Limitations

- No piece downloading or uploading
- Outgoing IPv4 connections only, with no encryption
- Peers are contacted one at a time
- For files inside subfolders, only the first folder name is shown
