#pragma once

// Linux test shim. The engine's FString uses MSVC CRT names; the tests only
// need them to declare and compile the CustomBots pure modules with g++.
#if !defined(_WIN32)
#include <cstddef>
#include <cstdarg>
#include <cwchar>
#include <cwctype>

static inline int _wcsicmp(const wchar_t* Left, const wchar_t* Right)
{
    while (*Left && *Right)
    {
        const wint_t A = std::towlower(*Left);
        const wint_t B = std::towlower(*Right);
        if (A != B)
        {
            return A < B ? -1 : 1;
        }
        ++Left;
        ++Right;
    }
    return *Left == *Right ? 0 : (*Left ? 1 : -1);
}

static inline int _wcsnicmp(const wchar_t* Left, const wchar_t* Right, size_t Count)
{
    while (Count > 0 && *Left && *Right)
    {
        const wint_t A = std::towlower(*Left);
        const wint_t B = std::towlower(*Right);
        if (A != B)
        {
            return A < B ? -1 : 1;
        }
        ++Left;
        ++Right;
        --Count;
    }
    if (Count == 0)
    {
        return 0;
    }
    return *Left == *Right ? 0 : (*Left ? 1 : -1);
}

static inline int _vscwprintf(const wchar_t* Format, va_list Args)
{
    wchar_t Buffer[2048];
    va_list Copy;
    va_copy(Copy, Args);
    const int Result = vswprintf(Buffer, sizeof(Buffer) / sizeof(Buffer[0]), Format, Copy);
    va_end(Copy);
    return Result;
}
#endif
