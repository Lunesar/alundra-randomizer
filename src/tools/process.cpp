#include "process.hpp"

#include <cerrno>
#include <exception>
#include <string>
#include <system_error>
#include <type_traits>

#if defined(_WIN32)
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
#else
    #include <fcntl.h>
    #include <spawn.h>
    #include <sys/wait.h>
    #include <unistd.h>

    extern char** environ;
#endif

#include "exception.hpp"

namespace process
{
    namespace
    {
        // Writes a control character as a hex code such as 0x0A, since the character
        // itself would not show up readably in an error message.
        std::string describe_character(char32_t value)
        {
            static const char* digits = "0123456789ABCDEF";
            std::string text = "0x";
            text += digits[(value >> 4) & 0xF];
            text += digits[value & 0xF];
            return text;
        }

        // Checks every path the tool will receive before anything is opened or started.
        void validate_all_paths(const std::filesystem::path& program,
                                const std::vector<std::filesystem::path>& arguments,
                                const std::filesystem::path& log_path)
        {
            validate_tool_path(program);
            for(const std::filesystem::path& argument : arguments)
                validate_tool_path(argument);
            validate_tool_path(log_path);
        }

        // The same message on both platforms when the tool log cannot be opened.
        [[noreturn]] void throw_log_error(const std::filesystem::path& log_path)
        {
            throw RandomizerException("Could not open tool log file for writing at path '"
                                      + display_path(log_path) + "'");
        }
    }

    // Converts a path to text for logs and error messages. Windows stores paths as wide
    // characters, and path.string() fails there when a character is not in the local
    // code page, so use UTF-8 instead. POSIX paths are kept as their original bytes.
    std::string display_path(const std::filesystem::path& path)
    {
#if defined(_WIN32)
        try
        {
            const std::u8string utf8 = path.u8string();
            return std::string(utf8.begin(), utf8.end());
        }
        catch(const std::exception&)
        {
            // Not valid Unicode: still show something rather than hiding the original error.
            std::string fallback;
            for(const wchar_t character : path.native())
                fallback += (character < 128) ? static_cast<char>(character) : '?';
            return fallback;
        }
#else
        return path.native();
#endif
    }

    // Paths come from the user (--input, --outputrom, --verbose) and, through the
    // Archipelago patcher, from the name of a downloaded .apalundra file. The tools are
    // started without a shell, so characters such as spaces, apostrophes, parentheses,
    // &, $, % or non-ASCII letters are harmless and stay allowed: real folders use them,
    // for example "C:\Users\O'Brien\Games (PS1)\". Only characters that cannot be part
    // of a legitimate path are refused:
    //   - control characters (below 0x20, and 0x7F) on every platform;
    //   - on Windows, " < > | ? *, which Windows itself forbids in file names.
    void validate_tool_path(const std::filesystem::path& path)
    {
        for(const auto character : path.native())
        {
            const char32_t value = static_cast<std::make_unsigned_t<std::remove_cv_t<decltype(character)>>>(character);
            if(value < 0x20 || value == 0x7F)
            {
                throw RandomizerException("Path '" + display_path(path) + "' contains a control character ("
                                          + describe_character(value) + "), which is not allowed.");
            }
#if defined(_WIN32)
            if(value == L'"' || value == L'<' || value == L'>' || value == L'|'
               || value == L'?' || value == L'*')
            {
                std::string shown(1, static_cast<char>(value));
                throw RandomizerException("Path '" + display_path(path) + "' contains '" + shown
                                          + "', which is not allowed in a Windows path.");
            }
#endif
        }
    }

    // Microsoft C runtime argument parsing: backslashes are literal unless they come
    // right before a double quote. Before a quote, 2n backslashes become n backslashes
    // and the quote ends the argument; 2n+1 backslashes become n backslashes and a
    // literal quote. So backslashes are doubled only when they precede a quote,
    // including the closing quote added here.
    std::wstring quote_windows_argument(const std::wstring& argument)
    {
        std::wstring quoted = L"\"";
        size_t backslashes = 0;

        for(const wchar_t character : argument)
        {
            if(character == L'\\')
            {
                ++backslashes;
                continue;
            }

            if(character == L'"')
            {
                quoted.append(backslashes * 2 + 1, L'\\');
                quoted += L'"';
            }
            else
            {
                quoted.append(backslashes, L'\\');
                quoted += character;
            }
            backslashes = 0;
        }

        quoted.append(backslashes * 2, L'\\');
        quoted += L'"';
        return quoted;
    }

#if defined(_WIN32)
    namespace
    {
        // Owns a Windows handle and closes it when it goes out of scope, including
        // when an exception is thrown.
        class Handle
        {
        public:
            explicit Handle(HANDLE handle) : _handle(handle) {}
            Handle(const Handle&) = delete;
            Handle& operator=(const Handle&) = delete;

