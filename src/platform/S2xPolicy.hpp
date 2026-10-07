#pragma once
#include <cstdint>
#include <string_view>

namespace s2x_policy
{
    inline constexpr std::uint32_t timestamp = 0x6963A4D9;
    inline constexpr std::uint32_t image_size = 0x12073200;
    inline constexpr char runtime_sha256[] = "6E785BA25E0133BD3ADE87B74F4269116BEA93B21D861EFE9CDD6B37FA941734";

    constexpr bool known_image(std::uint32_t stamp, std::uint32_t size)
    {
        return stamp == timestamp && size == image_size;
    }

    // Stable render window, not the S2x console or launch splash.
    constexpr bool render_window(std::wstring_view class_name, bool visible,
        bool same_process, int width, int height)
    {
        return class_name == L"S2" && visible && same_process && width > 0 && height > 0
            && static_cast<std::int64_t>(width) * height >= 450000;
    }
}
