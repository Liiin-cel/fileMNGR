#include "Controller.hpp"
#include "PathUtils.hpp"

#include <algorithm>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

#ifdef _WIN32
#ifndef _HAS_STD_BYTE
#define _HAS_STD_BYTE 0
#endif
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace
{
    constexpr size_t LEFT_WIDTH = 56;
    constexpr size_t RIGHT_WIDTH = 66;

#ifdef _WIN32
    constexpr WORD CONSOLE_COLOR_YELLOW = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
    constexpr WORD CONSOLE_COLOR_GREEN = FOREGROUND_GREEN | FOREGROUND_INTENSITY;
    constexpr WORD CONSOLE_COLOR_RED = FOREGROUND_RED | FOREGROUND_INTENSITY;
    constexpr WORD CONSOLE_COLOR_CYAN = FOREGROUND_BLUE | FOREGROUND_GREEN | FOREGROUND_INTENSITY;

    class ConsoleColorGuard
    {
    public:
        explicit ConsoleColorGuard(WORD attributes)
            : hOut_(GetStdHandle(STD_OUTPUT_HANDLE)), hasSaved_(false), savedAttr_(0)
        {
            if (hOut_ != INVALID_HANDLE_VALUE && hOut_ != nullptr)
            {
                CONSOLE_SCREEN_BUFFER_INFO info{};
                if (GetConsoleScreenBufferInfo(hOut_, &info))
                {
                    savedAttr_ = info.wAttributes;
                    hasSaved_ = true;
                    SetConsoleTextAttribute(hOut_, attributes);
                }
            }
        }

        ~ConsoleColorGuard()
        {
            if (hasSaved_ && hOut_ != INVALID_HANDLE_VALUE && hOut_ != nullptr)
            {
                SetConsoleTextAttribute(hOut_, savedAttr_);
            }
        }

        ConsoleColorGuard(const ConsoleColorGuard&) = delete;
        ConsoleColorGuard& operator=(const ConsoleColorGuard&) = delete;

    private:
        HANDLE hOut_;
        bool hasSaved_;
        WORD savedAttr_;
    };

    void initWindowsConsole()
    {
        SetConsoleOutputCP(CP_UTF8);
        SetConsoleCP(CP_UTF8);

        HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        if (hOut != INVALID_HANDLE_VALUE && hOut != nullptr)
        {
            CONSOLE_SCREEN_BUFFER_INFO info{};
            if (GetConsoleScreenBufferInfo(hOut, &info))
            {
                COORD bufSize = info.dwSize;
                if (bufSize.X < 130)
                {
                    bufSize.X = 130;
                    SetConsoleScreenBufferSize(hOut, bufSize);
                }
            }
        }
    }

    void clearScreen()
    {
        std::system("cls");
    }

    std::string resolveConfigPath()
    {
        wchar_t exePathBuf[MAX_PATH]{};
        DWORD len = GetModuleFileNameW(nullptr, exePathBuf, MAX_PATH);
        if (len > 0 && len < MAX_PATH)
        {
            std::error_code ec;
            fs::path exeDir = fs::path(exePathBuf).parent_path();
            fs::path localCfg = exeDir / L"Config.txt";

            if (fs::exists(localCfg, ec))
            {
                return PathUtils::pathToString(localCfg);
            }

            fs::path probe = exeDir / L".write_test.tmp";
            {
                std::ofstream testOut(probe, std::ios::app);
                if (testOut.is_open())
                {
                    testOut.close();
                    fs::remove(probe, ec);
                    return PathUtils::pathToString(localCfg);
                }
            }
        }

        const char* localAppData = std::getenv("LOCALAPPDATA");
        if (localAppData != nullptr && localAppData[0] != '\0')
        {
            std::error_code ec;
            fs::path appDir = PathUtils::makePath(localAppData) / "FileSorter";
            fs::create_directories(appDir, ec);
            return PathUtils::pathToString(appDir / "Config.txt");
        }

        return "Config.txt";
    }
#else
    class ConsoleColorGuard
    {
    public:
        explicit ConsoleColorGuard(int) {}
        ~ConsoleColorGuard() = default;
    };

    void initWindowsConsole() {}

    void clearScreen()
    {
        std::cout << "\033[2J\033[H";
    }

    std::string resolveConfigPath()
    {
        return "Config.txt";
    }
#endif

    size_t utf8DisplayLength(const std::string& s)
    {
        size_t count = 0;
        for (size_t i = 0; i < s.size(); ++i)
        {
            unsigned char c = static_cast<unsigned char>(s[i]);
            if ((c & 0xC0) != 0x80)
            {
                ++count;
            }
        }
        return count;
    }

    std::string utf8Truncate(const std::string& s, size_t maxChars)
    {
        if (utf8DisplayLength(s) <= maxChars)
        {
            return s;
        }
        if (maxChars <= 3)
        {
            return std::string(maxChars, '.');
        }

        size_t target = maxChars - 3;
        size_t chars = 0;
        size_t byteIdx = 0;
        while (byteIdx < s.size() && chars < target)
        {
            unsigned char c = static_cast<unsigned char>(s[byteIdx]);
            if ((c & 0xC0) != 0x80)
            {
                ++chars;
            }
            ++byteIdx;
            while (byteIdx < s.size() && (static_cast<unsigned char>(s[byteIdx]) & 0xC0) == 0x80)
            {
                ++byteIdx;
            }
        }
        return s.substr(0, byteIdx) + "...";
    }

    std::string padRightUtf8(const std::string& text, size_t width)
    {
        std::string cut = utf8Truncate(text, width);
        size_t len = utf8DisplayLength(cut);
        if (len < width)
        {
            cut.append(width - len, ' ');
        }
        return cut;
    }

    std::vector<std::string> splitAndWrapLines(const std::string& rawText, size_t maxWidth)
    {
        std::vector<std::string> out;
        std::istringstream iss(rawText);
        std::string line;
        while (std::getline(iss, line))
        {
            if (!line.empty() && line.back() == '\r')
            {
                line.pop_back();
            }
            if (line.empty())
            {
                out.push_back("");
                continue;
            }

            std::string remaining = line;
            while (utf8DisplayLength(remaining) > maxWidth)
            {
                size_t chars = 0;
                size_t byteIdx = 0;
                while (byteIdx < remaining.size() && chars < maxWidth)
                {
                    unsigned char c = static_cast<unsigned char>(remaining[byteIdx]);
                    if ((c & 0xC0) != 0x80)
                    {
                        ++chars;
                    }
                    ++byteIdx;
                    while (byteIdx < remaining.size() && (static_cast<unsigned char>(remaining[byteIdx]) & 0xC0) == 0x80)
                    {
                        ++byteIdx;
                    }
                }
                out.push_back(remaining.substr(0, byteIdx));
                remaining = remaining.substr(byteIdx);
            }
            out.push_back(remaining);
        }
        return out;
    }

    struct RightPaneState
    {
        std::string title = "ОКНО ПРОСМОТРА";
        std::vector<std::string> lines;
        int statusKind = 0;
    };

    std::vector<std::string> buildLeftColumn(const Controller& controller)
    {
        const AppConfig& cfg = controller.getConfig();
        std::vector<std::string> left;

        left.push_back("========================================================");
        left.push_back("               FILE SORTER (CONSOLE UI)                 ");
        left.push_back("========================================================");
        left.push_back(" Папка   : " + cfg.rootPath);
        left.push_back(" Скрытые : " + std::string(cfg.showHidden ? "ПОКАЗЫВАТЬ" : "СКРЫТЫ"));
        left.push_back(" Правила : " + std::to_string(cfg.sortRules.size()) + " по расш. | " +
            std::to_string(cfg.nameRules.size()) + " по имени");
        left.push_back("--------------------------------------------------------");
        left.push_back("[1x - Просмотр и навигация]");
        left.push_back("  11 - Содержимое текущей папки");
        left.push_back("  12 - Сменить рабочую папку");
        left.push_back("  13 - Переключить скрытые файлы");
        left.push_back("");
        left.push_back("[2x - Сортировка и откат]");
        left.push_back("  21 - Предпросмотр (dry-run)");
        left.push_back("  22 - Запустить сортировку");
        left.push_back("  23 - Откатить последнюю сортировку");
        left.push_back("");
        left.push_back("[3x - Правила и конфигурация]");
        left.push_back("  31 - Показать конфигурацию");
        left.push_back("  32 - Перезагрузить конфиг");
        left.push_back("  33 - Задать правило (.ext:папка)");
        left.push_back("  34 - Удалить правило (.ext)");
        left.push_back("  35 - Задать правило (имя:папка)");
        left.push_back("  36 - Удалить правило по имени");
        left.push_back("  37 - Сохранить конфиг в файл");
        left.push_back("");
        left.push_back("   0 - Выход");
        left.push_back("========================================================");

        return left;
    }

    void renderTwoPaneLayout(const Controller& controller, const RightPaneState& rightPane)
    {
        clearScreen();

        std::vector<std::string> left = buildLeftColumn(controller);
        std::vector<std::string> right;

        right.push_back("==================================================================");
        right.push_back(" " + rightPane.title);
        right.push_back("==================================================================");

        for (size_t i = 0; i < rightPane.lines.size(); ++i)
        {
            std::vector<std::string> wrapped = splitAndWrapLines(rightPane.lines[i], RIGHT_WIDTH - 1);
            for (size_t j = 0; j < wrapped.size(); ++j)
            {
                right.push_back(" " + wrapped[j]);
            }
        }

        size_t totalRows = (std::max)(left.size(), right.size());
        for (size_t row = 0; row < totalRows; ++row)
        {
            std::string lText = (row < left.size()) ? left[row] : "";
            std::string rText = (row < right.size()) ? right[row] : "";

            std::cout << padRightUtf8(lText, LEFT_WIDTH) << " | ";

#ifdef _WIN32
            if (row == 1)
            {
                WORD headerColor = CONSOLE_COLOR_CYAN;
                if (rightPane.statusKind == 1) headerColor = CONSOLE_COLOR_GREEN;
                else if (rightPane.statusKind == 2) headerColor = CONSOLE_COLOR_YELLOW;
                else if (rightPane.statusKind == 3) headerColor = CONSOLE_COLOR_RED;

                ConsoleColorGuard guard(headerColor);
                std::cout << padRightUtf8(rText, RIGHT_WIDTH);
            }
            else
            {
                std::cout << padRightUtf8(rText, RIGHT_WIDTH);
            }
#else
            std::cout << padRightUtf8(rText, RIGHT_WIDTH);
#endif
            std::cout << "\n";
        }

        std::cout << "Команда > ";
    }

    CommandResult executeCaptured(Controller& controller, ActionType action, const std::string& arg, std::string& capturedLogs)
    {
        std::ostringstream captureStream;
        std::streambuf* oldCout = std::cout.rdbuf(captureStream.rdbuf());
        CommandResult res = controller.execute(action, arg);
        std::cout.rdbuf(oldCout);
        capturedLogs = captureStream.str();
        return res;
    }

    bool readLineOrCancel(const std::string& prompt, std::string& out)
    {
        std::cout << prompt << " (Enter или 'b' — отмена): ";
        if (!std::getline(std::cin, out))
        {
            return false;
        }
        if (out.empty() || out == "b" || out == "B")
        {
            return false;
        }
        return true;
    }

    bool confirmAction(const std::string& question)
    {
        std::cout << question << " [y/N]: ";
        std::string ans;
        if (!std::getline(std::cin, ans))
        {
            return false;
        }
        return (ans == "y" || ans == "Y" || ans == "д" || ans == "Д");
    }

    void fillRightPaneFromResult(RightPaneState& pane, const std::string& title, const CommandResult& res, const std::string& capturedLogs)
    {
        pane.title = title;
        pane.lines.clear();

        if (!res.ok)
        {
            pane.statusKind = 3;
            pane.lines.push_back("[ОШИБКА] " + res.message);
        }
        else if (res.message.find("[DRY-RUN]") != std::string::npos)
        {
            pane.statusKind = 2;
            pane.lines.push_back(res.message);
        }
        else
        {
            pane.statusKind = 1;
            if (!res.message.empty())
            {
                pane.lines.push_back("[ОК] " + res.message);
            }
        }

        if (!capturedLogs.empty())
        {
            pane.lines.push_back("");
            pane.lines.push_back("--- Детали выполнения ---");
            std::istringstream iss(capturedLogs);
            std::string logLine;
            while (std::getline(iss, logLine))
            {
                if (!logLine.empty() && logLine.back() == '\r')
                {
                    logLine.pop_back();
                }
                if (!logLine.empty())
                {
                    size_t secondBracket = logLine.find("] [");
                    if (secondBracket != std::string::npos)
                    {
                        pane.lines.push_back(logLine.substr(secondBracket + 2));
                    }
                    else
                    {
                        pane.lines.push_back(logLine);
                    }
                }
            }
        }
    }

    void handleCommand(int choice, Controller& controller, RightPaneState& rightPane)
    {
        std::string logs;

        if (choice == 11)
        {
            CommandResult res = executeCaptured(controller, ActionType::ListDir, "", logs);
            rightPane.title = "СОДЕРЖИМОЕ ПАПКИ";
            rightPane.statusKind = res.ok ? 1 : 3;
            rightPane.lines.clear();
            rightPane.lines.push_back(res.message);
            rightPane.lines.push_back("");

            if (res.entries.empty())
            {
                rightPane.lines.push_back("(папка пуста или все элементы скрыты)");
            }
            else
            {
                for (size_t i = 0; i < res.entries.size(); ++i)
                {
                    const DirEntryInfo& e = res.entries[i];
                    std::string prefix = e.isDirectory ? "[DIR]  " : "[FILE] ";
                    std::string suffix = e.isHidden ? " (hidden)" : "";
                    rightPane.lines.push_back(prefix + e.name + suffix);
                }
            }
        }
        else if (choice == 12)
        {
            std::string path;
            if (!readLineOrCancel("Введите путь к папке", path))
            {
                rightPane.title = "ОТМЕНА";
                rightPane.statusKind = 0;
                rightPane.lines = { "Смена рабочей папки отменена." };
                return;
            }
            CommandResult res = executeCaptured(controller, ActionType::ChangeDir, path, logs);
            fillRightPaneFromResult(rightPane, "СМЕНА РАБОЧЕЙ ПАПКИ", res, logs);
        }
        else if (choice == 13)
        {
            CommandResult res = executeCaptured(controller, ActionType::ToggleHidden, "", logs);
            fillRightPaneFromResult(rightPane, "РЕЖИМ СКРЫТЫХ ФАЙЛОВ", res, logs);
        }
        else if (choice == 21)
        {
            CommandResult res = executeCaptured(controller, ActionType::PreviewSort, "", logs);
            fillRightPaneFromResult(rightPane, "ПРЕДПРОСМОТР СОРТИРОВКИ (DRY-RUN)", res, logs);
        }
        else if (choice == 22)
        {
            if (!confirmAction("Файлы в рабочей папке будут перемещены. Продолжить?"))
            {
                rightPane.title = "ОТМЕНА";
                rightPane.statusKind = 0;
                rightPane.lines = { "Реальная сортировка отменена пользователем." };
                return;
            }
            CommandResult res = executeCaptured(controller, ActionType::RunSort, "", logs);
            fillRightPaneFromResult(rightPane, "РЕЗУЛЬТАТ СОРТИРОВКИ", res, logs);
        }
        else if (choice == 23)
        {
            if (!confirmAction("Откатить последнюю сортировку по журналу?"))
            {
                rightPane.title = "ОТМЕНА";
                rightPane.statusKind = 0;
                rightPane.lines = { "Откат последней сортировки отменён." };
                return;
            }
            CommandResult res = executeCaptured(controller, ActionType::UndoSort, "", logs);
            fillRightPaneFromResult(rightPane, "ОТКАТ ПОСЛЕДНЕЙ СОРТИРОВКИ", res, logs);
        }
        else if (choice == 31)
        {
            CommandResult res = executeCaptured(controller, ActionType::ShowConfig, "", logs);
            rightPane.title = "ТЕКУЩАЯ КОНФИГУРАЦИЯ";
            rightPane.statusKind = 1;
            rightPane.lines = { res.message };
        }
        else if (choice == 32)
        {
            CommandResult res = executeCaptured(controller, ActionType::ReloadConfig, "", logs);
            fillRightPaneFromResult(rightPane, "ПЕРЕЗАГРУЗКА КОНФИГА", res, logs);
        }
        else if (choice == 33)
        {
            std::string ruleArg;
            if (!readLineOrCancel("Введите правило (.ext:папка или .ext:skip)", ruleArg))
            {
                rightPane.title = "ОТМЕНА";
                rightPane.statusKind = 0;
                rightPane.lines = { "Добавление правила по расширению отменено." };
                return;
            }
            CommandResult res = executeCaptured(controller, ActionType::SetRule, ruleArg, logs);
            fillRightPaneFromResult(rightPane, "ПРАВИЛО ПО РАСШИРЕНИЮ", res, logs);
        }
        else if (choice == 34)
        {
            std::string extArg;
            if (!readLineOrCancel("Введите расширение для удаления", extArg))
            {
                rightPane.title = "ОТМЕНА";
                rightPane.statusKind = 0;
                rightPane.lines = { "Удаление правила отменено." };
                return;
            }
            CommandResult res = executeCaptured(controller, ActionType::RemoveRule, extArg, logs);
            fillRightPaneFromResult(rightPane, "УДАЛЕНИЕ ПРАВИЛА", res, logs);
        }
        else if (choice == 35)
        {
            std::string ruleArg;
            if (!readLineOrCancel("Введите правило (фрагмент:папка или фрагмент:skip)", ruleArg))
            {
                rightPane.title = "ОТМЕНА";
                rightPane.statusKind = 0;
                rightPane.lines = { "Добавление правила по имени отменено." };
                return;
            }
            CommandResult res = executeCaptured(controller, ActionType::SetNameRule, ruleArg, logs);
            fillRightPaneFromResult(rightPane, "ПРАВИЛО ПО ФРАГМЕНТУ ИМЕНИ", res, logs);
        }
        else if (choice == 36)
        {
            std::string fragArg;
            if (!readLineOrCancel("Введите фрагмент имени для удаления", fragArg))
            {
                rightPane.title = "ОТМЕНА";
                rightPane.statusKind = 0;
                rightPane.lines = { "Удаление правила отменено." };
                return;
            }
            CommandResult res = executeCaptured(controller, ActionType::RemoveNameRule, fragArg, logs);
            fillRightPaneFromResult(rightPane, "УДАЛЕНИЕ ПРАВИЛА ПО ИМЕНИ", res, logs);
        }
        else if (choice == 37)
        {
            CommandResult res = executeCaptured(controller, ActionType::SaveConfig, "", logs);
            fillRightPaneFromResult(rightPane, "СОХРАНЕНИЕ КОНФИГУРАЦИИ", res, logs);
        }
        else if (choice == 0)
        {
            CommandResult res = executeCaptured(controller, ActionType::Exit, "", logs);
            clearScreen();
            std::cout << res.message << "\n";
        }
        else
        {
            rightPane.title = "НЕИЗВЕСТНАЯ КОМАНДА";
            rightPane.statusKind = 3;
            rightPane.lines = { "Пункта меню '" + std::to_string(choice) + "' не существует." };
        }
    }
}

