// fs_hash.h — 流式校验（CRC32C + SHA-256）
// 对标 src/file/file.cpp 的 checksum()/crc()/md5()：
//   * CRC 选型改为 Castagnoli(CRC32C)，检错能力优于 CRC32(IEEE)（见 S27）
//   * MD5 仅保留兼容，默认提供 SHA-256（FIPS 180-4，见 S28/S29）
//   * 全程流式：内存 O(1)，不把整文件读进 addr
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "fs_core.h"

namespace n_file2 {

// CRC32C（Castagnoli, 反射多项式 0x82F63B78）。标准校验值："123456789" -> 0xE3069283
uint32_t crc32c_update(uint32_t seed, const void* data, size_t length);
inline uint32_t crc32c(const void* data, size_t length) { return crc32c_update(0u, data, length); }

std::string hex_encode(const uint8_t* data, size_t length);

class Sha256 {
public:
    Sha256();
    void reset();
    void update(const void* data, size_t length);
    std::string hex();               // 结束并返回小写十六进制（幂等）
    void digest(uint8_t out[32]);    // 结束并取原始摘要（幂等）

private:
    void process(const uint8_t block[64]);
    void finalize();
    uint32_t state_[8];
    uint8_t buffer_[64];
    uint64_t total_bytes_;
    size_t buffered_;
    bool finalized_;
    uint8_t digest_[32];
};

// 逐块读取文件计算摘要；失败返回 Status。
Result<std::string> hash_file(const std::string& path, const std::string& algorithm,
                              uint64_t chunk_size = 1u << 20);

} // namespace n_file2
