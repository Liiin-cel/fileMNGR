
#pragma once


#include <map>
#include <string>
using namespace std;

struct AppConfig {
    string rootPath = ".";
    string logFile = "app.log";
    bool showHidden = false;
    string defaultSort = "name";
    map<string, string> sortRules;
};

class Config {
public:
    static AppConfig load(const string& filename);
    static void save(const string& filename, const AppConfig& config);
    static void saveDefault(const string& filename);

private:
    static string trim(const string& str);
    static string toLower(const string& str);
};