/*
 * MockFileSystem - Virtual file system for testing
 *
 * Allows tests to inject virtual files without touching the real filesystem.
 */

#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>
#include <cstdint>
#include <functional>

class MockFileSystem {
public:
    static MockFileSystem& instance() {
        static MockFileSystem fs;
        return fs;
    }

    void reset() {
        files_.clear();
        directories_.clear();
        read_counts_.clear();
        write_counts_.clear();
        read_callbacks_.clear();
    }

    void addFile(const std::string& path, const std::vector<uint8_t>& data) {
        files_[path] = data;
    }

    void addFile(const std::string& path, const void* data, size_t size) {
        files_[path] = std::vector<uint8_t>(static_cast<const uint8_t*>(data),
                                            static_cast<const uint8_t*>(data) + size);
    }

    void addDirectory(const std::string& path) {
        directories_.insert(path);
    }

    void removeFile(const std::string& path) {
        files_.erase(path);
    }

    bool exists(const std::string& path) const {
        return files_.find(path) != files_.end() ||
               directories_.find(path) != directories_.end();
    }

    bool isFile(const std::string& path) const {
        return files_.find(path) != files_.end();
    }

    bool isDirectory(const std::string& path) const {
        return directories_.find(path) != directories_.end();
    }

    std::vector<uint8_t> read(const std::string& path) const {
        auto it = files_.find(path);
        if (it != files_.end()) {
            return it->second;
        }
        return {};
    }

    size_t write(const std::string& path, const void* data, size_t size) {
        files_[path] = std::vector<uint8_t>(static_cast<const uint8_t*>(data),
                                            static_cast<const uint8_t*>(data) + size);
        write_counts_[path]++;
        return size;
    }

    size_t readCount(const std::string& path) const {
        auto it = read_counts_.find(path);
        return it != read_counts_.end() ? it->second : 0;
    }

    size_t writeCount(const std::string& path) const {
        auto it = write_counts_.find(path);
        return it != write_counts_.end() ? it->second : 0;
    }

    void onRead(const std::string& path, std::function<void(const std::vector<uint8_t>&)> callback) {
        read_callbacks_[path] = callback;
    }

    void triggerReadCallback(const std::string& path) {
        auto file_it = files_.find(path);
        auto cb_it = read_callbacks_.find(path);
        if (file_it != files_.end() && cb_it != read_callbacks_.end()) {
            cb_it->second(file_it->second);
        }
    }

    const std::map<std::string, std::vector<uint8_t>>& files() const { return files_; }
    size_t fileCount() const { return files_.size(); }

private:
    MockFileSystem() = default;

    std::map<std::string, std::vector<uint8_t>> files_;
    std::set<std::string> directories_;
    std::map<std::string, size_t> read_counts_;
    std::map<std::string, size_t> write_counts_;
    std::map<std::string, std::function<void(const std::vector<uint8_t>&)>> read_callbacks_;
};
