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

## Running the demo

On one laptop, with the student window and the teacher's browser side by side:

```sh
live/omascholar-live new-class "English 10"    # prints the class code and teacher link
live/omascholar-live serve                      # leave running
```

Open the teacher link in a browser. In Omascholar, press the eye, enter `localhost:8765`,
the class code, and a made-up name, and write.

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
