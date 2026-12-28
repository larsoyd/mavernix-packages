// draws button labels through the built style and reads the smooth text's pixels back
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFontMetricsF>
#include <QImage>
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPicture>
#include <QLabel>
#include <QPushButton>
#include <QRawFont>
#include <QStyle>
#include <QStyleFactory>
#include <QToolButton>
#include <cmath>
#include <cstdio>

// tool buttons ask for smooth text and push buttons do not, so each case has its control
static const char* theme = R"([%General]
author=test
[PanelButtonTool]
text.smooth=true
text.smooth.thin=toggle
text.toggle.color=#ffffff
text.normal.color=#800000
text.normal.bottom.color=#000080
text.shadow=true
text.shadow.color=#ffffff
text.shadow.xshift=0
text.shadow.yshift=2
text.shadow.depth=1
)";

static int fails = 0;

static void report(const char* name, bool ok, const QString& values)
{
    std::printf("[smooth] case=%s %s result=%s\n", name, qPrintable(values), ok ? "PASS" : "FAIL");
    fails += !ok;
}

// SMOOTH_DUMP names a folder for each case's picture
static QImage drawn(QWidget* widget, qreal ratio, QColor under, const char* name)
{
    QImage image(widget->size() * ratio, QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(ratio);
    image.fill(under);
    widget->render(&image, QPoint(), QRegion(), QWidget::DrawChildren);
    const QString dump = qEnvironmentVariable("SMOOTH_DUMP");
    if (!dump.isEmpty())
        image.save(dump + QLatin1Char('/') + QLatin1String(name) + QStringLiteral(".png"));
    return image;
}

static int spread(QRgb pixel)
{
    return qMax(qRed(pixel), qMax(qGreen(pixel), qBlue(pixel))) - qMin(qRed(pixel), qMin(qGreen(pixel), qBlue(pixel)));
}

// the same widget in the same state with no label, as what lies under the letters
static QImage bare(QAbstractButton* button, qreal ratio, QColor under)
{
    const QString text = button->text();
    button->setText(QString());
    const QImage image = drawn(button, ratio, under, "bare");
    button->setText(text);
    return image;
}

static int distance(QRgb a, QRgb b)
{
    return qAbs(qRed(a) - qRed(b)) + qAbs(qGreen(a) - qGreen(b)) + qAbs(qBlue(a) - qBlue(b));
}

// label pixels whose channels disagree, which only per channel filtering makes from black or white text
static int tinted(const QImage& image, const QImage& under)
{
    int count = 0;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
            count += image.pixel(x, y) != under.pixel(x, y) && spread(image.pixel(x, y)) > 24;
    return count;
}

// how far the label takes the picture from what is under it, in whole pixels of full contrast
static double ink(const QImage& image, const QImage& under)
{
    double sum = 0;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
            sum += qAbs(qGreen(image.pixel(x, y)) - qGreen(under.pixel(x, y))) / 255.0;
    return sum;
}

// the column where the label covers the most rows, and the first and last of them
struct Stem
{
    int column = -1, first = -1, last = -1;
};

static Stem stemOf(const QImage& image, const QImage& under)
{
    Stem stem;
    int most = 0;
    for (int x = 0; x < image.width(); ++x)
    {
        int rows = 0;
        for (int y = 0; y < image.height(); ++y)
            rows += distance(image.pixel(x, y), under.pixel(x, y)) > 150;
        if (rows > most)
            stem.column = x, most = rows;
    }
    for (int y = 0; stem.column >= 0 && y < image.height(); ++y)
        if (distance(image.pixel(stem.column, y), under.pixel(stem.column, y)) > 150)
            stem.last = y, stem.first = stem.first < 0 ? y : stem.first;
    return stem;
}

// how much of a pixel white text covers in one channel, from that channel mixed in gamma 2 with what was under it
static double covered(QRgb pixel, QRgb under, int shift = 8)
{
    const double mixed = std::pow(((pixel >> shift) & 255) / 255.0, 2), was = std::pow(((under >> shift) & 255) / 255.0, 2);
    return (mixed - was) / (1 - was);
}

// the width of the letter's stem halfway up
static double stemWidth(const QImage& image, const QImage& under, const Stem& stem)
{
    const int row = (stem.first + stem.last) / 2;
    double width = 0;
    for (int x = 0; x < image.width(); ++x)
        if (image.pixel(x, row) != under.pixel(x, row))
            width += covered(image.pixel(x, row), under.pixel(x, row));
    return width;
}

// where the stem's middle is on that row, by the same weights, as the mean of the three channels
static double stemMiddle(const QImage& image, const QImage& under, const Stem& stem)
{
    const int row = (stem.first + stem.last) / 2;
    double middles = 0;
    for (const int shift : {16, 8, 0})
    {
        double sum = 0, weights = 0;
        for (int x = 0; x < image.width(); ++x)
        {
            if (image.pixel(x, row) == under.pixel(x, row))
                continue;
            const double weight = covered(image.pixel(x, row), under.pixel(x, row), shift);
            sum += (x + 0.5) * weight, weights += weight;
        }
        middles += sum / weights;
    }
    return middles / 3;
}

// the stem's width from the font's own outline, drawn eight times larger, and its middle from the pen
struct OutlineStem
{
    double width = -1, middle = 0;
};

static OutlineStem outlineStem(const QFont& font, qreal pixels)
{
    QFont plain(font);
    plain.setHintingPreference(QFont::PreferNoHinting);
    plain.setPixelSize(2048);
    const QRawFont raw = QRawFont::fromFont(plain);
    const auto glyphs = raw.glyphIndexesForString(QStringLiteral("I"));
    if (glyphs.isEmpty())
        return {};
    const QPainterPath outline = raw.pathForGlyph(glyphs.first());
    const QRectF box = outline.boundingRect();
    const double scale = pixels / 2048 * 8;
    QImage sheet(int(box.width() * scale) + 4, 1, QImage::Format_Grayscale8);
    sheet.fill(0);
    QPainter painter(&sheet);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(2 - box.left() * scale, 0.5 - box.center().y() * scale);
    painter.scale(scale, scale);
    painter.fillPath(outline, Qt::white);
    painter.end();
    double width = 0, sum = 0;
    for (int x = 0; x < sheet.width(); ++x)
    {
        width += sheet.constScanLine(0)[x] / 255.0;
        sum += (x + 0.5 - 2) * sheet.constScanLine(0)[x] / 255.0;
    }
    return {width / 8, (sum / width + box.left() * scale) / 8};
}

static bool near(QRgb pixel, QColor want)
{
    return qAbs(qRed(pixel) - want.red()) < 45 && qAbs(qGreen(pixel) - want.green()) < 45 && qAbs(qBlue(pixel) - want.blue()) < 45;
}

int main(int argc, char** argv)
{
    const QString config = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (config.isEmpty() || !config.startsWith(QDir::tempPath()))
    {
        std::printf("[smooth] result=refused reason=config_home_not_private value=%s\n", qPrintable(config));
        return 2;
    }
    QDir(config).mkpath(QStringLiteral("Kvantum/Smooth"));
    QFile file(config + QStringLiteral("/Kvantum/Smooth/Smooth.kvconfig"));
    QFile choice(config + QStringLiteral("/Kvantum/kvantum.kvconfig"));
    if (!file.open(QIODevice::WriteOnly) || !choice.open(QIODevice::WriteOnly))
    {
        std::printf("[smooth] result=refused reason=config_not_written dir=%s\n", qPrintable(config));
        return 2;
    }
    file.write(theme);
    file.close();
    choice.write("[General]\ntheme=Smooth\n");
    choice.close();
    // the same theme with every plain label smooth, for a second style beside the first
    QDir(config).mkpath(QStringLiteral("Kvantum/SmoothItems"));
    QFile items(config + QStringLiteral("/Kvantum/SmoothItems/SmoothItems.kvconfig"));
    if (!items.open(QIODevice::WriteOnly))
    {
        std::printf("[smooth] result=refused reason=config_not_written dir=%s\n", qPrintable(config));
        return 2;
    }
    items.write(QByteArray(theme).replace("author=test", "author=test\nsmooth_item_text=true"));
    items.close();

    QApplication app(argc, argv);
    QStyle* style = QStyleFactory::create(QStringLiteral("kvantum"));
    if (!style)
    {
        std::printf("[smooth] result=refused reason=no_kvantum_style plugins=%s\n",
            qPrintable(qEnvironmentVariable("QT_PLUGIN_PATH")));
        return 2;
    }
    app.setStyle(style);
    QFont font = app.font();
    font.setPixelSize(48);
    app.setFont(font);

    // a lone button with a panel takes the theme's colours
    QWidget window;
    auto* button = new QToolButton(&window);
    button->setText(QStringLiteral("I"));
    button->setAutoRaise(false);
    button->resize(120, 120);
    window.setGeometry(400, 400, 300, 300);
    window.show();
    // a lone raised button has no panel and takes its colour from the palette
    auto flat = [&](QWidget& parent, QColor text) {
        QPalette palette = parent.palette();
        palette.setColor(QPalette::WindowText, text);
        palette.setColor(QPalette::ButtonText, text);
        parent.setPalette(palette);
        auto* raised = new QToolButton(&parent);
        raised->setText(QStringLiteral("I"));
        raised->setAutoRaise(true);
        raised->resize(120, 120);
        parent.setGeometry(400, 400, 300, 300);
        parent.show();
        return raised;
    };
    QWidget darkWindow, lightWindow;
    QToolButton* darkText = flat(darkWindow, Qt::black);
    QToolButton* lightText = flat(lightWindow, Qt::white);
    // a flat push button takes the same colour, and its text is the painter's own
    auto* stockText = new QPushButton(QStringLiteral("I"), &darkWindow);
    stockText->setFlat(true);
    stockText->setGeometry(140, 0, 120, 120);
    stockText->show();
    for (int i = 0; i < 20; ++i)
        app.processEvents();

    const QColor grey(128, 128, 128), white(255, 255, 255), black(0, 0, 0);

    // the fill runs from the top colour to the bottom one, over a shadow two rows lower
    QImage image = drawn(button, 1, grey, "gradient");
    Stem stem = stemOf(image, bare(button, 1, grey));
    bool ok = stem.column >= 0 && stem.last - stem.first > 20;
    const QRgb top = ok ? image.pixel(stem.column, stem.first + 2) : 0;
    const QRgb bottom = ok ? image.pixel(stem.column, stem.last - 3) : 0;
    const QRgb below = ok ? image.pixel(stem.column, stem.last) : 0;
    report("gradient", ok && near(top, QColor("#800000")) && near(bottom, QColor("#000080")),
        QStringLiteral("rows=%1 top=%2 bottom=%3").arg(stem.last - stem.first).arg(QColor(top).name(), QColor(bottom).name()));
    report("shadow", ok && near(below, white), QStringLiteral("below=%1 want=#ffffff").arg(QColor(below).name()));

    // the shadow falls as far as the picture's scale says
    auto shadowRows = [&](qreal ratio) {
        const QImage scaled = drawn(button, ratio, grey, "shadow_scaled");
        const Stem under = stemOf(scaled, bare(button, ratio, grey));
        int rows = 0;
        for (int y = under.last; under.column >= 0 && y >= under.first && near(scaled.pixel(under.column, y), white); --y)
            ++rows;
        return rows;
    };
    const int once = shadowRows(1), twice = shadowRows(2);
    report("shadow_scaled", once == 2 && twice == 4, QStringLiteral("rows=%1 rows_at_2=%2 want=2,4").arg(once).arg(twice));

    // black text takes a tint at its edges
    const QImage paper = bare(darkText, 1, white);
    image = drawn(darkText, 1, white, "tint");
    const int smooth = tinted(image, paper);
    const double smoothInk = ink(image, paper);
    report("tint", smooth > 40 && smoothInk > 100,
        QStringLiteral("tinted=%1 ink=%2").arg(smooth).arg(smoothInk, 0, 'f', 1));

    // letters kept from one paint to the next belong to their own words and face
    darkText->setText(QStringLiteral("II"));
    const double pair = ink(drawn(darkText, 1, white, "kept_pair"), paper);
    darkText->setText(QStringLiteral("I"));
    QFont heavy(font);
    heavy.setBold(true);
    darkText->setFont(heavy);
    const double bold = ink(drawn(darkText, 1, white, "kept_bold"), paper);
    darkText->setFont(font);
    const double again = ink(drawn(darkText, 1, white, "kept_again"), paper);
    report("kept", qAbs(pair - 2 * smoothInk) < 0.1 * smoothInk && bold > 1.2 * smoothInk && again == smoothInk,
        QStringLiteral("pair=%1 bold=%2 again=%3 one=%4").arg(pair, 0, 'f', 1).arg(bold, 0, 'f', 1).arg(again, 0, 'f', 1).arg(smoothInk, 0, 'f', 1));

    // a label that runs off the picture's left and top keeps the part that is left where it was
    QImage cut(60, 70, QImage::Format_ARGB32_Premultiplied);
    cut.fill(white);
    darkText->render(&cut, QPoint(-60, -50), QRegion(), QWidget::DrawChildren);
    int moved = 0, inked = 0;
    for (int y = 0; y < cut.height(); ++y)
        for (int x = 0; x < cut.width(); ++x)
        {
            moved += cut.pixel(x, y) != image.pixel(x + 60, y + 50);
            inked += cut.pixel(x, y) != white.rgb();
        }
    report("cut", moved == 0 && inked > 20, QStringLiteral("differing=%1 inked=%2").arg(moved).arg(inked));

    // the painter's own text, which every control below must equal
    QImage blank(120, 120, QImage::Format_ARGB32_Premultiplied);
    blank.fill(white);
    QImage own(blank);
    {
        QPainter painter(&own);
        painter.setFont(font);
        painter.setPen(black);
        painter.drawText(own.rect(), Qt::AlignCenter, QStringLiteral("I"));
    }
    const int ownTint = tinted(own, blank);
    const double ownInk = ink(own, blank);
    auto same = [&](const char* name, const QImage& picture, const QImage& under) {
        const int tint = tinted(picture, under);
        const double weight = ink(picture, under);
        const bool tells = qAbs(smoothInk - ownInk) > 0.05 * ownInk;
        report(name, tells && tint == ownTint && qAbs(weight - ownInk) < 0.02 * ownInk,
            QStringLiteral("tinted=%1 ink=%2 want_tinted=%3 want_ink=%4 smooth_ink=%5")
                .arg(tint).arg(weight, 0, 'f', 1).arg(ownTint).arg(ownInk, 0, 'f', 1).arg(smoothInk, 0, 'f', 1));
    };

    // a label that does not ask stays as it was
    same("off", drawn(stockText, 1, white, "off"), bare(stockText, 1, white));

    // text a widget hands to the style is smooth when the theme asks for it, as a plain label's is
    QFile choose(config + QStringLiteral("/Kvantum/kvantum.kvconfig"));
    if (!choose.open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        std::printf("[smooth] result=refused reason=config_not_written dir=%s\n", qPrintable(config));
        return 2;
    }
    choose.write("[General]\ntheme=SmoothItems\n");
    choose.close();
    QStyle* itemStyle = QStyleFactory::create(QStringLiteral("kvantum"));
    QWidget page;
    QPalette plain = page.palette();
    plain.setColor(QPalette::WindowText, black);
    plain.setColor(QPalette::Disabled, QPalette::WindowText, QColor(128, 128, 128));
    page.setPalette(plain);
    auto label = [&](const QString& text, QStyle* with) {
        auto* made = new QLabel(text, &page);
        made->setAlignment(Qt::AlignCenter);
        made->setFont(font);
        made->resize(120, 120);
        if (with)
            made->setStyle(with);
        return made;
    };
    QLabel* item = label(QStringLiteral("I"), itemStyle);
    QLabel* itemOff = label(QStringLiteral("I"), nullptr);
    page.setGeometry(400, 400, 300, 300);
    page.show();
    for (int i = 0; i < 20; ++i)
        app.processEvents();
    image = drawn(item, 1, white, "item");
    report("item", itemStyle && tinted(image, blank) > 40 && qAbs(ink(image, blank) - smoothInk) < 0.02 * smoothInk,
        QStringLiteral("tinted=%1 ink=%2 want_ink=%3").arg(tinted(image, blank)).arg(ink(image, blank), 0, 'f', 1).arg(smoothInk, 0, 'f', 1));
    same("item_off", drawn(itemOff, 1, white, "item_off"), blank);

    // a switched off label is smooth in the palette's own grey
    item->setEnabled(false);
    image = drawn(item, 1, white, "item_disabled");
    int darkest = 255;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
            darkest = qMin(darkest, qGreen(image.pixel(x, y)));
    report("item_disabled", tinted(image, blank) > 40 && qAbs(darkest - 128) < 6,
        QStringLiteral("tinted=%1 darkest=%2 want=128").arg(tinted(image, blank)).arg(darkest));
    item->setEnabled(true);

    // text asked for without a role takes the painter's own pen
    QImage penned(blank);
    {
        QPainter painter(&penned);
        painter.setFont(font);
        painter.setPen(QColor(64, 64, 64));
        itemStyle->drawItemText(&painter, penned.rect(), Qt::AlignCenter, plain, true, QStringLiteral("I"), QPalette::NoRole);
    }
    darkest = 255;
    for (int y = 0; y < penned.height(); ++y)
        for (int x = 0; x < penned.width(); ++x)
            darkest = qMin(darkest, qGreen(penned.pixel(x, y)));
    report("item_pen", tinted(penned, blank) > 40 && qAbs(darkest - 64) < 6,
        QStringLiteral("tinted=%1 darkest=%2 want=64").arg(tinted(penned, blank)).arg(darkest));

    // a picture from a colour font has no outline to smooth, so its label is drawn as a style without smoothing draws it
    // a space has no outline either and its label stays smooth
    auto worded = [&](QStyle* with, const QString& words) {
        QImage out(blank);
        QPainter painter(&out);
        painter.setFont(font);
        with->drawItemText(&painter, out.rect(), Qt::AlignCenter, plain, true, words, QPalette::WindowText);
        return out;
    };
    const QString face = QStringLiteral("\U0001FAE0I");
    const QImage stock = worded(style, face);
    const QImage faced = worded(itemStyle, face);
    int vivid = 0, apart = 0;
    for (int y = 0; y < faced.height(); ++y)
        for (int x = 0; x < faced.width(); ++x)
        {
            vivid += spread(faced.pixel(x, y)) > 100;
            apart += faced.pixel(x, y) != stock.pixel(x, y);
        }
    const QImage spaced = worded(itemStyle, QStringLiteral("I I"));
    report("item_picture", vivid > 500 && apart == 0 && tinted(spaced, blank) > 40,
        QStringLiteral("vivid=%1 want>500 differing_from_stock=%2 want=0 spaced_tinted=%3 want>40")
            .arg(vivid).arg(apart).arg(tinted(spaced, blank)));

    // a patterned brush is not one colour, so its text stays the painter's own
    QPalette dotted(plain);
    dotted.setBrush(QPalette::WindowText, QBrush(black, Qt::Dense4Pattern));
    QImage patterned(blank);
    {
        QPainter painter(&patterned);
        painter.setFont(font);
        itemStyle->drawItemText(&painter, patterned.rect(), Qt::AlignCenter, dotted, true, QStringLiteral("I"), QPalette::WindowText);
    }
    report("item_pattern", tinted(patterned, blank) == 0 && ink(patterned, blank) > 20 && ink(patterned, blank) < 0.8 * ownInk,
        QStringLiteral("tinted=%1 ink=%2 solid_ink=%3").arg(tinted(patterned, blank)).arg(ink(patterned, blank), 0, 'f', 1).arg(ownInk, 0, 'f', 1));

    // text on more than one line stays the painter's own
    QImage tall(120, 240, QImage::Format_ARGB32_Premultiplied);
    tall.fill(white);
    item->resize(120, 240);
    item->setText(QStringLiteral("I\nI"));
    image = drawn(item, 1, white, "item_lines");
    report("item_lines", tinted(image, tall) == ownTint && qAbs(ink(image, tall) - 2 * ownInk) < 0.04 * ownInk,
        QStringLiteral("tinted=%1 ink=%2 want_tinted=%3 want_ink=%4").arg(tinted(image, tall)).arg(ink(image, tall), 0, 'f', 1).arg(ownTint).arg(2 * ownInk, 0, 'f', 1));
    item->setText(QStringLiteral("I I"));
    item->setWordWrap(true);
    item->resize(40, 240);
    QImage narrow(40, 240, QImage::Format_ARGB32_Premultiplied);
    narrow.fill(white);
    image = drawn(item, 1, white, "item_wrapped");
    report("item_wrapped", tinted(image, narrow) == ownTint && qAbs(ink(image, narrow) - 2 * ownInk) < 0.04 * ownInk,
        QStringLiteral("tinted=%1 ink=%2 want_tinted=%3 want_ink=%4").arg(tinted(image, narrow)).arg(ink(image, narrow), 0, 'f', 1).arg(ownTint).arg(2 * ownInk, 0, 'f', 1));

    // a target that cannot be read back gets the painter's own text
    auto recorded = [&](const char* name) {
        QPicture picture;
        darkText->render(&picture, QPoint(), QRegion(), QWidget::DrawChildren);
        QImage played(blank);
        QPainter painter(&played);
        picture.play(&painter);
        painter.end();
        const QString dump = qEnvironmentVariable("SMOOTH_DUMP");
        if (!dump.isEmpty())
            played.save(dump + QLatin1Char('/') + QLatin1String(name) + QStringLiteral(".png"));
        return played;
    };
    const QImage withText = recorded("picture");
    darkText->setText(QString());
    const QImage withoutText = recorded("picture_bare");
    darkText->setText(QStringLiteral("I"));
    same("picture", withText, withoutText);

    // so does a turned painter, whose text stands on its side
    QImage turned(blank);
    {
        QPainter painter(&turned);
        painter.translate(120, 0);
        painter.rotate(90);
        darkText->render(&painter, QPoint(), QRegion(), QWidget::DrawChildren);
    }
    int left = 120, right = -1, upper = 120, lower = -1;
    for (int y = 0; y < 120; ++y)
        for (int x = 0; x < 120; ++x)
            if (qGreen(turned.pixel(x, y)) < 128)
                left = qMin(left, x), right = qMax(right, x), upper = qMin(upper, y), lower = qMax(lower, y);
    report("turned", right - left > 20 && right - left > 1.5 * (lower - upper),
        QStringLiteral("wide=%1 tall=%2").arg(right - left + 1).arg(lower - upper + 1));

    // a scale between whole ones is still one pixel of the picture to one of the screen, so its letters are tinted too
    for (const qreal ratio : {1.5, 0.75})
    {
        const QImage scaledImage = drawn(darkText, ratio, white, ratio > 1 ? "tint_scaled" : "tint_small");
        const int scaled = tinted(scaledImage, bare(darkText, ratio, white));
        const double scaledInk = ink(scaledImage, bare(darkText, ratio, white));
        report(ratio > 1 ? "tint_scaled" : "tint_small", scaled > 40 && scaledInk > smoothInk * ratio * ratio * 0.9,
            QStringLiteral("tinted=%1 ink=%2 ratio=%3").arg(scaled).arg(scaledInk, 0, 'f', 1).arg(ratio));
    }

    // a mnemonic mark is not drawn, and while Alt is down its letter gets a line under it
    darkText->setText(QStringLiteral("&I"));
    const double marked = ink(drawn(darkText, 1, white, "mnemonic"), paper);
    QKeyEvent altDown(QEvent::KeyPress, Qt::Key_Alt, Qt::AltModifier), altUp(QEvent::KeyRelease, Qt::Key_Alt, Qt::NoModifier);
    QApplication::sendEvent(darkText, &altDown);
    const double underlined = ink(drawn(darkText, 1, white, "underline"), paper) - smoothInk;
    QApplication::sendEvent(darkText, &altUp);
    darkText->setText(QStringLiteral("I"));
    const QFontMetricsF metrics(font);
    const double line = metrics.horizontalAdvance(QStringLiteral("I")) * qMax(1.0, std::round(metrics.lineWidth()));
    report("mnemonic", qAbs(marked - smoothInk) < 0.01 * smoothInk,
        QStringLiteral("ink=%1 want=%2").arg(marked, 0, 'f', 1).arg(smoothInk, 0, 'f', 1));
    report("underline", underlined > 0.7 * line && underlined < 1.4 * line,
        QStringLiteral("line_ink=%1 want=%2").arg(underlined, 0, 'f', 1).arg(line, 0, 'f', 1));

    // a see through colour mixes in by its alpha
    const QPalette solid = darkWindow.palette();
    QPalette faint = solid;
    faint.setColor(QPalette::WindowText, QColor(0, 0, 0, 128));
    faint.setColor(QPalette::ButtonText, QColor(0, 0, 0, 128));
    darkWindow.setPalette(faint);
    const double faintInk = ink(drawn(darkText, 1, white, "alpha"), paper);
    darkWindow.setPalette(solid);
    report("alpha", qAbs(faintInk - smoothInk * 128 / 255) < 0.03 * smoothInk,
        QStringLiteral("ink=%1 want=%2").arg(faintInk, 0, 'f', 1).arg(smoothInk * 128 / 255, 0, 'f', 1));

    // small letters are mostly edges: light on dark comes out bolder than dark on light
    QFont small(font);
    small.setPixelSize(12);
    darkText->setFont(small);
    lightText->setFont(small);
    darkText->setText(QStringLiteral("minimum"));
    lightText->setText(QStringLiteral("minimum"));
    const double dark = ink(drawn(darkText, 1.5, white, "gamma_dark"), bare(darkText, 1.5, white));
    const double light = ink(drawn(lightText, 1.5, black, "gamma_light"), bare(lightText, 1.5, black));
    report("gamma", dark > 20 && light / dark > 1.25 && light / dark < 2.2,
        QStringLiteral("dark=%1 light=%2 ratio=%3").arg(dark, 0, 'f', 1).arg(light, 0, 'f', 1).arg(light / dark, 0, 'f', 3));

    // stems are wider than the font's outline by the same step on each side, 0.3 pixels at this size
    lightText->setFont(font);
    lightText->setText(QStringLiteral("I"));
    image = drawn(lightText, 1.5, black, "stem");
    const QImage night = bare(lightText, 1.5, black);
    stem = stemOf(image, night);
    const double measured = stem.column >= 0 ? stemWidth(image, night, stem) : -1;
    const OutlineStem outline = outlineStem(font, 72);
    report("stem", outline.width > 2 && qAbs(measured - outline.width - 0.6) < 0.05,
        QStringLiteral("width=%1 outline=%2 grown=%3 want=0.600")
            .arg(measured, 0, 'f', 3).arg(outline.width, 0, 'f', 3).arg(measured - outline.width, 0, 'f', 3));

    // a state the theme lists as thin keeps the outline's own stems, still filtered per channel
    lightText->setCheckable(true);
    lightText->setChecked(true);
    const QImage thinImage = drawn(lightText, 1.5, black, "thin");
    const QImage thinNight = bare(lightText, 1.5, black);
    const Stem thinStem = stemOf(thinImage, thinNight);
    const double thin = thinStem.column >= 0 ? stemWidth(thinImage, thinNight, thinStem) : -1;
    report("thin", outline.width > 2 && qAbs(thin - outline.width) < 0.05 && tinted(thinImage, thinNight) > 40,
        QStringLiteral("width=%1 outline=%2 grown=%3 want=0.000 tinted=%4")
            .arg(thin, 0, 'f', 3).arg(outline.width, 0, 'f', 3).arg(thin - outline.width, 0, 'f', 3).arg(tinted(thinImage, thinNight)));
    lightText->setChecked(false);
    lightText->setCheckable(false);

    // the pen starts on a whole pixel and the letters sit an eighth of a pixel right of it,
    // less the 0.114 of a pixel that the three channels' filters lean left by
    const double middle = stem.column >= 0 ? stemMiddle(image, night, stem) : -1;
    const double from = middle - outline.middle + 0.5;
    const double shift = from - std::floor(from) - 0.5;
    report("shift", outline.width > 2 && qAbs(shift - (0.125 - 0.114)) < 0.04,
        QStringLiteral("middle=%1 outline=%2 shift=%3 want=0.011")
            .arg(middle, 0, 'f', 3).arg(outline.middle, 0, 'f', 3).arg(shift, 0, 'f', 3));

    // at text sizes the top of a small letter is a whole row, never a half covered one
    lightText->setText(QStringLiteral("o"));
    int weakest = 255, weakestSize = 0;
    for (int size = 9; size <= 16; ++size)
    {
        QFont text(font);
        text.setPixelSize(size);
        lightText->setFont(text);
        image = drawn(lightText, 1, black, "fit");
        const QImage dusk = bare(lightText, 1, black);
        int strongest = 0;
        for (int y = 0; y < image.height() && strongest == 0; ++y)
            for (int x = 0; x < image.width(); ++x)
                if (image.pixel(x, y) != dusk.pixel(x, y) && qGreen(image.pixel(x, y)) > 128)
                    strongest = qMax(strongest, qGreen(image.pixel(x, y)));
        std::printf("[smooth] fit size=%d top_row=%d\n", size, strongest);
        if (strongest < weakest)
            weakest = strongest, weakestSize = size;
    }
    report("fit", weakest >= 225, QStringLiteral("weakest=%1 size=%2 want>=225").arg(weakest).arg(weakestSize));

    std::printf("[smooth] result=%s failures=%d\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
