#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

#if defined(_MSC_VER)
#include <intrin.h>
#endif

#if !defined(ARXSTR_NO_STL)
#include <string>
#include <string_view>
#endif

#if !defined(ARXSTR_NOINLINE_MODE)
#define ARXSTR_NOINLINE_MODE 0
#endif

#if defined(_MSC_VER)
#if ARXSTR_NOINLINE_MODE
#define ARXSTR_INLINE_POLICY __declspec(noinline)
#else
#define ARXSTR_INLINE_POLICY __forceinline
#endif
#elif defined(__GNUC__) || defined(__clang__)
#if ARXSTR_NOINLINE_MODE
#define ARXSTR_INLINE_POLICY __attribute__((noinline))
#else
#define ARXSTR_INLINE_POLICY inline __attribute__((always_inline))
#endif
#else
#define ARXSTR_INLINE_POLICY inline
#endif

#ifndef ARXSTR_GLOBAL_SEED
#define ARXSTR_GLOBAL_SEED 0x517CC1B727220A95ULL
#endif

namespace arxstr {
namespace detail {

constexpr std::uint8_t rotl8(std::uint8_t v, unsigned r) noexcept {
    r &= 7u;
    return r ? static_cast<std::uint8_t>((v << r) | (v >> (8u - r))) : v;
}

constexpr std::uint8_t rotr8(std::uint8_t v, unsigned r) noexcept {
    r &= 7u;
    return r ? static_cast<std::uint8_t>((v >> r) | (v << (8u - r))) : v;
}

constexpr std::uint32_t rotl32(std::uint32_t v, unsigned r) noexcept {
    r &= 31u;
    return r ? ((v << r) | (v >> (32u - r))) : v;
}

constexpr std::uint64_t rotl64(std::uint64_t v, unsigned r) noexcept {
    r &= 63u;
    return r ? ((v << r) | (v >> (64u - r))) : v;
}

constexpr std::uint64_t rotr64(std::uint64_t v, unsigned r) noexcept {
    r &= 63u;
    return r ? ((v >> r) | (v << (64u - r))) : v;
}

constexpr std::uint64_t splitmix64(std::uint64_t x) noexcept {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

constexpr std::uint64_t fnv1a64(const char* s, std::uint64_t basis = 0xCBF29CE484222325ULL) noexcept {
    std::uint64_t h = basis;
    while (*s) {
        h ^= static_cast<std::uint8_t>(*s++);
        h *= 0x100000001B3ULL;
    }
    return h;
}

template <typename CharT, std::size_t N>
consteval std::uint64_t hash_literal(const CharT (&s)[N], std::uint64_t seed) noexcept {
    std::uint64_t h = 0xCBF29CE484222325ULL ^ seed;
    for (std::size_t i = 0; i < N; ++i) {
        using UChar = std::make_unsigned_t<CharT>;
        const UChar ch = static_cast<UChar>(s[i]);
        for (std::size_t b = 0; b < sizeof(CharT); ++b) {
            h ^= static_cast<std::uint8_t>(ch >> (b * 8));
            h *= 0x100000001B3ULL;
        }
    }
    return splitmix64(h);
}

constexpr std::uint64_t make_callsite_seed(
    std::uint64_t global_seed,
    const char* file,
    const char* date,
    const char* time,
    std::uint64_t line,
    std::uint64_t counter,
    std::uint64_t len) noexcept {
    std::uint64_t h = global_seed;
    h ^= fnv1a64(file);
    h = splitmix64(h ^ rotl64(fnv1a64(date), 13));
    h = splitmix64(h ^ rotl64(fnv1a64(time), 29));
    h = splitmix64(h ^ (line * 0x9E3779B97F4A7C15ULL));
    h = splitmix64(h ^ (counter * 0xD6E8FEB86659FD93ULL));
    h = splitmix64(h ^ (len * 0xA24BAED4963EE407ULL));
    return h;
}

constexpr std::uint8_t modinv256(std::uint8_t m) noexcept {
    std::uint8_t inv = m;
    inv = static_cast<std::uint8_t>(inv * static_cast<std::uint8_t>(2u - static_cast<std::uint8_t>(m * inv)));
    inv = static_cast<std::uint8_t>(inv * static_cast<std::uint8_t>(2u - static_cast<std::uint8_t>(m * inv)));
    inv = static_cast<std::uint8_t>(inv * static_cast<std::uint8_t>(2u - static_cast<std::uint8_t>(m * inv)));
    inv = static_cast<std::uint8_t>(inv * static_cast<std::uint8_t>(2u - static_cast<std::uint8_t>(m * inv)));
    return inv;
}

constexpr std::size_t gcd_size(std::size_t a, std::size_t b) noexcept {
    while (b != 0) {
        const std::size_t t = a % b;
        a = b;
        b = t;
    }
    return a;
}

consteval std::size_t pick_stride(std::size_t len, std::uint64_t seed) noexcept {
    if (len <= 1) {
        return 1;
    }
    std::size_t s = static_cast<std::size_t>((seed % (len - 1)) + 1);
    if ((s & 1u) == 0u && (len & 1u) == 0u) {
        s = (s + 1) % len;
        if (s == 0) {
            s = 1;
        }
    }
    for (std::size_t tries = 0; tries < len; ++tries) {
        if (gcd_size(s, len) == 1) {
            return s;
        }
        s = (s + 1) % len;
        if (s == 0) {
            s = 1;
        }
    }
    return 1;
}

constexpr std::size_t perm_index(std::size_t i, std::size_t len, std::size_t stride, std::size_t offset) noexcept {
    if (len <= 1) {
        return 0;
    }
    return static_cast<std::size_t>((static_cast<std::uint64_t>(i) * static_cast<std::uint64_t>(stride) + static_cast<std::uint64_t>(offset)) % static_cast<std::uint64_t>(len));
}

ARXSTR_INLINE_POLICY std::uint64_t launder_u64(std::uint64_t v) noexcept {
#if defined(_MSC_VER)
    volatile std::uint64_t tmp = v;
    _ReadWriteBarrier();
    return tmp;
#elif defined(__GNUC__) || defined(__clang__)
    asm volatile("" : "+r"(v) : : "memory");
    return v;
#else
    volatile std::uint64_t tmp = v;
    return tmp;
#endif
}

ARXSTR_INLINE_POLICY std::uint8_t read_volatile_u8(const std::uint8_t* ptr, std::size_t idx) noexcept {
    const volatile std::uint8_t* vp = ptr;
    return vp[idx];
}

ARXSTR_INLINE_POLICY void secure_wipe_bytes(void* ptr, std::size_t byte_len) noexcept {
    volatile std::uint8_t* p = static_cast<volatile std::uint8_t*>(ptr);
    for (std::size_t i = 0; i < byte_len; ++i) {
        p[i] = 0;
    }
#if defined(_MSC_VER)
    _ReadWriteBarrier();
#elif defined(__GNUC__) || defined(__clang__)
    asm volatile("" : : "r"(ptr) : "memory");
#endif
}

constexpr void arx_qr(std::uint32_t& a, std::uint32_t& b, std::uint32_t& c, std::uint32_t& d) noexcept {
    a += b; d ^= a; d = rotl32(d, 16);
    c += d; b ^= c; b = rotl32(b, 12);
    a += b; d ^= a; d = rotl32(d, 8);
    c += d; b ^= c; b = rotl32(b, 7);
}

template <unsigned Rounds>
constexpr void arx_block(
    std::uint64_t k0,
    std::uint64_t k1,
    std::uint64_t nonce,
    std::uint32_t counter,
    std::uint8_t out[32]) noexcept {
    const std::uint32_t w0 = static_cast<std::uint32_t>(k0);
    const std::uint32_t w1 = static_cast<std::uint32_t>(k0 >> 32);
    const std::uint32_t w2 = static_cast<std::uint32_t>(k1);
    const std::uint32_t w3 = static_cast<std::uint32_t>(k1 >> 32);
    const std::uint32_t w4 = static_cast<std::uint32_t>(nonce);
    const std::uint32_t w5 = static_cast<std::uint32_t>(nonce >> 32);
    const std::uint32_t w6 = counter;
    const std::uint32_t w7 = static_cast<std::uint32_t>(k0 >> 17) ^
                             static_cast<std::uint32_t>(nonce >> 11) ^
                             (counter * static_cast<std::uint32_t>(k1 | 1ULL));

    std::uint32_t s[8] = { w0, w1, w2, w3, w4, w5, w6, w7 };

    for (unsigned r = 0; r < Rounds; ++r) {
        arx_qr(s[0], s[1], s[2], s[3]);
        arx_qr(s[4], s[5], s[6], s[7]);
        arx_qr(s[0], s[5], s[2], s[7]);
        arx_qr(s[4], s[1], s[6], s[3]);
    }

    const std::uint32_t init[8] = { w0, w1, w2, w3, w4, w5, w6, w7 };
    for (int i = 0; i < 8; ++i) {
        const std::uint32_t v = s[i] + init[i];
        out[i * 4 + 0] = static_cast<std::uint8_t>(v);
        out[i * 4 + 1] = static_cast<std::uint8_t>(v >> 8);
        out[i * 4 + 2] = static_cast<std::uint8_t>(v >> 16);
        out[i * 4 + 3] = static_cast<std::uint8_t>(v >> 24);
    }
}

constexpr std::uint8_t shard_mask(std::size_t pos, std::uint64_t mask_key) noexcept {
    const std::uint64_t mixed = splitmix64(mask_key ^ (static_cast<std::uint64_t>(pos) * 0x9E3779B97F4A7C15ULL));
    return static_cast<std::uint8_t>(mixed >> ((pos & 7u) * 8u));
}

template <unsigned Variant>
constexpr std::uint8_t enc_byte(
    std::uint8_t plain,
    std::uint8_t ks,
    std::uint8_t km,
    std::uint8_t prev,
    std::uint8_t idx_byte,
    std::uint8_t odd_mult) noexcept {
    if constexpr (Variant == 0) {
        std::uint8_t v = static_cast<std::uint8_t>(plain ^ ks);
        v = static_cast<std::uint8_t>(v + km + prev);
        return rotl8(v, (km & 7u) | 1u);
    } else if constexpr (Variant == 1) {
        std::uint8_t v = static_cast<std::uint8_t>(plain + prev);
        v = rotl8(v, (ks & 7u) | 1u);
        return static_cast<std::uint8_t>(v ^ ks ^ km);
    } else if constexpr (Variant == 2) {
        std::uint8_t v = rotl8(plain, (static_cast<unsigned>(ks + idx_byte) & 7u) | 1u);
        return static_cast<std::uint8_t>((v ^ km) - ks - prev);
    } else {
        std::uint8_t v = static_cast<std::uint8_t>(plain ^ prev);
        v = static_cast<std::uint8_t>(static_cast<std::uint8_t>(v * odd_mult) + km);
        return static_cast<std::uint8_t>(rotl8(v, (ks & 7u) | 1u) ^ ks);
    }
}

template <unsigned Variant>
constexpr std::uint8_t dec_byte(
    std::uint8_t cipher,
    std::uint8_t ks,
    std::uint8_t km,
    std::uint8_t prev,
    std::uint8_t idx_byte,
    std::uint8_t odd_inv) noexcept {
    if constexpr (Variant == 0) {
        std::uint8_t v = rotr8(cipher, (km & 7u) | 1u);
        v = static_cast<std::uint8_t>(v - km - prev);
        return static_cast<std::uint8_t>(v ^ ks);
    } else if constexpr (Variant == 1) {
        std::uint8_t v = static_cast<std::uint8_t>(cipher ^ ks ^ km);
        v = rotr8(v, (ks & 7u) | 1u);
        return static_cast<std::uint8_t>(v - prev);
    } else if constexpr (Variant == 2) {
        std::uint8_t v = static_cast<std::uint8_t>((cipher + ks + prev) ^ km);
        return rotr8(v, (static_cast<unsigned>(ks + idx_byte) & 7u) | 1u);
    } else {
        std::uint8_t v = rotr8(static_cast<std::uint8_t>(cipher ^ ks), (ks & 7u) | 1u);
        v = static_cast<std::uint8_t>(v - km);
        v = static_cast<std::uint8_t>(v * odd_inv);
        return static_cast<std::uint8_t>(v ^ prev);
    }
}

struct key_shares {
    std::uint64_t a[4];
    std::uint64_t b[4];
    unsigned rot[4];
};

consteval key_shares split_keys(
    std::uint64_t k0,
    std::uint64_t k1,
    std::uint64_t nonce,
    std::uint64_t mask_key,
    std::uint64_t seed) noexcept {
    key_shares ks{};
    const std::uint64_t raw[4] = { k0, k1, nonce, mask_key };
    for (int i = 0; i < 4; ++i) {
        const std::uint64_t pad = splitmix64(seed ^ (0xA511E9B3ULL * static_cast<std::uint64_t>(i + 1)));
        const unsigned r = static_cast<unsigned>(((pad >> (i * 5)) & 31u) | 1u);
        ks.a[i] = pad;
        ks.b[i] = rotr64(raw[i] ^ pad, r);
        ks.rot[i] = r;
    }
    return ks;
}

ARXSTR_INLINE_POLICY void derive_effective_keys(
    const key_shares& shares,
    std::uint64_t runtime_salt,
    std::uint64_t& eff_k0,
    std::uint64_t& eff_k1,
    std::uint64_t& eff_n,
    std::uint64_t& eff_m) noexcept {
    const std::uint64_t s = launder_u64(runtime_salt);
    const std::uint64_t base0 = launder_u64(shares.a[0]) ^ rotl64(launder_u64(shares.b[0]), shares.rot[0]);
    const std::uint64_t base1 = launder_u64(shares.a[1]) ^ rotl64(launder_u64(shares.b[1]), shares.rot[1]);
    const std::uint64_t base2 = launder_u64(shares.a[2]) ^ rotl64(launder_u64(shares.b[2]), shares.rot[2]);
    const std::uint64_t base3 = launder_u64(shares.a[3]) ^ rotl64(launder_u64(shares.b[3]), shares.rot[3]);

    eff_k0 = splitmix64(base0 ^ s);
    eff_k1 = splitmix64(base1 ^ rotl64(s, 23));
    eff_n  = splitmix64(base2 ^ rotl64(s, 41));
    eff_m  = splitmix64(base3 ^ (s * 0x9E3779B97F4A7C15ULL));
}

template <typename CharT, std::size_t N, std::uint64_t Seed>
struct encrypted_blob {
    static constexpr std::size_t ByteLen = N * sizeof(CharT);
    static constexpr std::size_t ShardASize = (ByteLen + 1) / 2;
    static constexpr std::size_t ShardBSize = (ByteLen / 2) > 0 ? (ByteLen / 2) : 1;

    static constexpr unsigned Variant = static_cast<unsigned>(Seed & 3ULL);
    static constexpr unsigned Rounds  = static_cast<unsigned>(3ULL + ((Seed >> 2) % 3ULL));
    static constexpr std::size_t Stride = pick_stride(ByteLen, Seed >> 8);
    static constexpr std::size_t Offset = (ByteLen > 1) ? static_cast<std::size_t>((Seed >> 20) % ByteLen) : 0;
    static constexpr std::uint8_t OddMult = static_cast<std::uint8_t>(((Seed >> 32) & 0xFFu) | 1u);
    static constexpr std::uint8_t OddInv  = modinv256(OddMult);

    key_shares shares{};
    std::uint8_t shard_a[ShardASize]{};
    std::uint8_t shard_b[ShardBSize]{};

    consteval explicit encrypted_blob(const CharT (&str)[N], std::uint64_t expected_salt = 0ULL) noexcept {
        const std::uint64_t base_k0 = splitmix64(Seed ^ 0x243F6A8885A308D3ULL);
        const std::uint64_t base_k1 = splitmix64(base_k0 ^ 0x13198A2E03707344ULL);
        const std::uint64_t base_n  = splitmix64(base_k1 ^ 0xA4093822299F31D0ULL);
        const std::uint64_t base_m  = splitmix64(base_n  ^ 0x082EFA98EC4E6C89ULL);

        shares = split_keys(base_k0, base_k1, base_n, base_m, Seed);

        const std::uint64_t eff_k0 = splitmix64(base_k0 ^ expected_salt);
        const std::uint64_t eff_k1 = splitmix64(base_k1 ^ rotl64(expected_salt, 23));
        const std::uint64_t eff_n  = splitmix64(base_n  ^ rotl64(expected_salt, 41));
        const std::uint64_t eff_m  = splitmix64(base_m  ^ (expected_salt * 0x9E3779B97F4A7C15ULL));

        using UChar = std::make_unsigned_t<CharT>;
        std::uint8_t ks_block[32]{};
        std::uint32_t current_block = 0xFFFFFFFFu;
        std::uint8_t prev = static_cast<std::uint8_t>(eff_n & 0xFFu);

        for (std::size_t i = 0; i < ByteLen; ++i) {
            const std::uint32_t blk = static_cast<std::uint32_t>(i >> 5);
            if (blk != current_block) {
                current_block = blk;
                arx_block<Rounds>(eff_k0, eff_k1, eff_n, blk, ks_block);
            }

            const std::size_t ch_idx = i / sizeof(CharT);
            const std::size_t byte_off = i % sizeof(CharT);
            const UChar uch = static_cast<UChar>(str[ch_idx]);
            const std::uint8_t plain = static_cast<std::uint8_t>(uch >> (byte_off * 8));

            const std::uint8_t ks = ks_block[i & 31u];
            const std::uint8_t km = ks_block[(i + 13u) & 31u];
            const std::uint8_t cipher = enc_byte<Variant>(plain, ks, km, prev, static_cast<std::uint8_t>(i), OddMult);

            prev = static_cast<std::uint8_t>(cipher ^ rotl8(prev, 3) ^ ks);

            const std::size_t pos = perm_index(i, ByteLen, Stride, Offset);
            const std::uint8_t masked = static_cast<std::uint8_t>(cipher ^ shard_mask(pos, eff_m));
            if ((pos & 1u) == 0u) {
                shard_a[pos >> 1] = masked;
            } else {
                shard_b[pos >> 1] = masked;
            }
        }
    }
};

}

template <typename CharT, std::size_t N>
class secure_string {
    static_assert(N >= 1, "secure_string requires null-terminated literal size >= 1");

public:
    using char_type = CharT;

