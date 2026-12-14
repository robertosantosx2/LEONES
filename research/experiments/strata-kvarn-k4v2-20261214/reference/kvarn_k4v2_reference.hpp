// SPDX-License-Identifier: Apache-2.0
// KVarN K4V2 CPU reference for LEONES research.
// Inputs are already Hadamard-rotated; this file intentionally does not
// implement the external GEMM/Hadamard transform.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <utility>
#include <string>
#include <vector>

namespace leones::kvarn {

struct Config {
    std::size_t head_dim = 256;
    std::size_t group = 128;
    unsigned key_bits = 4;
    unsigned value_bits = 2;
    unsigned sinkhorn_iters = 8;
};

struct Layout {
    std::size_t k_packed = 0;
    std::size_t k_s_col = 0;
    std::size_t k_zp = 0;
    std::size_t k_s_row = 0;
    std::size_t v_packed = 0;
    std::size_t v_s_col = 0;
    std::size_t v_s_row = 0;
    std::size_t v_zp = 0;
    std::size_t raw_bytes = 0;
    std::size_t aligned_bytes = 0;
};

inline std::size_t checked_size_mul(std::size_t a, std::size_t b) {
    if (a != 0 && b > std::numeric_limits<std::size_t>::max() / a)
        throw std::length_error("KVarN layout size multiplication overflow");
    return a * b;
}

inline std::size_t checked_size_add(std::size_t a, std::size_t b) {
    if (b > std::numeric_limits<std::size_t>::max() - a)
        throw std::length_error("KVarN layout size addition overflow");
    return a + b;
}

inline std::size_t ceil_div(std::size_t a, std::size_t b) {
    if (b == 0) throw std::invalid_argument("KVarN ceil_div divisor is zero");
    return a / b + static_cast<std::size_t>(a % b != 0);
}

inline std::size_t next_power_of_two(std::size_t x) {
    if (x <= 1) return 1;
    constexpr std::size_t highest_power =
        std::size_t{1} << (std::numeric_limits<std::size_t>::digits - 1);
    if (x > highest_power)
        throw std::length_error("KVarN next power of two is not representable");
    --x;
    for (std::size_t s = 1; s < sizeof(x) * 8; s <<= 1) x |= x >> s;
    return x + 1;
}

inline Layout make_layout(const Config& c) {
    if (c.head_dim == 0 || c.group == 0 ||
        c.key_bits == 0 || c.value_bits == 0 ||
        c.key_bits > 8 || c.value_bits > 8 ||
        8 % c.key_bits != 0 || 8 % c.value_bits != 0) {
        throw std::invalid_argument("unsupported KVarN geometry/bit width");
    }
    const std::size_t k_values_per_byte = 8 / c.key_bits;
    const std::size_t v_values_per_byte = 8 / c.value_bits;
    if (c.head_dim % k_values_per_byte != 0 ||
        c.group % k_values_per_byte != 0 ||
        c.head_dim % v_values_per_byte != 0) {
        throw std::invalid_argument("unsupported KVarN geometry/bit width");
    }

    // Divide an aligned axis before multiplying so valid packed byte counts
    // are not rejected merely because an unnecessary intermediate is large.
    const auto k_bytes = checked_size_mul(c.head_dim, c.group / k_values_per_byte);
    const auto v_bytes = checked_size_mul(c.group, c.head_dim / v_values_per_byte);
    const auto two_d = checked_size_mul(c.head_dim, std::size_t{2});
    const auto two_g = checked_size_mul(c.group, std::size_t{2});
    const auto k_sc = checked_size_mul(checked_size_add(two_d, c.group), std::size_t{2});
    const auto v_sc = checked_size_mul(checked_size_add(c.head_dim, two_g), std::size_t{2});

    Layout l;
    l.k_packed = 0;
    l.k_s_col = k_bytes;
    l.k_zp = checked_size_add(l.k_s_col, two_d);
    l.k_s_row = checked_size_add(l.k_zp, two_d);
    l.v_packed = checked_size_add(l.k_s_row, two_g);
    l.v_s_col = checked_size_add(l.v_packed, v_bytes);
    l.v_s_row = checked_size_add(l.v_s_col, two_d);
    l.v_zp = checked_size_add(l.v_s_row, two_g);
    l.raw_bytes = checked_size_add(l.v_zp, two_g);
    const auto expected_raw = checked_size_add(
        checked_size_add(k_bytes, k_sc), checked_size_add(v_bytes, v_sc));
    if (l.raw_bytes != expected_raw)
        throw std::logic_error("internal KVarN layout mismatch");

    if (c.head_dim >= 256) {
        const auto slot = ceil_div(l.raw_bytes, c.group);
        l.aligned_bytes = checked_size_mul(next_power_of_two(slot), c.group);
    } else {
        l.aligned_bytes = checked_size_mul(ceil_div(l.raw_bytes, 8), std::size_t{8});
    }
    return l;
}
// IEEE-754 binary32 -> binary16, round-to-nearest-even.
inline std::uint16_t float_to_half(float value) {
    std::uint32_t x;
    std::memcpy(&x, &value, sizeof(x));
    const std::uint32_t sign = (x >> 16) & 0x8000u;
    std::uint32_t mantissa = x & 0x007fffffu;
    const int exp = static_cast<int>((x >> 23) & 0xffu) - 127 + 15;
    if (((x >> 23) & 0xffu) == 0xffu) {
        if (mantissa == 0) return static_cast<std::uint16_t>(sign | 0x7c00u);
        return static_cast<std::uint16_t>(sign | 0x7e00u);
    }
    if (exp <= 0) {
        if (exp < -10) return static_cast<std::uint16_t>(sign);
        mantissa |= 0x00800000u;
        const unsigned shift = static_cast<unsigned>(14 - exp);
        std::uint32_t half_m = mantissa >> shift;
        const std::uint32_t rem = mantissa & ((1u << shift) - 1u);
        const std::uint32_t halfway = 1u << (shift - 1u);
        if (rem > halfway || (rem == halfway && (half_m & 1u))) ++half_m;
        return static_cast<std::uint16_t>(sign | half_m);
    }
    if (exp >= 31) return static_cast<std::uint16_t>(sign | 0x7c00u);
    std::uint32_t half_m = mantissa >> 13;
    const std::uint32_t rem = mantissa & 0x1fffu;
    if (rem > 0x1000u || (rem == 0x1000u && (half_m & 1u))) {
        ++half_m;
        if (half_m == 0x400u) {
            half_m = 0;
            if (exp + 1 >= 31) return static_cast<std::uint16_t>(sign | 0x7c00u);
            return static_cast<std::uint16_t>(
                sign | (static_cast<std::uint32_t>(exp + 1) << 10));
        }
    }
    return static_cast<std::uint16_t>(sign | (static_cast<std::uint32_t>(exp) << 10) | half_m);
}

inline float half_to_float(std::uint16_t h) {
    const std::uint32_t sign = static_cast<std::uint32_t>(h & 0x8000u) << 16;
    std::uint32_t exp = (h >> 10) & 0x1fu;
    std::uint32_t mantissa = h & 0x03ffu;
    std::uint32_t out;
    if (exp == 0) {
        if (mantissa == 0) out = sign;
        else {
            int e = -14;
            while ((mantissa & 0x0400u) == 0) { mantissa <<= 1; --e; }
            mantissa &= 0x03ffu;
            out = sign | (static_cast<std::uint32_t>(e + 127) << 23) | (mantissa << 13);
        }
    } else if (exp == 31) {
        out = sign | 0x7f800000u | (mantissa << 13);
    } else {
        out = sign | ((exp - 15 + 127) << 23) | (mantissa << 13);
    }
    float f;
    std::memcpy(&f, &out, sizeof(f));
    return f;
}

struct Balanced {
    std::vector<float> values; // row-major R x C
    std::vector<float> s_col;  // C
    std::vector<float> s_row;  // R
};

inline float sample_std(const std::vector<float>& x, std::size_t begin,
                        std::size_t stride, std::size_t n) {
    if (n < 2) return 0.0f;
    // Welford in FP32, matching the reference's float32 tensor statistics
    // more closely than accumulating in double precision.
    float mean = 0.0f;
    float m2 = 0.0f;
    std::size_t count = 0;
    for (std::size_t i = 0; i < n; ++i) {
        const float value = x[begin + i * stride];
        ++count;
        const float delta = value - mean;
        mean += delta / static_cast<float>(count);
        const float delta2 = value - mean;
        m2 += delta * delta2;
    }
    return std::sqrt(std::max(0.0f, m2 / static_cast<float>(n - 1)));
}

inline float imbalance(const std::vector<float>& x, std::size_t rows, std::size_t cols) {
    float cmin = std::numeric_limits<float>::infinity(), cmax = 0.0f;
    float rmin = std::numeric_limits<float>::infinity(), rmax = 0.0f;
    for (std::size_t c = 0; c < cols; ++c) {
        const float s = sample_std(x, c, cols, rows);
        cmin = std::min(cmin, s); cmax = std::max(cmax, s);
    }
    for (std::size_t r = 0; r < rows; ++r) {
        const float s = sample_std(x, r * cols, 1, cols);
        rmin = std::min(rmin, s); rmax = std::max(rmax, s);
    }
    return cmax / std::max(cmin, 1e-8f) + rmax / std::max(rmin, 1e-8f);
}

inline Balanced variance_normalize(const std::vector<float>& input,
                                   std::size_t rows, std::size_t cols,
                                   unsigned iterations) {
    if (input.size() != rows * cols || rows < 2 || cols < 2)
        throw std::invalid_argument("Sinkhorn expects a rows x cols tile with both axes >= 2");
    constexpr float std_min = 1e-3f, std_max = 1e3f;
    constexpr float log_min = -0.3f, log_max = 10.0f;
    std::vector<float> log_col(cols, 0.0f), log_row(rows, 0.0f);
    std::vector<float> cur = input, best_col(cols, 1.0f), best_row(rows, 1.0f);
    float best_imb = imbalance(cur, rows, cols);

    auto recompute = [&]() {
        for (std::size_t r = 0; r < rows; ++r)
            for (std::size_t c = 0; c < cols; ++c)
                cur[r * cols + c] = input[r * cols + c] /
                    std::exp(log_col[c]) / std::exp(log_row[r]);
    };
    for (unsigned it = 0; it < iterations; ++it) {
        for (std::size_t c = 0; c < cols; ++c) {
            const float s = std::clamp(sample_std(cur, c, cols, rows), std_min, std_max);
            log_col[c] = std::clamp(log_col[c] + std::log(s), log_min, log_max);
        }
        recompute();
        for (std::size_t r = 0; r < rows; ++r) {
            const float s = std::clamp(sample_std(cur, r * cols, 1, cols), std_min, std_max);
            log_row[r] = std::clamp(log_row[r] + std::log(s), log_min, log_max);
        }
        recompute();
        const float current_imb = imbalance(cur, rows, cols);
        if (current_imb <= best_imb) {
            best_imb = current_imb;
            for (std::size_t c = 0; c < cols; ++c) best_col[c] = std::exp(log_col[c]);
            for (std::size_t r = 0; r < rows; ++r) best_row[r] = std::exp(log_row[r]);
        }
    }
    Balanced out;
    out.s_col = best_col;
    out.s_row = best_row;
    out.values.resize(input.size());
    for (std::size_t r = 0; r < rows; ++r)
        for (std::size_t c = 0; c < cols; ++c)
            out.values[r * cols + c] = input[r * cols + c] / best_col[c] / best_row[r];
    return out;
}


struct RotatedTiles {
    std::vector<float> k_rotated; // [D,G] = (K_raw[G,D] * H).T
    std::vector<float> v_rotated; // [G,D] = V_raw[G,D] * H
};

inline std::vector<float> normalized_hadamard(std::size_t D) {
    if (D == 0 || (D & (D - 1)) != 0)
        throw std::invalid_argument("Hadamard dimension must be a power of two");
    std::vector<float> h(1, 1.0f);
    std::size_t n = 1;
    while (n < D) {
        std::vector<float> next((n * 2) * (n * 2));
        const std::size_t m = n * 2;
        for (std::size_t r = 0; r < n; ++r)
            for (std::size_t c = 0; c < n; ++c) {
                const float x = h[r * n + c];
                next[r * m + c] = x;
                next[r * m + c + n] = x;
                next[(r + n) * m + c] = x;
                next[(r + n) * m + c + n] = -x;
            }
        h.swap(next);
        n = m;
    }
    const float inv = 1.0f / std::sqrt(static_cast<float>(D));
    for (float& x : h) x *= inv;
    return h;
}

inline RotatedTiles rotate_kv(const std::vector<float>& k_raw, // [G,D]
                              const std::vector<float>& v_raw, // [G,D]
                              std::size_t group, std::size_t D) {
    if (k_raw.size() != group * D || v_raw.size() != group * D)
        throw std::invalid_argument("raw K/V shape mismatch");
    const auto h_fp32 = normalized_hadamard(D);
    std::vector<float> h_fp16(h_fp32.size());
    for (std::size_t i = 0; i < h_fp32.size(); ++i)
        h_fp16[i] = half_to_float(float_to_half(h_fp32[i]));
    RotatedTiles out{std::vector<float>(D * group), std::vector<float>(group * D)};
    for (std::size_t t = 0; t < group; ++t) {
        for (std::size_t c = 0; c < D; ++c) {
            double ksum = 0.0, vsum = 0.0;
            for (std::size_t d = 0; d < D; ++d) {
                const float hd = h_fp16[d * D + c];
                const float kr = half_to_float(float_to_half(k_raw[t * D + d]));
                const float vr = half_to_float(float_to_half(v_raw[t * D + d]));
                ksum += static_cast<double>(kr) * hd;
                vsum += static_cast<double>(vr) * hd;
            }
            // Upstream stores the rotate-on-write GEMM result in FP16 scratch.
            out.k_rotated[c * group + t] = half_to_float(float_to_half(static_cast<float>(ksum)));
            out.v_rotated[t * D + c] = half_to_float(float_to_half(static_cast<float>(vsum)));
        }
    }
    return out;
}


struct EncodedTile {
    Config config;
    Layout layout;
    std::vector<std::uint8_t> bytes;
};

inline std::uint32_t round_to_even_nonnegative(float x) {
    // std::nearbyint follows the default IEEE round-to-nearest-even mode.
    return static_cast<std::uint32_t>(std::nearbyint(std::max(0.0f, x)));
}

inline void put_half(std::vector<std::uint8_t>& dst, std::size_t offset, float value) {
    const auto h = float_to_half(value);
    dst.at(offset) = static_cast<std::uint8_t>(h & 0xffu);
    dst.at(offset + 1) = static_cast<std::uint8_t>(h >> 8);
}
inline float get_half(const std::vector<std::uint8_t>& src, std::size_t offset) {
    const auto lo = static_cast<std::uint16_t>(src.at(offset));
    const auto hi = static_cast<std::uint16_t>(src.at(offset + 1));
    const auto h = static_cast<std::uint16_t>(lo | static_cast<std::uint16_t>(hi << 8));
    return half_to_float(h);
}

inline void write_packed(std::vector<std::uint8_t>& dst, std::size_t base,
                         const std::vector<std::uint32_t>& q,
                         std::size_t rows, std::size_t cols, unsigned bits) {
    const std::size_t per_byte = 8 / bits;
    if (cols % per_byte) throw std::invalid_argument("packed row width is not byte aligned");
    const std::uint32_t mask = (1u << bits) - 1u;
    for (std::size_t r = 0; r < rows; ++r) {
        for (std::size_t c = 0; c < cols; ++c) {
            const auto idx = base + r * (cols / per_byte) + c / per_byte;
            dst.at(idx) |= static_cast<std::uint8_t>((q[r * cols + c] & mask) << ((c % per_byte) * bits));
        }
    }
}

inline EncodedTile encode_k4v2(const std::vector<float>& k_rotated, // [D,G]
                               const std::vector<float>& v_rotated, // [G,D]
                               const Config& cfg = {}) {
    if (cfg.key_bits != 4 || cfg.value_bits != 2)
        throw std::invalid_argument("this reference currently implements K4V2 only");
    const std::size_t D = cfg.head_dim, G = cfg.group;
    if (k_rotated.size() != D * G || v_rotated.size() != G * D)
        throw std::invalid_argument("K/V tile shape mismatch");
    const Layout l = make_layout(cfg);
    const auto bk = variance_normalize(k_rotated, D, G, cfg.sinkhorn_iters);
    const auto bv = variance_normalize(v_rotated, G, D, cfg.sinkhorn_iters);
    EncodedTile out{cfg, l, std::vector<std::uint8_t>(l.aligned_bytes, 0)};

    std::vector<std::uint32_t> qk(D * G), qv(G * D);
    std::vector<float> kscale(D), kzp(D), vscale(G), vzp(G);
    for (std::size_t d = 0; d < D; ++d) {
        float lo = std::numeric_limits<float>::infinity(), hi = -lo;
        for (std::size_t t = 0; t < G; ++t) {
            const float x = bk.values[d * G + t];
            lo = std::min(lo, x); hi = std::max(hi, x);
        }
        const float scale = std::max((hi - lo) / 15.0f, 1e-10f);
        kscale[d] = bk.s_row[d] * scale;
        kzp[d] = bk.s_row[d] * lo;
        for (std::size_t t = 0; t < G; ++t)
            qk[d * G + t] = std::min(15u, round_to_even_nonnegative((bk.values[d * G + t] - lo) / scale));
    }
    for (std::size_t t = 0; t < G; ++t) {
        float lo = std::numeric_limits<float>::infinity(), hi = -lo;
        for (std::size_t d = 0; d < D; ++d) {
            const float x = bv.values[t * D + d];
            lo = std::min(lo, x); hi = std::max(hi, x);
        }
        const float scale = std::max((hi - lo) / 3.0f, 1e-10f);
        vscale[t] = bv.s_row[t] * scale;
        vzp[t] = bv.s_row[t] * lo;
        for (std::size_t d = 0; d < D; ++d)
            qv[t * D + d] = std::min(3u, round_to_even_nonnegative((bv.values[t * D + d] - lo) / scale));
    }

    write_packed(out.bytes, l.k_packed, qk, D, G, 4);
    for (std::size_t d = 0; d < D; ++d) {
        put_half(out.bytes, l.k_s_col + d * 2, kscale[d]);
        put_half(out.bytes, l.k_zp + d * 2, kzp[d]);
    }
    for (std::size_t t = 0; t < G; ++t) put_half(out.bytes, l.k_s_row + t * 2, bk.s_col[t]);

    write_packed(out.bytes, l.v_packed, qv, G, D, 2);
    for (std::size_t d = 0; d < D; ++d) put_half(out.bytes, l.v_s_col + d * 2, bv.s_col[d]);
    for (std::size_t t = 0; t < G; ++t) {
        put_half(out.bytes, l.v_s_row + t * 2, vscale[t]);
        put_half(out.bytes, l.v_zp + t * 2, vzp[t]);
    }
    return out;
}

inline std::uint32_t read_packed(const std::vector<std::uint8_t>& src,
                                std::size_t base, std::size_t row,
                                std::size_t col, std::size_t cols, unsigned bits) {
    const std::size_t per_byte = 8 / bits;
    const auto byte = src.at(base + row * (cols / per_byte) + col / per_byte);
    return (byte >> ((col % per_byte) * bits)) & ((1u << bits) - 1u);
}

struct Reconstructed {
    std::vector<float> k_rotated; // [D,G]
    std::vector<float> v_rotated; // [G,D]
};

inline std::pair<std::vector<float>, std::vector<float>> inverse_rotate_kv(
    const Reconstructed& rotated, std::size_t D, std::size_t G) {
    if (rotated.k_rotated.size() != D * G || rotated.v_rotated.size() != G * D)
        throw std::invalid_argument("rotated K/V shape mismatch");
    const auto h = normalized_hadamard(D);
    std::vector<float> k(G * D), v(G * D);
    for (std::size_t t = 0; t < G; ++t) {
        for (std::size_t d = 0; d < D; ++d) {
            double ks = 0.0, vs = 0.0;
            for (std::size_t c = 0; c < D; ++c) {
                const float hd = h[c * D + d];
                ks += static_cast<double>(rotated.k_rotated[c * G + t]) * hd;
                vs += static_cast<double>(rotated.v_rotated[t * D + c]) * hd;
            }
            k[t * D + d] = static_cast<float>(ks);
            v[t * D + d] = static_cast<float>(vs);
        }
    }
    return {std::move(k), std::move(v)};
}


inline Reconstructed decode_k4v2(const EncodedTile& tile) {
    const auto& c = tile.config;
    const auto& l = tile.layout;
    const std::size_t D = c.head_dim, G = c.group;
    Reconstructed out{std::vector<float>(D * G), std::vector<float>(G * D)};
    for (std::size_t d = 0; d < D; ++d) {
        const float sc = get_half(tile.bytes, l.k_s_col + d * 2);
        const float zp = get_half(tile.bytes, l.k_zp + d * 2);
        for (std::size_t t = 0; t < G; ++t) {
            const float sr = get_half(tile.bytes, l.k_s_row + t * 2);
            const auto q = read_packed(tile.bytes, l.k_packed, d, t, G, 4);
            out.k_rotated[d * G + t] = (static_cast<float>(q) * sc + zp) * sr;
        }
    }
    for (std::size_t t = 0; t < G; ++t) {
        const float sr = get_half(tile.bytes, l.v_s_row + t * 2);
        const float zp = get_half(tile.bytes, l.v_zp + t * 2);
        for (std::size_t d = 0; d < D; ++d) {
            const float sc = get_half(tile.bytes, l.v_s_col + d * 2);
            const auto q = read_packed(tile.bytes, l.v_packed, t, d, D, 2);
            out.v_rotated[t * D + d] = (static_cast<float>(q) * sr + zp) * sc;
        }
    }
    return out;
}

} // namespace leones::kvarn
