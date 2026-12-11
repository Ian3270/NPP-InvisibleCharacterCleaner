# Invisible Character Cleaner

A small Notepad++ plugin that cleans every invisible character out of the
current document, except ordinary spaces, tabs and line breaks.

It exists because text pasted from email, chat, Word or web pages often carries
characters you can't see (no-break spaces, zero-width spaces, direction marks),
and those break things downstream. A typical symptom is Oracle rejecting
perfectly good-looking SQL with `ORA-00911: invalid character`.

## Install

Download a zip from the Releases page, then use either option. Close Notepad++
first.

### Option 1: installer

1. Download `InvisibleCharacterCleaner_v<version>.zip` and extract it.
2. Run `install.bat` and approve the administrator prompt.

It finds Notepad++ in `Program Files` and `Program Files (x86)` and installs
the matching 64-bit or 32-bit build into each one.

### Option 2: manual

1. Check whether your Notepad++ is 32-bit or 64-bit under **? > About Notepad++**.
2. Download the matching zip: `InvisibleCharacterCleaner_v<version>_x64.zip`
   (64-bit) or `..._x86.zip` (32-bit).
3. Open the zip and drag the `InvisibleCharacterCleaner` folder inside it into
   `<Notepad++ folder>\plugins\`. You should end up with
   `plugins\InvisibleCharacterCleaner\InvisibleCharacterCleaner.dll`.

Use this option for portable or custom-location copies of Notepad++.

### Uninstall

Close Notepad++ and delete the `plugins\InvisibleCharacterCleaner` folder.

## Commands

All commands are under **Plugins > Invisible Character Cleaner**. Each one works
on the whole current document and can be undone with Ctrl+Z.

| Command | What it does |
| --- | --- |
| Clean invisible characters | See the table below |
| Convert line endings to LF | Same as Edit > EOL Conversion > Unix (LF) |
| Clean both | The two above in one step |

To assign a keyboard shortcut, use Settings > Shortcut Mapper > Plugin commands.

### What "Clean invisible characters" changes

| Characters | Result |
| --- | --- |
| No-break space (U+00A0), narrow no-break space (U+202F), en/em/thin/hair/figure spaces (U+2000 to U+200A), ideographic space (U+3000), Ogham space, math space, blank braille | Ordinary space |
| Zero-width space, joiner and non-joiner (U+200B to U+200D), word joiner, stray BOM (U+FEFF), soft hyphen (U+00AD), direction marks and overrides, variation selectors, tag characters, Hangul fillers | Removed |
| Control characters (U+0000 to U+001F except tab, CR and LF; U+007F; U+0080 to U+009F) | Removed |
| Line separator (U+2028), paragraph separator (U+2029), next line (U+0085) | The document's normal line break |

Ordinary spaces, tabs and line breaks are never touched.

Two things to know:

- Removing zero-width joiners and variation selectors can change how some emoji
  and some Arabic, Persian and Indic text are displayed.
- In ANSI (single-byte) documents only the no-break space, soft hyphen and
  control characters are cleaned, because the other byte values are visible
  characters such as curly quotes. Double-byte encodings are not supported;
  convert the document to UTF-8 first.

## License

MIT. See [LICENSE](LICENSE).