            ~Handle()
            {
                close();
            }

            HANDLE get() const
            {
                return _handle;
            }

            void close()
            {
                if(_handle != nullptr && _handle != INVALID_HANDLE_VALUE)
                {
                    CloseHandle(_handle);
                    _handle = nullptr;
                }
            }

        private:
            HANDLE _handle;
        };

        // Closes both handles Windows returns for a started process when the tool is done.
        struct ChildProcess
        {
            Handle process;
            Handle thread;
        };

        struct StartedProcess
        {
            bool started = false;
            PROCESS_INFORMATION info{};
        };

        // CreateProcessW takes the whole command line as one string, so each argument
        // is quoted with the C runtime rules. Wide strings keep non-ASCII paths intact.
        std::wstring build_command_line(const std::filesystem::path& program,
                                        const std::vector<std::filesystem::path>& arguments)
        {
            std::wstring command_line = quote_windows_argument(program.native());
            for(const std::filesystem::path& argument : arguments)
                command_line += L" " + quote_windows_argument(argument.native());
            return command_line;
        }

        // Opens the log for appending. The handle is marked inheritable so the tool
        // can write its output to the same file.
        Handle open_inheritable_log(const std::filesystem::path& log_path)
        {
            SECURITY_ATTRIBUTES inheritable{};
            inheritable.nLength = sizeof(inheritable);
            inheritable.bInheritHandle = TRUE;

            HANDLE log = CreateFileW(log_path.c_str(), FILE_APPEND_DATA,
                                     FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                     &inheritable, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if(log == INVALID_HANDLE_VALUE)
                throw_log_error(log_path);
            return Handle(log);
        }

        // Starts exactly the given program, without searching PATH. The tool keeps our
        // standard input, and its standard output and error go to the log.
        StartedProcess start_process(const std::filesystem::path& program, std::wstring& command_line, HANDLE log)
        {
            STARTUPINFOW startup{};
            startup.cb = sizeof(startup);
            startup.dwFlags = STARTF_USESTDHANDLES;
            startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
            startup.hStdOutput = log;
            startup.hStdError = log;

            StartedProcess child;
            child.started = CreateProcessW(program.c_str(), command_line.data(), nullptr, nullptr, TRUE,
                                           0, nullptr, nullptr, &startup, &child.info) != FALSE;
            return child;
        }

        // Waits for the tool to finish and reads its exit code.
        ToolResult wait_for_exit(const PROCESS_INFORMATION& info)
        {
            ChildProcess child{ Handle(info.hProcess), Handle(info.hThread) };

            WaitForSingleObject(info.hProcess, INFINITE);
            DWORD code = 0;
            GetExitCodeProcess(info.hProcess, &code);

            ToolResult result;
            result.launched = true;
            result.exited = true;
            result.exit_code = static_cast<int>(code);
            result.wait_status = result.exit_code;
            return result;
        }
    }

    ToolResult run_tool(const std::filesystem::path& program,
                        const std::vector<std::filesystem::path>& arguments,
                        const std::filesystem::path& log_path)
    {
        validate_all_paths(program, arguments, log_path);
        std::wstring command_line = build_command_line(program, arguments);
        Handle log = open_inheritable_log(log_path);

        const StartedProcess child = start_process(program, command_line, log.get());
        // The tool has its own copy of the log handle now.
        log.close();
        if(!child.started)
            return ToolResult{};
        return wait_for_exit(child.info);
    }
#else
    namespace
    {
        // Owns a file descriptor and closes it when it goes out of scope, including
        // when an exception is thrown.
        class FileDescriptor
        {
        public:
            explicit FileDescriptor(int fd) : _fd(fd) {}
            FileDescriptor(const FileDescriptor&) = delete;
            FileDescriptor& operator=(const FileDescriptor&) = delete;

            ~FileDescriptor()
            {
                close();
            }

            int get() const
            {
                return _fd;
            }

            void close()
            {
                if(_fd >= 0)
                {
                    ::close(_fd);
                    _fd = -1;
                }
            }

        private:
            int _fd;
        };

        // Holds the program name and arguments in the form posix_spawn expects.
        // The pointers refer to the stored strings, so the list cannot be copied or moved.
        struct ArgumentList
        {
            std::vector<std::string> storage;
            std::vector<char*> argv;

            ArgumentList(const std::filesystem::path& program,
                         const std::vector<std::filesystem::path>& arguments)
            {
                storage.push_back(program.native());
                for(const std::filesystem::path& argument : arguments)
                    storage.push_back(argument.native());

                for(std::string& argument : storage)
                    argv.push_back(argument.data());
                argv.push_back(nullptr);
            }

