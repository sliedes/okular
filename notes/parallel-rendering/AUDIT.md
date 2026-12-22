# Audit: `userMutex()` and `pdfdoc` access in the PDF backend

Okular `b0fb4b1c6d80`. Poppler line references are to `d21744cff4e5`.
From reading the source, unless a line says "measured" (see `RESULTS.md`).

Threads: **G** = GUI/main, **R** = pixmap render thread, **T** = text-page thread, **F** = font-extraction thread.

"Overlap render?" answers: may this run while *other pages* are rendering?

- **no**: must exclude every running render
- **in principle**: only reads document state, but see the next paragraph. Treat as **no**
- **yes**: safe

**Linearised files.** Poppler fills the shared XRef table of linearised PDFs lazily, so an operation that only *reads*
through it (`page()`, `links()`, outline, Info dict, fonts, named destinations) can *write* entries. Every render copies
that table without a lock. ThreadSanitizer showed this for `page()`. It is therefore not worth sorting these calls one
by one: **only `renderToImage()` and `textList()`, which work on their own XRef copy, should share a lock.
Everything else keeps exclusive access**, as it has now.

## Why mutations must exclude all renders

Each render starts with `XRef::copy()` (`poppler/XRef.cc:373`), which walks the entries of the shared XRef **without
taking the XRef mutex**. Every annotation, form or save operation that calls `setModifiedObject`, `addIndirectObject`
or `removeIndirectObject` writes those entries. Poppler's per-page lock does not help, because the edit and the render
are usually on different pages. Render hints and paper colour are plain members that `renderToImage()` reads
at its start.

## Code that takes `userMutex()`

| Where (`generator_pdf.cpp` unless noted) | Threads | Protects | Overlap render? |
|---|---|---|---|
| `doCloseDocument` 901 | G | destroys `annotProxy`, `pdfdoc` | **no** (callers have already waited for requests) |
| `generateDocumentInfo` 1028 | G | Info dict, `isEncrypted`, version | in principle |
| `generateDocumentSynopsis` 1083 | G | outline tree | in principle |
| `fontsForPage` 1165 | F | `FontIterator` | in principle |
| `embeddedFiles` 1199 | G | Catalog (has its own lock) | in principle |
| `image` 1351-1400 | R, and G for synchronous requests | the whole render, plus `links()`, `setObjectRects`, `rectsGenerated`, `resolveMediaLinkReferences` | **this is the target** |
| `textPage` 1493-1509 | T, and G via `requestTextPage()` | whole text extraction | yes for other pages; the same page serialises on Poppler's page lock |
| `print` 1611-1638 (rasterised) | G | render at print DPI, after changing render hints at 1593 | the render: yes. The hint change: **no** |
| `print` 1713-1722 (`PSConverter::convert`) | G | whole conversion | treat as **no** |
| `metaData` 1733-1772 | G | catalog lookups, scripts, form order | in principle |
| `reparseConfig` 1798 | G | `setPaperColor` | **no** |
| `exportTo` 1879 | G | text of each page | yes (`Page::text()` uses an XRef copy) |
| `save` 2176 | G | `annotationsOnOpenHash`, `setUniqueName`, whole-document write | **no** |
| `annots.cpp` 637, 718, 811 (`notifyAddition/Modification/Removal`) | G | annotation edits | **no** (writes the XRef) |

## `pdfdoc` and Poppler objects used without `userMutex()`

