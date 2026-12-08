#pragma once

#include <cctype>
#include <cwctype>
#include <filesystem>
#include <string>

namespace PathUtils
{
    inline std::filesystem::path makePath(const std::string& rawPath)
    {
        return std::filesystem::u8path(rawPath);
    }

    inline std::string pathToString(const std::filesystem::path& p)
    {
        return p.u8string();
    }

    inline std::string toLowerAscii(const std::string& text)
    {
        std::string result = text;
        for (size_t i = 0; i < result.size(); ++i)
        {
            result[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(result[i])));
        }
        return result;
    }

    inline std::wstring toLowerWide(const std::wstring& text)
    {
        std::wstring result = text;
        for (size_t i = 0; i < result.size(); ++i)
        {
            result[i] = static_cast<wchar_t>(std::towlower(static_cast<wint_t>(result[i])));
        }
        return result;
    }

    inline std::string toLowerUtf8(const std::string& text)
    {
        std::wstring wideLower = toLowerWide(makePath(text).wstring());
        return pathToString(std::filesystem::path(wideLower));
    }
}