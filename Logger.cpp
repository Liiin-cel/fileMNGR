
#include "Logger.hpp"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>
using namespace std;
using timepoint=   std::chrono::time_point<std::chrono::high_resolution_clock>
using namespace std.chrono;

    // функция для метк
    string currentTimestamp() {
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


