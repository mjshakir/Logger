#pragma once
//--------------------------------------------------------------
// Standard cpp library
//--------------------------------------------------------------
#include <chrono>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
//--------------------------------------------------------------
// User Defined library
//--------------------------------------------------------------
#include "LoggerAPI.hpp"
#include "LogLevel.hpp"
//--------------------------------------------------------------
namespace Logger {
    //--------------------------------------------------------------
    struct LOGGER_API LogRecord {
        public:
            //--------------------------------------------------------------
            LogRecord(void);
            ~LogRecord(void) = default;
            //--------------------------
            LogRecord(  const LogLevel& level_ = LogLevel::INFO,
                        std::string_view message_ = "",
                        std::string_view formatted_message_ = "",
                        const std::optional<std::chrono::system_clock::time_point>& now_ = std::nullopt,
                        std::optional<std::string_view> file_ = std::nullopt,
                        std::optional<std::string_view> function_name_ = std::nullopt,
                        std::optional<std::size_t> line_ = std::nullopt) noexcept;
            //--------------------------
            LogLevel level;
            std::string_view message, formatted_message;
            std::optional<std::chrono::system_clock::time_point> now;
            std::optional<std::string_view> file, function_name;
            std::optional<std::size_t> line;
        //--------------------------------------------------------------
    }; // end struct LogRecord
    //--------------------------------------------------------------
    // The one definition of how a record prints (its finished line); each backend's formatter derives from it.
    //--------------------------------------------------------------
    template <typename Base>
    struct LogRecordFormat : Base {
        //--------------------------
        template <typename Context>
        auto format(const LogRecord& record, Context& context) const;
        //--------------------------
    };// end struct LogRecordFormat
    //--------------------------------------------------------------
} // namespace Logger
//--------------------------------------------------------------
#if LOGGER_HAS_STD_FORMAT
template <>
struct std::formatter<Logger::LogRecord> : Logger::LogRecordFormat<std::formatter<std::string_view>> {};
#else
template <>
struct fmt::formatter<Logger::LogRecord> : Logger::LogRecordFormat<fmt::formatter<std::string_view>> {};
#endif
//--------------------------------------------------------------
#include "LogRecord.tpp"
//--------------------------------------------------------------
