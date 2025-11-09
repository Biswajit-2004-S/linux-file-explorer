// src/main.cpp
// Simple File Explorer - Day 2 (adds cd command)
// Compile: make (Makefile already set up)

#include <iostream>
#include <string>
#include <sstream>
#include <filesystem>
#include <iomanip>
#include <cstdlib>   // getenv

namespace fs = std::filesystem;

class FileExplorer {
public:
    FileExplorer() {
        cwd = fs::current_path();
        const char* home = std::getenv("HOME");
        homePath = home ? fs::path(home) : fs::path("/");
    }

    std::string current_path_str() const {
        return cwd.string();
    }

    void handle_command(const std::string &line) {
        std::string cmd;
        std::string rest;
        std::tie(cmd, rest) = split_command(line);

        if (cmd.empty()) return;

        if (cmd == "ls") {
            std::string arg = trim(rest);
            cmd_ls(arg);
        } else if (cmd == "pwd") {
            cmd_pwd();
        } else if (cmd == "cd") {
            std::string arg = trim(rest);
            cmd_cd(arg);
        } else if (cmd == "help") {
            print_help();
        } else if (cmd == "exit" || cmd == "quit") {
            running = false;
        } else {
            std::cout << "Unknown command: '" << cmd << "'. Type 'help'.\n";
        }
    }

    bool is_running() const { return running; }

private:
    fs::path cwd;
    fs::path homePath;
    bool running = true;

    static std::string trim(const std::string &s) {
        size_t a = s.find_first_not_of(" \t");
        if (a == std::string::npos) return "";
        size_t b = s.find_last_not_of(" \t");
        return s.substr(a, b - a + 1);
    }

    // Split first token as command and remainder as rest (preserve spaces in rest)
    static std::pair<std::string, std::string> split_command(const std::string &line) {
        std::istringstream iss(line);
        std::string cmd;
        if (!(iss >> cmd)) return {"", ""};
        std::string rest;
        std::getline(iss, rest); // get remainder including leading spaces
        return {cmd, rest};
    }

    void print_help() const {
        std::cout << "Commands (Day2):\n"
                  << "  ls [path]   - list files\n"
                  << "  pwd         - print full current directory\n"
                  << "  cd <dir>    - change directory (supports ~, absolute and relative)\n"
                  << "  help        - show help\n"
                  << "  exit, quit  - exit\n";
    }

    void cmd_pwd() const {
        std::cout << cwd << '\n';
    }

    void cmd_ls(const std::string &arg) {
        fs::path target = resolve_path(arg.empty() ? "." : arg);
        try {
            if (!fs::exists(target)) {
                std::cerr << "ls: path does not exist: " << target << '\n';
                return;
            }
            if (!fs::is_directory(target)) {
                std::cout << target.filename().string() << '\n';
                return;
            }
            for (auto &entry : fs::directory_iterator(target)) {
                auto p = entry.path();
                std::string name = p.filename().string();
                if (fs::is_directory(p)) std::cout << "[D] ";
                else std::cout << "    ";
                std::cout << name << '\n';
            }
        } catch (const fs::filesystem_error &e) {
            std::cerr << "ls error: " << e.what() << '\n';
        }
    }

    // cd implementation
    void cmd_cd(const std::string &arg) {
        std::string pathStr = trim(arg);
        if (pathStr.empty()) {
            // cd with no args goes to HOME
            cwd = homePath;
            return;
        }

        fs::path target = resolve_path(pathStr);

        try {
            if (!fs::exists(target)) {
                std::cerr << "cd: no such file or directory: " << target << '\n';
                return;
            }
            if (!fs::is_directory(target)) {
                std::cerr << "cd: not a directory: " << target << '\n';
                return;
            }
            cwd = fs::canonical(target);
        } catch (const fs::filesystem_error &e) {
            std::cerr << "cd error: " << e.what() << '\n';
        }
    }

    // Resolve ~ and relative/absolute paths against cwd
    fs::path resolve_path(const std::string &raw) const {
        if (raw.empty()) return cwd;
        std::string s = raw;

        // handle quoted path "like this"
        if ((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\'')) {
            s = s.substr(1, s.size()-2);
        }

        // expand ~ to home
        if (s == "~") return homePath;
        if (s.rfind("~/", 0) == 0) { // starts with ~/
            std::string tail = s.substr(2);
            return homePath / tail;
        }

        fs::path p(s);
        if (p.is_absolute()) return p;
        return cwd / p;
    }
};

int main() {
    FileExplorer explorer;
    std::string line;

    std::cout << "Simple File Explorer (Day 2). Type 'help' for commands.\n";

    while (explorer.is_running()) {
        // prompt: show last component or full root if empty
        fs::path p = fs::path(explorer.current_path_str());
        std::string prompt = p.filename().empty() ? p.string() : p.filename().string();
        std::cout << prompt << " > ";

        if (!std::getline(std::cin, line)) break;
        explorer.handle_command(line);
    }

    std::cout << "Exiting. Goodbye.\n";
    return 0;
}

