#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace process
{
    // How a tool finished. "launched" is false when the tool could not be started at all.
    // "exited" is false when the tool was stopped by a signal (POSIX only).
    struct ToolResult
    {
        bool launched = false;
        bool exited = false;
        int exit_code = 0;
        int wait_status = 0;
    };

    // Converts a path to text for logs and error messages without failing on
    // characters the local code page cannot represent. Windows paths become UTF-8.
    std::string display_path(const std::filesystem::path& path);

    // Throws a RandomizerException naming the path when it holds a character that is
    // never valid in a file path (see process.cpp for the list).
    void validate_tool_path(const std::filesystem::path& path);

    // Quotes one argument following the Microsoft C runtime rules, so the tool's argv
    // receives it unchanged. Always wraps the argument in double quotes.
    // Platform independent so it can be unit tested on any OS.
    std::wstring quote_windows_argument(const std::wstring& argument);

    // Runs a program directly, without a shell, passing each argument as is.
    // stdout and stderr of the program are appended to log_path, like ">> log 2>&1".
    // Every path is checked with validate_tool_path first.
    ToolResult run_tool(const std::filesystem::path& program,
                        const std::vector<std::filesystem::path>& arguments,
                        const std::filesystem::path& log_path);
}
