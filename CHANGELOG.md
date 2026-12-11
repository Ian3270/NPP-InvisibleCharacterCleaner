# Changelog

## 1.0.0

Initial release.

- **Clean invisible characters**: converts no-break and other Unicode spaces to
  ordinary spaces, removes zero-width characters, soft hyphens, direction
  marks, variation selectors, stray BOMs and control characters, and converts
  Unicode line separators to normal line breaks.
- **Convert line endings to LF**.
- **Clean both**: the two commands above in one step.
- 32-bit and 64-bit builds.
