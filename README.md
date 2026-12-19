# arxstr

[![CI](https://github.com/dekusx/arxstr/actions/workflows/ci.yml/badge.svg)](https://github.com/dekusx/arxstr/actions/workflows/ci.yml)
![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)
![header-only](https://img.shields.io/badge/header--only-yes-brightgreen)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow)](LICENSE)

Single-header C++20 compile-time string encryption. Drop `vendor/arxstr.hpp` into a project and forget about plain `xorstr`.

Standard xorstr headers get chewed up fast these days. They stick the ciphertext and the key right next to each other on the stack, xor them once, and call it a day. FLOSS, Unicorn/Qiling scripts, and half-decent IDA plugins dump every string in the binary without breaking a sweat. Worse, without volatile barriers MSVC `/O2` likes to constant-fold the whole thing straight back into `.rdata`.

`arxstr` doesn't pretend to make strings unrecoverable. Nothing running on a box the reverser controls can do that. What it actually does is break static string scans, FindCrypt rules, single-script bulk decryptors, and offline stack-string emulators.

## Layout

```
vendor/arxstr.hpp   single header, no CRT/OS deps beyond C++20 std headers
src/main.cpp        minimal usage example
```

## Build

MSVC (Windows x64):

```bat
cl /nologo /std:c++20 /W4 /WX /O2 /EHsc /MT src\main.cpp /Fe:arxstr_demo.exe
```

Clang or GCC:

```sh
g++ -std=c++20 -O2 -Wall -Wextra -Werror src/main.cpp -o arxstr_demo
```

Copy `vendor/arxstr.hpp` into your include path and `#include "arxstr.hpp"`, or clone it directly:

```sh
git clone https://github.com/dekusx/arxstr.git
```

It compiles clean with `/Zc:threadSafeInit-` too since there are no mutable function-local statics.

## Usage

### Temporary decryption

```cpp
GetModuleHandleA(ARXSTR("kernel32.dll"));
LoadLibraryW(ARXSTR(L"ntdll.dll"));
```

The macro returns a `secure_string` temporary with an implicit `const CharT*` conversion. The buffer lives on the stack until the end of the full-expression, then the destructor zeroes it through `volatile` writes.

Watch out for the dangling pointer trap:

```cpp
const char* bad = ARXSTR("nope"); // already wiped on the next line
puts(bad);
```

Don't do that. If you need the string across multiple lines, keep the object alive:

```cpp
auto token = ARXSTR_GUARD("scoped_token_42");
send_header(token.c_str());
token.clear(); // optional early wipe before scope exit
```

`ARXSTR_GUARD` is just an alias for `ARXSTR`. The object is non-copyable on purpose so decrypted bytes don't quietly leak into extra stack slots. Moves copy the buffer and immediately wipe the moved-from object.

### Tight callback scope

```cpp
auto len = ARXSTR_WITH("callback_secret", [](const char* p) {
    return std::strlen(p);
});
```

Decrypts, invokes the lambda, wipes before returning (even if the lambda throws).

### Runtime salt binding

```cpp
auto s = ARXSTR_BOUND("runtime_bound_value", 0x9F1A2B3C4D5E6F70ULL, derived_key);
```

`expected_const` goes straight into the `consteval` constructor, not into a template parameter, so it never ends up in `.rdata`, `.text`, or mangled symbol names. At runtime you pass a `uint64_t` computed from something an offline emulator doesn't have (environment check, PE field, integrity value, handshake response). Wrong value gives garbage bytes with a forced `\0` at index `N - 1` so C APIs won't walk off the stack.

### Compile-time hash

```cpp
constexpr std::uint64_t h = ARXSTR_HASH("kernel32.dll");
```

If you only need to compare strings, don't store them at all. `ARXSTR_HASH` runs FNV-1a over every byte of the literal (including the null terminator) followed by `splitmix64`, seeded with `ARXSTR_GLOBAL_SEED`. See `ComputeRuntimeHash` in `src/main.cpp` for matching it at runtime.

### STL helpers

When `ARXSTR_NO_STL` isn't set, `secure_string` exposes `.view()` (`std::basic_string_view<CharT>`) and `.str()` (`std::basic_string<CharT>`). Note that `.str()` allocates a normal `std::string`, so it won't auto-wipe when it goes out of scope.

## How it works

Each macro callsite gets a 64-bit seed from `ARXSTR_GLOBAL_SEED`, `__FILE__`, `__DATE__`, `__TIME__`, `__LINE__`, `__COUNTER__`, and `sizeof(literal)`. From that seed:

1. Four 64-bit values (`k0`, `k1`, `nonce`, `mask_key`) are derived and split into rotated XOR shares (`key_shares`). The raw keys aren't stored directly.
2. Keystream blocks of 32 bytes come from a ChaCha-style ARX quarter-round loop. No S-boxes, no `"expand 32-byte k"` sigma constants for FindCrypt/YARA to flag. Each callsite runs 3, 4, or 5 rounds depending on its seed.
3. Each plaintext byte runs through one of 4 reversible transforms picked at compile time via `if constexpr` (no runtime `switch` table, different instruction shape per callsite):
   - Variant 0: `xor`, `add` with running state, `rotl8`
   - Variant 1: `add` with running state, `rotl8`, `xor`
   - Variant 2: index-dependent `rotl8`, `xor`, `sub`
   - Variant 3: `xor`, multiply by a seed-chosen odd byte mod 256 (inverted with Newton's method at compile time), `add`, `rotl8`, `xor`
4. A CBC-style byte `prev` updates from each ciphertext byte so decryption has to run sequentially.
5. Output indices go through an affine bijection `(i * stride + offset) % ByteLen` where `gcd(stride, ByteLen) == 1`.
6. Masked ciphertext bytes split across two static arrays: even permuted indices in `shard_a`, odd in `shard_b`.
7. Runtime decryption reads shards through `const volatile uint8_t*` and runs key shares through a `volatile` + `_ReadWriteBarrier()` (or empty `asm volatile` on GCC/Clang) launder so `/O2` can't fold the loop away.
8. Decryption helpers are force-inlined by default, so there's no single `decrypt_string` stub to hook or enumerate by xref.

Works for both `char` (UTF-8 safe, never sign-extends) and `wchar_t` (2-byte on Windows, 4-byte on Linux).

## Build flags

Pass these via `/D` or `-D`:

| Flag | Default | Effect |
| --- | --- | --- |
| `ARXSTR_GLOBAL_SEED` | `0x517CC1B727220A95ULL` | Build-wide entropy. Set a fresh random 64-bit value per release build. |
| `ARXSTR_NOINLINE_MODE` | `0` | Set to `1` to outline decryptors. Smaller `.text`, weaker against xref hooks. |
| `ARXSTR_NO_STL` | undefined | Set to `1` to drop `<string>` and `<string_view>`. Useful for kernel drivers or freestanding builds. |

## Trade-offs and limits

- Force-inlining every callsite adds code size. If you wrap 800 UI strings in `ARXSTR`, your `.text` section will bloat. Turn on `ARXSTR_NOINLINE_MODE=1` for cold strings or only encrypt strings that actually matter.
- Same thing for performance: don't call `ARXSTR` inside a tight per-frame loop if you can decrypt once per scope or use `ARXSTR_HASH`.
- Dynamic analysis still beats it. Attach a debugger, break on `GetModuleHandleA` or `send`, and the plaintext sits right in `rcx`. Stack wiping only closes the window after the call finishes.
- Default `ARXSTR_GLOBAL_SEED` is public in the header. Override it in your build system.
- Two identical strings expanded in the same template instantiation can share `__COUNTER__` if your compiler handles it oddly inside templates; normal callsite macros get distinct seeds.
- MSVC builds emit `/DEFAULTLIB` strings like `_CRT_STDIO_ISO_WIDE_SPECIFIERS=0` inside `.obj` files, so if you grep an `.obj` for short words like `WIDE_` don't panic when you hit CRT metadata.

## License

MIT.
