// tests true premultiplied state cross-fade (animate_states=true) and Mavericks outer focus ring
#include <QApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFocusEvent>
#include <QHoverEvent>
#include <QHBoxLayout>
#include <QListWidget>
#include <QMainWindow>
#include <QPainter>
#include <QPushButton>
#include <QStyleFactory>
#include <QStyleOptionFocusRect>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <cstdio>

static const char* config = R"([%General]
author=test
animate_states=true
group_toolbar_buttons=true
text_focus_ring=3
[Hacks]
normal_default_pushbutton=true
[PanelButtonCommand]
frame=true
frame.element=button
frame.top=3
frame.bottom=3
frame.left=5
frame.right=5
interior=true
interior.element=button
text.margin=true
text.margin.top=0
text.margin.bottom=0
text.margin.left=9
text.margin.right=9
min_width=0
[ToolbarButton]
frame=true
frame.element=toolbtn
frame.top=3
frame.bottom=4
frame.left=6
frame.right=6
interior=true
interior.element=toolbtn
min_width=28
min_height=22
[PanelButtonTool]
inherits=ToolbarButton
[Focus]
frame=true
frame.element=focus
frame.top=1
frame.bottom=1
frame.left=1
frame.right=1
)";

static QByteArray picture()
{
    QByteArray svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"2600\" height=\"60\">\n";
    auto addRect = [&](const char* id, int x, int w, int h, const char* fill, const char* opacity) {
        svg += QStringLiteral("<rect id=\"%1\" x=\"%2\" y=\"0\" width=\"%3\" height=\"%4\" fill=\"%5\" fill-opacity=\"%6\"/>\n")
            .arg(QLatin1String(id)).arg(x).arg(w).arg(h).arg(QLatin1String(fill)).arg(QLatin1String(opacity)).toUtf8();
    };
    int x = 0;
    const char* parts[] = {"", "-left", "-right", "-top", "-bottom",
                           "-topleft", "-topright", "-bottomleft", "-bottomright"};
    // semi-transparent Mavericks bevel (alpha ~0.40) identical for normal and focused
    for (const char* base : {"button-normal", "button-focused", "toolbtn-normal", "toolbtn-focused"})
        for (const char* part : parts)
        {
            const QByteArray id = QByteArray(base) + part;
            addRect(id.constData(), x, 10, 10, "#000000", "0.40");
            x += 14;
        }
    // darker pressed state to prove cross-fade still animates smoothly
    for (const char* base : {"button-pressed", "toolbtn-pressed"})
        for (const char* part : parts)
        {
            const QByteArray id = QByteArray(base) + part;
            addRect(id.constData(), x, 10, 10, "#000000", "0.80");
            x += 14;
        }
    // bright magenta dotted focus box to detect unwanted Windows-style focus rect inside buttons
    for (const char* part : parts)
    {
        if (!*part)
            continue;
        const QByteArray id = QByteArray("focus") + part;
        addRect(id.constData(), x, 10, 10, "#ff00ff", "1.0");
        x += 14;
    }
    // Mavericks blue Aqua outer focus ring
    for (const char* part : parts)
    {
        if (!*part)
            continue;
        const QByteArray id = QByteArray("textfocusring-normal") + part;
        addRect(id.constData(), x, 10, 10, "#2080ff", "1.0");
        x += 14;
    }
    svg += "</svg>\n";
    return svg;
}

static int fails = 0;

static void expect(const char* name, bool ok, const QString& detail)
{
    std::printf("[crossfade-focus] case=%s %s result=%s\n", name, qPrintable(detail), ok ? "PASS" : "FAIL");
    fails += !ok;
}

static void settle(QApplication& app, int ms)
{
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
    app.processEvents();
}

static int countColor(const QImage& image, QRect area, QColor want, int tol = 35)
{
    int count = 0;
    const QRect box = area.intersected(image.rect());
    for (int y = box.top(); y <= box.bottom(); ++y)
        for (int x = box.left(); x <= box.right(); ++x)
        {
            const QColor c = image.pixelColor(x, y);
            if (qAbs(c.red() - want.red()) <= tol && qAbs(c.green() - want.green()) <= tol
                && qAbs(c.blue() - want.blue()) <= tol)
                ++count;
        }
    return count;
}

