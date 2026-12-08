#include "Logger.hpp"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace
{
    std::wstring toWidePath(const std::string& text)
    {
        if (text.empty())
        {
            return L"";
        }
        int len = MultiByteToWideChar(
            CP_UTF8,
            MB_ERR_INVALID_CHARS,
            text.data(),
            static_cast<int>(text.size()),
            nullptr,
            0
        );
        UINT cp = CP_UTF8;
        DWORD flags = MB_ERR_INVALID_CHARS;
        if (len <= 0)
        {
            cp = CP_ACP;
            flags = 0;
            len = MultiByteToWideChar(
                cp,
                flags,
                text.data(),
                static_cast<int>(text.size()),
                nullptr,
                0
            );
        }
        if (len <= 0)
        {
            return std::wstring(text.begin(), text.end());
        }
        std::wstring out(static_cast<size_t>(len), L'\0');
        MultiByteToWideChar(
            cp,
            flags,
            text.data(),
            static_cast<int>(text.size()),
            &out[0],
            len
        );
        return out;
    }
}
#endif

using namespace std;
using timepoint = std::chrono::system_clock::time_point;
using namespace std::chrono;

string currentTimestamp()
{
    timepoint now = system_clock::now();
    time_t nowTime = system_clock::to_time_t(now);

    tm localTm{};
#if defined(_WIN32)
    localtime_s(&localTm, &nowTime);
#else
    localtime_r(&nowTime, &localTm);
#endif

    ostringstream oss;
    oss << put_time(&localTm, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

Logger::Logger(const string& filename, bool printToConsole)
    : alsoPrintToConsole(printToConsole)
{
#ifdef _WIN32
    logFile.open(toWidePath(filename), ios::app);
#else
    logFile.open(filename, ios::app);
#endif
    if (!logFile.is_open())
    {
        cerr << "[ERROR] Не удалось открыть файл лога: " << filename << "\n";
    }
}

Logger::~Logger()
{
    logFile.close();
}

void Logger::log(const string& level, const string& message)
{
    string line = "[" + currentTimestamp() + "] [" + level + "] " + message;

    if (logFile.is_open())
    {
        logFile << line << "\n";
        logFile.flush();
    }

    if (alsoPrintToConsole)
    {
        if (level == "ERROR")
        {
            cerr << line << "\n";
        }
        else
        {
            cout << line << "\n";
        }
    }
}

void Logger::info(const string& message)
{
    log("INFO", message);
}

void Logger::warn(const string& message)
{
    log("WARN", message);
}

void Logger::error(const string& message)
{
    log("ERROR", message);
}