#ifndef JAPIC_HERMES_SCRIPT_BUFFER_H
#define JAPIC_HERMES_SCRIPT_BUFFER_H

#include <jsi/jsi.h>

#include <cstring>
#include <cstdint>
#include <memory>
#include <string>

class JapicHermesScriptBuffer final : public facebook::jsi::Buffer {
 public:
    JapicHermesScriptBuffer(const char *data, size_t size)
        : data_(size == 0 ? nullptr : std::make_unique<uint8_t[]>(size)),
          size_(size) {
        if (size != 0) std::memcpy(data_.get(), data, size);
    }

    explicit JapicHermesScriptBuffer(const std::string &source)
        : JapicHermesScriptBuffer(source.data(), source.size()) {}

    size_t size() const override { return size_; }
    const uint8_t *data() const override { return data_.get(); }

 private:
    std::unique_ptr<uint8_t[]> data_;
    size_t size_;
};

#endif
