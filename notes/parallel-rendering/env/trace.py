import re
p='/tmp/claude-0/s/106719310418/scratchpad/src/okular/generators/poppler/generator_pdf.cpp'
s=open(p).read()
helper='''
// TRACE (measurement only)
#include <QThread>
#include <chrono>
static double traceMs()
{
    static const auto t0 = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}
#define TRACE(what, page) if (qEnvironmentVariableIsSet("OKULAR_TRACE")) fprintf(stderr, "TRACE %.2f %s page=%d thread=%p\\n", traceMs(), what, page, (void *)QThread::currentThreadId())

QImage PDFGenerator::image('''
s=s.replace('\nQImage PDFGenerator::image(',helper,1)
a=s.index('QImage PDFGenerator::image('); b=s.index('template<typename PopplerLinkType',a)
f=s[a:b]
f=f.replace('    userMutex()->lock();','    TRACE("image_enter", page->number());\n    userMutex()->lock();\n    TRACE("image_locked", page->number());',1)
i=f.rindex('    userMutex()->unlock();'); f=f[:i]+'    TRACE("image_done", page->number());\n'+f[i:]
s=s[:a]+f+s[b:]
a=s.index('Okular::TextPage *PDFGenerator::textPage('); b=s.index('QByteArray PDFGenerator::requestFontData',a)
f=s[a:b]
f=f.replace('    userMutex()->lock();','    TRACE("text_enter", page->number());\n    userMutex()->lock();\n    TRACE("text_locked", page->number());',1)
i=f.rindex('    userMutex()->unlock();'); f=f[:i]+'    TRACE("text_done", page->number());\n'+f[i:]
s=s[:a]+f+s[b:]
open(p,'w').write(s)
