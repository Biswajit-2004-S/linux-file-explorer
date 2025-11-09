// src/main.cpp
// Simple File Explorer - Day 4 (adds search functionality)
// Compile with: make

#include <iostream>
#include <string>
#include <sstream>
#include <vector>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <cstdlib>
#include <chrono>
#include <regex>

namespace fs = std::filesystem;

// Helper: split args preserving quoted tokens
static std::vector<std::string> split_args_preserve_quotes(const std::string &s) {
    std::vector<std::string> out;
    std::istringstream iss(s);
    std::string token;
    while (iss >> std::ws) {
        if (iss.peek() == '"' || iss.peek() == '\'') {
            char quote = iss.get();
            std::string part;
            char c;
            while (iss.get(c)) {
                if (c == quote) break;
                part.push_back(c);
            }
            out.push_back(part);
        } else {
            if (!(iss >> token)) break;
            out.push_back(token);
        }
    }
    return out;
}

// Convert a shell-style glob pattern (with * and ?) to a regex string.
// Escape other regex meta-characters.
static std::string glob_to_regex(const std::string &glob) {
    std::string re;
    re.reserve(glob.size() * 2);
    for (size_t i = 0; i < glob.size(); ++i) {
        char c = glob[i];
        switch (c) {
            case '*': re += ".*"; break;
            case '?': re += "."; break;
            case '.': re += "\\."; break;
            case '\\': re += "\\\\"; break;
            case '+': case '^': case '$': case '(': case ')':
            case '{': case '}': case '[': case ']': case '|':
                re.push_back('\\'); re.push_back(c); break;
            default:
                re.push_back(c);
        }
    }
    return "^" + re + "$";
}

class FileExplorer {
public:
    FileExplorer() {
        cwd = fs::current_path();
        const char* home = std::getenv("HOME");
        homePath = home ? fs::path(home) : fs::path("/");
    }

    std::string current_path_str() const { return cwd.string(); }
    bool is_running() const { return running; }

    void handle_command(const std::string &line) {
        auto parts = split_into_command_and_args(line);
        std::string cmd = parts.first;
        std::string rest = parts.second;

        if (cmd.empty()) return;

        if (cmd == "ls") cmd_ls(trim(rest));
        else if (cmd == "pwd") cmd_pwd();
        else if (cmd == "cd") cmd_cd(trim(rest));
        else if (cmd == "help") print_help();
        else if (cmd == "exit" || cmd == "quit") running = false;
        else if (cmd == "cp") cmd_cp(rest);
        else if (cmd == "mv") cmd_mv(rest);
        else if (cmd == "rm") cmd_rm(rest);
        else if (cmd == "mkdir") cmd_mkdir(trim(rest));
        else if (cmd == "touch") cmd_touch(trim(rest));
        else if (cmd == "search") cmd_search(rest);
        else std::cout << "Unknown command: '" << cmd << "'. Type 'help'.\n";
    }

private:
    fs::path cwd;
    fs::path homePath;
    bool running = true;

    // --- Utility helpers ---
    static std::string trim(const std::string &s) {
        size_t a = s.find_first_not_of(" \t");
        if (a == std::string::npos) return "";
        size_t b = s.find_last_not_of(" \t");
        return s.substr(a, b - a + 1);
    }

    static std::pair<std::string, std::string> split_into_command_and_args(const std::string &line) {
        std::istringstream iss(line);
        std::string cmd;
        if (!(iss >> cmd)) return {"", ""};
        std::string rest;
        std::getline(iss, rest);
        return {cmd, rest};
    }

    fs::path resolve_path(const std::string &raw) const {
        if (raw.empty()) return cwd;
        std::string s = raw;
        // remove surrounding quotes if present
        if (s.size() >= 2 && ((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\''))) {
            s = s.substr(1, s.size()-2);
        }
        if (s == "~") return homePath;
        if (s.rfind("~/", 0) == 0) return homePath / s.substr(2);
        fs::path p(s);
        if (p.is_absolute()) return p;
        return cwd / p;
    }

    void print_help() const {
        std::cout << "Commands (Day4):\n"
                  << "  ls [path]\n"
                  << "  pwd\n"
                  << "  cd <dir>\n"
                  << "  cp [-r] <src> <dst>\n"
                  << "  mv <src> <dst>\n"
                  << "  rm [-r] <path>\n"
                  << "  mkdir <name>\n"
                  << "  touch <file>\n"
                  << "  search [-r] <pattern> [path]\n"
                  << "      pattern supports * and ? (e.g. *.cpp, data?.txt)\n"
                  << "      -r: recursive (search in subdirectories)\n"
                  << "  help\n"
                  << "  exit\n";
    }

