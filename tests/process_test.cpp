#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "../src/tools/exception.hpp"
#include "../src/tools/process.hpp"

namespace
{
    int checks = 0;

    void check(bool condition, const std::string& message)
    {
        ++checks;
        if(!condition)
            throw std::runtime_error(message);
    }

    std::string narrow(const std::wstring& text)
    {
        std::string out;
        for(const wchar_t c : text)
            out += static_cast<char>(c);
        return out;
    }

    void check_quote(const std::wstring& argument, const std::wstring& expected)
    {
        const std::wstring actual = process::quote_windows_argument(argument);
        check(actual == expected, "quote(" + narrow(argument) + ") = " + narrow(actual)
                                  + ", expected " + narrow(expected));
    }

    void test_windows_quoting()
    {
        check_quote(L"", L"\"\"");
        check_quote(L"-x", L"\"-x\"");
        check_quote(L"plain.bin", L"\"plain.bin\"");
        check_quote(L"a b", L"\"a b\"");
        check_quote(L"O'Brien (PS1)", L"\"O'Brien (PS1)\"");
        check_quote(L"a&b|$c", L"\"a&b|$c\"");
        // An embedded quote is escaped with one backslash.
        check_quote(L"a\"b", L"\"a\\\"b\"");
        // Backslashes not followed by a quote stay as they are.
        check_quote(L"a\\b", L"\"a\\b\"");
        // Backslashes before an embedded quote are doubled, then the quote is escaped.
        check_quote(L"a\\\"b", L"\"a\\\\\\\"b\"");
        check_quote(L"a\\\\\"b", L"\"a\\\\\\\\\\\"b\"");
        // Trailing backslashes are doubled so they do not escape the closing quote.
        check_quote(L"ab\\", L"\"ab\\\\\"");
        check_quote(L"ab\\\\", L"\"ab\\\\\\\\\"");
        check_quote(L"C:\\dir\\", L"\"C:\\dir\\\\\"");
        check_quote(L"$(touch pwned) `id` %PATH%", L"\"$(touch pwned) `id` %PATH%\"");
    }

    bool rejected(const std::filesystem::path& path, std::string& message)
    {
        try
        {
            process::validate_tool_path(path);
        }
        catch(RandomizerException& e)
        {
            message = e.what();
            return true;
        }
        return false;
    }

    void test_validation()
    {
        std::string message;
        const std::filesystem::path allowed[] = {
            "Alundra (USA) (Rev 1).bin",
            "/home/O'Brien/Games (PS1)/Alundra.bin",
            "a&b $c `d` ;e.bin",
            "./tmp_dump/",
            "100% saves/100%.bin",
            "caf\xC3\xA9/\xE6\x97\xA5\xE6\x9C\xAC.bin",
        };
        for(const std::filesystem::path& path : allowed)
            check(!rejected(path, message), "ordinary path was rejected: " + path.string());

        const std::string controls[] = {
            std::string("bad\nname.bin"),
            std::string("bad\tname.bin"),
            std::string("bad\rname.bin"),
            std::string("bad\x01name.bin"),
            std::string("bad\x7Fname.bin"),
        };
        for(const std::string& path : controls)
        {
            check(rejected(path, message), "control character was accepted");
            check(message.find("control character") != std::string::npos, "unclear control message: " + message);
        }

#if defined(_WIN32)
        for(const char* path : { "a\"b", "a<b", "a>b", "a|b", "a?b", "a*b" })
        {
            check(rejected(path, message), std::string("Windows special character was accepted: ") + path);
            check(message.find(path) != std::string::npos, "message does not name the path: " + message);
        }
#else
        // Without a shell these are ordinary filename characters on POSIX.
        for(const char* path : { "a\"b", "a<b", "a>b", "a|b", "a%b", "a?b", "a*b", "a\\b" })
            check(!rejected(path, message), std::string("POSIX filename character was rejected: ") + path);
#endif
    }

    // A log that cannot be opened must be reported as a log error, and the tool
    // must not be started.
    void check_log_error(const std::filesystem::path& program, const std::filesystem::path& log)
    {
        std::string message;
        bool threw = false;
        try
        {
            const process::ToolResult result = process::run_tool(program, {}, log);
            message = "unwritable log did not throw, exit code " + std::to_string(result.exit_code);
        }
        catch(RandomizerException& e)
        {
            message = e.what();
            threw = true;
        }
        const std::string expected = "Could not open tool log file for writing at path '"
                                     + process::display_path(log) + "'";
        check(threw && message == expected, "unexpected result for unwritable log: " + message);
    }

