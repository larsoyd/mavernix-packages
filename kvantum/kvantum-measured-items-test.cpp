// asks the built style for the size of list items and lays them out again at that size,
// for a delegate that lets the style measure and for one that keeps margins of its own inside the text box
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QStyleFactory>
#include <QStyleOptionViewItem>
#include <cstdio>

static const char* config = R"([%General]
author=test
animate_states=false
[ItemView]
frame=true
frame.element=itemview
frame.top=1
frame.bottom=1
frame.left=%1
frame.right=%1
interior=true
interior.element=itemview
text.margin=true
text.margin.left=2
text.margin.right=2
text.margin.top=0
text.margin.bottom=0
)";

static int fails = 0;

static void expect(const char* name, int margin, int got, int want, bool ok)
{
    std::printf("[measured-items] case=%s margin=%d got=%d want=%d result=%s\n", name, margin, got, want, ok ? "PASS" : "FAIL");
    fails += !ok;
}

static QStyleOptionViewItem item(const QString& text, Qt::Alignment side, QStyleOptionViewItem::Position picture)
{
    QStyleOptionViewItem option;
    option.font = qApp->font();
    option.fontMetrics = QFontMetrics(option.font);
    option.features = QStyleOptionViewItem::HasDisplay;
    option.text = text;
    option.displayAlignment = side | Qt::AlignVCenter;
    option.decorationPosition = picture;
    option.decorationSize = QSize(32, 32);
    return option;
}

int main(int argc, char** argv)
{
    const int frame = argc > 1 ? atoi(argv[1]) : 1;
    const QString folder = QString::fromLocal8Bit(qgetenv("XDG_CONFIG_HOME")) + "/Kvantum";
    QDir().mkpath(folder + "/Test");
    QFile choice(folder + "/kvantum.kvconfig"), theme(folder + "/Test/Test.kvconfig");
    if (!choice.open(QIODevice::WriteOnly) || !theme.open(QIODevice::WriteOnly))
        return 2;
    choice.write("[General]\ntheme=Test\n");
    theme.write(QString::fromLatin1(config).arg(frame).toLatin1());
    choice.close();
    theme.close();

    QApplication app(argc, argv);
    QStyle* style = QStyleFactory::create("kvantum");
    if (!style)
    {
        std::printf("[measured-items] result=FAIL no kvantum style\n");
        return 2;
    }
    const int margin = style->pixelMetric(QStyle::PM_FocusFrameHMargin);
    expect("theme_margin", margin, margin, frame + 2, margin == frame + 2);
    for (const Qt::Alignment side : {Qt::AlignLeft, Qt::AlignRight})
        for (const QString& text : {QStringLiteral("16 items"), QStringLiteral("31.10.2026 at 22:25"), QStringLiteral("0 B")})
        {
            QStyleOptionViewItem option = item(text, side, QStyleOptionViewItem::Left);
            const int words = option.fontMetrics.size(0, text).width();
            const QSize plain = style->sizeFromContents(QStyle::CT_ItemViewItem, &option, QSize());
            expect("style_measures", margin, plain.width(), words + 2 * (margin + 1), qAbs(plain.width() - words - 2 * (margin + 1)) <= 1);

            const QSize own(words + 2 * margin, option.fontMetrics.height());
            option.rect = QRect(QPoint(0, 0), style->sizeFromContents(QStyle::CT_ItemViewItem, &option, own));
            const int room = style->subElementRect(QStyle::SE_ItemViewItemText, &option).width() - 2 * margin;
            expect("delegate_measures", margin, room, words, room >= words && room <= words + 2);
        }
    // under a picture the text wraps in the width the view gives, so nothing is added there
    QStyleOptionViewItem below = item(QStringLiteral("page.html"), Qt::AlignHCenter, QStyleOptionViewItem::Top);
    const int alone = style->sizeFromContents(QStyle::CT_ItemViewItem, &below, QSize()).width();
    const int measured = style->sizeFromContents(QStyle::CT_ItemViewItem, &below, QSize(80, 60)).width();
    expect("picture_on_top", margin, measured, alone, measured == alone);
    std::printf("[measured-items] result=%s failures=%d\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
