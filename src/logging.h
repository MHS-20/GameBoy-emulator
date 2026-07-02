#pragma once

#include "common.h"

class Logging {
public:
    static Logging& Instance();

    void Log(const char* fmt, ...);
    void LogToConsole(const char* fmt, ...);

private:
    Logging();
    ~Logging();

    FILE* m_File;
};