int main()
{
    try
    {
        initWindowsConsole();

        std::string configPath = resolveConfigPath();

        std::ostringstream initCapture;
        std::streambuf* oldCout = std::cout.rdbuf(initCapture.rdbuf());
        Controller controller(configPath);
        std::cout.rdbuf(oldCout);

        if (!controller.isRunning())
        {
            clearScreen();
            std::cout << "[DEBUG] controller.isRunning() == false сразу после создания.\n"
                << "Config path: " << configPath << "\n"
                << "Init output:\n" << initCapture.str() << "\n";
            return 0;
        }

        RightPaneState rightPane;
        rightPane.title = "ДОБРО ПОЖАЛОВАТЬ";
        rightPane.statusKind = 0;
        rightPane.lines.push_back("Выберите действие из левого меню:");
        rightPane.lines.push_back("* 11 — посмотреть файлы в рабочей папке");
        rightPane.lines.push_back("* 21 — безопасный предпросмотр сортировки");
        rightPane.lines.push_back("* 22 — выполнить сортировку файлов");
        rightPane.lines.push_back("* 23 — откатить последнюю сортировку");
        rightPane.lines.push_back("* 31 — посмотреть текущие правила и конфиг");
        rightPane.lines.push_back("");
        rightPane.lines.push_back("Файл конфигурации:");
        rightPane.lines.push_back(configPath);

        while (controller.isRunning())
        {
            renderTwoPaneLayout(controller, rightPane);

            int choice = -1;
            if (!(std::cin >> choice))
            {
                if (std::cin.eof())
                {
                    std::cout << "\n[DEBUG] Поток ввода (std::cin) достиг EOF.\n";
                    break;
                }
                std::cin.clear();
                std::string junk;
                std::getline(std::cin, junk);
                rightPane.title = "ПОДСКАЗКА";
                rightPane.statusKind = 2;
                rightPane.lines = { "Введите двузначный номер команды из меню слева (или 0 для выхода)." };
                continue;
            }

            std::string junk;
            std::getline(std::cin, junk);

            handleCommand(choice, controller, rightPane);
        }

        return 0;
    }
    catch (const std::exception& ex)
    {
        std::cerr << "\n[EXCEPTION] " << ex.what() << "\n";
        return 1;
    }
    catch (...)
    {
        std::cerr << "\n[EXCEPTION] Неизвестное исключение.\n";
        return 1;
    }
}