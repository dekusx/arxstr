#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>

#include "../vendor/arxstr.hpp"

static std::uint64_t ComputeRuntimeHash(const char* Input) noexcept
{
    if (!Input)
        return 0;

    std::uint64_t Hash = 0xCBF29CE484222325ULL ^ static_cast<std::uint64_t>(ARXSTR_GLOBAL_SEED);
    while (*Input)
    {
        Hash ^= static_cast<std::uint8_t>(*Input++);
        Hash *= 0x100000001B3ULL;
    }

    Hash ^= 0x00U;
    Hash *= 0x100000001B3ULL;
    return arxstr::detail::splitmix64(Hash);
}

static volatile std::uint64_t GlobalEnvKey = 0x9F1A2B3C4D5E6F70ULL;

int main()
{
    std::puts(ARXSTR("hello from arxstr"));
    std::wprintf(
        L"%ls\n",
        static_cast<const wchar_t*>(ARXSTR(L"ntdll.dll"))
    );

    {
        auto TokenGuard = ARXSTR_GUARD("scoped_token_42");
        std::printf("guard: %s (%zu bytes)\n", TokenGuard.c_str(), TokenGuard.size());

        TokenGuard.clear();
        std::printf("after clear: '%s'\n", TokenGuard.c_str());
    }

    const std::size_t CallbackLen = ARXSTR_WITH(
        "callback_secret",
        [](const char* PlainText)
        {
            std::printf("with: %s\n", PlainText);
            return std::strlen(PlainText);
        }
    );
    std::printf("callback length: %zu\n", CallbackLen);

    auto BoundOk = ARXSTR_BOUND(
        "runtime_bound_value",
        0x9F1A2B3C4D5E6F70ULL,
        GlobalEnvKey
    );
    std::printf("bound ok: %s\n", BoundOk.c_str());

    auto BoundBad = ARXSTR_BOUND(
        "runtime_bound_value",
        0x9F1A2B3C4D5E6F70ULL,
        GlobalEnvKey ^ 1ULL
    );
    std::printf(
        "bound mismatch matches expected: %s\n",
        (std::strcmp(BoundBad.c_str(), ARXSTR("runtime_bound_value")) == 0) ? "yes" : "no"
    );

    constexpr std::uint64_t ExpectedMod = ARXSTR_HASH("kernel32.dll");
    const char* ProbeName = "kernel32.dll";
    std::printf(
        "hash match: %s\n",
        (ComputeRuntimeHash(ProbeName) == ExpectedMod) ? "yes" : "no"
    );

    return 0;
}
