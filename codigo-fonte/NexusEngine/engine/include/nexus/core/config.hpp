#pragma once
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>

namespace nexus {

class EngineConfig {
public:
    void set(const std::string& key, const std::string& value) { values_[key] = value; }

    std::string get(const std::string& key, const std::string& fallback = "") const {
        auto it = values_.find(key);
        return (it != values_.end()) ? it->second : fallback;
    }

    bool saveToFile(const std::string& path) const {
        std::ofstream out(path);
        if (!out.is_open()) return false;
        for (const auto& kv : values_) {
            out << kv.first << "=" << kv.second << "\n";
        }
        return out.good();
    }

    bool loadFromFile(const std::string& path) {
        std::ifstream in(path);
        if (!in.is_open()) return false;
        values_.clear();
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty() || line[0] == '#') continue;
            const auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            values_[line.substr(0, eq)] = line.substr(eq + 1);
        }
        return true;
    }

private:
    std::unordered_map<std::string, std::string> values_;
};

} // namespace nexus
