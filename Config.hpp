#pragma once

#include <map>
#include <string>

struct AppConfig
{
    std::string rootPath = ".";
    std::string logFile = "app.log";
    bool showHidden = false;
    std::string defaultSort = "name";
    std::map<std::string, std::string> sortRules;
    std::map<std::string, std::string> nameRules;
};

class Config
{
public:
    static AppConfig load(const std::string& filename);
    static void save(const std::string& filename, const AppConfig& config);
    static void saveDefault(const std::string& filename);

private:
    static std::string trim(const std::string& str);
    static std::string toLower(const std::string& str);
};