// the pointer arriving at (8, 8), which Qt 5 and Qt 6 build differently
static QHoverEvent hoverEnter()
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return QHoverEvent(QEvent::HoverEnter, QPointF(8, 8), QPointF(8, 8), QPointF(-1, -1));
#else
    return QHoverEvent(QEvent::HoverEnter, QPointF(8, 8), QPointF(-1, -1));
#endif
}

int main(int argc, char** argv)
{
    const QString home = QString::fromLocal8Bit(qgetenv("XDG_CONFIG_HOME"));
    const QString dir = home + QStringLiteral("/Kvantum/CrossFadeTest");
    QDir().mkpath(dir);
    QFile cfg(dir + QStringLiteral("/CrossFadeTest.kvconfig"));
    if (!cfg.open(QIODevice::WriteOnly)) return 2;
    cfg.write(config);
    cfg.close();
    QFile svg(dir + QStringLiteral("/CrossFadeTest.svg"));
    if (!svg.open(QIODevice::WriteOnly)) return 2;
    svg.write(picture());
    svg.close();
    QFile kv(home + QStringLiteral("/Kvantum/kvantum.kvconfig"));
    if (!kv.open(QIODevice::WriteOnly)) return 2;
    kv.write("[General]\ntheme=CrossFadeTest\n");
    kv.close();

    QApplication app(argc, argv);
    app.setStyle(QStyleFactory::create(QStringLiteral("kvantum")));

    QMainWindow win;
    win.resize(360, 180);
    auto* tb = win.addToolBar(QStringLiteral("Main"));
    auto* tbtn = new QToolButton(tb);
    tbtn->setText(QStringLiteral("Tool"));
    tb->addWidget(tbtn);

    auto* cw = new QWidget(&win);
    auto* lay = new QVBoxLayout(cw);
    lay->setContentsMargins(20, 20, 20, 20);
    auto* row = new QHBoxLayout();
    row->setSpacing(16);
    auto* pbtn = new QPushButton(QStringLiteral("Cancel"), cw);
    auto* other = new QPushButton(QStringLiteral("Other"), cw);
    row->addWidget(pbtn);
    row->addWidget(other);
    lay->addLayout(row);
    auto* list = new QListWidget(cw);
    list->addItem(QStringLiteral("Row"));
    lay->addWidget(list);
    win.setCentralWidget(cw);
    win.show();
    list->setFocus();
    win.activateWindow();
    QCursor::setPos(win.mapToGlobal(QPoint(320, 150)));
    settle(app, 250);

    // 1. Hovering a translucent QToolButton with animate_states=true must never flash darker
    QImage baseImg = win.grab().toImage();
    QPoint tpt = tbtn->mapTo(&win, QPoint(4, 2));
    int tBase = qGray(baseImg.pixel(tpt));
    QCursor::setPos(tbtn->mapToGlobal(QPoint(8, 8)));
    tbtn->setAttribute(Qt::WA_UnderMouse, true);
    QHoverEvent enterT = hoverEnter();
    QApplication::sendEvent(tbtn, &enterT);
    tbtn->update();
    int tMin = tBase;
    for (int i = 0; i < 10; ++i)
    {
        settle(app, 22);
        QImage fr = win.grab().toImage();
        tMin = qMin(tMin, qGray(fr.pixel(tpt)));
    }
    expect("hover_no_flash_toolbutton", tBase - tMin <= 2,
           QStringLiteral("base=%1 min_mid=%2 drop=%3").arg(tBase).arg(tMin).arg(tBase - tMin));

    // 2. Hovering a translucent QPushButton with animate_states=true must never flash darker
    QPoint ppt = pbtn->mapTo(&win, QPoint(6, 2));
    int pBase = qGray(win.grab().toImage().pixel(ppt));
    QCursor::setPos(pbtn->mapToGlobal(QPoint(8, 8)));
    pbtn->setAttribute(Qt::WA_UnderMouse, true);
    QHoverEvent enterP = hoverEnter();
    QApplication::sendEvent(pbtn, &enterP);
    pbtn->update();
    int pMin = pBase;
    for (int i = 0; i < 10; ++i)
    {
        settle(app, 22);
        QImage fr = win.grab().toImage();
        pMin = qMin(pMin, qGray(fr.pixel(ppt)));
    }
    expect("hover_no_flash_pushbutton", pBase - pMin <= 2,
           QStringLiteral("base=%1 min_mid=%2 drop=%3").arg(pBase).arg(pMin).arg(pBase - pMin));

    // 3. Pressing a button with animate_states=true still cross-fades through intermediate levels
    settle(app, 200);
    QMouseEvent pressP(QEvent::MouseButtonPress, QPointF(8, 8), QPointF(8, 8), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(pbtn, &pressP);
    pbtn->setDown(true);
    int midSamples = 0;
    int pressedFinal = 0;
    QList<int> seq;
    for (int i = 0; i < 12; ++i)
    {
        settle(app, 18);
        int g = qGray(win.grab().toImage().pixel(ppt));
        seq.append(g);
    }
    pressedFinal = seq.last();
    for (int g : seq)
        if (g < pBase - 5 && g > pressedFinal + 5)
            ++midSamples;
    expect("press_crossfade_runs", midSamples >= 1 && pressedFinal < pBase - 20,
           QStringLiteral("base=%1 final=%2 mid_samples=%3").arg(pBase).arg(pressedFinal).arg(midSamples));
    pbtn->setDown(false);
    settle(app, 250);

    // 4. Programmatic/mouse focus on QPushButton: no dotted box and no unsolicited outer ring
    pbtn->setFocus(Qt::MouseFocusReason);
    settle(app, 80);
    QImage clickImg = win.grab().toImage();
    QRect pRect(pbtn->mapTo(&win, QPoint(0, 0)), pbtn->size());
    int clickDots = countColor(clickImg, pRect, QColor(255, 0, 255));
    int clickRing = countColor(clickImg, pRect.adjusted(-4, -4, 4, 4), QColor(32, 128, 255));
    expect("click_focus_no_dotted_box", clickDots == 0 && clickRing == 0,
           QStringLiteral("dotted=%1 ring=%2").arg(clickDots).arg(clickRing));

    // 5. Keyboard Tab focus on QPushButton: Mavericks blue Aqua outer focus ring, zero dotted inner box
    other->setFocus(Qt::TabFocusReason);
    settle(app, 80);
    QImage tabImg = win.grab().toImage();
    QRect oRect(other->mapTo(&win, QPoint(0, 0)), other->size());
    int tabDots = countColor(tabImg, oRect, QColor(255, 0, 255));
    int tabRing = countColor(tabImg, oRect.adjusted(-4, -4, 4, 4), QColor(32, 128, 255));
    expect("tab_focus_aqua_ring", tabDots == 0 && tabRing >= 40,
           QStringLiteral("dotted=%1 ring=%2").arg(tabDots).arg(tabRing));

    // 6. Moving Tab focus immediately clears the previous control's focus ring on the very next paint
    pbtn->setFocus(Qt::TabFocusReason);
    app.processEvents();
    QImage moveImg = win.grab().toImage();
    int oldRing = countColor(moveImg, oRect.adjusted(-4, -4, 4, 4), QColor(32, 128, 255));
    int newRing = countColor(moveImg, pRect.adjusted(-4, -4, 4, 4), QColor(32, 128, 255));
    expect("tab_focus_clears_previous_ring", oldRing == 0 && newRing >= 40,
           QStringLiteral("old_ring=%1 new_ring=%2").arg(oldRing).arg(newRing));

    // 7. PE_FrameFocusRect on list views stays active (not globally disabled)
    QImage focusImg(60, 24, QImage::Format_ARGB32_Premultiplied);
    focusImg.fill(Qt::white);
    {
        QPainter p(&focusImg);
        QStyleOptionFocusRect opt;
        opt.rect = QRect(4, 4, 52, 16);
        opt.state = QStyle::State_Enabled | QStyle::State_HasFocus;
        app.style()->drawPrimitive(QStyle::PE_FrameFocusRect, &opt, &p, list);
    }
    int listDots = countColor(focusImg, focusImg.rect(), QColor(255, 0, 255));
    expect("list_focus_rect_preserved", listDots >= 40, QStringLiteral("list_focus_px=%1").arg(listDots));

    std::printf("[crossfade-focus] result=%s failures=%d\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