    void cmd_pwd() const { std::cout << cwd << '\n'; }

    void cmd_ls(const std::string &arg) {
        fs::path target = resolve_path(arg.empty() ? "." : arg);
        try {
            if (!fs::exists(target)) { std::cerr << "ls: path does not exist: " << target << '\n'; return; }
            if (!fs::is_directory(target)) { std::cout << target.filename().string() << '\n'; return; }
            for (auto &entry : fs::directory_iterator(target)) {
                auto p = entry.path();
                std::cout << (fs::is_directory(p) ? "[D] " : "    ") << p.filename().string() << '\n';
            }
        } catch (const fs::filesystem_error &e) { std::cerr << "ls error: " << e.what() << '\n'; }
    }

    void cmd_cd(const std::string &arg) {
        std::string a = trim(arg);
        if (a.empty()) { cwd = homePath; return; }
        fs::path target = resolve_path(a);
        try {
            if (!fs::exists(target)) { std::cerr << "cd: no such file or directory: " << target << '\n'; return; }
            if (!fs::is_directory(target)) { std::cerr << "cd: not a directory: " << target << '\n'; return; }
            cwd = fs::canonical(target);
        } catch (const fs::filesystem_error &e) { std::cerr << "cd error: " << e.what() << '\n'; }
    }

