#pragma once

#include "logger.h"

#include <fstream>
#include <filesystem>	
#include <stdexcept>
#include <cryptopp/sha.h>

void PrintAt(int x, int y, std::string& str) noexcept;




class Exception : public std::runtime_error
{
public:
	using runtime_error::runtime_error;

};

class Parser
{
public:
	struct BData
	{
		enum class Type
		{
			Int,
			String,
			Dict,
			List,
			End
		} b_type;
		std::string b_data;
		size_t id = 0;
		BData(const std::string& str, Type t)
		{
			b_data = str;
			b_type = t;
		}
		BData(const std::string& str, Type t, size_t cond)
		{
			b_data = str;
			b_type = t;
			id = cond;
		}
	};
	void readFile(const std::filesystem::path& path);
	void addString(const std::string& ref);
	void printData() noexcept;
	void printPieces();
	std::string GetSHA1oIHash();
	std::string encodeInfoHash(const std::vector<BData>& vec);
	std::vector<BData>* GetDataContainer()
	{
		return &m_data;
	}
	

	const std::filesystem::path getPath();
	std::string bEncode(const std::string& ref, BData::Type t) noexcept;
	inline std::string toHex(const std::string& bin)
	{
		std::ostringstream oss;
		for (unsigned char c : bin)
			oss << std::hex << std::setw(2) << std::setfill('0') << std::uppercase << static_cast<int>(c);
		return oss.str();
	}
	enum class State
	{
		ReadyForData,
		Int,
		Str,
		List,
		Dict,
		Length
	};

protected:
	std::vector<BData> m_data;
	Logger* logger = Logger::Get();
private:

	State m_state = State::ReadyForData;
	void ProcessChar(const char& c);
	void GetHash() noexcept;
	void Fill() noexcept;

	
	inline void Reset()
	{
		counter = 0; temp.clear(); m_string.clear();
	}
	std::string m_int, m_string, temp, m_hash, info_hash; size_t counter = 0, ldcount = 0;

};


