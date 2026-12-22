"""Derives stress.cpp from Poppler's qt6/tests/stress-threads-qt6.cpp.
Usage: make_stress.py path/to/stress-threads-qt6.cpp > stress.cpp

- std::mutex instead of QMutex: Qt is not instrumented, so TSan cannot see QMutex's slow path
- keeps the documents alive: upstream destroys each one at the end of the loop body, under the running threads
- releases the annotation that removeAnnotation() deletes; upstream frees it twice
- leaves with _exit(), so static destruction does not race the threads
- STRESS_RW=1: renders and text extraction take a lock shared, every other call takes it exclusively
- STRESS_PRIME=1: render one page of each document before starting the threads
- STRESS_NOEDIT=1: no annotation edits
"""
import re
import sys

s = open(sys.argv[1]).read()
s = s.replace("#include <QMutex>\n", "")
s = s.replace("QMutexLocker mutexLocker(m_annotationMutex);", "Exclusive guard;\n            std::lock_guard<std::mutex> mutexLocker(*m_annotationMutex);")
s = s.replace("QMutex", "std::mutex")
s = s.replace("class SillyThread : public QThread", """#include <cstdlib>
#include <mutex>
#include <shared_mutex>
static const bool useRw = getenv("STRESS_RW");
static const bool noEdit = getenv("STRESS_NOEDIT");
static std::shared_mutex rw;
static std::mutex turnstile; // stops a stream of readers from starving a writer
struct Shared {
    Shared() { if (useRw) { std::lock_guard<std::mutex> t(turnstile); rw.lock_shared(); } }
    ~Shared() { if (useRw) rw.unlock_shared(); }
};
struct Exclusive {
    Exclusive() { if (useRw) { turnstile.lock(); rw.lock(); turnstile.unlock(); } }
    ~Exclusive() { if (useRw) rw.unlock(); }
};

class SillyThread : public QThread""", 1)
s = s.replace("            QImage image = page->renderToImage();", "            Shared guard;\n            QImage image = page->renderToImage();")
for what, lock in (("search", "Shared"), ("text", "Shared"), ("links", "Exclusive"), ("form fields", "Exclusive"), ("thumbnail", "Exclusive"), ("fonts", "Exclusive")):
    s, n = re.subn(r'            qDebug\(\) << "%s\.\.\.";' % what, "            %s guard;" % lock, s)
    assert n == 1, what
s = re.sub(r'qDebug\(\) << "(add|modify|remove) annotation\.\.\.";', "", s)
s = re.sub(r"if \(QRandomGenerator::global\(\)->bounded\(2\) == 0\) \{\n            Exclusive guard;\n            std::lock", "if (!noEdit && QRandomGenerator::global()->bounded(2) == 0) {\n            Exclusive guard;\n            std::lock", s)
s, n = re.subn(
    r"page->removeAnnotation\(annotations\[(.*?)\]\.get\(\)\);\s*annotations\.erase\(.*?\);\n",
    "const quint32 victim = \\1;\n                    page->removeAnnotation(annotations[victim].release());\n                    annotations.erase(annotations.begin() + victim);\n",
    s,
)
assert n == 1
s = s.replace("std::unique_ptr<Poppler::Document> document = Poppler::Document::load(file);", "auto &document = *new std::unique_ptr<Poppler::Document>(Poppler::Document::load(file));")
s = s.replace("        for (int i = 0; i < sillyCount; ++i) {", """        if (getenv("STRESS_PRIME")) { // first render of each document runs alone
            loadPage(document.get(), 0)->renderToImage();
        }
        for (int i = 0; i < sillyCount; ++i) {""", 1)
s = s.replace("    sleep(duration);\n\n    return EXIT_SUCCESS;", "    sleep(duration);\n    _exit(EXIT_SUCCESS);")
sys.stdout.write(s)