    secure_string() noexcept : cleared_(true) {
        buf_[0] = CharT{ 0 };
    }

    template <std::uint64_t Seed>
    ARXSTR_INLINE_POLICY explicit secure_string(
        const detail::encrypted_blob<CharT, N, Seed>& blob,
        std::uint64_t runtime_salt) noexcept
        : cleared_(false) {
        decrypt_into(blob, runtime_salt);
    }

    secure_string(const secure_string&) = delete;
    secure_string& operator=(const secure_string&) = delete;

    secure_string(secure_string&& other) noexcept : cleared_(other.cleared_) {
        if (!other.cleared_) {
            for (std::size_t i = 0; i < N; ++i) {
                buf_[i] = other.buf_[i];
            }
            other.clear();
        } else {
            buf_[0] = CharT{ 0 };
        }
    }

    secure_string& operator=(secure_string&& other) noexcept {
        if (this != &other) {
            clear();
            cleared_ = other.cleared_;
            if (!other.cleared_) {
                for (std::size_t i = 0; i < N; ++i) {
                    buf_[i] = other.buf_[i];
                }
                other.clear();
            } else {
                buf_[0] = CharT{ 0 };
            }
        }
        return *this;
    }

    ~secure_string() noexcept {
        clear();
    }

    ARXSTR_INLINE_POLICY const CharT* c_str() const noexcept {
        return buf_;
    }

