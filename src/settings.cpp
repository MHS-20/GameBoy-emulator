#include "settings.h"
#include <fstream>

Settings& Settings::Instance() {
    static Settings instance;
    return instance;
}

bool Settings::Load(const std::string& path) {
    std::ifstream file(path.c_str());
    if (!file.is_open())
        return false;

    std::string line;
    while (std::getline(file, line)) {
        size_t colon = line.find(':');
        if (colon == std::string::npos) continue;

        std::string key = line.substr(0, colon);
        std::string value = line.substr(colon + 1);

        // trim whitespace
        while (!key.empty() && key.back() == ' ') key.pop_back();
        while (!value.empty() && value.front() == ' ') value.erase(0, 1);

        if (!key.empty())
            m_Map[key] = value;
    }

    return true;
}

std::string Settings::Get(const std::string& key) const {
    auto it = m_Map.find(key);
    if (it != m_Map.end())
        return it->second;
    return "";
}
