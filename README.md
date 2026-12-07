# Omascholar

Omawrite for school: write papers in Markdown and cite sources in MLA style. A thin fork of
[Omawrite](https://github.com/omacom/omawrite) for [PacOS](https://github.com/seawolf-seno),
kept close to upstream; everything below the Omascholar section is Omawrite's own README.

## Cite a source

`Ctrl+Shift+K`, or the quotation-mark button in the footer, opens Cite. Pick a book, a
website or a journal article and fill in what the source shows; the dialog shows the
in-text citation and the Works Cited entry as you type, in MLA 9 style. Insert puts the
in-text citation, such as `(Okafor 45)`, at the caret, and adds the entry to a
`## Works Cited` section at the end of the paper, in alphabetical order, starting the
section if there isn't one. Your sources are kept in
`~/.local/share/omascholar/sources.json`, on your own laptop, so the next paper can cite
them in one click.

## Print in MLA format

`Ctrl+Shift+P`, or the printer button in the footer, prints the paper the MLA way: US
Letter, one-inch margins, Times New Roman 12 point (Liberation Serif, which has the same
measurements), double-spaced, your last name and the page number at the top right of every
page, the four-line heading (name, teacher, course, date) and a centred title on the first
page, paragraphs indented half an inch, block quotations set in, and Works Cited on a new
page with hanging indents. The paper's first `# ` heading is its title. Omascholar
remembers your name, teacher and course; to save a PDF for Canvas, choose Print to file.

## Share with teacher

The eye button in the footer shares the paper with your teacher while you write: join
with the class server and the class code your teacher gives you. While it's on, the footer
says so; stop whenever you like. The teacher opens **Omascholar Class** from the app
launcher, makes a class with a button, and watches in the browser, with a replay of how
the paper was written, and can highlight
words and leave a note: it shows beside your paper, on those words, a moment later. See
`docs/teacher-live-view.md`.

Coming: filling a source in from an ISBN or DOI.

Build and test as below; the app is `build/omascholar`, and `pkgbuild/PKGBUILD` packages it
(`cd pkgbuild && makepkg`).

---

# Omawrite

A dead-simple Markdown writing app built with Qt Quick and C++ that automatically follows system dark/light mode.

<img width="2948" height="3227" alt="screenshot-2026-06-23_15-24-08" src="https://github.com/user-attachments/assets/4e930c0d-edda-4046-b444-a59eff523329" />
<img width="2948" height="3227" alt="screenshot-2026-06-23_15-23-23" src="https://github.com/user-attachments/assets/8ced7c26-961b-4ded-b263-84403001a951" />


## Install

Install via the Omarchy Package Repository via the `omawrite` package. It's installed by default in new installations of Omarchy (from Quattro forward).

## Command line

`omawrite` opens an empty document and `omawrite FILE` opens a Markdown file.
`omawrite --help` answers in the terminal without opening a window.

## Shortcuts

- `Ctrl+S` saves. Unsaved documents use the XDG desktop portal file picker.
- `Ctrl+Shift+S` saves as.
- `Ctrl+O` opens a Markdown file through the portal picker.
- `Ctrl+P` opens the system print dialog.
- `Ctrl+N` opens a new Omawrite window.
- `Ctrl+Z`, `Ctrl+Shift+Z`, and `Ctrl+Y` handle undo and redo.
- `Super+F` toggles fullscreen. Qt maps this key as `Meta+F`.
- `Ctrl+F` searches the document. Use `Enter` or `Ctrl+G` for the next match and `Shift+Enter` for the previous match.
- `Ctrl+H` opens find and replace.
- `Ctrl+B`, `Ctrl+I`, and `Ctrl+Shift+X` toggle bold, italic, and strikethrough Markdown. `Ctrl+K` inserts a link.
- `Ctrl+=` and `Ctrl+-` change the text size, `Ctrl+0` returns to the default.
  `Ctrl+scroll` does the same.
- `Ctrl+Shift+C` copies the rendered document as HTML, with plain text as a fallback.
- `Ctrl+?`, `Ctrl+/`, or `F1` shows the keyboard shortcut reference.
- In the unsaved-changes dialog, `C`, `D`, and `S` choose Cancel, Discard, and Save, with or without `Alt`. `Escape` cancels.

Once a document has been saved to a file, edits are auto-saved to that file a
moment after you stop typing, so `Ctrl+S` is rarely needed. Untitled drafts are
never auto-saved — they wait for an explicit save so Omawrite never picks a file
name for you. Unsaved drafts are recovered after an abnormal exit. Omawrite also
watches open files and warns before an external change can replace local work;
auto-save pauses until you reload, keep your version, or save. A recovered draft
is never auto-saved over its file — save it to keep it.

The font button in the footer picks the writing font from any installed text font,
and Omawrite remembers the choice. IBM Plex Mono is the default.

Text follows the desktop text size — `omarchy display text size`, or GNOME's
`text-scaling-factor` — and re-flows without a restart. The default of 12px leaves
Omawrite at the size it is designed around; larger and smaller sizes scale from there.
`Ctrl+=`, `Ctrl+-`, and `Ctrl+scroll` set your own size on top of that, from 50% to
300% in browser-sized steps. It is remembered for the next window you open.

Omawrite speaks the language picked under Omarchy's Setup > Language and switches with it, without a restart. Right-to-left languages mirror the window. The translations live in `src/i18n/`, one JSON file per language keyed by the English text, and `src/i18n/en.json` lists every string to translate.

## Requirements

- Qt 6: `qt6-base` and `qt6-declarative` (which includes Qt Quick Controls)
- `xdg-desktop-portal` and a portal backend

The IBM Plex Mono font is bundled under the SIL Open Font License 1.1; see
`fonts/OFL.txt`. The font is copyright IBM Corp.

## Build

For a local build, install the Qt requirements above, a C++17 compiler such as `gcc`, `cmake`, and `make`. `bin/build` configures and builds into `build/`, and `bin/test` builds and runs the Qt test suite through `ctest`.

```sh
./bin/test
./build/omawrite
```

`bin/test` runs the Qt test suite with the offscreen platform, so it does not
require an active graphical session. To open a file with the local build:

```sh
./build/omawrite path/to/document.md
```