    ARXSTR_INLINE_POLICY const CharT* get() const noexcept {
        return buf_;
    }

    ARXSTR_INLINE_POLICY operator const CharT*() const noexcept {
        return buf_;
    }

    constexpr std::size_t size() const noexcept {
        return N - 1;
    }

    constexpr std::size_t capacity() const noexcept {
        return N;
    }

    constexpr std::size_t byte_size() const noexcept {
        return N * sizeof(CharT);
    }

#if !defined(ARXSTR_NO_STL)
    std::basic_string_view<CharT> view() const noexcept {
        return std::basic_string_view<CharT>(buf_, N - 1);
    }

    std::basic_string<CharT> str() const {
        return std::basic_string<CharT>(buf_, N - 1);
    }
#endif

    ARXSTR_INLINE_POLICY void clear() noexcept {
        if (!cleared_) {
            detail::secure_wipe_bytes(buf_, sizeof(buf_));
            cleared_ = true;
        }
    }

private:
    template <std::uint64_t Seed>
    ARXSTR_INLINE_POLICY void decrypt_into(
        const detail::encrypted_blob<CharT, N, Seed>& blob,
        std::uint64_t runtime_salt) noexcept {
        using Blob = detail::encrypted_blob<CharT, N, Seed>;
        using UChar = std::make_unsigned_t<CharT>;

        std::uint64_t eff_k0 = 0, eff_k1 = 0, eff_n = 0, eff_m = 0;
        detail::derive_effective_keys(blob.shares, runtime_salt, eff_k0, eff_k1, eff_n, eff_m);

        std::uint8_t ks_block[32]{};
        std::uint32_t current_block = 0xFFFFFFFFu;
        std::uint8_t prev = static_cast<std::uint8_t>(eff_n & 0xFFu);

        std::uint8_t raw_out[Blob::ByteLen]{};

        for (std::size_t i = 0; i < Blob::ByteLen; ++i) {
            const std::uint32_t blk = static_cast<std::uint32_t>(i >> 5);
            if (blk != current_block) {
                current_block = blk;
                detail::arx_block<Blob::Rounds>(eff_k0, eff_k1, eff_n, blk, ks_block);
            }

            const std::size_t pos = detail::perm_index(i, Blob::ByteLen, Blob::Stride, Blob::Offset);
            const std::uint8_t masked = ((pos & 1u) == 0u)
                ? detail::read_volatile_u8(blob.shard_a, pos >> 1)
                : detail::read_volatile_u8(blob.shard_b, pos >> 1);
            const std::uint8_t cipher = static_cast<std::uint8_t>(masked ^ detail::shard_mask(pos, eff_m));

            const std::uint8_t ks = ks_block[i & 31u];
            const std::uint8_t km = ks_block[(i + 13u) & 31u];

            raw_out[i] = detail::dec_byte<Blob::Variant>(cipher, ks, km, prev, static_cast<std::uint8_t>(i), Blob::OddInv);
            prev = static_cast<std::uint8_t>(cipher ^ detail::rotl8(prev, 3) ^ ks);
        }

        for (std::size_t c = 0; c < N; ++c) {
            UChar val = 0;
            for (std::size_t b = 0; b < sizeof(CharT); ++b) {
                val = static_cast<UChar>(val | (static_cast<UChar>(raw_out[c * sizeof(CharT) + b]) << (b * 8)));
            }
            buf_[c] = static_cast<CharT>(val);
        }

        buf_[N - 1] = CharT{ 0 };

        detail::secure_wipe_bytes(raw_out, sizeof(raw_out));
        detail::secure_wipe_bytes(ks_block, sizeof(ks_block));
        eff_k0 = detail::launder_u64(0);
        eff_k1 = detail::launder_u64(0);
        eff_n  = detail::launder_u64(0);
        eff_m  = detail::launder_u64(0);
    }