    void test_unwritable_log()
    {
        const std::filesystem::path root = std::filesystem::temp_directory_path() / "alundra_process_log_test";
        std::filesystem::remove_all(root);
        std::filesystem::create_directories(root);

        check_log_error(root / "unused-tool", root / "missing-directory" / "tool.log");
        // A directory cannot be opened as a file for writing.
        check_log_error(root / "unused-tool", root);

        const std::string text = "caf\xC3\xA9/\xE6\x97\xA5\xE6\x9C\xAC\n.bin";
        const std::u8string utf8(text.begin(), text.end());
        std::string message;
        check(rejected(std::filesystem::path(utf8), message), "control character in a non-ASCII path was accepted");
        check(message.find(text) != std::string::npos, "error message did not show the non-ASCII path: " + message);

        std::filesystem::remove_all(root);
    }

#ifndef WIN32
    std::string read_file(const std::filesystem::path& path)
    {
        std::ifstream in(path, std::ios::binary);
        std::ostringstream out;
        out << in.rdbuf();
        return out.str();
    }

    // Runs a stub script in place of dumpsxiso. The stub writes each argument it
    // received, separated by NUL, to argv.bin in the working directory.
    void test_arguments_arrive_intact()
    {
        const std::filesystem::path root = std::filesystem::temp_directory_path() / "alundra_process_test";
        std::filesystem::remove_all(root);
        std::filesystem::create_directories(root);
        const std::filesystem::path previous = std::filesystem::current_path();
        std::filesystem::current_path(root);

        const std::filesystem::path stub = root / "stub tool.sh";
        {
            std::ofstream out(stub);
            out << "#!/bin/sh\n"
                   ": > argv.bin\n"
                   "for a in \"$@\"; do printf '%s\\0' \"$a\" >> argv.bin; done\n"
                   "echo stub stdout\n"
                   "echo stub stderr >&2\n"
                   "exit \"${STUB_EXIT:-0}\"\n";
        }
        std::filesystem::permissions(stub, std::filesystem::perms::owner_all);

        const std::filesystem::path marker = root / "pwned";
        const std::vector<std::filesystem::path> arguments = {
            "disc $(touch '" + marker.string() + "').bin",
            "-x",
            "dir `touch '" + marker.string() + "'`",
            "quote\" and 'apostrophe' and spaces",
            "back\\slash",
            "semi;colon && echo hi | cat",
            "trailing\\",
            "",
        };

        const std::filesystem::path log = root / "tool.log";
        {
            std::ofstream header(log);
            header << ">>> header\n";
        }

        const process::ToolResult result = process::run_tool(stub, arguments, log);
        check(result.launched && result.exited && result.exit_code == 0, "stub did not run cleanly");
        check(!std::filesystem::exists(marker), "an argument was executed as a shell command");

        std::string expected;
        for(const std::filesystem::path& argument : arguments)
        {
            expected += argument.string();
            expected += '\0';
        }
        check(read_file(root / "argv.bin") == expected, "the stub received different arguments");

        const std::string logged = read_file(log);
        check(logged == ">>> header\nstub stdout\nstub stderr\n", "log was not appended as expected: " + logged);

        setenv("STUB_EXIT", "3", 1);
        const process::ToolResult failed = process::run_tool(stub, {}, log);
        unsetenv("STUB_EXIT");
        check(failed.launched && failed.exited && failed.exit_code == 3, "exit code 3 was not reported");

        const process::ToolResult missing = process::run_tool(root / "missing-tool", {}, log);
        check(missing.launched && missing.exited && missing.exit_code == 127, "missing tool was not reported as 127");

        bool threw = false;
        try
        {
            process::run_tool(stub, { std::filesystem::path(std::string("bad\nname")) }, log);
        }
        catch(RandomizerException&)
        {
            threw = true;
        }
        check(threw, "run_tool accepted a control character");

        std::filesystem::current_path(previous);
        std::filesystem::remove_all(root);
    }
#endif
}

int main()
{
    try
    {
        test_windows_quoting();
        test_validation();
        test_unwritable_log();
#ifndef WIN32
        test_arguments_arrive_intact();
#endif
    }
    catch(const std::exception& e)
    {
        std::cerr << "process_test failed: " << e.what() << std::endl;
        return 1;
    }
    std::cout << "process_test: " << checks << " checks passed" << std::endl;
    return 0;
}