            ArgumentList(const ArgumentList&) = delete;
            ArgumentList& operator=(const ArgumentList&) = delete;
        };

        // Opens the log here, before starting anything, so a log that cannot be written
        // is reported as a log error and not mistaken for a problem with the tool.
        // The returned descriptor is always above stderr, so moving it onto stdout and
        // stderr in the child cannot get them mixed up.
        FileDescriptor open_log_for_append(const std::filesystem::path& log_path)
        {
            int fd;
            do
            {
                fd = ::open(log_path.c_str(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0666);
            }
            while(fd < 0 && errno == EINTR);
            if(fd < 0)
                throw_log_error(log_path);

            // open() reuses the lowest free descriptor, which may be stdin, stdout or
            // stderr if that one was closed. Move the log out of the way in that case.
            if(fd <= STDERR_FILENO)
            {
                const int moved = ::fcntl(fd, F_DUPFD_CLOEXEC, STDERR_FILENO + 1);
                ::close(fd);
                if(moved < 0)
                    throw_log_error(log_path);
                fd = moved;
            }
            return FileDescriptor(fd);
        }

        // Describes the redirection done in the child just before the tool starts:
        // stdout and stderr both go to the log, like ">> log 2>&1". stdin is left alone.
        class FileActions
        {
        public:
            explicit FileActions(int log_fd)
            {
                check(posix_spawn_file_actions_init(&_actions));
                int error = posix_spawn_file_actions_adddup2(&_actions, log_fd, STDOUT_FILENO);
                if(error == 0)
                    error = posix_spawn_file_actions_adddup2(&_actions, log_fd, STDERR_FILENO);
                if(error == 0)
                    error = posix_spawn_file_actions_addclose(&_actions, log_fd);
                if(error != 0)
                {
                    // A constructor that throws does not run its destructor.
                    posix_spawn_file_actions_destroy(&_actions);
                    check(error);
                }
            }

            FileActions(const FileActions&) = delete;
            FileActions& operator=(const FileActions&) = delete;

            ~FileActions()
            {
                posix_spawn_file_actions_destroy(&_actions);
            }

            const posix_spawn_file_actions_t* get() const
            {
                return &_actions;
            }

        private:
            posix_spawn_file_actions_t _actions;

            static void check(int error)
            {
                if(error != 0)
                    throw RandomizerException("Could not redirect tool output to the log file: "
                                              + std::generic_category().message(error));
            }
        };

        struct StartedProcess
        {
            pid_t pid = -1;
            int error = 0;
        };

        // Starts exactly the given program with its arguments. posix_spawn does not use
        // a shell and does not search PATH.
        StartedProcess start_process(const std::filesystem::path& program, const ArgumentList& arguments,
                                     const FileActions& actions)
        {
            StartedProcess child;
            child.error = posix_spawn(&child.pid, program.c_str(), actions.get(), nullptr,
                                      arguments.argv.data(), environ);
            return child;
        }

        // Reports a program that could not be started the way the shell used to:
        // 127 when it was not found, 126 when it could not be executed.
        ToolResult result_from_spawn_error(int error)
        {
            ToolResult result;
            if(error == ENOENT || error == EACCES || error == ENOTDIR || error == ELOOP || error == ENOEXEC)
            {
                result.launched = true;
                result.exited = true;
                result.exit_code = (error == ENOENT || error == ENOTDIR) ? 127 : 126;
                result.wait_status = result.exit_code << 8;
            }
            return result;
        }

        // Waits for the tool to finish. A signal interrupting the wait only means
        // the wait has to be repeated.
        ToolResult wait_for_child(pid_t child)
        {
            ToolResult result;
            int status = 0;
            while(waitpid(child, &status, 0) < 0)
            {
                if(errno != EINTR)
                    return result;
            }

            result.launched = true;
            result.wait_status = status;
            result.exited = WIFEXITED(status);
            result.exit_code = result.exited ? WEXITSTATUS(status) : status;
            return result;
        }
    }

    ToolResult run_tool(const std::filesystem::path& program,
                        const std::vector<std::filesystem::path>& arguments,
                        const std::filesystem::path& log_path)
    {
        validate_all_paths(program, arguments, log_path);
        const ArgumentList argument_list(program, arguments);
        FileDescriptor log = open_log_for_append(log_path);
        const FileActions actions(log.get());

        const StartedProcess child = start_process(program, argument_list, actions);
        // The tool has its own copies of the log descriptor now.
        log.close();
        if(child.error != 0)
            return result_from_spawn_error(child.error);
        return wait_for_child(child.pid);
    }
#endif
}
