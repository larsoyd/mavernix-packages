// draws icon-only push buttons through the built style with wide frame ends and looks for the icon
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QPixmap>
#include <QPushButton>
#include <QStyleFactory>
#include <cstdio>

static const char* config = R"([%General]
author=test
animate_states=false
[PanelButtonCommand]
frame=true
frame.element=button
frame.top=5
frame.bottom=5
frame.left=20
frame.right=20
interior=true
interior.element=button
text.margin=1
text.margin.left=0
text.margin.right=0
text.margin.top=0
text.margin.bottom=0
)";

static const char* picture = R"(<svg xmlns="http://www.w3.org/2000/svg" width="200" height="40">
<rect id="button-normal" x="0" y="0" width="20" height="20" fill="#c0c0c0"/>
<rect id="button-normal-left" x="30" y="0" width="20" height="20" fill="#808080"/>
<rect id="button-normal-right" x="60" y="0" width="20" height="20" fill="#808080"/>
<rect id="button-normal-top" x="90" y="0" width="20" height="20" fill="#808080"/>
<rect id="button-normal-bottom" x="120" y="0" width="20" height="20" fill="#808080"/>
</svg>
)";

static int fails = 0;

static void expect(const char* name, bool ok, const QString& detail)
{
    std::printf("[icon-button] case=%s %s result=%s\n", name, qPrintable(detail), ok ? "PASS" : "FAIL");
    fails += !ok;
}

// the box of red icon pixels in a button drawn at the given size
static QRect iconBox(const QSize& size, const QString& text)
{
    QPixmap red(16, 16);
    red.fill(Qt::red);
    QPushButton button{QIcon(red), text};
    button.setIconSize(QSize(16, 16));
    button.setFixedSize(size);
    button.show();
    const QImage image = button.grab().toImage();
    QRect box;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
        {
            const QColor c = image.pixelColor(x, y);
            if (c.red() > 200 && c.green() < 60 && c.blue() < 60)
                box |= QRect(x, y, 1, 1);
        }
    return box;
}

static QString text(const QRect& box)
{
    return QStringLiteral("box=%1,%2,%3x%4").arg(box.x()).arg(box.y()).arg(box.width()).arg(box.height());
}

int main(int argc, char** argv)
{
    const QString home = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (home.isEmpty() || !home.startsWith(QDir::tempPath()))
    {
        std::printf("[icon-button] result=refused reason=config_home_not_private value=%s\n", qPrintable(home));
        return 2;
    }
    QDir(home).mkpath(QStringLiteral("Kvantum/Ends"));
    QFile theme(home + QStringLiteral("/Kvantum/Ends/Ends.kvconfig"));
    QFile svg(home + QStringLiteral("/Kvantum/Ends/Ends.svg"));
    QFile choice(home + QStringLiteral("/Kvantum/kvantum.kvconfig"));
    if (!theme.open(QIODevice::WriteOnly) || !svg.open(QIODevice::WriteOnly) || !choice.open(QIODevice::WriteOnly))
    {
        std::printf("[icon-button] result=refused reason=config_not_written dir=%s\n", qPrintable(home));
        return 2;
    }
    theme.write(config);
    svg.write(picture);
    choice.write("[General]\ntheme=Ends\n");
    theme.close();
    svg.close();
    choice.close();

    QApplication app(argc, argv);
    QStyle* style = QStyleFactory::create(QStringLiteral("kvantum"));
    if (!style)
    {
        std::printf("[icon-button] result=refused reason=no_kvantum_style plugins=%s\n",
            qPrintable(qEnvironmentVariable("QT_PLUGIN_PATH")));
        return 2;
    }
    app.setStyle(style);

    // a square button narrower than both ends together, as KDE's url field puts beside it
    const QRect narrow = iconBox(QSize(28, 28), QString());
    expect("narrow_icon_only", narrow.size() == QSize(16, 16) && narrow.center().x() >= 13 && narrow.center().x() <= 14,
        text(narrow));
    const QRect wide = iconBox(QSize(80, 28), QString());
    expect("wide_icon_only", wide.size() == QSize(16, 16) && qAbs(wide.center().x() - 39) <= 1, text(wide));
    const QRect labelled = iconBox(QSize(120, 28), QStringLiteral("Open"));
    expect("labelled", labelled.size() == QSize(16, 16), text(labelled));

    std::printf("[icon-button] result=%s failures=%d\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
