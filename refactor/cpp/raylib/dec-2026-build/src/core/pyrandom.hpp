// Bit-exact port of CPython's `random.Random` (MT19937 + the pure-Python helpers used by the game):
// seed(int), random(), getrandbits(k<=64), randrange, randint, uniform, choice, shuffle, choices.
// Dungeon layouts generated from a seed therefore match the Python game room-for-room.
#pragma once
#include <cstdint>
#include <vector>

namespace mesa {

class PyRandom {
public:
    PyRandom() { seed(5489); }
    explicit PyRandom(uint64_t s) { seed(s); }
    void seed(uint64_t s);
    void seed_time();

    uint32_t genrand_uint32();
    double random();                       // [0, 1)
    uint64_t getrandbits(int k);           // 1..64
    uint64_t randbelow(uint64_t n);        // CPython _randbelow_with_getrandbits
    int64_t randrange(int64_t stop) { return static_cast<int64_t>(randbelow(static_cast<uint64_t>(stop))); }
    int64_t randrange(int64_t start, int64_t stop) { return start + static_cast<int64_t>(randbelow(static_cast<uint64_t>(stop - start))); }
    int64_t randint(int64_t a, int64_t b) { return randrange(a, b + 1); }
    double uniform(double a, double b) { return a + (b - a) * random(); }
    template <class T>
    const T& choice(const std::vector<T>& v) { return v[static_cast<size_t>(randbelow(v.size()))]; }
    template <class T>
    void shuffle(std::vector<T>& v) {
        for (size_t i = v.size(); i-- > 1;) {
            size_t j = static_cast<size_t>(randbelow(i + 1));
            std::swap(v[i], v[j]);
        }
    }
    // random.choices(population, weights, k=1)[0] -> index
    size_t choices_index(const std::vector<double>& weights);

private:
    void init_genrand(uint32_t s);
    void init_by_array(const std::vector<uint32_t>& key);
    uint32_t mt_[624];
    int mti_ = 625;
};

}  // namespace mesa
