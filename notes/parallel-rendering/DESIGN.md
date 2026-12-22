# Design: rendering several PDF pages at once in Okular

Status: proposal for review. Nothing in Okular has been changed. Evidence is in `RESULTS.md`, the lock audit in `AUDIT.md`.

## Is it worth doing?

**Yes, for throughput. It will not make a single page appear sooner.**

- Rendering 8-16 pages took 2.5 to 3.2 times less time with 4 threads on 4 cores, with identical output.
- That helps continuous and facing-pages views with several pages on screen, thumbnails, and paging quickly through
  heavy documents, because preloads are ready sooner.
- A single visible page takes as long as today. If preloads compete for all cores it takes *longer* (up to 44%
  measured), so scheduling has to prevent that.
- The danger is in Poppler rather than Okular. A naive version **crashes with the Poppler that Ubuntu 26.04 ships**
  (15 of 600 runs). I found a workaround that needs no new Poppler: 0 of 600.

## The rules

1. **Lock.** `renderToImage()` and `textList()` take a `QReadWriteLock` shared. Everything else that touches the document
   takes it exclusively, including calls that take no lock today.
   In the corrected stress test this took ThreadSanitizer from 72 reports to 0.
2. **First render alone.** The first render of each document takes the lock exclusively. This avoids Poppler's two
   first-render races on every version Okular supports.
3. **Visible first.** Start no preload while a non-preload request is waiting or running. Together with today's
   cancellation, a visible page never competes with preloads.
4. **Distinct pages.** Never run two requests for the same page at once: Poppler serialises them, and one worker would idle.
5. **Opt-in.** Only the PDF backend asks for more than one worker.
6. **Linearised files stay serial** until a Poppler with a lock in `XRef::copy()` is required
   (`Poppler::Document::isLinearized()` detects them). This is a precaution: with Okular's load order I saw no race in
   linearised files, but the code allows one through `links()`.

### Does the GUI thread wait longer?

An exclusive caller waits for the longest running render. Today it waits for the one running render, so the worst
case is similar, though it is hit more often. Two things keep it bounded: only the GUI thread starts renders, so none
start while it waits, and `QReadWriteLock` holds back new readers when a writer is waiting. `requestTextPage()` (text
selection, search) gets better: it now waits behind a render of *any* page, and would wait only for the same page.

Edits could also abort running renders before taking the lock. I would add that only if the delay is noticeable.

## Changes

**Core (private classes, plus one enum value)**

- New `Generator::GeneratorFeature` value, for example `ParallelRendering`. Adding an enumerator keeps the ABI. Without it
  a generator gets one worker and behaves as now.
- `GeneratorPrivate` holds up to N `PixmapGenerationThread` objects in place of one, and a busy count in place of
  `mPixmapReady`. N = min(4, cores - 1), at least 1.
- `canGeneratePixmap()` returns "a worker is free". `closeDocument()` waits until none is busy.
- `sendGeneratorPixmapRequest()` keeps dispatching until no worker is free or no request is eligible (rules 3 and 4).
- Keep the single text thread. A cancelled render must abort text extraction only for *its own* page. Today it
  aborts, and waits for, whatever page the text thread is on.
- Count in-flight renders towards the pixmap memory limit.

**PDF backend**

- The lock from rule 1. `userMutex()` stays in the API for the other backends.
- Move `setObjectRects()`, `rectsGenerated` and `resolveMediaLinkReferences()` to the GUI thread. Still create the links on
  the worker, one at a time under a small mutex.
- Make the `xrefReconstructed` flag atomic.

## Commits, in review order

Rough size guess: 300-400 lines in total, excluding tests.

| # | Commit | Useful on its own? |
|---|---|---|
| 1 | Take the lock for form edits, form reset, render hints and layer links | **yes**: these race with the render thread today |
| 2 | Set object rects on the GUI thread | **yes**: `Page::m_rects` races today |
| 3 | Abort text extraction only for the cancelled page | yes |
| 4 | Turn the PDF backend's mutex into a read-write lock | text requests stop waiting for other pages |
| 5 | Core: several workers, still with N = 1 everywhere | no behaviour change |
| 6 | Core: dispatch loop with rules 3 and 4, and tests with a fake generator | no behaviour change at N = 1 |
| 7 | PDF backend: rules 2 and 6, then opt in | turns it on |

Commits 1-3 fix existing bugs. They would be a good first contact with the maintainers whatever happens to the rest.

Layer toggles in the sidebar bypass Okular completely (the view calls Poppler's model). They need a small
proxy model that takes the lock, either in commit 1 or as a separate commit.

**Poppler, separately:** `poppler-candidate-fix.diff` (2 lines) fixes both unreported races in my tests.
The stress test also needs its two lifetime bugs fixed. Neither blocks the Okular work.

## Tests to add

- Fake threaded generator: N requests really overlap; no preload starts before a visible request finishes; never two
  requests for one page; close, cancel and observer removal with several requests in flight.
- PDF: rendered pages equal serial output; annotation and form edits while pages render.
- By hand: `okbench` before and after, for the visible page, the jump and the total.

## Alternatives rejected

| Alternative | Why not |
|---|---|
| Open the document once per worker | Avoids most locking, but each annotation or form edit would have to be replayed in every copy. More memory, and no faster in the brief's benchmark |
| Rely on Poppler's own locks | Measured: 72 race reports with edits, and crashes on the first render |
| Require Poppler 26.11 or newer | Fixes only one of the first-render races, and drops the distributions people use |
| `QThreadPool` or ThreadWeaver | Would work, but replaces classes that a small array of the existing threads can reuse. A larger diff for no gain |
| Several processes | Out of scope in the brief |
| Remove the lock and keep one worker | No gain: scheduling also serialises |

## Open questions

1. **Has someone already tried this in a merge request?** I could not search `invent.kde.org` from the cloud.
2. **Do the maintainers want it?** The 2012 WONTFIX was for a reason that no longer applies, but nobody has said so
   since. Ask before writing commits 5-7. Bug 318576 is the open request.
3. Is rule 6 too cautious? Linearised files are common on the web. A Poppler developer could say whether
   `links()` can still fill the XRef once every page and annotation is loaded.
4. Should `N` be a setting? I suggest not.
5. Is commit 1's lock around form edits safe against re-entry from form scripts? It needs checking, because the lock is
   not recursive.

## Recommendation

Go ahead in two stages: commits 1-3 as bug fixes, and at the same time ask the maintainers about question 2. Start
commits 4-7 only after a positive answer.
