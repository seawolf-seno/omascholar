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
- The package also installs **Omascholar Class** (`omascholar-class.desktop`), the
  teacher's live view. Teacher build: keep it, and let the teacher's account run
  `pkexec ufw allow 8765/tcp` (or open port 8765 when the laptop is set up, and leave
  `~/.local/share/omascholar-live/firewall-open` so it doesn't ask). Student build: hide
  it (`NoDisplay=true` in a copy under `~/.local/share/applications`, or a pacos rule):
  a student running a class server is no use and opens a port.
