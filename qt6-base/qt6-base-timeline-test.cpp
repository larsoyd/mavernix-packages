// runs a default timeline against the built QtCore and counts the frames it hands out
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QTimeLine>
#include <QTimer>
#include <cstdio>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    QTimeLine line(200);
    int frames = 0;
    QElapsedTimer clock;
    QObject::connect(&line, &QTimeLine::valueChanged, [&] { ++frames; });
    QObject::connect(&line, &QTimeLine::finished, [&] { app.exit(0); });
    QTimer::singleShot(5000, [&] { app.exit(2); });
    clock.start();
    line.start();
    const int code = app.exec();
    // stock qt steps every 40 ms, 5 frames in 200 ms, the 4 ms timer gives about 50
    const bool ok = code == 0 && line.updateInterval() == 4 && frames >= 20;
    std::printf("[timeline] interval=%d frames=%d ms=%lld exit=%d\n", line.updateInterval(), frames, clock.elapsed(), code);
    std::printf("[timeline] result=%s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
