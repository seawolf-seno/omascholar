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
- **Teacher live view** (`src/liveshare.*`, `src/ShareDialog.qml`, `src/NotesMargin.qml`,
  `live/`): writing leaves the laptop, and teacher notes come back, only while the student
  has Share with teacher on, and the footer always says so. Fictional papers only until families have been told (`docs/teacher-live-view.md`).
  The server stays standard-library Python and logs counts, never names or text.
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
- 2026-12-03: seno reported leadership approval for the teacher live view; built the same
  day. Share with teacher (footer eye) sends the paper a moment after typing to
  `live/omascholar-live`; the teacher's browser page shows papers live, highlights new
  writing, replays change by change, and notes when 100+ characters arrive at once. Tested
  end to end (real server, sending while it's down and after) and run as a fictional demo
  on seno's laptop; not yet across two laptops, not with HTTPS, families not yet told.
- 2026-12-04: released as `omascholar-v0.3.0` on GitHub (the fork keeps Omawrite's own
  `v*` tags, so ours are `omascholar-v*`).
- 2026-12-07: teacher notes, asked for by the teacher seno is testing with. In the live
  view the teacher selects words and adds a note; within about two seconds it shows
  beside the student's paper in Omascholar, the words highlighted, and stays on them as
  the student writes. Notes only while sharing; the teacher can delete them. Positions
  now count in UTF-16 at the server's edges, which also fixes the live view garbling a
  paper after an emoji. All tests pass (server 14, app tests including the real
  window); checked by driving the teacher page in headless Chromium against a real
  server, with a fictional paper. Not yet tried across two laptops or by the teacher.
- 2026-12-07: teacher setup is buttons only, asked for by seno: **Omascholar Class** in
  the app launcher (`live/omascholar-class`) asks for the password once to open the
  firewall, starts the server and opens a home page (`live/home.html`, this laptop only)
  with the teacher's classes, **Make class**, the address students type, and **Stop**;
  the class page has **Show to class** for the projector. Tested with stand-ins for the
  password prompt and browser (21 server tests) and the pages driven in headless
  Chromium; the real launcher and password prompt not yet tried on a teacher's laptop.
- Not built yet: filling a source in from an ISBN or DOI; the live view on a school server;
  the student answering or marking a note done.
