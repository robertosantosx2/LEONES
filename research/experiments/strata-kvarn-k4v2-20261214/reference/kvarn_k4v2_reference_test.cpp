// SPDX-License-Identifier: Apache-2.0
#include "kvarn_k4v2_reference.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

using namespace leones::kvarn;

static void require(bool ok, const std::string& message) {
    if (!ok) throw std::runtime_error(message);
}

int main() {
    try {
        Config cfg;
        cfg.head_dim = 256;
        cfg.group = 128;
        cfg.sinkhorn_iters = 8;

        require(float_to_half(1.0f) == 0x3c00u, "binary16 1.0");
        require(float_to_half(1.00048828125f) == 0x3c00u, "binary16 ties-to-even down");
        require(float_to_half(1.00146484375f) == 0x3c02u, "binary16 ties-to-even up");
        require(float_to_half(std::ldexp(1.0f, -24)) == 0x0001u, "binary16 minimum subnormal");
        require(float_to_half(65504.0f) == 0x7bffu, "binary16 maximum finite");
        require(half_to_float(0x3c00u) == 1.0f, "binary16 decode 1.0");

        bool rejected = false;
        Config extreme = cfg;
        extreme.head_dim = std::numeric_limits<std::size_t>::max() - 3;
        try { (void)make_layout(extreme); }
        catch (const std::length_error&) { rejected = true; }
        require(rejected, "reject packed-layout multiplication overflow");

        rejected = false;
        try { (void)ceil_div(1, 0); }
        catch (const std::invalid_argument&) { rejected = true; }
        require(rejected, "reject zero ceil_div divisor");

        rejected = false;
        try { (void)next_power_of_two(std::numeric_limits<std::size_t>::max()); }
        catch (const std::length_error&) { rejected = true; }
        require(rejected, "reject unrepresentable next power of two");

        const auto layout = make_layout(cfg);
        require(layout.k_packed == 0, "K payload offset");
        require(layout.k_s_col == 16384, "K scale offset");
        require(layout.k_zp == 16896, "K zero-point offset");
        require(layout.k_s_row == 17408, "K token-scale offset");
        require(layout.v_packed == 17664, "V payload offset");
        require(layout.v_s_col == 25856, "V channel-scale offset");
        require(layout.v_s_row == 26368, "V token-scale offset");
        require(layout.v_zp == 26624, "V zero-point offset");
        require(layout.raw_bytes == 26880, "raw tile bytes");
        require(layout.aligned_bytes == 32768, "aligned tile bytes");

        std::vector<float> k(cfg.group * cfg.head_dim);
        std::vector<float> v(cfg.group * cfg.head_dim);
        for (std::size_t t = 0; t < cfg.group; ++t)
            for (std::size_t d = 0; d < cfg.head_dim; ++d) {
                const float xk = static_cast<float>(d * 17 + t * 13);
                const float xv = static_cast<float>(t * 19 + d * 7);
                k[t * cfg.head_dim + d] =
                    0.7f * std::sin(xk * 0.013f) + 0.2f * std::cos(xk * 0.031f) +
                    0.001f * static_cast<float>(static_cast<int>(d % 11) - 5);
                v[t * cfg.head_dim + d] =
                    0.6f * std::cos(xv * 0.017f) - 0.15f * std::sin(xv * 0.043f) +
                    0.002f * static_cast<float>(static_cast<int>(t % 9) - 4);
            }

        const auto rotated = rotate_kv(k, v, cfg.group, cfg.head_dim);
        const auto encoded = encode_k4v2(rotated.k_rotated, rotated.v_rotated, cfg);
        require(encoded.bytes.size() == 32768, "serialized tile size");
        const auto encoded_again = encode_k4v2(rotated.k_rotated, rotated.v_rotated, cfg);
        require(encoded.bytes == encoded_again.bytes, "deterministic encoding");
        for (std::size_t i = layout.raw_bytes; i < layout.aligned_bytes; ++i)
            require(encoded.bytes[i] == 0, "alignment padding must be zero");
        const auto decoded = decode_k4v2(encoded);
        const auto restored = inverse_rotate_kv(decoded, cfg.head_dim, cfg.group);
        double k_sq = 0.0, v_sq = 0.0, k_ref = 0.0, v_ref = 0.0;
        for (std::size_t i = 0; i < k.size(); ++i) {
            const double e = static_cast<double>(restored.first[i]) - k[i];
            k_sq += e * e; k_ref += static_cast<double>(k[i]) * k[i];
        }
        for (std::size_t i = 0; i < v.size(); ++i) {
            const double e = static_cast<double>(restored.second[i]) - v[i];
            v_sq += e * e; v_ref += static_cast<double>(v[i]) * v[i];
        }
        const double k_rel = std::sqrt(k_sq / k_ref);
        const double v_rel = std::sqrt(v_sq / v_ref);
        require(std::isfinite(k_rel) && std::isfinite(v_rel), "finite reconstruction error");

        // Explicit low-bit ordering: first value occupies least-significant bits.
        std::vector<std::uint32_t> q4{1, 2, 3, 4};
        std::vector<std::uint8_t> packed4(2, 0);
        write_packed(packed4, 0, q4, 1, 4, 4);
        require(packed4[0] == 0x21 && packed4[1] == 0x43, "K nibble ordering");
        std::vector<std::uint32_t> q2{1, 2, 3, 0};
        std::vector<std::uint8_t> packed2(1, 0);
        write_packed(packed2, 0, q2, 1, 4, 2);
        require(packed2[0] == 0x39, "V 2-bit packing order");

        std::cout << "KVarN K4V2 reference: PASS\n"
                  << "raw_bytes=" << layout.raw_bytes << "\n"
                  << "aligned_bytes=" << layout.aligned_bytes << "\n"
                  << "K_relative_RMSE=" << k_rel << "\n"
                  << "V_relative_RMSE=" << v_rel << "\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "KVarN K4V2 reference: FAIL: " << e.what() << "\n";
        return 1;
    }
}
