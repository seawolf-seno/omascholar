# Teacher live view (plan, not built)

Teachers asked to see students' writing as it happens, the way they can watch a shared
Google Doc. This is the plan; nothing here is built yet.

## Approval comes first

Watching a student write is a privacy decision. Before any code sends writing off a
student's laptop:

1. School leadership approves it, in the same review as the consent and AI-use policy.
2. Families are told what teachers can see, when, and how long it is kept.
3. Until then it runs only on fictional papers, in the pacos VM.

## How it would work

Omawrite already saves a paper to its file a moment after the student stops typing. So the
editor barely changes:

- **A small companion service** (`omascholar-share`) watches the files of assignments the
  student has opened for sharing, takes a snapshot on every save, and sends the change
  (not the whole paper) to the school's own server. Nothing goes to an outside company.
- **The server** keeps each paper's history and shows the teacher a live view and a
  replay: what was typed, when, and what was pasted in. Candidates to build on: the
  `pim-server` (Prosody), which already knows classes and runs at school, or a
  OmaLocker-style folder sync. Decide before building.
- **In Omascholar** the only change is a notice in the footer: "Shared with Ms. Rivera"
  (fictional), visible whenever sharing is on. A student can always see whether their
  teacher can see the paper.

## Questions for leadership

- Only during class, or also at home?
- Which assignments: every paper, or only ones the teacher marks?
- How long is the history kept, and who else can see it (parents, advisors)?
- Does a student choose to share, or is it set by the assignment?
