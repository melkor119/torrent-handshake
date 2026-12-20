#include "bencode.h"

size_t count_y = 1;

void PrintAt(int x, int y, std::string& str) noexcept
{

	HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
	COORD pos = { static_cast<SHORT>(x), static_cast<SHORT>(y) };
	SetConsoleCursorPosition(hConsole, pos);
	std::cout << str << std::endl;
}

void Parser::addString(const std::string& ref)
{
	for (char c : ref)
		ProcessChar(c);
	if (counter != 0)
	{
		logger->log(Logger::LogType::WARNING, std::format("The string must have been {0} bytes but it ended at {1} bytes", temp, counter));
		m_data.push_back(BData(m_string, BData::Type::String));
		Reset();
		Fill();
	}
}


void Parser::GetHash() noexcept
{
	for (auto it = m_data.begin(); it != m_data.end(); ++it) {
		if (it->b_data == "pieces") {
			auto next = std::next(it);
			if (next != m_data.end()) {
				m_hash = next->b_data;
			}
			break;
		}
	}
}

void Parser::printData() noexcept
{
	GetHash();
	size_t count_x = 0;
	for (auto it = m_data.begin(); it != m_data.end(); it++, count_y++)
	{
		if (it->b_type == BData::Type::Dict)
			count_x++;
		else if (it->b_type == BData::Type::End && it->b_data == "]")
			count_x--;
		if (it->b_type != BData::Type::Dict)
			PrintAt(count_x, count_y, it->b_data);
		else
			PrintAt(count_x - 1, count_y, it->b_data);
		if (it->b_data == "pieces")
		{
			std::cout << "Do you want to print SHA-1 hashes of pieces? Y/N" << std::endl;
			count_y++;
			char a; std::cin >> a; a = std::toupper(a); std::cout << std::endl;
			count_y++;
			if (a == 'Y')
				printPieces();
			it++;			
		}
	}
}

void Parser::printPieces()
{
	constexpr size_t SHA1_HASH_SIZE = 20;
	if (m_hash.size() % 20 != 0)
	{
		throw Exception("Total hash is not a power of 20.");
		return;
	}
	else
	{
		size_t hashAmount = m_hash.size() / SHA1_HASH_SIZE;
		for (size_t i = 0; i < hashAmount; i++)
		{
			std::string hash = m_hash.substr(i * SHA1_HASH_SIZE, SHA1_HASH_SIZE);
			std::cout << "Pieces " << i + 1 << ":\t" << toHex(hash) << std::endl;
			Sleep(100);
		}
	}
}

std::string Parser::GetSHA1oIHash()
{
	CryptoPP::SHA1 SHA1;
	std::string msg = encodeInfoHash(m_data);
	if (msg.empty())
		throw Exception("The torrent file has no info dictionary.");
	std::string digest;
	SHA1.Update((const byte*)msg.data(), msg.size());
	digest.resize(SHA1.DigestSize());
	
	SHA1.Final((byte*)digest.data());
	//Returns SHA-1 Hash, need to format to hex	
	if (digest.size() != 20)
		throw Exception("Failed to generate SHA1 hash of the torrent info dict.");
	return digest;
}

void Parser::readFile(const std::filesystem::path& path)
{
	std::ifstream fileIn(path, std::ios::binary);
	if (!fileIn.is_open())
		throw Exception("File could not be opened!");
	fileIn.seekg(0, std::ios::end);
	size_t fileSize = fileIn.tellg();
	fileIn.seekg(0, std::ios::beg);
	std::string fileData(fileSize, '\0');
	fileIn.read(fileData.data(), fileSize);
	addString(fileData);

	// A complete torrent file is one dictionary with every list and dictionary closed
	if (m_data.empty() || m_data.front().b_type != BData::Type::Dict || ldcount != 0 || m_state != State::ReadyForData)
		throw Exception("Not a valid torrent file, or the file is incomplete.");
}


const std::filesystem::path Parser::getPath()
{
	char buff[MAX_PATH] = {};
	std::filesystem::path path;
	OPENFILENAMEA OPFA = {
		.lStructSize = sizeof(OPENFILENAMEA),
		.hwndOwner = NULL,
		.lpstrFilter = "Torrent Files (*.torrent)\0*.torrent\0\0",
		.lpstrFile = buff,
		.nMaxFile = MAX_PATH,
		.Flags = OFN_FILEMUSTEXIST & OFN_READONLY,
		.lpstrDefExt = "torrent" };

	if (GetOpenFileNameA(&OPFA))
		path = buff;

	else
	{
		std::cout << "Couldn't retrieve path with error code: " << std::hex << CommDlgExtendedError() << std::endl;
		throw Exception("Failed to return file path.");
	}
	return path;
}

