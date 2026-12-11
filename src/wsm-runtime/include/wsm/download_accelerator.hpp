#pragma once
// Downloads in several connections at once, for the runtime tools, which use one.
//
// reims-util fetches macOS through a proxy when ALL_PROXY names one. This is that proxy, on
// 127.0.0.1, for the time of the download. Apple's recovery image comes over plain HTTP from a
// server that gives each connection little (0.8-1.6 MB/s measured, 2.9 with eight): it is fetched
// here in eight connections, ahead of what the tool asks for, and handed over in order. HTTPS goes
// through untouched; Apple's 18 GB installer filled the line with one connection anyway.
// The tool checks every part against Apple's signed list of hashes, as it does without this.
#include <functional>
#include <memory>
#include <string>

namespace wsm::runtime {

class DownloadAccelerator {
public:
    struct Options {
        int lanes = 8;                       // sixteen were slower than eight
        size_t block = 1u << 20;
        size_t ahead = 48;                   // blocks held in memory at most
        uint64_t least = 4u << 20;           // smaller requests aren't worth it
        std::function<bool(const std::string& host)> allowed;   // default: Apple and GitHub
    };
    DownloadAccelerator();
    explicit DownloadAccelerator(Options options);
    ~DownloadAccelerator();                  // ends every transfer
    DownloadAccelerator(const DownloadAccelerator&) = delete;
    DownloadAccelerator& operator=(const DownloadAccelerator&) = delete;

    // "http://127.0.0.1:<port>", or "" when it could not start (the tool then downloads by itself).
    const std::string& address() const;

private:
    struct Impl;
    std::shared_ptr<Impl> impl_;
};

// "bytes=10-19" -> 10, 19. False for open, several or wrong ranges.
bool parse_byte_range(const std::string& value, uint64_t& first, uint64_t& last);
}  // namespace wsm::runtime
