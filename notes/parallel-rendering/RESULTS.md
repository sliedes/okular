# Results of the investigation, 2026-12-22

Okular `b0fb4b1c6d80`; Poppler `d21744cff4e5` (HEAD) and 26.01.0 (Ubuntu 26.04's version). Claude cloud VM,
4 vCPU, 15 GB. Okular was built against Ubuntu's Poppler 26.01 and Qt 6 in an Ubuntu 26.04 container.

## 1. Earlier work

| Source | Finding |
|---|---|
| [Bug 185908](https://bugs.kde.org/show_bug.cgi?id=185908), 2009 | "render pages in individual threads". Closed WONTFIX by Albert Astals Cid in June 2012: "none of our backends is threadsafe" |
| [Bug 341161](https://bugs.kde.org/show_bug.cgi?id=341161), 2014 | same wish, closed as a duplicate in 2018 for the same reason |
| [Bug 318576](https://bugs.kde.org/show_bug.cgi?id=318576), 2013 | "parallel rendering of pages". Still open (UNCONFIRMED), no developer comment |
| okular-devel archive, 2006-10 to 2026-12, all 243 files, searched by keyword | no patch and no design discussion found |
| [Poppler issue 1800](https://gitlab.freedesktop.org/poppler/poppler/-/issues/1800) | LittleCMS initialisation race crashes multi-threaded renderers. Fixed in 26.11.0 |

The WONTFIX reason predates Poppler's thread-safe rendering (0.23, 2013), so it no longer holds for PDF.

**Not checked:** Okular merge requests. `invent.kde.org` answers 403 to API and git requests from the cloud VM.
Someone should search there in a browser for "thread" and "parallel" before any work starts.

A web search extract from the poppler list (January 2013) says the intended contract was any number of rendering
threads, "but all rendering has stop before something else is to be called". I could not open the page itself, but the
ThreadSanitizer results below agree with it.

## 2. Build and test baseline

- Unmodified Okular builds (447 steps, 5 min 21 s).
- **32 of 32 tests pass.** 29 pass under `ctest` with the offscreen platform. `mainshelltest`, `parttest` and
  `annotationtoolbartest` need an icon theme, and the last two also need `ninja install` first (for the annotation
  tool definitions). I ran those three under Xvfb with openbox.

## 3. Serialization, observed

Trace of `mixed.pdf`, 1600 px wide (ms):

```
  0.02 image_locked page=0        0.15 text_enter  page=0
158.20 image_done   page=0      158.33 text_locked page=0
159.50 image_enter  page=1      164.06 text_done   page=0
                                164.18 image_locked page=1
366.02 image_done   page=1
```

Renders never overlap. Text extraction of a page waits for the whole render of that page, and the next render then
waits for the text extraction. A side effect: only every second preloaded page gets its text page, because the text
thread is still busy when the next render starts.

## 4. Benchmarks

`okbench`: today's Okular, 1 visible page plus preloads, 1600 px wide, better of 2 runs. "Jump" is the time for a newly
visible page while a preload is running, range of 3 runs.

| PDF | pages | visible page | all pages | jump |
|---|---|---|---|---|
| text | 16 | 61 ms | 941 ms | 59-65 ms |
| mixed | 16 | 137 ms | 2304 ms | 149-158 ms |
| vector | 16 | 241 ms | 4078 ms | 244-255 ms |
| images | 8 | 174 ms | 1386 ms | 199-284 ms |

`qtbench`: the same Poppler call (`renderToImage`, plus hashing the image) from N threads on one document. This is the ceiling for Okular.
Same pages and width, best of 2:

| PDF | 1 thread | 2 | 3 | 4 | speed-up with 4 |
|---|---|---|---|---|---|
| text | 846 ms | 437 | 337 | 324 | 2.6x |
| mixed | 2230 ms | 1152 | 1004 | 708 | 3.2x |
| vector | 4023 ms | 2138 | 1711 | 1246 | 3.2x |
| images | 1355 ms | 811 | 512 | 550 | 2.5x |

All images were identical to serial rendering. Single-threaded Okular is 1-11% slower than single-threaded Poppler,
so the scheduler itself is not a bottleneck.

**The visible page can get slower.** Time for page 0 while other threads render other pages (8 pages, best of 4):

| PDF | alone | 1 other thread | 3 other threads |
|---|---|---|---|
| text | 54 ms | 54 | 55 |
| mixed | 137 ms | 139 | 196 (+44%) |
| vector | 253 ms | 256 | 343 (+36%) |
| images | 165 ms | 167 | 176 (+7%) |

## 5. Races in Poppler

The brief's benchmark was built with `ENABLE_LCMS=OFF`, so it could not see the first two. Distributions enable LCMS.

| Race | Affects | Status upstream |
|---|---|---|
| LittleCMS globals, first renders in the process | up to 26.10 | fixed in 26.11.0 |
| **`Catalog::getXYZ2DisplayTransforms()`**: checks and copies a `shared_ptr` outside its lock; first renders of each document | 26.01 and HEAD | **I found no report** |
| **`XRef::copy()` takes no lock.** Every render calls it. It races with any annotation edit, and in linearised files also with reads that fill the table lazily | 26.01 and HEAD | **I found no report** |
| Page annotation list initialisation | up to 26.04 | locked in 26.05, reworked in 26.06. Okular loads all annotations at open, so it should not be affected |

How it shows up with **Ubuntu's stock Poppler 26.01**, 12 threads, `simple-multipage.pdf`:

| Mode | Crashes |
|---|---|
| render in parallel straight away | **15 in 600 runs** |
| load all pages first (Okular already does), then let the first render finish alone | **0 in 600 runs** |

ThreadSanitizer, 4 threads, render + text + links, 10 files (including linearised ones):

| Mode | Poppler | Files with races |
|---|---|---|
| Okular's load order | HEAD | 8 of 10 (all `getXYZ2DisplayTransforms`) |
| Okular's load order + first render alone | HEAD | **0 of 10** |
| same | 26.01 | **0 of 10** |
| Okular's load order, no solo render, Poppler patched (`poppler-candidate-fix.diff`) | HEAD + patch | **0 of 10** |

The patch is not enough if pages are also *loaded* in parallel. Okular does not do that.

### Stress test

Poppler's `stress-threads-qt6.cpp` is broken: it destroys each document while the threads still use it, and frees removed
annotations twice. `bench/make_stress.py` makes a corrected copy. 40 s, 4 files, 2 render threads and 1 mixed thread per
file (search, text, links, forms, fonts, annotation add/modify/remove):

| Locking | Poppler | Reports |
|---|---|---|
| upstream's (a mutex around annotation edits only) | HEAD | **72** |
| renders and text shared, everything else exclusive | HEAD | **0** |
| same | 26.01 | **0** |

Limits: Qt, FreeType, Fontconfig and LittleCMS were not instrumented. TSan only sees code that ran. Form *edits*, layer
toggles, encrypted, damaged and signed files were not tested under concurrency.
