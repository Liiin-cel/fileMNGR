#pragma once

#include "Config.hpp"
#include "Logger.hpp"
#include "Sorter.hpp"

#include <string>
#include <vector>

enum class ActionType
{
    ShowConfig,
    ReloadConfig,
    SaveConfig,
    SetRule,
    RemoveRule,
    SetNameRule,
    RemoveNameRule,
    RunSort,
    PreviewSort,
    UndoSort,
    ListDir,
    ChangeDir,
    ToggleHidden,
    Exit
};

struct DirEntryInfo
{
    std::string name;
    bool isDirectory = false;
    bool isHidden = false;
};

struct CommandResult
{
    bool ok = true;
    bool shouldExit = false;
    std::string message;
    std::vector<DirEntryInfo> entries;
    SortStats sortStats;
};

class Controller
{
public:
    Controller(const std::string& configPath);

    bool isRunning() const;
    const AppConfig& getConfig() const;
    CommandResult execute(ActionType action, const std::string& arg = "");

private:
    std::string configPath_;
    AppConfig config_;
    Logger logger_;
    bool running_ = true;

    CommandResult handleShowConfig();
    CommandResult handleReloadConfig();
    CommandResult handleSaveConfig();
    CommandResult handleSetRule(const std::string& arg);
    CommandResult handleRemoveRule(const std::string& arg);
    CommandResult handleSetNameRule(const std::string& arg);
    CommandResult handleRemoveNameRule(const std::string& arg);
    CommandResult handleRunSort();
    CommandResult handlePreviewSort();
    CommandResult handleUndoSort();
    CommandResult handleListDir(const std::string& targetPath);
    CommandResult handleChangeDir(const std::string& targetPath);
    CommandResult handleToggleHidden();
    CommandResult handleExit();
};