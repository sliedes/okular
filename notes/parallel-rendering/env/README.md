Scripts used for the measurements, kept for reference. They assume a scratch directory mounted at `/s` in a container
made from `Dockerfile`, with `src/okular`, `poppler` (d21744cff4e5) and `poppler-2601` (d3c0e9c) checked out in it.

- `cfg.sh`: configures Okular and the Poppler variants
- `gui.sh`: runs one Okular test under Xvfb and openbox (run `ninja install` first)
- `trace.py`: adds the timing trace to a scratch copy of `generator_pdf.cpp`
- `ok.sh`: runs `okbench`; `okbench.cpp` was built by adding it to `autotests/CMakeLists.txt` as a plain executable
- `bq.sh`: builds `qtbench` and the stress test against one Poppler variant
- `ts.sh`, `tsall2.sh`: ThreadSanitizer runs
