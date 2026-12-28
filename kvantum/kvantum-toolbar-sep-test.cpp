// draws grouped tool bar buttons and default push buttons through the built style
#include <QApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QMainWindow>
#include <QPushButton>
#include <QStyleFactory>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <cstdio>

static const char* config = R"([%General]
author=test
animate_states=false
group_toolbar_buttons=true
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
)";

static QByteArray picture()
{
    QByteArray svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"1600\" height=\"60\">\n";
    auto addRect = [&](const char* id, int x, int w, int h, const char* fill) {
        svg += QStringLiteral("<rect id=\"%1\" x=\"%2\" y=\"0\" width=\"%3\" height=\"%4\" fill=\"%5\"/>\n")
            .arg(QLatin1String(id)).arg(x).arg(w).arg(h).arg(QLatin1String(fill)).toUtf8();
    };
    int x = 0;
    const char* parts[] = {"", "-left", "-right", "-top", "-bottom",
                           "-topleft", "-topright", "-bottomleft", "-bottomright"};
    for (const char* base : {"button-normal", "toolbtn-normal", "toolbtn-normal-inactive"})
        for (const char* part : parts)
        {
            const QByteArray id = QByteArray(base) + part;
            addRect(id.constData(), x, 10, 10, "#dcdcdc");
            x += 14;
        }
    // separator elements with a 1 px coloured stripe along the right edge
    auto addSep = [&](const char* id, const char* fill) {
        svg += QStringLiteral("<g id=\"%1\"><rect x=\"%2\" y=\"0\" width=\"6\" height=\"10\" fill=\"none\"/>"
                              "<rect x=\"%3\" y=\"0\" width=\"1\" height=\"10\" fill=\"%4\"/></g>\n")
            .arg(QLatin1String(id)).arg(x).arg(x + 5).arg(QLatin1String(fill)).toUtf8();
        x += 14;
    };
    for (const char* end : {"", "-top", "-bottom"})
    {
        addSep((QByteArray("toolbtn-separator") + end).constData(), "#00c800");
        addSep((QByteArray("toolbtn-separator-inactive") + end).constData(), "#0040ff");
    }
    svg += "</svg>\n";
    return svg;
}

static int fails = 0;

static void expect(const char* name, bool ok, const QString& detail)
{
    std::printf("[toolbar-sep] case=%s %s result=%s\n", name, qPrintable(detail), ok ? "PASS" : "FAIL");
    fails += !ok;
}

static void settle(QApplication& app, int ms)
{
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
    app.processEvents();
}

static int countColor(const QImage& image, int x0, int x1, QColor want)
{
    int count = 0;
    for (int y = 2; y < image.height() - 2; ++y)
        for (int x = qMax(0, x0); x < qMin(image.width(), x1); ++x)
        {
            const QColor c = image.pixelColor(x, y);
            if (qAbs(c.red() - want.red()) <= 25 && qAbs(c.green() - want.green()) <= 25
                && qAbs(c.blue() - want.blue()) <= 25)
                ++count;
        }
    return count;
}

static QToolBar* makeBar(QMainWindow& win, QToolButton* out[3])
{
    auto* bar = win.addToolBar(QStringLiteral("Main"));
    bar->setMovable(false);
    for (int i = 0; i < 3; ++i)
    {
        out[i] = new QToolButton(bar);
        out[i]->setText(QStringLiteral("B%1").arg(i));
        out[i]->setToolButtonStyle(Qt::ToolButtonTextOnly);
        bar->addWidget(out[i]);
    }
    return bar;
}

int main(int argc, char** argv)
{
    const QString home = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (home.isEmpty() || !home.startsWith(QDir::tempPath()))
    {
        std::printf("[toolbar-sep] result=refused reason=config_home_not_private value=%s\n", qPrintable(home));
        return 2;
    }
    QDir(home).mkpath(QStringLiteral("Kvantum/SepTest"));
    QFile theme(home + QStringLiteral("/Kvantum/SepTest/SepTest.kvconfig"));
    QFile svg(home + QStringLiteral("/Kvantum/SepTest/SepTest.svg"));
    QFile choice(home + QStringLiteral("/Kvantum/kvantum.kvconfig"));
    if (!theme.open(QIODevice::WriteOnly) || !svg.open(QIODevice::WriteOnly) || !choice.open(QIODevice::WriteOnly))
    {
        std::printf("[toolbar-sep] result=refused reason=config_not_written dir=%s\n", qPrintable(home));
        return 2;
    }
    theme.write(config);
    svg.write(picture());
    choice.write("[General]\ntheme=SepTest\n");
    theme.close();
    svg.close();
    choice.close();

    QApplication app(argc, argv);
    QStyle* style = QStyleFactory::create(QStringLiteral("kvantum"));
    if (!style)
    {
        std::printf("[toolbar-sep] result=refused reason=no_kvantum_style plugins=%s\n",
            qPrintable(qEnvironmentVariable("QT_PLUGIN_PATH")));
        return 2;
    }
    app.setStyle(style);

    QMainWindow back, front;
    QToolButton* backBtns[3];
    QToolButton* frontBtns[3];
    makeBar(back, backBtns);
    makeBar(front, frontBtns);
    back.setGeometry(100, 100, 260, 80);
    front.setGeometry(400, 100, 260, 80);
    back.show();
    front.show();
    front.activateWindow();
    settle(app, 200);
    if (!front.isActiveWindow())
    {
        std::printf("[toolbar-sep] result=refused reason=window_not_active\n");
        return 2;
    }

    const QColor activeSep("#00c800");
    const QColor inactiveSep("#0040ff");
    const QImage img0 = frontBtns[0]->grab().toImage();
    const QImage img1 = frontBtns[1]->grab().toImage();
    const QImage img2 = frontBtns[2]->grab().toImage();
    const int sep0 = countColor(img0, img0.width() - 3, img0.width(), activeSep);
    const int sep1 = countColor(img1, img1.width() - 3, img1.width(), activeSep);
    const int sep2 = countColor(img2, img2.width() - 3, img2.width(), activeSep);
    expect("active_first_sep", sep0 >= 10, QStringLiteral("px=%1").arg(sep0));
    expect("active_middle_sep", sep1 >= 10, QStringLiteral("px=%1").arg(sep1));
    expect("active_last_clean", sep2 == 0, QStringLiteral("px=%1").arg(sep2));

    const QImage bImg0 = backBtns[0]->grab().toImage();
    const int bSep0 = countColor(bImg0, bImg0.width() - 3, bImg0.width(), inactiveSep);
    expect("inactive_first_sep", bSep0 >= 10, QStringLiteral("px=%1").arg(bSep0));

    // with normal_default_pushbutton=true a default button must not reserve bold text width
    QPushButton plain(QStringLiteral("Restore Defaults..."));
    plain.setAutoDefault(false);
    plain.setDefault(false);
    QPushButton defBtn(QStringLiteral("Restore Defaults..."));
    defBtn.setAutoDefault(true);
    defBtn.setDefault(true);
    const QSize ps = plain.sizeHint();
    const QSize ds = defBtn.sizeHint();
    expect("default_button_no_bold_delta", ds == ps,
        QStringLiteral("plain=%1x%2 default=%3x%4").arg(ps.width()).arg(ps.height()).arg(ds.width()).arg(ds.height()));

    std::printf("[toolbar-sep] result=%s failures=%d\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
