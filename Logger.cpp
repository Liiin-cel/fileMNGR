#include "Logger.hpp"
#include "PathUtils.hpp"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>

using timepoint = std::chrono::system_clock::time_point;

namespace
{
    std::string currentTimestamp()
    {
        timepoint now = std::chrono::system_clock::now();
        std::time_t nowTime = std::chrono::system_clock::to_time_t(now);

        std::tm localTm{};
        localTm = *std::localtime(&nowTime);

        std::ostringstream oss;
        oss << std::put_time(&localTm, "%Y-%m-%d %H:%M:%S");
        return oss.str();
    }
}

Logger::Logger(const std::string& filename, bool printToConsole)
    : alsoPrintToConsole(printToConsole)
{
    logFile.open(PathUtils::makePath(filename), std::ios::app);
    if (!logFile.is_open())
    {
        std::cerr << "[ERROR] Не удалось открыть файл лога: " << filename << "\n";
    }
}

Logger::~Logger()
{
    logFile.close();
}

void Logger::log(const std::string& level, const std::string& message)
{
    std::string line = "[" + currentTimestamp() + "] [" + level + "] " + message;

    if (logFile.is_open())
    {
        logFile << line << "\n";
        logFile.flush();
    }

    if (alsoPrintToConsole)
    {
        if (level == "ERROR")
        {
            std::cerr << line << "\n";
        }
        else
        {
            std::cout << line << "\n";
        }
    }
}

void Logger::info(const std::string& message)
{
    log("INFO", message);
}

void Logger::warn(const std::string& message)
{
    log("WARN", message);
}

void Logger::error(const std::string& message)
{
    log("ERROR", message);
}