| Where | Threads | Risk today | With parallel renders |
|---|---|---|---|
| `init`, `loadPages`, `swapBackingFile` 759-1010 | G | none: runs before any request, or after `clearAndWaitForRequests()` | unchanged |
| `isAllowed` 1266-1278 | G | reads permission flags fixed at load time | harmless |
| `defaultPageLayout`, `defaultPageContinuous` 1214, 1234 | G | Catalog, locked by Poppler | harmless |
| `layersModel` 1245 | G | lazily creates the model, on G only | harmless in itself; see the next row |
| **layer toggles in the sidebar** (`OptContentModel::setData`, called directly by the view) | G | writes `OptionalContentGroup::m_state`, a plain member that renders read. **Racy today** | same race, more readers. No Okular code is on this path, so it needs a proxy model or `QAbstractItemModel` wrapper to lock |
| `opaqueAction` 1252 (`applyLink`) | G | same as the row above | **no** |
| `opaqueAction` 1255 (`applyResetFormsLink`) | G | edits forms and the XRef. **Racy today** | **no** |
| **form-field setters**, `formfields.cpp` 81-389 (`setText`, `setAppearanceText`, `setState`, `setCurrentChoices`, ...) | G | regenerate appearance streams and write the XRef. **Racy today**: this file has no lock | **no** |
| form-field getters in the same file | G | read annotation/field state | in principle |
| `PopplerFormFieldSignature` validate/sign, `sign` 2258 | G | signing writes the XRef. **Racy today** | **no** |
| `setDocumentRenderHints` 1818-1851 | G | plain `m_hints` member read by a running render. **Racy today** | **no** |
| `print` 1593-1594 (`setRenderHint`) | G | same, and the hints are not restored under a lock | **no** |
| `print` 1604, 1681 (`numPages`) | G | constant | harmless |
| `requestFontData` 1522 | G | makes its own `XRef::copy()` | yes, apart from the unlocked copy itself |
| `save` 2169 (`pdfConverter()`) | G | only allocates | harmless |

So five groups of calls already race with the *single* render thread. Parallel rendering does not create these
bugs, but it makes them more likely, because some render is in flight for more of the time.

## State outside Poppler touched from render threads

| State | Finding |
|---|---|
| `rectsGenerated` (`QBitArray`) | read before the lock (1348), written under it (1394). Eight pages share a byte, so shared-mode renders race. Move the bookkeeping to the GUI thread or give it its own mutex |
| `Page::m_rects` via `setObjectRects()` | written on R, read on G with no lock by `objectRect()`, `hasObjectRect()` and others on every mouse move. **Racy today.** Best fix: return the links with the result and set them on the GUI thread |
| `resolveMediaLinkReferences()` | mutates `Action` objects of the page and iterates `annotationsOnOpenHash`, which G modifies in `annots.cpp`. Same fix |
| `xrefReconstructionHandler()` 2326 | called from a render thread on damaged files; plain `bool` test-and-set, then emits a signal. Needs `std::atomic<bool>::exchange` |
| `partialUpdateCallback` | **safe.** Partial updates and the thread's completion are both posted by the rendering thread to the same receiver (the generator), and Qt delivers those in order. A pool keeps this only if each worker posts its own completion to the generator |

## Core (`core/generator.cpp`, `core/document.cpp`)

| Item | Finding |
|---|---|
| `clearAndWaitForRequests()` | **works with several requests in flight.** It loops until `m_executingPixmapRequests` is empty, and only the GUI thread touches `m_closingLoop` |
| `Generator::closeDocument()` | waits on the single flags `mPixmapReady && mTextPageReady`. Needs a count of busy workers |
| `generatePixmap()` | connects to `QThread::started` to start text extraction, and re-queues itself with a 0 ms timer. Both assume one pixmap thread |
| `pixmapGenerationFinished()` on an aborted render | calls `mTextPageGenerationThread->wait()` on the GUI thread, **whatever page** the text thread is on. With several renders, cancelling page A would abort text extraction of page B |
| `requestDone()` | calls `sendGeneratorPixmapRequest()` once, which submits at most one request. That keeps a full pool full but never fills it. Needs a loop |
| `sendGeneratorPixmapRequest()` | the 30 ms polling timer is re-armed on every call while busy, so several can be pending. Harmless but wasteful |
| cancellation (`requestPixmaps`, 1.C) | a new visible request cancels **every** lower-priority render in flight. Acceptable, but it discards up to N-1 preloads |
| memory limit | `m_allocatedPixmapsTotalMemory` counts finished pixmaps. In-flight work can overshoot by (workers x page size), about 33 MB per extra worker for a 4K-sized page |
