//--------------------------------------------------------------
// Text format unit test (GoogleTest): the level, the record and a whole console line.
// The build picks the fmt or the std::print path; the expected bytes follow that choice.
//--------------------------------------------------------------
#include "Logger.hpp"
#include "LogLevel.hpp"
#include "LogRecord.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstdio>
#include <string>
#include <string_view>

#include <unistd.h>
//--------------------------------------------------------------
namespace {
    //--------------------------
    constexpr std::size_t STAMP_LENGTH = 19UL; // "YYYY-MM-DD HH:MM:SS"
    //--------------------------
    std::string text_of(const Logger::LogLevel level) {
#if LOGGER_HAS_STD_FORMAT
        return std::format("{}", level);
#else
        return fmt::format("{}", level);
#endif
    }
    //--------------------------
    std::string text_of(const Logger::LogRecord& record) {
#if LOGGER_HAS_STD_FORMAT
        return std::format("{}", record);
#else
        return fmt::format("{}", record);
#endif
    }
    //--------------------------
    // Runs `emit` with the given descriptor sent to a file and returns what was written.
    template <typename Emit>
    std::string captured(const int descriptor, Emit emit) {
        std::fflush(stdout);
        std::fflush(stderr);
        const int saved = ::dup(descriptor);
        std::FILE* file = std::fopen("gtest_format_capture.txt", "w");
        ::dup2(::fileno(file), descriptor);
        emit();
        std::fflush(stdout);
        std::fflush(stderr);
        ::dup2(saved, descriptor);
        ::close(saved);
        std::fclose(file);
        std::FILE* const read = std::fopen("gtest_format_capture.txt", "r");
        std::string      text;
        std::array<char, 256> block{};
        std::size_t           got = 0;
        while (read != nullptr and (got = std::fread(block.data(), 1UL, block.size(), read)) > 0) {
            text.append(block.data(), got);
        }
        if (read != nullptr) {
            std::fclose(read);
        }
        return text;
    }
    //--------------------------
    bool has_stamp(const std::string& line) {
        if (line.size() < STAMP_LENGTH) {
            return false;
        }
        const std::string_view stamp = std::string_view(line).substr(0, STAMP_LENGTH);
        for (std::size_t i = 0; i < STAMP_LENGTH; ++i) {
            const bool separator = (i == 4 or i == 7) ? stamp[i] == '-' : (i == 10) ? stamp[i] == ' '
                                 : (i == 13 or i == 16) ? stamp[i] == ':' : (stamp[i] >= '0' and stamp[i] <= '9');
            if (!separator) {
                return false;
            }
        }
        return true;
    }
    //--------------------------
}// end anonymous namespace
//--------------------------------------------------------------
TEST(Format, LogLevelText) {
    EXPECT_EQ(text_of(Logger::LogLevel::DEBUG), "DEBUG");
    EXPECT_EQ(text_of(Logger::LogLevel::ERROR), "ERROR");
    EXPECT_EQ(text_of(Logger::LogLevel::WARNING), "WARNING");
    EXPECT_EQ(text_of(Logger::LogLevel::INFO), "INFO");
    EXPECT_EQ(text_of(static_cast<Logger::LogLevel>(0)), "UNKNOWN");
}
//--------------------------------------------------------------
TEST(Format, RecordText) {
    const Logger::LogRecord record(Logger::LogLevel::INFO, "message", "the whole line");
    EXPECT_EQ(text_of(record), "the whole line");
}
//--------------------------------------------------------------
TEST(Format, InfoLine) {
    const std::string out = captured(STDOUT_FILENO, [] { Logger::Logger::instance().info("hello {}", 7); });
    ASSERT_TRUE(has_stamp(out));
    EXPECT_EQ(out.substr(STAMP_LENGTH), " [INFO]: hello 7\n");
}
//--------------------------------------------------------------
TEST(Format, ErrorLine) {
#if LOGGER_HAS_STD_FORMAT
    const std::string out = captured(STDERR_FILENO, [] { Logger::Logger::instance().error("bad {}", 1); });
    constexpr std::string_view begin = "\x1b[31m";
    constexpr std::string_view end   = "\x1b[0m\n";
#else
    const std::string out = captured(STDOUT_FILENO, [] { Logger::Logger::instance().error("bad {}", 1); });
    constexpr std::string_view begin = "\x1b[38;2;255;000;000m"; // fmt pads each channel to three digits
    constexpr std::string_view end   = "\n\x1b[0m"; // fmt ends the colour after the newline
#endif
    ASSERT_GT(out.size(), begin.size() + end.size());
    EXPECT_EQ(out.substr(0, begin.size()), begin);
    const std::string line = out.substr(begin.size());
    ASSERT_TRUE(has_stamp(line));
    EXPECT_EQ(line.substr(STAMP_LENGTH), std::string(" [ERROR]: bad 1") + std::string(end));
}
//--------------------------------------------------------------
