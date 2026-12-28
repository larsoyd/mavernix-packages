// draws a push button through the built style onto devices scaled between whole steps and reads its frame
#include <QApplication>
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QPainter>
#include <QPushButton>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleOptionButton>
#include <cstdio>

static const char* config = R"([%General]
author=test
animate_states=false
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
min_width=0
)";

// every part is a picture twice its size, as a theme's pictures often are: light, with a dark line
// one unit wide on the second unit in from the button's outer edge
static QByteArray picture()
{
    QByteArray svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:xlink=\"http://www.w3.org/1999/xlink\" "
                     "width=\"400\" height=\"40\">\n";
    struct Part { const char* name; int w, h; bool left, top, right, bottom; };
    const Part parts[] = {
        {"", 20, 16, false, false, false, false},
        {"-left", 5, 16, true, false, false, false}, {"-right", 5, 16, false, false, true, false},
        {"-top", 20, 3, false, true, false, false}, {"-bottom", 20, 3, false, false, false, true},
        {"-topleft", 5, 3, true, true, false, false}, {"-topright", 5, 3, false, true, true, false},
        {"-bottomleft", 5, 3, true, false, false, true}, {"-bottomright", 5, 3, false, false, true, true},
    };
    int x = 0;
    for (const Part& part : parts)
    {
        QImage image(part.w * 2, part.h * 2, QImage::Format_ARGB32);
        image.fill(QColor(0xf0, 0xf0, 0xf0));
        QPainter painter(&image);
        const QColor dark(0x40, 0x40, 0x40);
        if (part.left) painter.fillRect(2, 0, 2, image.height(), dark);
        if (part.right) painter.fillRect(image.width() - 4, 0, 2, image.height(), dark);
        if (part.top) painter.fillRect(0, 2, image.width(), 2, dark);
        if (part.bottom) painter.fillRect(0, image.height() - 4, image.width(), 2, dark);
        painter.end();
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "PNG");
        svg += QStringLiteral("<image id=\"button-normal%1\" x=\"%2\" y=\"0\" width=\"%3\" height=\"%4\" "
                              "preserveAspectRatio=\"none\" xlink:href=\"data:image/png;base64,")
                   .arg(QLatin1String(part.name)).arg(x).arg(part.w).arg(part.h).toUtf8()
            + png.toBase64() + "\"/>\n";
        x += part.w + 6;
    }
    return svg + "</svg>\n";
}

static int fails = 0;

struct Frame
{
    int left = -1, right = -1, top = -1, bottom = -1;
    int leftLine = 0, rightLine = 0, topLine = 0, bottomLine = 0, showing = 0;
};

static bool ground(QRgb pixel)
{
    return qRed(pixel) - qGreen(pixel) > 12;
}

