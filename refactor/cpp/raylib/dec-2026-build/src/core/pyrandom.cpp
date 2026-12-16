#include "pyrandom.hpp"

#include <chrono>

namespace mesa {

static constexpr int N = 624;
static constexpr int M = 397;

void PyRandom::init_genrand(uint32_t s) {
    mt_[0] = s;
    for (mti_ = 1; mti_ < N; ++mti_) {
        mt_[mti_] = 1812433253u * (mt_[mti_ - 1] ^ (mt_[mti_ - 1] >> 30)) + static_cast<uint32_t>(mti_);
    }
}

void PyRandom::init_by_array(const std::vector<uint32_t>& key) {
    init_genrand(19650218u);
    int i = 1, j = 0;
    const int key_length = static_cast<int>(key.size());
    int k = N > key_length ? N : key_length;
    for (; k; --k) {
        mt_[i] = (mt_[i] ^ ((mt_[i - 1] ^ (mt_[i - 1] >> 30)) * 1664525u)) + key[static_cast<size_t>(j)] + static_cast<uint32_t>(j);
        ++i;
        ++j;
        if (i >= N) { mt_[0] = mt_[N - 1]; i = 1; }
        if (j >= key_length) j = 0;
    }
    for (k = N - 1; k; --k) {
        mt_[i] = (mt_[i] ^ ((mt_[i - 1] ^ (mt_[i - 1] >> 30)) * 1566083941u)) - static_cast<uint32_t>(i);
        ++i;
        if (i >= N) { mt_[0] = mt_[N - 1]; i = 1; }
    }
    mt_[0] = 0x80000000u;
}

void PyRandom::seed(uint64_t s) {
    // CPython: key = 32-bit little-endian words of abs(seed); seed 0 -> [0]
    std::vector<uint32_t> key;
    if (s == 0) key.push_back(0);
    while (s) {
        key.push_back(static_cast<uint32_t>(s & 0xFFFFFFFFu));
        s >>= 32;
    }
    init_by_array(key);
}

void PyRandom::seed_time() {
    auto t = static_cast<uint64_t>(std::chrono::high_resolution_clock::now().time_since_epoch().count());
    seed(t ^ (t >> 29));
}

uint32_t PyRandom::genrand_uint32() {
    static const uint32_t mag01[2] = {0x0u, 0x9908b0dfu};
    uint32_t y;
    if (mti_ >= N) {
        int kk;
        for (kk = 0; kk < N - M; ++kk) {
            y = (mt_[kk] & 0x80000000u) | (mt_[kk + 1] & 0x7fffffffu);
            mt_[kk] = mt_[kk + M] ^ (y >> 1) ^ mag01[y & 0x1u];
        }
        for (; kk < N - 1; ++kk) {
            y = (mt_[kk] & 0x80000000u) | (mt_[kk + 1] & 0x7fffffffu);
            mt_[kk] = mt_[kk + (M - N)] ^ (y >> 1) ^ mag01[y & 0x1u];
        }
        y = (mt_[N - 1] & 0x80000000u) | (mt_[0] & 0x7fffffffu);
        mt_[N - 1] = mt_[M - 1] ^ (y >> 1) ^ mag01[y & 0x1u];
        mti_ = 0;
    }
    y = mt_[mti_++];
    y ^= (y >> 11);
    y ^= (y << 7) & 0x9d2c5680u;
    y ^= (y << 15) & 0xefc60000u;
    y ^= (y >> 18);
    return y;
}

double PyRandom::random() {
    uint32_t a = genrand_uint32() >> 5, b = genrand_uint32() >> 6;
    return (a * 67108864.0 + b) * (1.0 / 9007199254740992.0);
}

uint64_t PyRandom::getrandbits(int k) {
    if (k <= 0) return 0;
    if (k <= 32) return genrand_uint32() >> (32 - k);
    // CPython fills 32-bit words least-significant first; the final word is truncated.
    uint64_t lo = genrand_uint32();
    uint64_t hi = genrand_uint32() >> (64 - k);
    return lo | (hi << 32);
}

uint64_t PyRandom::randbelow(uint64_t n) {
    if (n == 0) return 0;
    int k = 0;
    for (uint64_t t = n; t; t >>= 1) ++k;  // n.bit_length()
    uint64_t r = getrandbits(k);
    while (r >= n) r = getrandbits(k);
    return r;
}

size_t PyRandom::choices_index(const std::vector<double>& weights) {
    std::vector<double> cum(weights.size());
    double acc = 0.0;
    for (size_t i = 0; i < weights.size(); ++i) {
        acc += weights[i];
        cum[i] = acc;
    }
    double x = random() * acc;
    // bisect_right(cum, x, 0, hi=n-1)
    size_t lo = 0, hi = weights.empty() ? 0 : weights.size() - 1;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        if (x < cum[mid]) hi = mid;
        else lo = mid + 1;
    }
    return lo;
}

}  // namespace mesa