    // ---------- Day3 commands (cp/mv/rm/mkdir/touch) ----------
    void cmd_cp(const std::string &rest) {
        auto args = split_args_preserve_quotes(rest);
        bool recursive = false;
        std::vector<std::string> files;
        for (auto &a : args) {
            if (a == "-r") recursive = true;
            else files.push_back(a);
        }
        if (files.size() != 2) { std::cerr << "Usage: cp [-r] <src> <dst>\n"; return; }
        fs::path src = resolve_path(files[0]);
        fs::path dst = resolve_path(files[1]);
        try {
            if (!fs::exists(src)) { std::cerr << "cp: source does not exist: " << src << '\n'; return; }
            if (fs::is_directory(src)) {
                if (!recursive) { std::cerr << "cp: source is a directory. Use -r to copy recursively.\n"; return; }
                fs::copy(src, dst, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
            } else {
                if (dst.has_parent_path() && !fs::exists(dst.parent_path())) fs::create_directories(dst.parent_path());
                fs::copy_file(src, dst, fs::copy_options::overwrite_existing);
            }
            std::cout << "Copied.\n";
        } catch (const fs::filesystem_error &e) { std::cerr << "cp error: " << e.what() << '\n'; }
    }

    void cmd_mv(const std::string &rest) {
        auto args = split_args_preserve_quotes(rest);
        if (args.size() != 2) { std::cerr << "Usage: mv <src> <dst>\n"; return; }
        fs::path src = resolve_path(args[0]);
        fs::path dst = resolve_path(args[1]);
        try {
            if (!fs::exists(src)) { std::cerr << "mv: source does not exist: " << src << '\n'; return; }
            fs::rename(src, dst);
            std::cout << "Moved.\n";
        } catch (const fs::filesystem_error &e) {
            // fallback copy+remove
            try {
                if (fs::is_directory(src)) {
                    fs::copy(src, dst, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
                    fs::remove_all(src);
                } else {
                    if (dst.has_parent_path() && !fs::exists(dst.parent_path())) fs::create_directories(dst.parent_path());
                    fs::copy_file(src, dst, fs::copy_options::overwrite_existing);
                    fs::remove(src);
                }
                std::cout << "Moved (via copy+remove fallback).\n";
            } catch (const fs::filesystem_error &e2) { std::cerr << "mv error: " << e2.what() << '\n'; }
        }
    }

    void cmd_rm(const std::string &rest) {
        auto args = split_args_preserve_quotes(rest);
        bool recursive = false;
        std::vector<std::string> files;
        for (auto &a : args) {
            if (a == "-r") recursive = true;
            else files.push_back(a);
        }
        if (files.size() != 1) { std::cerr << "Usage: rm [-r] <path>\n"; return; }
        fs::path target = resolve_path(files[0]);
        try {
            if (!fs::exists(target)) { std::cerr << "rm: path does not exist: " << target << '\n'; return; }
            if (fs::is_directory(target)) {
                if (!recursive) { std::cerr << "rm: path is a directory. Use -r to remove recursively.\n"; return; }
                fs::remove_all(target);
            } else {
                fs::remove(target);
            }
            std::cout << "Removed.\n";
        } catch (const fs::filesystem_error &e) { std::cerr << "rm error: " << e.what() << '\n'; }
    }

    void cmd_mkdir(const std::string &rest) {
        std::string arg = trim(rest);
        if (arg.empty()) { std::cerr << "Usage: mkdir <directory_name>\n"; return; }
        fs::path target = resolve_path(arg);
        try {
            if (fs::exists(target)) { std::cerr << "mkdir: already exists: " << target << '\n'; return; }
            fs::create_directories(target);
            std::cout << "Directory created: " << target << '\n';
        } catch (const fs::filesystem_error &e) { std::cerr << "mkdir error: " << e.what() << '\n'; }
    }

    void cmd_touch(const std::string &rest) {
        std::string arg = trim(rest);
        if (arg.empty()) { std::cerr << "Usage: touch <file>\n"; return; }
        fs::path target = resolve_path(arg);
        try {
            if (fs::exists(target)) {
                // bump mtime by 1 second (works with C++17)
                auto t = fs::last_write_time(target);
                fs::last_write_time(target, t + std::chrono::seconds(1));
            } else {
                if (target.has_parent_path() && !fs::exists(target.parent_path())) fs::create_directories(target.parent_path());
                std::ofstream ofs(target.string(), std::ios::app);
                ofs.close();
            }
            std::cout << "Touched: " << target << '\n';
        } catch (const fs::filesystem_error &e) { std::cerr << "touch error: " << e.what() << '\n'; }
    }

    // ---------- Day4: search implementation ----------
    // usage:
    //   search <pattern>
    //   search -r <pattern>
    //   search <pattern> <path>
    //   search -r <pattern> <path>
    void cmd_search(const std::string &rest) {
        auto args = split_args_preserve_quotes(rest);
        bool recursive = false;
        std::string pattern;
        fs::path search_root = cwd;

        // parse args: possible orders: [-r] <pattern> [path]
        size_t idx = 0;
        if (idx < args.size() && args[idx] == "-r") { recursive = true; idx++; }
        if (idx < args.size()) { pattern = args[idx++]; }
        if (idx < args.size()) { search_root = resolve_path(args[idx++]); }

        if (pattern.empty()) {
            std::cerr << "Usage: search [-r] <pattern> [path]\n";
            return;
        }

        if (!fs::exists(search_root) || !fs::is_directory(search_root)) {
            std::cerr << "search: path does not exist or is not a directory: " << search_root << '\n';
            return;
        }

        std::string regex_str = glob_to_regex(pattern);
        std::regex re;
        try {
            re = std::regex(regex_str, std::regex_constants::ECMAScript | std::regex_constants::icase);
        } catch (const std::regex_error &e) {
            std::cerr << "search: invalid pattern\n";
            return;
        }

        if (recursive) {
            for (auto it = fs::recursive_directory_iterator(search_root, fs::directory_options::skip_permission_denied); it != fs::recursive_directory_iterator(); ++it) {
                try {
                    const auto &p = it->path();
                    std::string name = p.filename().string();
                    if (std::regex_match(name, re)) std::cout << p << '\n';
                } catch (const fs::filesystem_error &) {
                    // skip entries that cannot be accessed
                }
            }
        } else {
            for (auto &entry : fs::directory_iterator(search_root)) {
                try {
                    auto p = entry.path();
                    std::string name = p.filename().string();
                    if (std::regex_match(name, re)) std::cout << p << '\n';
                } catch (const fs::filesystem_error &) { }
            }
        }
    }
};

int main() {
    FileExplorer explorer;
    std::string line;
    std::cout << "Simple File Explorer (Day 4). Type 'help' for commands.\n";
    while (explorer.is_running()) {
        fs::path p = fs::path(explorer.current_path_str());
        std::string prompt = p.filename().empty() ? p.string() : p.filename().string();
        std::cout << prompt << " > ";
        if (!std::getline(std::cin, line)) break;
        explorer.handle_command(line);
    }
    std::cout << "Exiting. Goodbye.\n";
    return 0;
}

