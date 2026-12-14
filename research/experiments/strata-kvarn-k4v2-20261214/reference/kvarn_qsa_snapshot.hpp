// SPDX-License-Identifier: Apache-2.0
// Host-only versioned snapshot contract for KVarN/QSA canonical state.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace leones::kvarn::qsa {

struct SnapshotGeometry {
    std::uint32_t head_dim = 256;
    std::uint32_t kv_heads = 2;
    std::uint32_t qsa_layers = 10;
    std::uint32_t group_tokens = 128;
    std::uint32_t sink_tokens = 128;
    std::uint32_t record_bytes_per_tile = 655360; // 64 KiB/layer x 10 layers
    std::uint32_t fp16_bytes_per_token = 20480;   // K+V, 2 heads, 10 layers
    std::uint32_t k_bits = 4;
    std::uint32_t v_bits = 2;
};

struct SnapshotState {
    SnapshotGeometry geometry{};
    std::uint64_t committed_tokens = 0; // includes the FP16 sink
    std::vector<std::uint8_t> sink;
    std::vector<std::vector<std::uint8_t>> tiles;
    std::vector<std::uint8_t> tail; // FP16 tokens after the last complete tile
    std::uint32_t tail_tokens = 0;
};

class SnapshotCodec {
public:
    static constexpr std::uint32_t format_version = 1;
    static constexpr std::size_t header_bytes = 72;

    // Returns the exact wire size after validating state and checking every
    // intermediate addition/multiplication. Callers may use this for budgeting.
    static std::size_t encoded_size(const SnapshotState& state) {
        validate(state);
        const auto records = checked_mul(state.tiles.size(),
                                         state.geometry.record_bytes_per_tile);
        return checked_add(checked_add(checked_add(header_bytes, state.sink.size()),
                                       records),
                           checked_add(state.tail.size(), 4));
    }

    static std::vector<std::uint8_t> encode(const SnapshotState& state) {
        const auto wire_size = encoded_size(state);
        std::vector<std::uint8_t> out;
        out.reserve(wire_size);
        const char magic[8] = {'K','V','A','R','N','S','N','P'};
        out.insert(out.end(), magic, magic + 8);
        put32(out, format_version);
        put32(out, state.geometry.head_dim);
        put32(out, state.geometry.kv_heads);
        put32(out, state.geometry.qsa_layers);
        put32(out, state.geometry.group_tokens);
        put32(out, state.geometry.sink_tokens);
        put32(out, state.geometry.record_bytes_per_tile);
        put32(out, state.geometry.fp16_bytes_per_token);
        put32(out, state.geometry.k_bits);
        put32(out, state.geometry.v_bits);
        put64(out, state.committed_tokens);
        put64(out, static_cast<std::uint64_t>(state.tiles.size()));
        put32(out, state.tail_tokens);
        put32(out, 0); // reserved; must remain zero in version 1
        if (out.size() != header_bytes) throw std::logic_error("snapshot header layout drift");
        out.insert(out.end(), state.sink.begin(), state.sink.end());
        for (const auto& tile : state.tiles) out.insert(out.end(), tile.begin(), tile.end());
        out.insert(out.end(), state.tail.begin(), state.tail.end());
        put32(out, crc32(out.data(), out.size()));
        return out;
    }

