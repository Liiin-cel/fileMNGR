#include "Sorter.hpp"

#include <cctype>
#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;
using namespace std;

bool Sorter::isHidden(const string& pathStr) {
    fs::path p(pathStr);
    string name = p.filename().string();
    if (!name.empty() && name[0] == '.') {
        return true;
    }

    return false;
}

string Sorter::toLowerExtension(const string& ext) {
    string lower = ext;
    for (size_t i = 0; i < lower.size(); ++i) {
        lower[i] = static_cast<char>(tolower(static_cast<unsigned char>(lower[i])));
    }
    return lower;
}

string Sorter::buildUniqueTargetPath(const string& targetDir, const string& filename) {
    fs::path dirPath(targetDir);
    fs::path candidate = dirPath / filename;

    if (!fs::exists(candidate)) {
        return candidate.string();
    }

    fs::path basePath(filename);
    string stem = basePath.stem().string();
    string ext = basePath.extension().string();

    for (size_t counter = 1;; ++counter) {
        string nextName = stem + "_" + to_string(counter) + ext;
        fs::path nextCandidate = dirPath / nextName;
        if (!fs::exists(nextCandidate)) {
            return nextCandidate.string();
        }
    }
}