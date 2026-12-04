# omascholar

Omawrite for school: Markdown writing for student papers, with MLA citations and (planned) a
teacher's live view. Part of the school dev platform initiative (see `~/.claude/CLAUDE.md`).
Fizzy: PacOS board, card #54. Fork of `omacom/omawrite` (remote `upstream`); siblings
`../pacos` (packages it for students), `../omaclass`, `../omalocker`, `../pim-server`.

- **Stay a thin fork.** Omascholar's own code goes in its own files (`src/citations.*`,
  `src/CiteDialog.qml`, `tests/citations_tests.cpp`, `docs/`); edits to upstream files are
  small and marked `Omascholar`. Rebase onto `upstream/master` often: `git fetch upstream &&
  git rebase upstream/master`. Never reformat upstream code.
- Upstream's `tests/omawrite_tests.cpp` stays as upstream wrote it, except where the rename
  changes what it checks (marked `Omascholar`); our tests go in `tests/citations_tests.cpp`.
  `bin/test` runs both. A PR to upstream only for a general fix that isn't about school.
- Every string handed to `qsTr()` goes in `src/i18n/en.json` (a test checks). Other languages
  fall back to English.
- MLA 9 rules live in `src/citations.cpp`, the MLA page layout in `src/mlapaper.cpp`; each
  rule has a test with a made-up source or paper.
- Student sources are kept in `~/.local/share/omascholar/sources.json`, on the student's laptop
  only. The app name is `omascholar`, so settings and drafts never mix with Omawrite's.
- Fictional names only in tests, fixtures, screenshots and docs.
- **Teacher live view:** no code that sends a student's writing anywhere until leadership has
  approved it and families have been told (see `docs/teacher-live-view.md`). Students always
  see when it is on.
- Build: `cmake` comes from mise (`mise use -g cmake`); `bin/test` builds and runs everything.

## Status
- 2026-12-03: forked from Omawrite 0.7.2 (upstream `7c794f2`). Cite works: Ctrl+Shift+K or
  the footer quote-mark button; books, websites and journal articles; in-text citation at
  the caret, MLA 9 entry in an alphabetical Works Cited section; sources kept for the next
  paper. All tests pass (upstream's and 14 of ours, including one that drives the real
  window); `pkgbuild/PKGBUILD` builds the package and runs the tests. Tested only on fictional sources on seno's laptop; not yet packaged into pacos
  or tried by a teacher or student.
- 2026-12-03: Print in MLA format (Ctrl+Shift+P or the footer printer button): Letter,
  1-inch margins, Times New Roman/Liberation Serif 12, double-spaced, "Lastname N" running
  head, four-line heading, centred title, half-inch indents, block quotes set in, Works Cited
  on a new page with hanging indents. Layout in `src/mlapaper.*`, tested in
  `tests/mlapaper_tests.cpp` (a 300 dpi PDF); a three-page fictional paper checked by eye.
  Printing to a real printer not tried yet.
- Not built yet: filling a source in from an ISBN or DOI, the teacher live view.