    static SnapshotState decode(const std::vector<std::uint8_t>& bytes,
                                const SnapshotGeometry& expected = {}) {
        if (bytes.size() < header_bytes + 4) throw std::invalid_argument("truncated KVarN snapshot header");
        const std::uint8_t magic[8] = {'K','V','A','R','N','S','N','P'};
        for (std::size_t i=0;i<8;++i)
            if (bytes[i] != magic[i]) throw std::invalid_argument("bad KVarN snapshot magic");
        std::size_t p=8;
        const auto version=get32(bytes,p);
        if (version != format_version) throw std::invalid_argument("unsupported KVarN snapshot version");
        SnapshotState s;
        s.geometry.head_dim=get32(bytes,p);
        s.geometry.kv_heads=get32(bytes,p);
        s.geometry.qsa_layers=get32(bytes,p);
        s.geometry.group_tokens=get32(bytes,p);
        s.geometry.sink_tokens=get32(bytes,p);
        s.geometry.record_bytes_per_tile=get32(bytes,p);
        s.geometry.fp16_bytes_per_token=get32(bytes,p);
        s.geometry.k_bits=get32(bytes,p);
        s.geometry.v_bits=get32(bytes,p);
        s.committed_tokens=get64(bytes,p);
        const auto tile_count=get64(bytes,p);
        s.tail_tokens=get32(bytes,p);
        if (get32(bytes,p)!=0) throw std::invalid_argument("nonzero reserved snapshot header field");
        if (p != header_bytes) throw std::logic_error("snapshot parser header drift");
        if (!same_geometry(s.geometry,expected)) throw std::invalid_argument("KVarN snapshot geometry mismatch");
        if (tile_count > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()))
            throw std::length_error("snapshot tile count exceeds host size");
        const auto sink_size=checked_mul(s.geometry.sink_tokens,s.geometry.fp16_bytes_per_token);
        const auto tail_size=checked_mul(s.tail_tokens,s.geometry.fp16_bytes_per_token);
        const auto records_size=checked_mul(static_cast<std::size_t>(tile_count),s.geometry.record_bytes_per_tile);
        const auto payload=checked_add(checked_add(sink_size,records_size),tail_size);
        if (payload > bytes.size()-header_bytes-4 || header_bytes+payload+4 != bytes.size())
            throw std::invalid_argument("KVarN snapshot payload length mismatch or truncation");
        const auto stored=read32_at(bytes,bytes.size()-4);
        if (stored != crc32(bytes.data(),bytes.size()-4))
            throw std::invalid_argument("KVarN snapshot checksum mismatch");
        const auto expected_tokens=checked_add(s.geometry.sink_tokens,
            checked_add(checked_mul(static_cast<std::size_t>(tile_count),s.geometry.group_tokens),s.tail_tokens));
        if (s.committed_tokens != expected_tokens || s.tail_tokens >= s.geometry.group_tokens)
            throw std::invalid_argument("KVarN snapshot committed extent is inconsistent");
        std::size_t off=header_bytes;
        s.sink.assign(bytes.begin()+static_cast<std::ptrdiff_t>(off),
                      bytes.begin()+static_cast<std::ptrdiff_t>(off+sink_size)); off+=sink_size;
        s.tiles.reserve(static_cast<std::size_t>(tile_count));
        for(std::size_t i=0;i<static_cast<std::size_t>(tile_count);++i) {
            s.tiles.emplace_back(bytes.begin()+static_cast<std::ptrdiff_t>(off),
                bytes.begin()+static_cast<std::ptrdiff_t>(off+s.geometry.record_bytes_per_tile));
            off+=s.geometry.record_bytes_per_tile;
        }
        s.tail.assign(bytes.begin()+static_cast<std::ptrdiff_t>(off),
                      bytes.begin()+static_cast<std::ptrdiff_t>(off+tail_size));
        validate(s);
        return s;
    }

    // A prefix ending inside a published tile needs the runtime's exact
    // KVarN decoder to materialize that tile prefix into FP16 tail staging.
    // The codec deliberately does not invent a second quantization/decode path.
    using PrefixDecoder = std::function<std::vector<std::uint8_t>(
        const std::vector<std::uint8_t>&, std::uint32_t)>;

    static SnapshotState prefix(const SnapshotState& source, std::uint64_t tokens,
                                const PrefixDecoder& decode_prefix = {}) {
        validate(source);
        if (tokens < source.geometry.sink_tokens || tokens > source.committed_tokens)
            throw std::invalid_argument("prefix extent outside snapshot committed range");
        SnapshotState out;
        out.geometry=source.geometry;
        out.committed_tokens=tokens;
        out.sink=source.sink;
        const auto after_sink=tokens-source.geometry.sink_tokens;
        const auto full=static_cast<std::size_t>(after_sink/source.geometry.group_tokens);
        out.tail_tokens=static_cast<std::uint32_t>(after_sink%source.geometry.group_tokens);
        if (full>source.tiles.size()) throw std::logic_error("prefix tile extent exceeds source");
        out.tiles.assign(source.tiles.begin(),source.tiles.begin()+static_cast<std::ptrdiff_t>(full));
        const auto tail_bytes=checked_mul(out.tail_tokens,out.geometry.fp16_bytes_per_token);
        if (tail_bytes) {
            if (full < source.tiles.size()) {
                if (!decode_prefix) throw std::invalid_argument("partial prefix of a published tile requires KVarN decoder");
                out.tail=decode_prefix(source.tiles[full],out.tail_tokens);
            } else {
                out.tail.assign(source.tail.begin(),source.tail.begin()+static_cast<std::ptrdiff_t>(tail_bytes));
            }
            if (out.tail.size()!=tail_bytes) throw std::invalid_argument("prefix decoder returned wrong FP16 byte count");
        }
        validate(out);
        return out;
    }

    static void restore_transactional(SnapshotState& destination,
                                       const std::vector<std::uint8_t>& wire,
                                       const SnapshotGeometry& expected = {}) {
        auto candidate=decode(wire,expected); // decode fully before mutating destination
        destination=std::move(candidate);
    }

