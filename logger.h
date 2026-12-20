#pragma once


#include <iostream>	
#include <time.h>
#include <WinSock2.h>
#include <Windows.h>
#include <sstream>
#include <string>


class Logger
{

public:
	HANDLE hFile = NULL;

	enum class LogType
	{
		INFO,
		WARNING
	};

	~Logger()
	{
		CloseHandle(hFile);
	}

	static Logger* Get()
	{
		return instanceptr;
	}

	void log(LogType type, const std::string& msg)
	{
		time_t now = time(NULL);
		struct tm* time = localtime(&now);
		char localTime[20];
		strftime(localTime, sizeof(localTime), "%d %m %Y %T", time);
			std::ostringstream oss;
			oss << "[" << localTime << "]\t" << GetTypeName(type) << " " << msg << "\n" << std::endl;
			std::string buffer = oss.str();
			DWORD bytesWritten;
			DWORD fPointer = SetFilePointer(
				hFile,
				0,
				NULL,
				FILE_END
			);
			if (fPointer == INVALID_SET_FILE_POINTER)
				std::cout << "An error has occurred setting the file pointer: " << GetLastError() << std::endl;
			BOOL wFile = WriteFile(hFile, buffer.data(), buffer.size(), &bytesWritten, NULL);
			if (!wFile)
				std::cout << "Write to log file failed with error code:" << GetLastError() << std::endl;
	}

private:

	static Logger* instanceptr;

	Logger(const Logger&) = delete;
	Logger()
	{
		hFile = CreateFileA
		(
			"torrent-handshake.log",
			GENERIC_READ | GENERIC_WRITE,
			FILE_SHARE_READ,
			NULL,
			OPEN_ALWAYS,
			FILE_ATTRIBUTE_NORMAL,
			NULL
		);

		if (hFile == INVALID_HANDLE_VALUE)
		{
			std::cout << "Failed to create a log file, error: " << GetLastError() << std::endl;
		}
	}
	std::string GetTypeName(LogType type)
	{
		switch (type)
		{
		case LogType::INFO:
			return "INFO:";
		case LogType::WARNING:
			return "WARNING:";
		}
	}


};
