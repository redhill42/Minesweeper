#pragma once

#include <string>
#include <unordered_map>
#include <QString>

namespace minesweeper {
namespace i18n {

// Lightweight i18n — mirrors Java LocalStrings pattern.
// Call setLanguage("en") or setLanguage("zh") before creating UI.

inline std::string currentLang = "en";

inline std::unordered_map<std::string, std::string> en = {
    {"Minesweeper",  "Minesweeper"},
    {"Beginner",     "Beginner"},
    {"Intermediate", "Intermediate"},
    {"Expert",       "Expert"},
    {"Solver",       "Solver"},
    {"Solve",        "Solve"},
    {"Step",         "Step"},
    {"Uncertain",    "When uncertain"},
    {"Guess",        "Guess"},
    {"Cheat",        "Cheat"},
    {"Pause",        "Pause"},
    {"Greedy",       "Greedy mode"},
    {"ClickOnly",    "No flags"},
    {"AlwaysRun",    "Always run"},
    {"SolveResult",  "Guess: %1, Time: %2"},
};

inline std::unordered_map<std::string, std::string> zh = {
    {"Minesweeper",  "扫雷"},
    {"Beginner",     "初级"},
    {"Intermediate", "中级"},
    {"Expert",       "高级"},
    {"Solver",       "自动化"},
    {"Solve",        "自动"},
    {"Step",         "单步"},
    {"Uncertain",    "当不确定时"},
    {"Guess",        "猜雷"},
    {"Cheat",        "作弊"},
    {"Pause",        "暂停"},
    {"Greedy",       "贪心模式"},
    {"ClickOnly",    "不标雷模式"},
    {"AlwaysRun",    "持续运行"},
    {"SolveResult",  "猜雷：%1，用时：%2"},
};

inline const std::unordered_map<std::string, std::string>& current() {
    return (currentLang == "zh") ? zh : en;
}

inline void setLanguage(const std::string& lang) {
    currentLang = lang;
}

inline std::string tr(const std::string& key) {
    const auto& map = current();
    auto it = map.find(key);
    return (it != map.end()) ? it->second : key;
}

} // namespace i18n

// Short alias matching Java LocalStrings._L pattern
inline std::string _L(const std::string& key) {
    return i18n::tr(key);
}

inline QString _LS(const std::string& key) {
    return QString::fromStdString(i18n::tr(key));
}

} // namespace minesweeper
