#include "preview/art_data.h"

// The art file, put into the library by the assembler. WP_ART_FILE comes from build.sh.
__asm__(".section .rodata\n"
        ".balign 16\n"
        "wp_gun_art: .incbin \"" WP_ART_FILE "\"\n"
        "wp_gun_art_end:\n"
        ".previous\n");

extern "C" {
[[gnu::visibility("hidden")]] extern const std::byte wp_gun_art[], wp_gun_art_end[];
}

std::span<const std::byte> artFile() { return {wp_gun_art, wp_gun_art_end}; }
