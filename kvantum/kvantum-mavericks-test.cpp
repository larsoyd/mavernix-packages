// draws the mavericks control parts through the built style and reads their colours back
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFocusFrame>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QStyleFactory>
#include <QStyleOptionSpinBox>
#include <QVBoxLayout>
#include <cstdio>

static const char* config = R"([%General]
author=test
textless_progressbar=true
progressbar_fill_speed=200
spin_stepper_width=19
spin_stepper_height=27
inline_spin_indicators=false
vertical_spin_indicators=false
combo_as_lineedit=true
combo_lineedit_button=true
default_button_pulse=400
text_focus_ring=2
animate_states=false
[GeneralColors]
text.selection.color=#b5d5ff
inactive.text.selection.color=#d4d4d4
text.selection.text.color=#000000
[PanelButtonCommand]
frame=false
interior=true
interior.element=button
[ItemView]
frame=false
interior=true
interior.element=itemview
text.press.color=#ff0000
text.toggle.color=#00ff00
[DropDownButton]
frame=false
interior=true
interior.element=dropdown
indicator.size=0
[Progressbar]
frame=false
interior=true
interior.element=groove
[ProgressbarContents]
frame=false
interior=true
interior.element=fill
interior.x.patternsize=20
)";

static QByteArray rect(const char* id, const char* fill, int x)
{
    return QStringLiteral("<rect id=\"%1\" x=\"%2\" y=\"0\" width=\"20\" height=\"20\" fill=\"%3\"/>\n")
        .arg(QLatin1String(id)).arg(x).arg(QLatin1String(fill)).toUtf8();
}

static QByteArray picture()
{
    QByteArray svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"2000\" height=\"40\">\n";
    const char* parts[][2] = {
        {"button-normal", "#c0c0c0"}, {"button-normal-inactive", "#c0c0c0"}, {"button-default", "#0000ff"},
        {"button-default-normal-inactive", "#ffff00"}, {"button-default-pulsed", "#ff0000"},
        {"stepper-up-normal", "#00a000"}, {"stepper-down-normal", "#a05000"},
        {"dropdown-normal", "#0000c8"}, {"dropdown-focused", "#0000c8"},
        {"groove-normal", "#f0f0f0"}, {"itemview-pressed", "#1060e0"}, {"itemview-toggled", "#d4d4d4"}, {"progress-busy-normal", "#00c0c0"},
        {"textfocusring-normal-top", "#ff00ff"}, {"textfocusring-normal-bottom", "#ff00ff"},
        {"textfocusring-normal-left", "#ff00ff"}, {"textfocusring-normal-right", "#ff00ff"},
        {"textfocusring-normal-topleft", "#ff00ff"}, {"textfocusring-normal-topright", "#ff00ff"},
        {"textfocusring-normal-bottomleft", "#ff00ff"}, {"textfocusring-normal-bottomright", "#ff00ff"}};
    int x = 0;
    for (const auto& part : parts)
        svg += rect(part[0], part[1], x += 30);
    // half dark, half light, so a moving fill shows
    svg += "<g id=\"fill-normal\"><rect x=\"1000\" y=\"0\" width=\"10\" height=\"20\" fill=\"#202020\"/>"
           "<rect x=\"1010\" y=\"0\" width=\"10\" height=\"20\" fill=\"#e0e0e0\"/></g>\n";
    return svg + "</svg>\n";
}

static int fails = 0;

static void expect(const char* name, bool ok, const QString& detail)
{
    std::printf("[mavericks] case=%s %s result=%s\n", name, qPrintable(detail), ok ? "PASS" : "FAIL");
    fails += !ok;
}

static bool near(QColor a, QColor b)
{
    return qAbs(a.red() - b.red()) < 12 && qAbs(a.green() - b.green()) < 12 && qAbs(a.blue() - b.blue()) < 12;
}

static QImage grabbed(QWidget* widget, const char* name)
{
    const QImage image = widget->grab().toImage();
    const QString dump = qEnvironmentVariable("MAVERICKS_DUMP");
    if (!dump.isEmpty())
        image.save(dump + QLatin1Char('/') + QLatin1String(name) + QStringLiteral(".png"));
    return image;
}

static void settle(QApplication& app, int ms)
{
    QElapsedTimer clock;
    clock.start();
    while (clock.elapsed() < ms)
        app.processEvents(QEventLoop::AllEvents, 10);
}

