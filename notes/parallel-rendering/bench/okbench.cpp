// Headless benchmark at the Okular::Document level.
// Usage: okbench file.pdf pages width [reps] [jumpMs]
// Requests page 0 as "visible" (priority 1) and pages 1..N-1 as preloads, all asynchronous,
// the way PageView does, and reports when each finished pixmap reaches the observer.
// With jumpMs, the last page becomes the visible one after that delay, replacing all earlier requests, as when
// the user jumps while preloads are running. Reports how long that page then takes.
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QMimeDatabase>
#include <QTimer>
#include <QUrl>
#include <algorithm>
#include <cstdio>
#include <vector>

#include "core/area.h"
#include "core/document.h"
#include "core/generator.h"
#include "core/observer.h"
#include "core/page.h"
#include "settings_core.h"

class Obs : public Okular::DocumentObserver
{
public:
    Okular::Document *doc = nullptr;
    QEventLoop *loop = nullptr;
    QElapsedTimer t;
    int w = 0, h = 0, wanted = 0, stopPage = -1;
    std::vector<qint64> done; // per page, ns; -1 = pending
    int count = 0;
    void notifyPageChanged(int page, int flags) override
    {
        // Partial updates also arrive here; hasPixmap() with a size is true only for the full one
        if (!(flags & Pixmap) || done[page] >= 0 || !doc->page(page)->hasPixmap(this, w, h)) {
            return;
        }
        done[page] = t.nsecsElapsed();
        ++count;
        if (stopPage >= 0 ? page == stopPage : count == wanted) {
            loop->quit();
        }
    }
};

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    if (argc < 4) {
        return 2;
    }
    const QString file = QString::fromLocal8Bit(argv[1]);
    const int maxPages = atoi(argv[2]), width = atoi(argv[3]), reps = argc > 4 ? atoi(argv[4]) : 1, jumpMs = argc > 5 ? atoi(argv[5]) : 0;
    Okular::SettingsCore::instance(QStringLiteral("okbench"));
    Okular::SettingsCore::setMemoryLevel(Okular::SettingsCore::EnumMemoryLevel::Greedy);
    for (int r = 0; r < reps; ++r) {
        Okular::Document doc(nullptr);
        Obs o;
        o.doc = &doc;
        doc.addObserver(&o);
        if (doc.openDocument(file, QUrl(), QMimeDatabase().mimeTypeForFile(file)) != Okular::Document::OpenSuccess) {
            fprintf(stderr, "open failed\n");
            return 1;
        }
        const int n = std::min<int>(maxPages, doc.pages());
        const Okular::Page *p0 = doc.page(0);
        o.w = width;
        o.h = int(width * p0->height() / p0->width());
        o.done.assign(doc.pages(), -1);
        o.wanted = n;
        QList<Okular::PixmapRequest *> reqs;
        for (int i = 0; i < n; ++i) {
            Okular::PixmapRequest::PixmapRequestFeatures f = Okular::PixmapRequest::Asynchronous;
            if (i) {
                f |= Okular::PixmapRequest::Preload;
            }
            auto *req = new Okular::PixmapRequest(&o, i, o.w, o.h, 1.0, i ? 4 : 1, f);
            // Without a rect, large requests switch to tiles and are then discarded
            req->setNormalizedRect(Okular::NormalizedRect(0, 0, 1, 1));
            reqs << req;
        }
        QEventLoop loop;
        o.loop = &loop;
        QTimer::singleShot(120000, &loop, &QEventLoop::quit);
        o.t.start();
        doc.requestPixmaps(reqs);
        qint64 jumpAt = 0;
        if (jumpMs) {
            QTimer::singleShot(jumpMs, &loop, [&] {
                o.stopPage = n - 1;
                jumpAt = o.t.nsecsElapsed();
                auto *req = new Okular::PixmapRequest(&o, n - 1, o.w, o.h, 1.0, 1, Okular::PixmapRequest::Asynchronous);
                req->setNormalizedRect(Okular::NormalizedRect(0, 0, 1, 1));
                doc.requestPixmaps({req});
            });
        }
        if (o.count < n) {
            loop.exec();
        }
        if (jumpMs) {
            printf("rep=%d jump_latency_ms=%.1f (page %d, %d pages were done)\n", r, (o.done[n - 1] - jumpAt) / 1e6, n - 1, o.count - 1);
            doc.removeObserver(&o);
            doc.closeDocument();
            continue;
        }
        const qint64 all = o.t.nsecsElapsed();
        printf("rep=%d pages=%d done=%d first_visible_ms=%.1f all_ms=%.1f\n", r, n, o.count, o.done[0] / 1e6, all / 1e6);
        fflush(stdout);
        doc.removeObserver(&o);
        doc.closeDocument();
    }
}
