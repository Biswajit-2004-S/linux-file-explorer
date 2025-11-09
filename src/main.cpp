// src/main.cpp
// Simple File Explorer - Day 1
// Compile with: g++ -std=c++17 src/main.cpp -o file_explorer

#include <iostream>
#include <string>
#include <sstream>
#include <filesystem>
#include <iomanip>

namespace fs = std::filesystem;

class FileExplorer {
public:
    FileExplorer() {
        cwd = fs::current_path();
    }

    // returns current working directory as string
    std::string current_path_str() const {
        return cwd.string();
    }

    // Handle a full command line
    void handle_command(const std::string &line) {
        std::istringstream iss(line);
        std::string cmd;
        if (!(iss >> cmd)) return; // empty line

        if (cmd == "ls") {
            std::string arg;
            // if there is an argument, use it; otherwise list cwd
            if (iss >> std::ws && std::getline(iss, arg)) {
                // trim leading spaces
                if (!arg.empty() && arg.front() == ' ') arg.erase(0, arg.find_first_not_of(' '));
                if (!arg.empty()) cmd_ls(arg);
                else cmd_ls(""); // no arg after all
            } else {
                cmd_ls("");
            }
        } else if (cmd == "pwd") {
            cmd_pwd();
        } else if (cmd == "help") {
            print_help();
        } else if (cmd == "exit" || cmd == "quit") {
            running = false;
        } else {
            std::cout << "Unknown command: '" << cmd << "'. Type 'help' for list.\n";
        }
    }

    bool is_running() const { return running; }

private:
    fs::path cwd;
    bool running = true;

    void print_help() const {
        std::cout << "Simple File Explorer - Commands (Day 1)\n"
                  << "  ls [path]   - list files in current directory or given path\n"
                  << "  pwd         - print current directory\n"
                  << "  help        - show this help\n"
                  << "  exit, quit  - exit program\n";
    }

    void cmd_pwd() const {
        std::cout << cwd << '\n';
    }

    void cmd_ls(const std::string &arg) {
        fs::path target = cwd;
        if (!arg.empty()) {
            // if arg is absolute, use it; otherwise join with cwd
            fs::path p(arg);
            if (p.is_absolute()) target = p;
            else target = cwd / p;
        }

        try {
            if (!fs::exists(target)) {
                std::cerr << "ls: path does not exist: " << target << '\n';
                return;
            }
            if (!fs::is_directory(target)) {
                // if it's a file, just print file name
                std::cout << target.filename().string() << '\n';
                return;
            }

            // list directory entries
            for (auto &entry : fs::directory_iterator(target)) {
                auto p = entry.path();
                std::string name = p.filename().string();

                // mark directories with [D]
                if (fs::is_directory(p)) std::cout << "[D] ";
                else std::cout << "    ";

                std::cout << name << '\n';
            }
        } catch (const fs::filesystem_error &e) {
            std::cerr << "ls error: " << e.what() << '\n';
        }
    }
};

int main() {
    FileExplorer explorer;
    std::string line;

    std::cout << "Simple File Explorer (Day 1). Type 'help' for commands.\n";

    while (explorer.is_running()) {
        // show a prompt with last path part to avoid very long prompt
        fs::path p = fs::path(explorer.current_path_str());
        std::string prompt = p.filename().empty() ? p.string() : p.filename().string();
        std::cout << prompt << " > ";

        if (!std::getline(std::cin, line)) break; // EOF or ctrl+d
        explorer.handle_command(line);
    }

    std::cout << "Exiting. Goodbye.\n";
    return 0;
}
