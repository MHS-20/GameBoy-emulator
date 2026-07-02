#include "logging.h"
#include <cstdarg>

Logging& Logging::Instance() {
    static Logging instance;
    return instance;
}

Logging::Logging() {
    m_File = fopen("emulator.log", "w");
}

Logging::~Logging() {
    if (m_File)
        fclose(m_File);
}

void Logging::Log(const char* fmt, ...) {
    if (!m_File) return;
    va_list args;
    va_start(args, fmt);
    vfprintf(m_File, fmt, args);
    va_end(args);
    fflush(m_File);
}

void Logging::LogToConsole(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);

    if (m_File) {
        va_start(args, fmt);
        vfprintf(m_File, fmt, args);
        va_end(args);
        fflush(m_File);
    }
}
