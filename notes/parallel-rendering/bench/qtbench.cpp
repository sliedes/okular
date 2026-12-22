// Calls Poppler::Page::renderToImage the way Okular's PDFGenerator::image() does, from N threads.
// Usage: qtbench file.pdf threads width maxpages reps [text] [cold] [prime] [load] [links]
//   text: each thread also runs Page::textList() on the page after its render, like Okular's text thread
//   cold: no serial reference pass first, so that lazy global initialisation is raced
//   load:  after opening, touch every page, its annotations and form fields serially, like PDFGenerator::loadPages()
//   links: each thread calls Page::links() after a render, like the end of PDFGenerator::image()
//   prime: render page 0 once, alone, after opening each document and before starting the threads
#include <QGuiApplication>
#include <QImage>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <poppler-form.h>
#include <poppler-qt6.h>
#include <thread>
#include <vector>

static size_t hashImage(const QImage &i)
{
    size_t h = qHash(i.size());
    const size_t row = size_t(i.width()) * i.depth() / 8;
    for (int y = 0; y < i.height(); ++y) {
        h = qHashBits(i.constScanLine(y), row, h);
    }
    return h;
}

int main(int c, char **v)
{
    QGuiApplication app(c, v);
    if (c < 6) {
        return 2;
    }
    const int T = atoi(v[2]), width = atoi(v[3]), reps = atoi(v[5]);
    bool text = false, cold = false, prime = false, load = false, links = false;
    for (int i = 6; i < c; ++i) {
        text |= !strcmp(v[i], "text");
        cold |= !strcmp(v[i], "cold");
        prime |= !strcmp(v[i], "prime");
        load |= !strcmp(v[i], "load");
        links |= !strcmp(v[i], "links");
    }
    Poppler::setDebugErrorFunction([](const QString &, const QVariant &) { }, {});
    auto open = [&] {
        auto d = Poppler::Document::load(QString::fromLocal8Bit(v[1]));
        if (!d || d->isLocked()) {
            fprintf(stderr, "cannot open\n");
            exit(3);
        }
        d->setRenderHint(Poppler::Document::Antialiasing);
        d->setRenderHint(Poppler::Document::TextAntialiasing);
        for (int i = 0; load && i < d->numPages(); ++i) {
            if (auto p = d->page(i)) {
                p->annotations();
                p->formFields();
                p->label();
            }
        }
        return d;
    };
    auto render = [&](Poppler::Document *d, int i) {
        auto p = d->page(i);
        if (!p) {
            return size_t(0);
        }
        const double dpi = width / p->pageSizeF().width() * 72.0;
        const QImage img = p->renderToImage(dpi, dpi, -1, -1, -1, -1, Poppler::Page::Rotate0, nullptr, nullptr, nullptr, {});
        if (text) {
            p->textList();
        }
        if (links) {
            p->links();
        }
        return hashImage(img);
    };
    const int N = std::min(atoi(v[4]), open()->numPages());
    std::vector<size_t> ref;
    if (!cold) {
        auto d = open();
        for (int i = 0; i < N; ++i) {
            ref.push_back(render(d.get(), i));
        }
    }
    double best = 1e9, first = 1e9; // first: latency of page 0 while the other threads render their pages
    std::atomic<int> bad {0};
    for (int r = 0; r < reps; ++r) {
        auto d = open();
        if (prime) {
            render(d.get(), 0);
        }
        std::atomic<int> next {0};
        const auto t0 = std::chrono::steady_clock::now();
        std::vector<std::thread> th;
        for (int t = 0; t < T; ++t) {
            th.emplace_back([&] {
                for (int i; (i = next++) < N;) {
                    const size_t h = render(d.get(), i);
                    if (i == 0) {
                        first = std::min(first, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
                    }
                    if (!cold && h != ref[i]) {
                        ++bad;
                    }
                }
            });
        }
        for (auto &x : th) {
            x.join();
        }
        best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    }
    printf("threads=%d pages=%d best_ms=%.1f page0_ms=%.1f mismatches=%d\n", T, N, best, first, bad.load());
}
