#pragma once
//--------------------------------------------------------------
// Standard cpp library
//--------------------------------------------------------------
#include <cstdint>
#include <string_view>
//--------------------------------------------------------------
// User Defined library
//--------------------------------------------------------------
#include "LoggerAPI.hpp"
//--------------------------------------------------------------
// Format library
//--------------------------------------------------------------
#if LOGGER_HAS_STD_FORMAT
    #include <format>
#else
    #include <fmt/format.h>
#endif
//--------------------------------------------------------------
namespace Logger {
    //--------------------------------------------------------------
    enum class LogLevel : uint8_t {
        DEBUG   = 1 << 0,
        ERROR   = 1 << 1,
        WARNING = 1 << 2,
        INFO    = 1 << 3
    }; // end enum class LogLevel : uint8_t
    //--------------------------------------------------------------
    constexpr std::string_view level_name(LogLevel level) noexcept {
        switch (level) {
            case LogLevel::DEBUG:
                return "DEBUG";
            case LogLevel::ERROR:
                return "ERROR";
            case LogLevel::WARNING:
                return "WARNING";
            case LogLevel::INFO:
                return "INFO";
            default:
                return "UNKNOWN";
        }// end switch (level)
    }// end constexpr std::string_view level_name(LogLevel level) noexcept
    //--------------------------------------------------------------
    // The one definition of how a level prints; each backend's formatter below derives from it.
    //--------------------------------------------------------------
    template <typename Base>
    struct LogLevelFormat : Base {
        //--------------------------
        template <typename Context>
        auto format(LogLevel level, Context& context) const;
        //--------------------------
    };// end struct LogLevelFormat
    //--------------------------------------------------------------
} // namespace Logger
//--------------------------------------------------------------
#if LOGGER_HAS_STD_FORMAT
template <>
struct std::formatter<Logger::LogLevel> : Logger::LogLevelFormat<std::formatter<std::string_view>> {};
#else
template <>
struct fmt::formatter<Logger::LogLevel> : Logger::LogLevelFormat<fmt::formatter<std::string_view>> {};
#endif
//--------------------------------------------------------------
#include "LogLevel.tpp"
//--------------------------------------------------------------

