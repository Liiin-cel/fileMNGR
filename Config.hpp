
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
