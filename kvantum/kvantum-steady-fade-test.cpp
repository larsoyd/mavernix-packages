// fades between two states of real widgets: equal states must hold still at every scale,
// different ones must stay between their ends, and the steps must be finer than a fast screen's frames
#include <QApplication>
#include <QBuffer>
#include <QCheckBox>
#include <QComboBox>
#include <QCursor>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QHoverEvent>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QScrollBar>
#include <QSlider>
#include <QStyleFactory>
#include <QTimer>
#include <cstdio>

static const char* config = R"([%General]
author=test
animate_states=true
combo_focus_rect=false
tickless_slider_handle_size=21
slider_width=5
slider_handle_width=22
slider_handle_length=19
[PanelButtonCommand]
frame=true
frame.element=part
frame.top=3
frame.bottom=3
frame.left=5
frame.right=5
interior=true
interior.element=part
[ComboBox]
inherits=PanelButtonCommand
[LineEdit]
inherits=PanelButtonCommand
[ScrollbarSlider]
inherits=PanelButtonCommand
[Slider]
frame=true
frame.element=part
interior=true
interior.element=part
frame.top=2
frame.bottom=2
frame.left=2
frame.right=2
[SliderCursor]
frame=false
interior=true
interior.element=knob
[CheckBox]
interior=true
interior.element=box
)";

static QByteArray picture()
{
    QByteArray svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:xlink=\"http://www.w3.org/1999/xlink\" width=\"2000\" height=\"60\">\n";
    int x = 0;
    // embedded pictures as themes made from art have, since Qt mixes those another way than drawn shapes
    auto embed = [&](const QByteArray& id, const QImage& part, int width, int height) {
        QByteArray png;
        QBuffer buffer(&png);
        part.save(&buffer, "PNG");
        svg += "<image id=\"" + id + "\" x=\"" + QByteArray::number(x) + "\" y=\"0\" width=\"" + QByteArray::number(width)
               + "\" height=\"" + QByteArray::number(height) + "\" xlink:href=\"data:image/png;base64," + png.toBase64() + "\"/>\n";
        x += width + 4;
    };
    auto add = [&](const QByteArray& id, const char* fill, qreal opacity) {
        QImage part(10, 10, QImage::Format_ARGB32);
        QColor color(QString::fromLatin1(fill));
        color.setAlphaF(opacity);
        part.fill(color);
        embed(id, part, 10, 10);
    };
    // shaded across and down, as a flat picture hides a part that is sampled one pixel off
    QImage knob(44, 38, QImage::Format_ARGB32);
    for (int row = 0; row < knob.height(); ++row)
        for (int column = 0; column < knob.width(); ++column)
            knob.setPixelColor(column, row, QColor(5*column, 6*row, 128));
    const char* sides[] = {"-left", "-right", "-top", "-bottom", "-topleft", "-topright", "-bottomleft", "-bottomright"};
    for (const char* state : {"normal", "focused", "pressed", "toggled"})
    {
        // almost white and opaque inside, see-through at the edge, as a light push button is
        const bool down = *state == 'p';
        add(QByteArray("part-") + state, down ? "#c0c0c0" : "#ececec", 1);
        for (const char* side : sides)
            add(QByteArray("part-") + state + side, "#000000", down ? 0.6 : 0.4);
        embed(QByteArray("knob-") + state, knob, 22, 19);
        embed(QByteArray("knob-tickless-") + state, knob, 21, 21);
        add(QByteArray("box-") + state, down ? "#c0c0c0" : "#ececec", 0.8);
        add(QByteArray("box-checked-") + state, "#4080f0", 0.8);
    }
    return svg + "</svg>\n";
}

static int fails = 0;

static void expect(const QString& name, bool ok, const QString& detail)
{
    std::printf("[steady-fade] case=%s %s result=%s\n", qPrintable(name), qPrintable(detail), ok ? "PASS" : "FAIL");
    fails += !ok;
}

static void settle(int ms)
{
    QEventLoop loop;
    QTimer::singleShot(ms, Qt::PreciseTimer, &loop, &QEventLoop::quit);
    loop.exec();
}

