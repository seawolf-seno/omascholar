# What pacos needs for Omascholar

Changes for `../pacos`, written here because we only work in this repo.

- Build the package from `pkgbuild/PKGBUILD` (`cd pkgbuild && makepkg`) and add it to the
  pacos repo, the way Omadesmos and OmaMastery are.
- Student build: depend on `omascholar`, and add these to the student home's `writable` list:
  `.local/share/omascholar` (the student's saved sources), `.local/share/Omacom/omascholar`
  (unsaved drafts), `.config/Omacom/omascholar.conf` (font, text size, window) and
  `.cache/Omacom/omascholar`. The `Omacom` folder comes from upstream's organization name.
- A key to open it, like Super+4 for Omadesmos, if students should reach it without the
  launcher. Behind the PacTerminus gate like the others.
- Open Markdown files with it for students: `xdg-mime default omascholar.desktop text/markdown`.
- Keep Omawrite installed beside it; they don't share settings.
