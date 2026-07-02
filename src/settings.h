#pragma once

#include "common.h"
#include <map>

class Settings {
public:
    static Settings& Instance();

    bool Load(const std::string& path = "settings.ini");
    std::string Get(const std::string& key) const;

private:
    Settings() = default;
    std::map<std::string, std::string> m_Map;
};
