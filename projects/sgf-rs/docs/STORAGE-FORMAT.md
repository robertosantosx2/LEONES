# Orbital store format v1

All integers are little-endian. Header: 8 bytes, ASCII `SGFRS001`.

Each frame: `u32 body_len | body[body_len] | u32 fnv1a32(body)`.

Body fields in order:

1. `u64 record_id`
2. `u64 token_start`
3. `u64 token_end` (exclusive; must exceed start)
4. `u16 session_utf8_len`
5. session UTF-8 bytes (1..=256)
6. `u8 fidelity`: 0 exact source, 1 exact KV, 2 approximate reconstruction, 3 semantic summary
7. `u32 payload_len`
8. opaque payload bytes

Maximum payload is 64 MiB. Maximum frame body is payload limit plus 1024 bytes. Unknown versions, invalid fields, checksum mismatches and truncated frames are errors. FNV-1a is for accidental corruption detection only, not tamper resistance. Version 1 has no index; reads are sequential.
