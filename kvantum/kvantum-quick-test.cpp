// draws a menu panel and a spin box through the built style with no widget behind them, as qt quick does
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QPainter>
#include <QStyleFactory>
#include <QStyleOptionMenuItem>
#include <QStyleOptionSpinBox>
#include <cstdio>

static const char* config = R"([%General]
author=test
spin_stepper_width=19
spin_stepper_height=27
inline_spin_indicators=false
vertical_spin_indicators=false
animate_states=false
[LineEdit]
frame=true
frame.element=lineedit
frame.top=2
frame.bottom=2
frame.left=2
frame.right=2
interior=true
interior.element=lineedit
text.margin.left=4
text.margin.right=4
[Menu]
frame=true
frame.element=menu
frame.top=2
frame.bottom=2
frame.left=2
frame.right=2
interior=true
interior.element=menu
)";

static QByteArray picture()
{
    const char* sides[] = {"", "-top", "-bottom", "-left", "-right", "-topleft", "-topright", "-bottomleft", "-bottomright"};
    const char* parts[][3] = {{"lineedit-normal", "#ffffff", "#0000ff"}, {"menu-normal", "#ff0000", "#00ff00"},
                              {"stepper-up-normal", "#00a000", nullptr}, {"stepper-down-normal", "#a05000", nullptr}};
    QByteArray svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"2000\" height=\"40\">\n";
    int x = 0;
    for (const auto& part : parts)
        for (const char* side : sides)
        {
            if (*side && !part[2])
                continue;
            svg += QStringLiteral("<rect id=\"%1%2\" x=\"%3\" y=\"0\" width=\"20\" height=\"20\" fill=\"%4\"/>\n")
                       .arg(QLatin1String(part[0]), QLatin1String(side)).arg(x += 30).arg(QLatin1String(*side ? part[2] : part[1])).toUtf8();
        }
    return svg + "</svg>\n";
}

static int fails = 0;

static void expect(const char* name, const QString& got, const QString& want)
{
    std::printf("[quick] case=%s got=%s want=%s result=%s\n", name, qPrintable(got), qPrintable(want), got == want ? "PASS" : "FAIL");
    fails += got != want;
}

static QString words(const QRect& r)
{
    return QStringLiteral("%1,%2,%3x%4").arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height());
}

int main(int argc, char** argv)
{
    const QString home = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (home.isEmpty() || !home.startsWith(QDir::tempPath()))
    {
        std::printf("[quick] result=refused reason=config_home_not_private value=%s\n", qPrintable(home));
        return 2;
    }
    QDir(home).mkpath(QStringLiteral("Kvantum/Quick"));
    QFile theme(home + QStringLiteral("/Kvantum/Quick/Quick.kvconfig"));
    QFile svg(home + QStringLiteral("/Kvantum/Quick/Quick.svg"));
    QFile choice(home + QStringLiteral("/Kvantum/kvantum.kvconfig"));
    if (!theme.open(QIODevice::WriteOnly) || !svg.open(QIODevice::WriteOnly) || !choice.open(QIODevice::WriteOnly))
        return 2;
    theme.write(config);
    svg.write(picture());
    choice.write("[General]\ntheme=Quick\n");
    theme.close();
    svg.close();
    choice.close();

    QApplication app(argc, argv);
    QStyle* style = QStyleFactory::create("kvantum");
    if (!style)
    {
        std::printf("[quick] result=FAIL reason=no_kvantum_style\n");
        return 2;
    }

    QImage image(120, 60, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::magenta);
    {
        QPainter painter(&image);
        QStyleOptionMenuItem option;
        option.state = QStyle::State_Enabled | QStyle::State_Active;
        option.rect = image.rect();
        style->drawPrimitive(QStyle::PE_PanelMenu, &option, &painter, nullptr);
    }
    expect("menu_interior", image.pixelColor(60, 30).name(), "#ff0000");
    expect("menu_frame", image.pixelColor(60, 0).name(), "#00ff00");

    QStyleOptionSpinBox spin;
    spin.state = QStyle::State_Enabled | QStyle::State_Active;
    spin.rect = QRect(0, 0, 120, 27);
    spin.frame = true;
    spin.fontMetrics = QFontMetrics(app.font());
    spin.subControls = QStyle::SC_SpinBoxFrame | QStyle::SC_SpinBoxUp | QStyle::SC_SpinBoxDown | QStyle::SC_SpinBoxEditField;
    const QRect up = style->subControlRect(QStyle::CC_SpinBox, &spin, QStyle::SC_SpinBoxUp, nullptr);
    const QRect edit = style->subControlRect(QStyle::CC_SpinBox, &spin, QStyle::SC_SpinBoxEditField, nullptr);
    expect("stepper_place", words(up), "101,0,19x13");
    image.fill(Qt::magenta);
    {
        QPainter painter(&image);
        style->drawComplexControl(QStyle::CC_SpinBox, &spin, &painter, nullptr);
    }
    expect("stepper", image.pixelColor(110, 6).name(), "#00a000");
    expect("field_frame", image.pixelColor(50, 0).name(), "#0000ff");
    expect("field_left_frame", image.pixelColor(0, 13).name(), "#0000ff");
    expect("field_interior", image.pixelColor(50, 13).name(), "#ffffff");
    // two for the frame and four for the text margin
    expect("text_starts_inside_the_field", QString::number(edit.left()), "6");
    int end = 119;
    while (end > 0 && image.pixelColor(end, 13) != QColor("#0000ff"))
        --end;
    expect("text_ends_inside_the_field", QString::number(end - edit.right()), "6");
    spin.rect.setWidth(style->sizeFromContents(QStyle::CT_SpinBox, &spin, QSize(40, 15), nullptr).width());
    const int room = style->subControlRect(QStyle::CC_SpinBox, &spin, QStyle::SC_SpinBoxEditField, nullptr).width();
    expect("content_fits", room >= 40 && room < 60 ? "yes" : QString::number(room), "yes");

    spin.rect.setWidth(120);
    spin.frame = false;
    image.fill(Qt::magenta);
    {
        QPainter painter(&image);
        style->drawComplexControl(QStyle::CC_SpinBox, &spin, &painter, nullptr);
    }
    expect("frameless_field", image.pixelColor(50, 13).name(), "#ff00ff");
    std::printf("[quick] result=%s failures=%d\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
