// draws tool bar buttons through the built style and reads the label's colours back
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QMainWindow>
#include <QMenuBar>
#include <QStyleFactory>
#include <QToolBar>
#include <QToolButton>
#include <QImage>
#include <cstdio>

#define NORMAL_COLOURS R"(
text.normal.color=#ff0000
text.normal.bottom.color=#0000ff
text.normal.inactive.color=#00ff00
text.normal.inactive.bottom.color=#ff00ff
)"

// the button's own normal bottoms are wrong on purpose: on a stylable tool bar the normal
// state takes the tool bar's colours, and its bottoms have to come along
#define BUTTON_COLOURS R"(
text.normal.color=#ff0000
text.normal.bottom.color=#00ffff
text.normal.inactive.color=#00ff00
text.normal.inactive.bottom.color=#ffff00
text.disabled.color=#ffff00
text.disabled.bottom.color=#00ffff
)"

static const char* theme =
    "[%General]\nauthor=test\n[PanelButtonTool]" BUTTON_COLOURS "[ToolbarButton]" BUTTON_COLOURS "[Toolbar]" NORMAL_COLOURS "[MenuBar]" NORMAL_COLOURS;

struct Ink
{
    QColor top, bottom;
    int rows = 0;
};

// the label's column with the most saturated pixels, read at its first and last such row
static Ink readStem(const QImage& image)
{
    auto saturated = [&](int x, int y) {
        const QColor c = image.pixelColor(x, y);
        return qMax(c.red(), qMax(c.green(), c.blue())) - qMin(c.red(), qMin(c.green(), c.blue())) > 120;
    };
    int best = -1, bestRows = 0;
    for (int x = 0; x < image.width(); ++x)
    {
        int rows = 0;
        for (int y = 0; y < image.height(); ++y)
            rows += saturated(x, y);
        if (rows > bestRows)
            best = x, bestRows = rows;
    }
    Ink ink;
    if (best < 0)
        return ink;
    int first = -1, last = -1;
    for (int y = 0; y < image.height(); ++y)
        if (saturated(best, y))
            last = y, first = first < 0 ? y : first;
    ink.top = image.pixelColor(best, first + 1);
    ink.bottom = image.pixelColor(best, last - 1);
    ink.rows = bestRows;
    return ink;
}

static int fails = 0;

// GRADIENT_DUMP names a folder for each case's picture
static QImage grabbed(QWidget* widget, const char* name)
{
    const QImage image = widget->grab().toImage();
    const QString dump = qEnvironmentVariable("GRADIENT_DUMP");
    if (!dump.isEmpty())
        image.save(dump + QLatin1Char('/') + QLatin1String(name) + QStringLiteral(".png"));
    return image;
}

// the ink must start at the top colour and end at the bottom one
static void expect(const char* name, const Ink& ink, QColor top, QColor bottom)
{
    auto near = [](QColor a, QColor b) {
        return qAbs(a.red() - b.red()) < 45 && qAbs(a.green() - b.green()) < 45 && qAbs(a.blue() - b.blue()) < 45;
    };
    const bool ok = ink.rows > 10 && near(ink.top, top) && near(ink.bottom, bottom);
    std::printf("[gradient] case=%s rows=%d top=%s bottom=%s want_top=%s want_bottom=%s result=%s\n", name, ink.rows,
        qPrintable(ink.top.name()), qPrintable(ink.bottom.name()), qPrintable(top.name()), qPrintable(bottom.name()),
        ok ? "PASS" : "FAIL");
    fails += !ok;
}

int main(int argc, char** argv)
{
    const QString config = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (config.isEmpty() || !config.startsWith(QDir::tempPath()))
    {
        std::printf("[gradient] result=refused reason=config_home_not_private value=%s\n", qPrintable(config));
        return 2;
    }
    QDir(config).mkpath(QStringLiteral("Kvantum/Grad"));
    QFile file(config + QStringLiteral("/Kvantum/Grad/Grad.kvconfig"));
    QFile choice(config + QStringLiteral("/Kvantum/kvantum.kvconfig"));
    if (!file.open(QIODevice::WriteOnly) || !choice.open(QIODevice::WriteOnly))
    {
        std::printf("[gradient] result=refused reason=config_not_written dir=%s\n", qPrintable(config));
        return 2;
    }
    file.write(theme);
    file.close();
    choice.write("[General]\ntheme=Grad\n");
    choice.close();

    QApplication app(argc, argv);
    QStyle* style = QStyleFactory::create(QStringLiteral("kvantum"));
    if (!style)
    {
        std::printf("[gradient] result=refused reason=no_kvantum_style plugins=%s\n",
            qPrintable(qEnvironmentVariable("QT_PLUGIN_PATH")));
        return 2;
    }
    app.setStyle(style);
    QFont font = app.font();
    font.setPixelSize(48);
    app.setFont(font);

    auto make = [](QMainWindow& window) {
        auto* bar = window.addToolBar(QStringLiteral("bar"));
        auto* button = new QToolButton;
        button->setText(QStringLiteral("I"));
        button->setAutoRaise(false);
        bar->addWidget(button);
        // away from the pointer, which sits at the screen's corner and would mark the button hovered
        window.setGeometry(400, 400, 300, 200);
        window.show();
        return button;
    };
    QMainWindow first, second;
    QToolButton* button = make(first);
    make(second);
    // a button in a menu bar's corner takes the menu bar's colours in the same way
    auto* corner = new QToolButton;
    corner->setText(QStringLiteral("I"));
    corner->setAutoRaise(true);
    first.menuBar()->setCornerWidget(corner);
    first.menuBar()->addMenu(QStringLiteral("M"));

    // an auto-raised button off any tool bar takes its colour from the palette, with no gradient
    QWidget plainWindow;
    QPalette orange = plainWindow.palette();
    orange.setColor(QPalette::WindowText, QColor("#ff8000"));
    orange.setColor(QPalette::ButtonText, QColor("#ff8000"));
    plainWindow.setPalette(orange);
    auto* raised = new QToolButton(&plainWindow);
    raised->setText(QStringLiteral("I"));
    raised->setAutoRaise(true);
    raised->adjustSize();
    plainWindow.setGeometry(400, 400, 200, 200);
    plainWindow.show();

    auto settle = [&](QWidget& active) {
        active.activateWindow();
        for (int i = 0; i < 20; ++i)
            app.processEvents();
    };
    settle(first);
    if (!first.isActiveWindow())
    {
        std::printf("[gradient] result=refused reason=window_not_active\n");
        return 2;
    }
    expect("active", readStem(grabbed(button, "active")), QColor("#ff0000"), QColor("#0000ff"));
    expect("menu_bar", readStem(grabbed(corner, "menu_bar")), QColor("#ff0000"), QColor("#0000ff"));
    button->setEnabled(false);
    expect("disabled", readStem(grabbed(button, "disabled")), QColor("#ffff00"), QColor("#00ffff"));
    button->setEnabled(true);
    settle(plainWindow);
    expect("palette", readStem(grabbed(raised, "palette")), QColor("#ff8000"), QColor("#ff8000"));
    settle(second);
    if (first.isActiveWindow())
    {
        std::printf("[gradient] result=refused reason=window_still_active\n");
        return 2;
    }
    expect("inactive", readStem(grabbed(button, "inactive")), QColor("#00ff00"), QColor("#ff00ff"));
    std::printf("[gradient] result=%s failures=%d\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
