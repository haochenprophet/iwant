// fs_hash.cpp — CRC32C / SHA-256 实现（无外部依赖）
#include "fs_hash.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

#include "fs_core.h"

namespace n_file2 {
namespace {

struct Crc32cTable {
    uint32_t v[256];
    Crc32cTable()
    {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1u) ? (0x82F63B78u ^ (c >> 1)) : (c >> 1);
            v[i] = c;
        }
    }
};

const Crc32cTable& crc_table()
{
    static const Crc32cTable table; // C++11 起函数内静态对象初始化线程安全
    return table;
}

inline uint32_t rotr(uint32_t x, uint32_t n) { return (x >> n) | (x << (32 - n)); }

const uint32_t kSha256K[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};

} // namespace

uint32_t crc32c_update(uint32_t seed, const void* data, size_t length)
{
    const Crc32cTable& table = crc_table();
    const uint8_t* p = static_cast<const uint8_t*>(data);
    uint32_t crc = ~seed; // 反射算法：输入输出取反
    for (size_t i = 0; i < length; ++i) crc = table.v[(crc ^ p[i]) & 0xFFu] ^ (crc >> 8);
    return ~crc;
}

std::string hex_encode(const uint8_t* data, size_t length)
{
    static const char* kHex = "0123456789abcdef";
    std::string out;
    out.resize(length * 2);
    for (size_t i = 0; i < length; ++i) {
        out[2 * i] = kHex[(data[i] >> 4) & 0x0F];
        out[2 * i + 1] = kHex[data[i] & 0x0F];
    }
    return out;
}

// ---------------------------------------------------------------- SHA-256

Sha256::Sha256()
{
    reset();
}

void Sha256::reset()
{
    state_[0] = 0x6a09e667u;
    state_[1] = 0xbb67ae85u;
    state_[2] = 0x3c6ef372u;
    state_[3] = 0xa54ff53au;
    state_[4] = 0x510e527fu;
    state_[5] = 0x9b05688cu;
    state_[6] = 0x1f83d9abu;
    state_[7] = 0x5be0cd19u;
    total_bytes_ = 0;
    buffered_ = 0;
    finalized_ = false;
    std::memset(buffer_, 0, sizeof(buffer_));
    std::memset(digest_, 0, sizeof(digest_));
}

void Sha256::process(const uint8_t block[64])
{
    uint32_t w[64];
    for (int i = 0; i < 16; ++i) {
        w[i] = ((uint32_t)block[i * 4] << 24) | ((uint32_t)block[i * 4 + 1] << 16) |
               ((uint32_t)block[i * 4 + 2] << 8) | (uint32_t)block[i * 4 + 3];
    }
    for (int i = 16; i < 64; ++i) {
        uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = state_[0], b = state_[1], c = state_[2], d = state_[3];
    uint32_t e = state_[4], f = state_[5], g = state_[6], h = state_[7];
    for (int i = 0; i < 64; ++i) {
        uint32_t s1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
        uint32_t ch = (e & f) ^ (~e & g);
        uint32_t temp1 = h + s1 + ch + kSha256K[i] + w[i];
        uint32_t s0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t temp2 = s0 + maj;
        h = g; g = f; f = e; e = d + temp1;
        d = c; c = b; b = a; a = temp1 + temp2;
    }
    state_[0] += a; state_[1] += b; state_[2] += c; state_[3] += d;
    state_[4] += e; state_[5] += f; state_[6] += g; state_[7] += h;
}

void Sha256::update(const void* data, size_t length)
{
    if (finalized_ || length == 0) return;
    const uint8_t* p = static_cast<const uint8_t*>(data);
    total_bytes_ += length;
    if (buffered_ != 0) {
        size_t need = 64 - buffered_;
        size_t take = std::min(need, length);
        std::memcpy(buffer_ + buffered_, p, take);
        buffered_ += take;
        p += take;
        length -= take;
        if (buffered_ == 64) {
            process(buffer_);
            buffered_ = 0;
        }
    }
    while (length >= 64) {
        process(p);
        p += 64;
        length -= 64;
    }
    if (length != 0) {
        std::memcpy(buffer_, p, length);
        buffered_ = length;
    }
}

void Sha256::finalize()
{
    if (finalized_) return;
    uint64_t bits = total_bytes_ * 8ull;
    uint8_t pad[72];
    std::memset(pad, 0, sizeof(pad));
    size_t pad_len = (buffered_ < 56) ? (56 - buffered_) : (120 - buffered_);
    pad[0] = 0x80;
    for (int i = 0; i < 8; ++i) pad[pad_len + i] = (uint8_t)((bits >> (56 - 8 * i)) & 0xFF);
    // update() 会改动 total_bytes_，先记下再续喂；pad_len 已包含长度字段
    size_t saved_total = (size_t)total_bytes_;
    update(pad, pad_len + 8);
    total_bytes_ = (uint64_t)saved_total;
    for (int i = 0; i < 8; ++i) {
        digest_[i * 4] = (uint8_t)((state_[i] >> 24) & 0xFF);
        digest_[i * 4 + 1] = (uint8_t)((state_[i] >> 16) & 0xFF);
        digest_[i * 4 + 2] = (uint8_t)((state_[i] >> 8) & 0xFF);
        digest_[i * 4 + 3] = (uint8_t)(state_[i] & 0xFF);
    }
    finalized_ = true;
}

void Sha256::digest(uint8_t out[32])
{
    finalize();
    std::memcpy(out, digest_, 32);
}

std::string Sha256::hex()
{
    finalize();
    return hex_encode(digest_, 32);
}

// ---------------------------------------------------------------- 文件摘要

Result<std::string> hash_file(const std::string& path, const std::string& algorithm, uint64_t chunk_size)
{
    Result<FileHandle> handle = FileHandle::open_read(path);
    if (!handle.ok()) return handle.status();

    const bool want_sha = (algorithm == "sha256" || algorithm == "sha-256" || algorithm == "sha2");
    const bool want_crc = (algorithm == "crc32c" || algorithm == "crc");
    if (!want_sha && !want_crc) {
        return Status(Err::invalid_argument, "unknown hash algorithm: " + algorithm);
    }

    std::vector<uint8_t> buffer((size_t)(chunk_size ? chunk_size : (1u << 20)));
    Sha256 sha;
    uint32_t crc = 0;
    for (;;) {
        Result<size_t> got = handle.value().read(buffer.data(), buffer.size());
        if (!got.ok()) return got.status();
        if (got.value() == 0) break;
        if (want_sha) sha.update(buffer.data(), got.value());
        else crc = crc32c_update(crc, buffer.data(), got.value());
    }
    if (want_sha) return sha.hex();

    char text[16];
    std::snprintf(text, sizeof(text), "%08x", crc);
    return std::string(text);
}

} // namespace n_file2
