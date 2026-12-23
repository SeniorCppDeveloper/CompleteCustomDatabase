#include "db_engine.h"
#include <chrono>

namespace db {

    MemTable::MemTable(size_t max_size) : current_size_(0), max_size_(max_size) {}

    MemTable::~MemTable() = default;

    bool MemTable::put(const std::string& key, const std::string& value) {
        return put(Record(key, value));
    }

    bool MemTable::put(const Record& source) {
        std::lock_guard<std::mutex> lock(mutex_);

        Record rec = source;

        auto it = table_.find(rec.key);
        if (it != table_.end()) {
            current_size_ -= (it->second.key.size() + it->second.value.size());
        }

        size_t new_size = rec.key.size() + rec.value.size();
        table_[rec.key] = std::move(rec);
        current_size_ += new_size;

        return true;
    }

    bool MemTable::get(const std::string& key, std::string& value, bool& deleted) const {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = table_.find(key);
        if (it != table_.end()) {
            deleted = it->second.deleted;
            if (!deleted) {
                value = it->second.value;
            }
            return true;
        }

        return false;
    }

    bool MemTable::del(const std::string& key) {
        uint64_t timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()
        ).count();
        return del(key, timestamp);
    }

    bool MemTable::del(const std::string& key, uint64_t timestamp) {
        std::lock_guard<std::mutex> lock(mutex_);

        Record rec;
        rec.key = key;
        rec.deleted = true;
        rec.timestamp = timestamp;

        auto it = table_.find(key);
        if (it != table_.end()) {
            current_size_ -= (it->second.key.size() + it->second.value.size());
            it->second = std::move(rec);
        }
        else {
            table_[key] = std::move(rec);
        }
        current_size_ += key.size();

        return true;
    }

    size_t MemTable::size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return current_size_;
    }

    bool MemTable::empty() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return table_.empty();
    }

    std::vector<Record> MemTable::flush() {
        std::lock_guard<std::mutex> lock(mutex_);

        std::vector<Record> records;
        records.reserve(table_.size());

        for (const auto& pair : table_) {
            records.push_back(pair.second);
        }

        table_.clear();
        current_size_ = 0;

        return records;
    }

    void MemTable::clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        table_.clear();
        current_size_ = 0;
    }

} 