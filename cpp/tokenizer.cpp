#include <algorithm>
#include <chrono>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <vector>

static bool is_alpha_or_digit(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9');
}

static char to_lower(char c) {
    if (c >= 'A' && c <= 'Z') return c + ('a' - 'A');
    return c;
}

static std::vector<std::string> tokenize(const std::string &text) {
    std::vector<std::string> tokens;
    std::string current;

    for (size_t i = 0; i < text.size(); i++) {
        char c = text[i];
        if (is_alpha_or_digit(c)) {
            current.push_back(to_lower(c));
        } else if (c == '-' && !current.empty() && i + 1 < text.size() &&
                   is_alpha_or_digit(text[i + 1])) {
            current.push_back('-');
        } else if (c == '\'' && !current.empty() && i + 1 < text.size() &&
                   is_alpha_or_digit(text[i + 1])) {
        } else {
            if (!current.empty() && current.back() == '-') {
                current.pop_back();
            }
            if (current.size() >= 2) {
                tokens.push_back(current);
            }
            current.clear();
        }
    }
    if (!current.empty() && current.back() == '-') current.pop_back();
    if (current.size() >= 2) tokens.push_back(current);

    return tokens;
}

static std::vector<std::string> list_files(const std::string &dir) {
    std::vector<std::string> files;
    DIR *d = opendir(dir.c_str());
    if (!d) return files;
    struct dirent *entry;
    while ((entry = readdir(d)) != nullptr) {
        std::string name = entry->d_name;
        if (name.size() > 4 && name.substr(name.size() - 4) == ".txt") {
            files.push_back(dir + "/" + name);
        }
    }
    closedir(d);
    std::sort(files.begin(), files.end());
    return files;
}

static std::string read_file(const std::string &path) {
    std::ifstream f(path);
    if (!f.is_open()) return "";
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <input_dir> <output_dir>" << std::endl;
        return 1;
    }

    std::string input_dir = argv[1];
    std::string output_dir = argv[2];
    std::string tokens_dir = output_dir + "/tokens";

    mkdir(output_dir.c_str(), 0755);
    mkdir(tokens_dir.c_str(), 0755);

    auto files = list_files(input_dir);
    if (files.empty()) {
        std::cerr << "No .txt files found in " << input_dir << std::endl;
        return 1;
    }

    std::map<std::string, int> global_freq;
    long long total_tokens = 0;
    long long total_token_len = 0;
    long long total_input_bytes = 0;

    auto start = std::chrono::high_resolution_clock::now();

    for (size_t i = 0; i < files.size(); i++) {
        std::string content = read_file(files[i]);
        total_input_bytes += content.size();

        size_t line1 = content.find('\n');
        size_t line2 = (line1 != std::string::npos) ? content.find('\n', line1 + 1) : std::string::npos;
        std::string body = (line2 != std::string::npos) ? content.substr(line2 + 1) : content;

        auto tokens = tokenize(body);
        total_tokens += tokens.size();

        char fname[64];
        snprintf(fname, sizeof(fname), "%06zu.tok", i);
        std::ofstream out(tokens_dir + "/" + fname);
        for (auto &t : tokens) {
            total_token_len += t.size();
            global_freq[t]++;
            out << t << "\n";
        }

        if ((i + 1) % 1000 == 0 || i + 1 == files.size()) {
            std::cerr << "\rTokenized " << (i + 1) << "/" << files.size() << " documents" << std::flush;
        }
    }
    std::cerr << std::endl;

    auto end = std::chrono::high_resolution_clock::now();
    double elapsed_ms = std::chrono::duration<double, std::milli>(end - start).count();

    std::vector<std::pair<int, std::string>> freq_vec;
    freq_vec.reserve(global_freq.size());
    for (auto &kv : global_freq) {
        freq_vec.push_back({kv.second, kv.first});
    }
    std::sort(freq_vec.begin(), freq_vec.end(), [](auto &a, auto &b) {
        return a.first > b.first;
    });

    std::ofstream freq_out(output_dir + "/freq.txt");
    for (auto &p : freq_vec) {
        freq_out << p.second << "\t" << p.first << "\n";
    }

    double elapsed_sec = elapsed_ms / 1000.0;
    double avg_token_len = total_tokens > 0 ? (double)total_token_len / total_tokens : 0;
    double kb_per_sec = elapsed_sec > 0 ? (total_input_bytes / 1024.0) / elapsed_sec : 0;

    std::ofstream stats_out(output_dir + "/stats.txt");
    stats_out << "Documents:          " << files.size() << "\n";
    stats_out << "Total tokens:       " << total_tokens << "\n";
    stats_out << "Unique tokens:      " << global_freq.size() << "\n";
    stats_out << "Average token len:  " << avg_token_len << "\n";
    stats_out << "Total input:        " << total_input_bytes / 1024 << " KB\n";
    stats_out << "Time:               " << elapsed_sec << " sec\n";
    stats_out << "Speed:              " << kb_per_sec << " KB/sec\n";

    std::cout << "Documents:          " << files.size() << std::endl;
    std::cout << "Total tokens:       " << total_tokens << std::endl;
    std::cout << "Unique tokens:      " << global_freq.size() << std::endl;
    std::cout << "Average token len:  " << avg_token_len << std::endl;
    std::cout << "Speed:              " << kb_per_sec << " KB/sec" << std::endl;

    return 0;
}
