# Teacher live view

A teacher watches papers as students write them, and replays how a paper was written.
seno reported leadership approval on 2026-12-03. Before real students use it, families
are told what teachers can see, when, and how long it is kept. Until then: fictional
papers only.

## How it works

- **The student** turns it on in Omascholar: the eye button in the footer, Share with
  teacher, then the class server, the class code and their name. From then on, a moment
  after they type (once typing pauses for a second, and at least every three seconds),
  the paper goes to the class server. While it is on, the footer says "Your teacher sees
  this paper live (English 10)" and the eye is lit. They can stop at any time. A paper
  written while the server can't be reached goes when it can.
- **The server**, `live/omascholar-live`, is one Python file with no dependencies. It
  keeps each class's code and the teacher's secret link, and each paper's history as one
  line per change (what changed, not the whole paper) under
  `~/.local/share/omascholar-live/`. It logs counts, never names or text.
- **The teacher** opens the class's teacher link in a browser. They see every shared
  paper, a dot beside students writing now, the newest writing highlighted and fading
  over a minute, a replay (slider and Play) of the paper change by change, and a note
  each time a lot of text (100 characters or more) arrived at once: pasted or dropped
  in, which typing between two updates can't do. The first share of a paper that was
  already started isn't counted.
- **Notes.** In the live view the teacher selects words in a paper, presses Add note and
  writes a note. It shows beside the student's paper in Omascholar within about two
  seconds: the words highlighted, the note in the margin level with them. As the student
  keeps writing, the note stays on those words (writing just before or after them stays
  outside it); if the student rewrites all of them, the note stays where they were and
  says so. Clicking a note in Omascholar selects its words. The teacher can delete a
  note; the student can't. Notes come to the student only while Share with teacher is
  on, and only for the paper they're sharing. The server keeps them beside the paper's
  history (`<paper>.notes.json`).

## For the teacher: buttons only

1. Open **Omascholar Class** from the app launcher. The first time, the desktop asks for
   the teacher's password: that lets students' laptops reach this one through Omarchy's
   firewall (`ufw allow 8765/tcp`, once). The class server starts, and the browser opens
   its home page.
2. Type a class name and press **Make class**. The class page opens.
3. Press **Show to class** to put the class server address and class code on the
   projector. Students press the eye in Omascholar and type them.
4. Next time, Omascholar Class opens straight to the home page with every class.
   **Stop the class server** is at the bottom of it.

The home page (`http://127.0.0.1:8765/`) answers only on the teacher's own laptop: it
holds every class's teacher link. It also says when the laptop isn't on a network, or
when the firewall is still closed (the teacher said no to the password).

`omascholar-class` (the launcher) starts the server as a user service
(`systemctl --user status omascholar-class-8765`); it stops when the teacher logs out.

## Running it by hand

```sh
live/omascholar-live new-class "English 10"    # prints the class code and teacher link
live/omascholar-live serve                      # leave running
```

Open the teacher link in a browser. In Omascholar, press the eye, enter `localhost:8765`,
the class code, and a made-up name, and write. Classes made with `new-class` while the
server runs appear once it restarts; the home page's button doesn't need that.

Across two laptops, run the server on the teacher's laptop and give students its address
(`hostname -I`) and port 8765. Pacifica Student Wi-Fi keeps laptops from reaching each
other, so this needs another network (or the server on a school machine students can
reach) until it moves to a school server.

## Before real students

- Families are told, as above.
- The server moves to a school machine with HTTPS. As it is, it speaks plain HTTP:
  fine for a demo on one laptop or a trusted network, not for real papers.
- Decide with leadership, and write down here: only during class or at home too; every
  paper or only assignments the teacher marks; how long histories are kept (now: until
  deleted); who else may see them; whether students choose to share or the assignment
  does (now: the student turns it on).
- The class code is all a student needs to join, and anyone with it can add a paper
  under any name. Tie joining to the student's school account when it moves to a school
  server.
- Notes are read with the class code and the paper's id, which comes from the student's
  name and the paper's file path. Someone in the class who knows both could read
  another student's notes. Tie reading notes to the student's account too.
- Decide with leadership whether teacher notes are kept with the paper's history, and
  for how long.