private:
    static bool same_geometry(const SnapshotGeometry&a,const SnapshotGeometry&b) {
        return a.head_dim==b.head_dim && a.kv_heads==b.kv_heads &&
          a.qsa_layers==b.qsa_layers && a.group_tokens==b.group_tokens &&
          a.sink_tokens==b.sink_tokens && a.record_bytes_per_tile==b.record_bytes_per_tile &&
          a.fp16_bytes_per_token==b.fp16_bytes_per_token && a.k_bits==b.k_bits && a.v_bits==b.v_bits;
    }
    static std::size_t checked_mul(std::size_t a,std::size_t b) {
        if (a && b>std::numeric_limits<std::size_t>::max()/a) throw std::length_error("snapshot size overflow");
        return a*b;
    }
    static std::size_t checked_add(std::size_t a,std::size_t b) {
        if (b>std::numeric_limits<std::size_t>::max()-a) throw std::length_error("snapshot size overflow");
        return a+b;
    }
    static std::uint64_t checked_u64_mul(std::uint64_t a, std::uint64_t b) {
        if (a && b > std::numeric_limits<std::uint64_t>::max() / a)
            throw std::length_error("snapshot geometry byte-size overflow");
        return a*b;
    }
    static std::uint64_t checked_u64_add(std::uint64_t a, std::uint64_t b) {
        if (b > std::numeric_limits<std::uint64_t>::max() - a)
            throw std::length_error("snapshot geometry byte-size overflow");
        return a+b;
    }
    static std::uint64_t expected_record_bytes_per_tile(const SnapshotGeometry& g) {
        const std::uint64_t d=g.head_dim, group=g.group_tokens;
        const std::uint64_t matrix=checked_u64_mul(d,group);
        const std::uint64_t metadata=checked_u64_mul(
            checked_u64_add(checked_u64_mul(d,3),checked_u64_mul(group,3)),2);
        const std::uint64_t raw=checked_u64_add(checked_u64_add(matrix/2,matrix/4),metadata);
        std::uint64_t aligned=0;
        if (d < 256) aligned=checked_u64_mul(checked_u64_add(raw,7)/8,8);
        else {
            const std::uint64_t slot=checked_u64_add(raw,group-1)/group;
            std::uint64_t power=1;
            while(power<slot) {
                if(power>std::numeric_limits<std::uint64_t>::max()/2)
                    throw std::length_error("snapshot aligned record size overflow");
                power*=2;
            }
            aligned=checked_u64_mul(power,group);
        }
        return checked_u64_mul(checked_u64_mul(aligned,g.kv_heads),g.qsa_layers);
    }
    static std::uint64_t expected_fp16_bytes_per_token(const SnapshotGeometry& g) {
        return checked_u64_mul(checked_u64_mul(
            checked_u64_mul(g.head_dim,g.kv_heads),g.qsa_layers),4);
    }
    static void validate(const SnapshotState&s) {
        const auto&g=s.geometry;
        if(!g.head_dim||!g.kv_heads||!g.qsa_layers||!g.group_tokens||!g.sink_tokens||
           !g.record_bytes_per_tile||!g.fp16_bytes_per_token||g.k_bits!=4||g.v_bits!=2||
           g.group_tokens%2!=0||g.head_dim%4!=0||s.tail_tokens>=g.group_tokens)
            throw std::invalid_argument("invalid KVarN snapshot geometry or tail");
        if (g.record_bytes_per_tile != expected_record_bytes_per_tile(g) ||
            g.fp16_bytes_per_token != expected_fp16_bytes_per_token(g))
            throw std::invalid_argument("KVarN snapshot byte strides disagree with geometry");
        if(s.sink.size()!=checked_mul(g.sink_tokens,g.fp16_bytes_per_token))
            throw std::invalid_argument("KVarN snapshot sink size mismatch");
        if(s.tiles.size()>std::numeric_limits<std::uint64_t>::max()/g.group_tokens)
            throw std::length_error("snapshot token extent overflow");
        for(const auto&t:s.tiles) if(t.size()!=g.record_bytes_per_tile)
            throw std::invalid_argument("KVarN snapshot tile record size mismatch");
        if(s.tail.size()!=checked_mul(s.tail_tokens,g.fp16_bytes_per_token))
            throw std::invalid_argument("KVarN snapshot FP16 tail size mismatch");
        const auto extent=checked_add(g.sink_tokens,checked_add(
            checked_mul(s.tiles.size(),g.group_tokens),s.tail_tokens));
        if(s.committed_tokens!=extent) throw std::invalid_argument("KVarN snapshot committed token extent mismatch");
    }
    static void put32(std::vector<std::uint8_t>&o,std::uint32_t v){for(unsigned i=0;i<4;++i)o.push_back(static_cast<std::uint8_t>(v>>(8*i)));}
    static void put64(std::vector<std::uint8_t>&o,std::uint64_t v){for(unsigned i=0;i<8;++i)o.push_back(static_cast<std::uint8_t>(v>>(8*i)));}
    static std::uint32_t get32(const std::vector<std::uint8_t>&b,std::size_t&p){if(p+4>b.size())throw std::invalid_argument("truncated snapshot field");std::uint32_t v=0;for(unsigned i=0;i<4;++i)v|=static_cast<std::uint32_t>(b[p++])<<(8*i);return v;}
    static std::uint64_t get64(const std::vector<std::uint8_t>&b,std::size_t&p){if(p+8>b.size())throw std::invalid_argument("truncated snapshot field");std::uint64_t v=0;for(unsigned i=0;i<8;++i)v|=static_cast<std::uint64_t>(b[p++])<<(8*i);return v;}
    static std::uint32_t read32_at(const std::vector<std::uint8_t>&b,std::size_t p){std::uint32_t v=0;for(unsigned i=0;i<4;++i)v|=static_cast<std::uint32_t>(b[p+i])<<(8*i);return v;}
    static std::uint32_t crc32(const std::uint8_t*d,std::size_t n){std::uint32_t c=0xffffffffu;for(std::size_t i=0;i<n;++i){c^=d[i];for(unsigned j=0;j<8;++j)c=(c>>1)^(0xedb88320u & (0u-(c&1u)));}return ~c;}
};

} // namespace leones::kvarn::qsa
