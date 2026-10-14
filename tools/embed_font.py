#!/usr/bin/env python3
"""Convert the small bundled icon font into a link-time UI resource."""

from pathlib import Path
import sys


def main() -> int:
    source = Path(sys.argv[1]).read_bytes()
    output = Path(sys.argv[2])
    lines = [
        "#include <cstddef>",
        "namespace plainroot::ui::widgets {",
        "namespace {",
        "alignas(16) constexpr unsigned char kIconFont[] = {",
    ]
    for offset in range(0, len(source), 16):
        chunk = source[offset : offset + 16]
        lines.append("  " + ", ".join(f"0x{byte:02x}" for byte in chunk) + ",")
    lines.extend(
        [
            "};",
            "}",
            "const unsigned char* bundled_icon_font_data(std::size_t* size) noexcept {",
            "  if (size != nullptr) *size = sizeof(kIconFont);",
            "  return kIconFont;",
            "}",
            "}",
            "",
        ]
    )
    output.write_text("\n".join(lines), encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