// the button's box in the device's pixels, the darkest grey near each of its edges, and how much ground shows inside
static Frame measure(QPushButton& button, qreal ratio, int shift)
{
    QImage image(qRound(160 * ratio), qRound(60 * ratio), QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(ratio);
    image.fill(QColor(255, 0, 255));
    {
        QPainter painter(&image);
        // the bevel alone, with no widget ground under it, so a gap between two parts shows what is behind
        QStyleOptionButton option;
        option.initFrom(&button);
        option.rect = QRect(10 + shift, 10 + shift, button.width(), button.height());
        option.state &= ~(QStyle::State_HasFocus | QStyle::State_MouseOver);
        button.style()->drawControl(QStyle::CE_PushButtonBevel, &option, &painter, &button);
    }
    Frame frame;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
            if (!ground(image.pixel(x, y)))
            {
                frame.left = frame.left < 0 ? x : qMin(frame.left, x);
                frame.right = qMax(frame.right, x);
                frame.top = frame.top < 0 ? y : frame.top;
                frame.bottom = y;
            }
    if (frame.left < 0)
        return frame;
    const int cx = (frame.left + frame.right) / 2, cy = (frame.top + frame.bottom) / 2;
    frame.leftLine = frame.rightLine = frame.topLine = frame.bottomLine = 255;
    for (int step = 0; step < 4; ++step)
    {
        frame.leftLine = qMin(frame.leftLine, qGreen(image.pixel(frame.left + step, cy)));
        frame.rightLine = qMin(frame.rightLine, qGreen(image.pixel(frame.right - step, cy)));
        frame.topLine = qMin(frame.topLine, qGreen(image.pixel(cx, frame.top + step)));
        frame.bottomLine = qMin(frame.bottomLine, qGreen(image.pixel(cx, frame.bottom - step)));
    }
    for (int y = frame.top; y <= frame.bottom; ++y)
        for (int x = frame.left; x <= frame.right; ++x)
            frame.showing += ground(image.pixel(x, y));
    return frame;
}

static void scale(QPushButton& button, qreal ratio, bool exact)
{
    Frame first;
    for (int shift = 0; shift < 4; ++shift)
    {
        const Frame f = measure(button, ratio, shift);
        if (shift == 0)
            first = f;
        bool ok = f.left >= 0 && f.showing == 0 && qAbs(f.leftLine - f.rightLine) <= 6
            && qAbs(f.topLine - f.bottomLine) <= 6 && qAbs(f.leftLine - first.leftLine) <= 6
            && qAbs(f.topLine - first.topLine) <= 6 && f.leftLine < 0xc0 && f.topLine < 0xc0;
        if (exact)
            ok = ok && f.leftLine == 0x40 && f.topLine == 0x40;
        std::printf("[whole-pixel] scale=%.2f shift=%d box=%d,%d %dx%d lines left=%d right=%d top=%d bottom=%d "
                    "ground_showing=%d result=%s\n", ratio, shift, f.left, f.top, f.right - f.left + 1,
                    f.bottom - f.top + 1, f.leftLine, f.rightLine, f.topLine, f.bottomLine, f.showing,
                    ok ? "PASS" : "FAIL");
        fails += !ok;
    }
}

int main(int argc, char** argv)
{
    const QString home = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (home.isEmpty() || !home.startsWith(QDir::tempPath()))
    {
        std::printf("[whole-pixel] result=refused reason=config_home_not_private value=%s\n", qPrintable(home));
        return 2;
    }
    QDir(home).mkpath(QStringLiteral("Kvantum/PixelTest"));
    QFile theme(home + QStringLiteral("/Kvantum/PixelTest/PixelTest.kvconfig"));
    QFile svg(home + QStringLiteral("/Kvantum/PixelTest/PixelTest.svg"));
    QFile choice(home + QStringLiteral("/Kvantum/kvantum.kvconfig"));
    if (!theme.open(QIODevice::WriteOnly) || !svg.open(QIODevice::WriteOnly) || !choice.open(QIODevice::WriteOnly))
    {
        std::printf("[whole-pixel] result=refused reason=config_not_written dir=%s\n", qPrintable(home));
        return 2;
    }
    theme.write(config);
    svg.write(picture());
    choice.write("[General]\ntheme=PixelTest\n");
    theme.close();
    svg.close();
    choice.close();

    QApplication app(argc, argv);
    QStyle* style = QStyleFactory::create(QStringLiteral("kvantum"));
    if (!style || !style->inherits("Kvantum::Style"))
    {
        std::printf("[whole-pixel] result=refused reason=built_style_not_loaded\n");
        return 2;
    }
    app.setStyle(style);
    QPushButton button;
    button.setAttribute(Qt::WA_DontShowOnScreen);
    button.resize(81, 22);
    button.show();
    app.processEvents();

    scale(button, 1.0, true);
    scale(button, 2.0, true);
    for (qreal ratio : {0.75, 1.25, 1.5})
        scale(button, ratio, false);
    std::printf("[whole-pixel] result=%s\n", fails ? "FAIL" : "PASS");
    return fails ? 1 : 0;
}