static QImage grab(QWidget& win, qreal ratio)
{
    QImage image((QSizeF(win.size())*ratio).toSize(), QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(ratio);
    image.fill(Qt::white);
    win.render(&image);
    return image;
}

// how far the picture lies outside the span of its two ends, in levels
static int outside(const QImage& a, const QImage& z, const QImage& now)
{
    int worst = 0;
    for (int y = 0; y < a.height(); ++y)
    {
        const uchar *pa = a.constScanLine(y), *pz = z.constScanLine(y), *pn = now.constScanLine(y);
        for (int x = 0; x < a.width()*4; ++x)
            worst = qMax(worst, qMax(pn[x] - qMax(pa[x], pz[x]), qMin(pa[x], pz[x]) - pn[x]));
    }
    return worst;
}

static int change(const QImage& a, const QImage& z)
{
    int most = 0;
    for (int y = 0; y < a.height(); ++y)
        for (int x = 0; x < a.width()*4; ++x)
            most = qMax(most, qAbs(a.constScanLine(y)[x] - z.constScanLine(y)[x]));
    return most;
}

static void hover(QWidget* w, bool in)
{
    // the style asks where the pointer is as well
    QCursor::setPos(in ? w->mapToGlobal(QPoint(8, 8)) : w->window()->mapToGlobal(QPoint(180, 20)));
    w->setAttribute(Qt::WA_UnderMouse, in);
    const QPointF here(8, 8), away(-1, -1);
    const auto type = in ? QEvent::HoverEnter : QEvent::HoverLeave;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QHoverEvent e(type, in ? here : away, in ? here : away, in ? away : here);
#else
    QHoverEvent e(type, in ? here : away, in ? away : here);
#endif
    QApplication::sendEvent(w, &e);
    w->update();
}

struct Film { int off = 0, moved = 0, pictures = 1; qint64 ended = 0; };

template <typename Act> static Film film(QWidget& win, qreal ratio, Act act)
{
    const QImage a = grab(win, ratio);
    QList<QImage> all;
    QList<qint64> at;
    QElapsedTimer clock;
    clock.start();
    act();
    while (clock.elapsed() < 330)
    {
        all << grab(win, ratio);
        at << clock.elapsed();
        settle(2);
    }
    Film f;
    f.moved = change(a, all.last());
    for (int i = 0; i < all.size(); ++i)
    {
        f.off = qMax(f.off, outside(a, all.last(), all[i]));
        if (i && all[i] != all[i - 1])
        {
            ++f.pictures;
            f.ended = at[i];
        }
    }
    return f;
}

int main(int argc, char** argv)
{
    const QString home = QString::fromLocal8Bit(qgetenv("XDG_CONFIG_HOME"));
    QDir().mkpath(home + QStringLiteral("/Kvantum/SteadyFade"));
    const QList<QPair<QString, QByteArray>> files = {
        {QStringLiteral("SteadyFade/SteadyFade.kvconfig"), config},
        {QStringLiteral("SteadyFade/SteadyFade.svg"), picture()},
        {QStringLiteral("kvantum.kvconfig"), "[General]\ntheme=SteadyFade\n"}};
    for (const auto& one : files)
    {
        QFile f(home + QStringLiteral("/Kvantum/") + one.first);
        if (!f.open(QIODevice::WriteOnly)) return 2;
        f.write(one.second);
    }

    // a scaled program carries rounding errors that drawing into a scaled picture alone does not
    qputenv("QT_SCALE_FACTOR", "1.25");
    QApplication app(argc, argv);
    app.setCursorFlashTime(0);
    app.setStyle(QStyleFactory::create(QStringLiteral("kvantum")));

    for (const qreal ratio : {1.0, 0.75, 1.25, 2.0})
    {
        QWidget win;
        win.resize(231, 193);
        auto* rest = new QPushButton(&win);
        rest->setGeometry(151, 131, 71, 23);
        auto* push = new QPushButton(&win);
        push->setGeometry(11, 7, 121, 23);
        auto* combo = new QComboBox(&win);
        combo->setGeometry(11, 37, 121, 23);
        auto* line = new QLineEdit(&win);
        line->setGeometry(11, 67, 121, 23);
        auto* scroll = new QScrollBar(Qt::Horizontal, &win);
        scroll->setGeometry(11, 97, 121, 15);
        auto* box = new QCheckBox(&win);
        box->setGeometry(11, 127, 31, 23);
        auto* slider = new QSlider(Qt::Horizontal, &win);
        slider->setGeometry(12, 160, 150, slider->sizeHint().height());
        slider->setValue(50);
        win.show();
        win.activateWindow();
        rest->setFocus();
        QCursor::setPos(win.mapToGlobal(QPoint(180, 20)));
        settle(260);
        const QString scale = QStringLiteral("@%1").arg(ratio);

        const QList<QPair<QString, QWidget*>> all = {{QStringLiteral("push"), push}, {QStringLiteral("combo"), combo},
            {QStringLiteral("scroll"), scroll}, {QStringLiteral("box"), box}, {QStringLiteral("slider"), slider}};
        for (const auto& one : all)
            for (const bool in : {true, false})
            {
                const Film f = film(win, ratio, [&] { hover(one.second, in); });
                expect(one.first + (in ? QStringLiteral("_enter") : QStringLiteral("_leave")) + scale, f.off <= 2 && (f.moved <= 1 || one.second == scroll || one.second == combo),
                       QStringLiteral("off=%1 moved=%2").arg(f.off).arg(f.moved));
            }
        // at some of these places the knob lies on half a pixel, where a rounding error moves it
        int moved = 0;
        for (int place = 0; place < 16 && ratio != qRound(ratio); ++place)
        {
            slider->move(12 + place%4, 160 + place/4);
            settle(4);
            const QImage still = grab(win, ratio);
            hover(slider, true);
            grab(win, ratio);
            settle(60);
            moved += change(still, grab(win, ratio)) > 2;
            hover(slider, false);
            settle(230);
        }
        expect(QStringLiteral("slider_places") + scale, moved == 0, QStringLiteral("moved_at=%1").arg(moved));
        const Film focus = film(win, ratio, [&] { line->setFocus(); });
        expect(QStringLiteral("line_focus") + scale, focus.off <= 2, QStringLiteral("off=%1 moved=%2").arg(focus.off).arg(focus.moved));
        rest->setFocus();
        settle(260);
        for (const bool down : {true, false})
        {
            hover(push, down);
            const Film f = film(win, ratio, [&] { push->setDown(down); });
            expect((down ? QStringLiteral("push_down") : QStringLiteral("push_up")) + scale, f.off <= 2 && f.moved >= 30,
                   QStringLiteral("off=%1 moved=%2").arg(f.off).arg(f.moved));
            // 200 ms in steps of 40 are 6 pictures, a slow machine still gets well past that
            expect((down ? QStringLiteral("pace_down") : QStringLiteral("pace_up")) + scale,
                   f.pictures >= 12 && f.ended >= 150 && f.ended <= 320,
                   QStringLiteral("pictures=%1 ended_ms=%2").arg(f.pictures).arg(f.ended));
        }
    }
    std::printf("[steady-fade] result=%s failures=%d\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