    CharT buf_[N]{};
    bool cleared_{ false };
};

template <typename CharT, std::size_t N, std::uint64_t Seed, typename StorageTag>
ARXSTR_INLINE_POLICY secure_string<CharT, N> make_decrypted(
    const detail::encrypted_blob<CharT, N, Seed>& blob,
    std::uint64_t runtime_salt,
    StorageTag) noexcept {
    return secure_string<CharT, N>(blob, runtime_salt);
}

template <typename CharT, std::size_t N, std::uint64_t Seed, typename Fn>
ARXSTR_INLINE_POLICY decltype(auto) with_decrypted(
    const detail::encrypted_blob<CharT, N, Seed>& blob,
    std::uint64_t runtime_salt,
    Fn&& fn) {
    secure_string<CharT, N> guard(blob, runtime_salt);
    return fn(guard.c_str());
}

}

#define ARXSTR_INTERNAL_SEED(lit_expr) \
    (::arxstr::detail::make_callsite_seed( \
        static_cast<std::uint64_t>(ARXSTR_GLOBAL_SEED), \
        __FILE__, __DATE__, __TIME__, \
        static_cast<std::uint64_t>(__LINE__), \
        static_cast<std::uint64_t>(__COUNTER__), \
        static_cast<std::uint64_t>(sizeof(lit_expr))))

#define ARXSTR(lit) \
    ([&]() noexcept { \
        using CharT_ = ::std::remove_cv_t<::std::remove_reference_t<decltype((lit)[0])>>; \
        constexpr ::std::size_t N_ = sizeof(lit) / sizeof(CharT_); \
        constexpr ::std::uint64_t Seed_ = ARXSTR_INTERNAL_SEED(lit); \
        static constexpr ::arxstr::detail::encrypted_blob<CharT_, N_, Seed_> blob_(lit, 0ULL); \
        struct tag_ {}; \
        return ::arxstr::make_decrypted(blob_, 0ULL, tag_{}); \
    }())

#define ARXSTR_GUARD(lit) ARXSTR(lit)

#define ARXSTR_BOUND(lit, expected_const, runtime_expr) \
    ([&](::std::uint64_t rt_salt_) noexcept { \
        using CharT_ = ::std::remove_cv_t<::std::remove_reference_t<decltype((lit)[0])>>; \
        constexpr ::std::size_t N_ = sizeof(lit) / sizeof(CharT_); \
        constexpr ::std::uint64_t Seed_ = ARXSTR_INTERNAL_SEED(lit); \
        static constexpr ::arxstr::detail::encrypted_blob<CharT_, N_, Seed_> blob_(lit, static_cast<::std::uint64_t>(expected_const)); \
        struct tag_ {}; \
        return ::arxstr::make_decrypted(blob_, rt_salt_, tag_{}); \
    }(static_cast<::std::uint64_t>(runtime_expr)))

#define ARXSTR_WITH(lit, fn) \
    ([&]() { \
        using CharT_ = ::std::remove_cv_t<::std::remove_reference_t<decltype((lit)[0])>>; \
        constexpr ::std::size_t N_ = sizeof(lit) / sizeof(CharT_); \
        constexpr ::std::uint64_t Seed_ = ARXSTR_INTERNAL_SEED(lit); \
        static constexpr ::arxstr::detail::encrypted_blob<CharT_, N_, Seed_> blob_(lit, 0ULL); \
        return ::arxstr::with_decrypted(blob_, 0ULL, (fn)); \
    }())

#define ARXSTR_HASH(lit) \
    (::arxstr::detail::hash_literal((lit), static_cast<::std::uint64_t>(ARXSTR_GLOBAL_SEED)))