std::string Parser::encodeInfoHash(const std::vector<Parser::BData>& vec)
{
	size_t temp = 0;
	std::string BEncode_data;
	for (auto it = vec.begin(); it != vec.end(); it++)
	{
		if (it->b_data == "info")
		{
			auto next = std::next(it);
			if (next->b_type == Parser::BData::Type::Dict)
			{
				it++;
				temp = it->id;
				BEncode_data += bEncode(it->b_data, it->b_type);
				it++;
				for (; it->id != temp; it++)
				{
					BEncode_data += bEncode(it->b_data, it->b_type);
				}
				BEncode_data += bEncode(it->b_data, it->b_type);
				break;
			}
		}
	}
	return BEncode_data;
}

std::string Parser::bEncode(const std::string& ref, BData::Type t) noexcept
{
	// Works only for my own format
	if (ref == "[")
		return "d";
	else if (ref == "{")
		return "l";
	else if (ref == "]" || ref == "}")
		return "e";
	else  if (t == BData::Type::String)
	{
		std::ostringstream oss;
		oss << std::to_string(ref.size()) << ":" << ref;
		return oss.str();
	}
	else if (t == BData::Type::Int)
	{
		return "i" + ref + "e";
	}
}

void Parser::Fill() noexcept
{
	for (auto it = m_data.rbegin(); it != m_data.rend(); it++)
	{
		if (it->b_type == BData::Type::Dict && it->id == ldcount)
		{
			m_data.push_back(BData("]", BData::Type::End, ldcount));
			ldcount--;
			break;
		}
		else if (it->b_type == BData::Type::List && it->id == ldcount)
		{
			m_data.push_back(BData("}", BData::Type::End, ldcount));
			ldcount--;
			break;
		}
	}
}

void Parser::ProcessChar(const char& c)
{
	

	switch (m_state)
	{
	case State::ReadyForData:
	{
		switch (c)
		{
		case 'i':
			m_state = State::Int;
			break;
		case 'd':
			m_state = State::Dict;
			ldcount++;
			m_data.push_back(BData("[", BData::Type::Dict, ldcount));
			break;
		case 'l':
			m_state = State::List;
			ldcount++;
			m_data.push_back(BData("{", BData::Type::List, ldcount));
			break;
		case 'e':
			Fill();
			break;
		default:
			if (c >= -1 && c <= 255)
			{
				if (isdigit(c))
				{
					m_state = State::Length;
					temp += c;
				}
			}
		}
		break;
	}
	case State::Int:
	{
		switch (c)
		{
		case 'e':
			m_data.push_back(BData(m_int, BData::Type::Int));
			m_state = State::ReadyForData;
			m_int = "";
			break;
		case '-':
			m_int += c;
			break;
		default:
			if (isdigit(c))
				m_int += c;
			break;
		}
		break;
	}
	case State::Dict:
	{
		switch (c)
		{
		case 'i':
			m_state = State::Int;
			break;
		case 'e':
			Fill();
			m_state = State::ReadyForData;
			break;
		case 'd':
			ldcount++;
			m_data.push_back(BData("[", BData::Type::Dict, ldcount));
			m_state = State::ReadyForData;
			break;
		case 'l':
			ldcount++;
			m_data.push_back(BData("{", BData::Type::List, ldcount));
			m_state = State::ReadyForData;
			break;
		default:
			if (isdigit(c))
			{
				m_state = State::Length;
				temp = c;
				break;
			}
		}
		break;
	}
	case State::List:
	{
		switch (c)
		{
		case 'i':
			m_state = State::Int;
			break;
		case 'e':
			Fill();
			m_state = State::ReadyForData;
			break;
		case 'd':
			ldcount++;
			m_data.push_back(BData("[", BData::Type::Dict, ldcount));
			m_state = State::ReadyForData;
			break;
		case 'l':
			ldcount++;
			m_data.push_back(BData("{", BData::Type::List, ldcount));
			m_state = State::ReadyForData;
			break;
		default:
			if (isdigit(c))
			{
				m_state = State::Length;
				temp = c;
				break;
			}
		}
		break;
	}
	case State::Str:
	{
		m_string += c;
		counter++;

		if (counter == std::stoi(temp))
		{
			m_data.push_back(BData(m_string, BData::Type::String));
			m_state = State::ReadyForData;
			Reset();
		}
		break;
	}
	case State::Length:
	{
		if (isdigit(c))
		{
			temp += c;
			break;
		}
		else if (c == ':')
		{
			if (std::stoi(temp) == 0)
			{
				// "0:" is an empty string, there are no characters to read
				m_data.push_back(BData("", BData::Type::String));
				m_state = State::ReadyForData;
				Reset();
			}
			else
				m_state = State::Str;
			break;
		}
	}
	}

}