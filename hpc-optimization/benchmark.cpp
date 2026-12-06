#include <algorithm>
#include <chrono>
#include <cstdint>
#include <forward_list>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <vector>

using Clock = std::chrono::steady_clock;
using Value = std::uint32_t;
using Sum = std::uint64_t;
constexpr int trials = 9;

// Identical deterministic payload for both containers.
Value value_at(std::size_t i) { return static_cast<Value>(i % 1009); }

// Perform exactly one full scan; uint64_t avoids overflow for tested sizes.
template<class Container>
Sum scan(const Container& values) {
    Sum total = 0;
    for (Value v : values) total += v;
    return total;
}

// Measure only traversal and reduction; verify the returned result afterward.
template<class Container>
double measure(const Container& values, Sum expected) {
    const auto start = Clock::now();
    const Sum actual = scan(values);
    const auto end = Clock::now();
    if (actual != expected) throw std::runtime_error("Checksum mismatch");
    return std::chrono::duration<double, std::milli>(end-start).count();
}

double median(std::vector<double> times) {
    std::sort(times.begin(), times.end());
    return times[times.size()/2];
}

int main() {
    // Verify edge cases independently before benchmarking.
    if (scan(std::vector<Value>{}) != 0 ||
        scan(std::forward_list<Value>{}) != 0 ||
        scan(std::vector<Value>{7, 0, 42}) != 49 ||
        scan(std::forward_list<Value>{7, 0, 42}) != 49)
        throw std::runtime_error("Edge case failure");
    std::cerr << "PASS: empty and small-container checks\n";
    std::cout << "n,trial,list_ms,vector_ms,checksum\n";
    std::cout << std::fixed << std::setprecision(6);

    for (std::size_t n : {10000u, 100000u, 1000000u, 4000000u}) {
        std::vector<Value> packed;
        packed.reserve(n);
        Sum expected = 0;
        for (std::size_t i = 0; i < n; ++i) {
            packed.push_back(value_at(i));
            expected += value_at(i);
        }
        // Reverse insertion preserves exactly the same order as the vector.
        std::forward_list<Value> linked;
        for (std::size_t i = n; i > 0; --i)
            linked.push_front(packed[i-1]);

        // Warm up both paths, outside measured trials.
        if (scan(linked) != expected || scan(packed) != expected)
            throw std::runtime_error("Warm-up mismatch");

        std::vector<double> list_times, vector_times;
        for (int t = 0; t < trials; ++t) {
            double a, b;
            // Alternate order to reduce systematic first/second-run bias.
            if (t % 2 == 0) {
                a = measure(linked, expected);
                b = measure(packed, expected);
            } else {
                b = measure(packed, expected);
                a = measure(linked, expected);
            }
            list_times.push_back(a);
            vector_times.push_back(b);
            std::cout << n << ',' << t+1 << ',' << a << ',' << b
                      << ',' << expected << '\n';
        }
        const double a = median(list_times), b = median(vector_times);
        std::cerr << std::fixed << std::setprecision(4)
                  << "n=" << n << " | list=" << a << " ms | vector="
                  << b << " ms | speedup=" << a/b
                  << "x | checksum=" << expected << "\n";
    }
    std::cerr << "PASS: all 72 timed scans matched expected sums\n";
}
