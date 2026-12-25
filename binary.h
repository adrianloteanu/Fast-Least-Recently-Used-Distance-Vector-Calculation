#pragma once
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <unistd.h>

// Raw little-endian uint64s. A pipe can split a record across reads.
template<class Consume, class BeforeBlock>
void readBinary(int fd, Consume consume, BeforeBlock beforeBlock) {
    uint64_t block[8192];
    auto *bytes = reinterpret_cast<unsigned char *>(block);
    size_t carry = 0;
    for (;;) {
        beforeBlock();
        auto n = read(fd, bytes + carry, sizeof block - carry);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) throw std::runtime_error("binary read failed");
        if (!n) break;
        size_t total = carry + n;
        for (size_t i = 0; i < total / 8; ++i) {
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
            consume(__builtin_bswap64(block[i]));
#else
            consume(block[i]);
#endif
        }
        carry = total % 8;
        if (carry) std::memmove(bytes, bytes + total - carry, carry);
    }
    if (carry) throw std::runtime_error("incomplete 8-byte binary record");
}

template<class Consume>
void readBinary(int fd, Consume consume) {
    readBinary(fd, consume, [] {});
}