int main(int argc, char** argv)
{
    const QString home = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (home.isEmpty() || !home.startsWith(QDir::tempPath()))
    {
        std::printf("[mavericks] result=refused reason=config_home_not_private value=%s\n", qPrintable(home));
        return 2;
    }
    QDir(home).mkpath(QStringLiteral("Kvantum/Mav"));
    QFile theme(home + QStringLiteral("/Kvantum/Mav/Mav.kvconfig"));
    QFile svg(home + QStringLiteral("/Kvantum/Mav/Mav.svg"));
    QFile choice(home + QStringLiteral("/Kvantum/kvantum.kvconfig"));
    if (!theme.open(QIODevice::WriteOnly) || !svg.open(QIODevice::WriteOnly) || !choice.open(QIODevice::WriteOnly))
    {
        std::printf("[mavericks] result=refused reason=config_not_written dir=%s\n", qPrintable(home));
        return 2;
    }
    theme.write(config);
    svg.write(picture());
    choice.write("[General]\ntheme=Mav\n");
    theme.close();
    svg.close();
    choice.close();

    QApplication app(argc, argv);
    QStyle* style = QStyleFactory::create(QStringLiteral("kvantum"));
    if (!style)
    {
        std::printf("[mavericks] result=refused reason=no_kvantum_style plugins=%s\n",
            qPrintable(qEnvironmentVariable("QT_PLUGIN_PATH")));
        return 2;
    }
    app.setStyle(style);

    QWidget front, back;
    auto* rows = new QVBoxLayout(&front);
    rows->setContentsMargins(10, 10, 10, 10);
    auto* bar = new QProgressBar;
    bar->setRange(0, 100);
    bar->setValue(50);
    bar->setTextVisible(true);
    bar->setFixedSize(200, 20);
    auto* busy = new QProgressBar;
    busy->setRange(0, 0);
    busy->setFixedSize(200, 20);
    auto* spin = new QSpinBox;
    spin->setFixedSize(120, 27);
    auto* combo = new QComboBox;
    combo->setEditable(true);
    combo->addItem(QStringLiteral("x"));
    combo->setFixedSize(200, 26);
    auto* field = new QLineEdit;
    field->setFixedWidth(150);
    auto* pulsing = new QPushButton;
    pulsing->setFixedSize(60, 22);
    pulsing->setDefault(true);
    for (QWidget* widget : {static_cast<QWidget*>(bar), static_cast<QWidget*>(busy), static_cast<QWidget*>(spin), static_cast<QWidget*>(combo),
                            static_cast<QWidget*>(field), static_cast<QWidget*>(pulsing)})
        rows->addWidget(widget);
    auto* asleep = new QPushButton(&back);
    asleep->setGeometry(10, 10, 60, 22);
    asleep->setDefault(true);
    front.setGeometry(400, 400, 260, 440);
    back.setGeometry(700, 400, 100, 60);
    back.show();
    front.show();
    front.activateWindow();
    field->setFocus();
    settle(app, 300);
    if (!front.isActiveWindow())
    {
        std::printf("[mavericks] result=refused reason=window_not_active\n");
        return 2;
    }

    const QImage first = grabbed(bar, "bar");
    int dark = 0;
    for (int x = 100; x < first.width(); ++x)
        for (int y = 0; y < first.height(); ++y)
            dark += qGray(first.pixel(x, y)) < 60;
    expect("textless_bar", dark == 0, QStringLiteral("dark_pixels_in_empty_half=%1 want=0").arg(dark));
    settle(app, 120);
    const QImage later = grabbed(bar, "bar-later");
    expect("fill_moves", first != later, QStringLiteral("frames_differ=%1").arg(first != later));

    // the busy pattern covers the whole bar instead of one moving chunk
    const QImage working = grabbed(busy, "busy");
    int covered = 0;
    for (int x = 4; x < working.width() - 4; ++x)
        covered += near(working.pixelColor(x, working.height() / 2), QColor("#00c0c0"));
    expect("busy_pattern", covered == working.width() - 8,
        QStringLiteral("pattern_columns=%1 want=%2").arg(covered).arg(working.width() - 8));

    const QPalette palette = field->palette();
    expect("text_selection", palette.color(QPalette::Active, QPalette::Highlight) == QColor("#b5d5ff")
                                 && palette.color(QPalette::Inactive, QPalette::Highlight) == QColor("#d4d4d4"),
        QStringLiteral("active=%1 inactive=%2").arg(palette.color(QPalette::Active, QPalette::Highlight).name(),
            palette.color(QPalette::Inactive, QPalette::Highlight).name()));

    QStyleOptionSpinBox option;
    option.initFrom(spin);
    option.rect = spin->rect();
    option.subControls = QStyle::SC_All;
    const QRect up = style->subControlRect(QStyle::CC_SpinBox, &option, QStyle::SC_SpinBoxUp, spin);
    const QImage stepper = grabbed(spin, "spin");
    const QColor upColour = stepper.pixelColor(110, 6), downColour = stepper.pixelColor(110, 20);
    expect("stepper", up == QRect(101, 0, 19, 13) && near(upColour, QColor("#00a000"))
                          && near(downColour, QColor("#a05000")),
        QStringLiteral("up=%1,%2,%3x%4 up_colour=%5 down_colour=%6").arg(up.x()).arg(up.y()).arg(up.width())
            .arg(up.height()).arg(upColour.name(), downColour.name()));

    const QImage box = grabbed(combo, "combo");
    const QColor button = box.pixelColor(box.width() - 6, box.height() / 2);
    expect("combo_button", near(button, QColor("#0000c8")), QStringLiteral("button_colour=%1").arg(button.name()));

    const QRect around = field->geometry().adjusted(-1, -1, 1, 1);
    const QImage window = grabbed(&front, "front");
    const QColor ring = window.pixelColor(around.left(), around.center().y());
    const bool framed = !front.findChildren<QFocusFrame*>().isEmpty();
    expect("focus_ring", framed && near(ring, QColor("#ff00ff")),
        QStringLiteral("focus_frame=%1 ring_colour=%2").arg(framed).arg(ring.name()));

    const QImage sleeping = grabbed(asleep, "asleep");
    const QColor dim = sleeping.pixelColor(30, 11);
    expect("default_inactive", near(dim, QColor("#ffff00")), QStringLiteral("colour=%1").arg(dim.name()));

    int reds = 0;
    QStringList seen;
    for (int i = 0; i < 6; ++i)
    {
        const QColor now = grabbed(pulsing, "pulse").pixelColor(30, 11);
        seen << now.name();
        reds = qMax(reds, now.red());
        settle(app, 70);
    }
    expect("pulse", reds > 60, QStringLiteral("most_red=%1 seen=%2").arg(reds).arg(seen.join(QLatin1Char(','))));

    // qt keeps a view active without focus only when its window selection is asked for
    QListWidget list;
    list.setFixedSize(60, 20);
    rows->addWidget(&list);
    QImage pick(60, 60, QImage::Format_ARGB32);
    const QColor picks[] = {QColor("#1060e0"), QColor("#d4d4d4")};
    const QColor inks[] = {QColor("#ff0000"), QColor("#00ff00")};
    QFont big = list.font();
    big.setPixelSize(50);
    big.setBold(true);
    const QStyle::State states[] = {QStyle::State_Active, QStyle::State_None};
    QStringList drawn;
    bool right = !list.hasFocus();
    for (int i = 0; i < 2; ++i)
    {
        pick.fill(Qt::white);
        QPainter painter(&pick);
        QStyleOptionViewItem item;
        item.initFrom(&list);
        item.rect = pick.rect();
        item.state = QStyle::State_Enabled | QStyle::State_Selected | states[i];
        style->drawPrimitive(QStyle::PE_PanelItemViewItem, &item, &painter, &list);
        const QColor fill = pick.pixelColor(2, 2);
        item.text = QStringLiteral("I");
        item.font = big;
        item.features |= QStyleOptionViewItem::HasDisplay;
        item.displayAlignment = Qt::AlignCenter;
        style->drawControl(QStyle::CE_ItemViewItem, &item, &painter, &list);
        painter.end();
        bool inked = false;
        for (int y = 0; y < pick.height(); ++y)
            for (int x = 0; x < pick.width(); ++x)
                inked = inked || near(pick.pixelColor(x, y), inks[i]);
        drawn << fill.name() + (inked ? QStringLiteral("/ink_ok") : QStringLiteral("/ink_missing"));
        right = right && near(fill, picks[i]) && inked;
    }
    expect("active_pick_without_focus", right, QStringLiteral("active=%1 want=#1060e0/ink_ok not_active=%2 want=#d4d4d4/ink_ok")
        .arg(drawn.value(0), drawn.value(1)));

    std::printf("[mavericks] result=%s failures=%d\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
