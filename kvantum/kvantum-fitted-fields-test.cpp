// focus rings fit the field they go round, pop-up labels end before their arrow and text stays in its box
#include <QApplication>
#include <QBoxLayout>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QStyleFactory>
#include <QTableWidget>
#include <cstdio>

static const char* config = R"([%General]
author=test
text_focus_ring=3
spin_stepper_width=19
spin_stepper_height=27
inline_spin_indicators=false
vertical_spin_indicators=false
combo_focus_rect=false
smooth_item_text=true
animate_states=false
[PanelButtonCommand]
frame=false
interior=true
interior.element=button
text.smooth=true
text.normal.color=#000000
text.focus.color=#000000
text.press.color=#000000
text.toggle.color=#000000
[LineEdit]
frame=true
frame.element=field
interior=true
interior.element=field
frame.top=3
frame.bottom=1
frame.left=2
frame.right=2
text.margin.top=2
text.margin.bottom=2
text.margin.left=2
text.margin.right=2
[ComboBox]
inherits=PanelButtonCommand
frame=true
frame.element=popup
interior.element=popup
frame.top=3
frame.right=13
frame.bottom=3
frame.left=4
text.margin=true
text.margin.top=0
text.margin.bottom=0
text.margin.left=7
text.margin.right=0
indicator.element=none
[CheckBox]
inherits=PanelButtonCommand
interior.element=checkbox
)";

static const QColor ring_colour(0xff, 0x00, 0xff);

static QByteArray picture()
{
    QByteArray svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"2000\" height=\"40\">\n";
    int x = 0;
    const auto add = [&](const QString& id, const char* fill) {
        svg += QStringLiteral("<rect id=\"%1\" x=\"%2\" y=\"0\" width=\"20\" height=\"20\" fill=\"%3\"/>\n")
            .arg(id).arg(x += 30).arg(QLatin1String(fill)).toUtf8();
    };
    const char* sides[] = {"-top", "-bottom", "-left", "-right", "-topleft", "-topright", "-bottomleft", "-bottomright"};
    for (const char* side : sides)
    {
        add(QLatin1String("textfocusring-normal") + QLatin1String(side), "#ff00ff");
        add(QLatin1String("field-normal") + QLatin1String(side), "#00a0a0");
        add(QLatin1String("popup-normal") + QLatin1String(side), "#e0e0e0");
    }
    add(QStringLiteral("field-normal"), "#ffffff");
    add(QStringLiteral("popup-normal"), "#e0e0e0");
    add(QStringLiteral("button-normal"), "#e0e0e0");
    add(QStringLiteral("checkbox-normal"), "#808080");
    add(QStringLiteral("stepper-up-normal"), "#00a000");
    add(QStringLiteral("stepper-down-normal"), "#a05000");
    return svg + "</svg>\n";
}

static int fails = 0;

static void expect(const char* name, bool ok, const QString& detail)
{
    std::printf("[fitted-fields] case=%s %s result=%s\n", name, qPrintable(detail), ok ? "PASS" : "FAIL");
    fails += !ok;
}

static void settle(int ms)
{
    QElapsedTimer clock;
    clock.start();
    while (clock.elapsed() < ms)
        QApplication::processEvents(QEventLoop::AllEvents, 10);
}

static QImage grabbed(QWidget* widget, const char* name)
{
    const QImage image = widget->grab().toImage().convertToFormat(QImage::Format_RGB32);
    const QString dump = qEnvironmentVariable("FITTED_DUMP");
    if (!dump.isEmpty())
        image.save(dump + QLatin1Char('/') + QLatin1String(name) + QStringLiteral(".png"));
    return image;
}

static int ringPixels(const QImage& image, const QRect& area)
{
    int count = 0;
    const QRect box = area & image.rect();
    for (int y = box.top(); y <= box.bottom(); ++y)
        for (int x = box.left(); x <= box.right(); ++x)
            count += image.pixelColor(x, y) == ring_colour;
    return count;
}

// how much of each 3 px band outside the box is ring, top right bottom left
static QString bands(const QImage& image, const QRect& box)
{
    const QRect sides[] = {QRect(box.left(), box.top() - 3, box.width(), 3), QRect(box.right() + 1, box.top(), 3, box.height()),
                           QRect(box.left(), box.bottom() + 1, box.width(), 3), QRect(box.left() - 3, box.top(), 3, box.height())};
    QStringList seen;
    for (const QRect& side : sides)
        seen << QString::number(100 * ringPixels(image, side) / (side.width() * side.height()));
    return seen.join(QLatin1Char(','));
}

static const QString whole_ring = QStringLiteral("100,100,100,100");

static QRect inWindow(const QWidget* widget)
{
    return QRect(widget->mapTo(widget->window(), QPoint(0, 0)), widget->size());
}

// dark pixels of a label drawn on light ground
static QRect ink(const QImage& image, const QRect& area)
{
    QRect box;
    for (int y = area.top(); y <= area.bottom(); ++y)
        for (int x = area.left(); x <= area.right(); ++x)
            if (qGray(image.pixel(x, y)) < 0x90)
                box |= QRect(x, y, 1, 1);
    return box;
}

int main(int argc, char** argv)
{
    const QString home = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (home.isEmpty() || !home.startsWith(QDir::tempPath()))
    {
        std::printf("[fitted-fields] result=refused reason=config_home_not_private value=%s\n", qPrintable(home));
        return 2;
    }
    QDir(home).mkpath(QStringLiteral("Kvantum/Fit"));
    const QPair<QString, QByteArray> files[] = {{QStringLiteral("/Kvantum/Fit/Fit.kvconfig"), config},
                                                {QStringLiteral("/Kvantum/Fit/Fit.svg"), picture()},
                                                {QStringLiteral("/Kvantum/kvantum.kvconfig"), "[General]\ntheme=Fit\n"}};
    for (const auto& file : files)
    {
        QFile out(home + file.first);
        if (!out.open(QIODevice::WriteOnly) || out.write(file.second) != file.second.size())
        {
            std::printf("[fitted-fields] result=refused reason=config_not_written file=%s\n", qPrintable(file.first));
            return 2;
        }
    }

    QApplication app(argc, argv);
    QStyle* style = QStyleFactory::create(QStringLiteral("kvantum"));
    if (!style)
    {
        std::printf("[fitted-fields] result=refused reason=no_style\n");
        return 2;
    }
    app.setStyle(style);
    QFont interface = app.font();
    interface.setPixelSize(13);
    app.setFont(interface);

    QWidget window;
    window.resize(420, 420);
    // no margins, as the rows of a settings pane have none
    auto* holder = new QWidget(&window);
    holder->setGeometry(40, 30, 200, 120);
    auto* field = new QLineEdit(holder);
    field->setGeometry(0, 0, 120, field->sizeHint().height());
    auto* inner = new QLineEdit(holder);
    inner->setGeometry(20, 60, 120, field->height());
    auto* bare = new QLineEdit(&window);
    bare->setFrame(false);
    bare->setGeometry(40, 170, 120, 24);
    auto* own = new QLineEdit(&window);
    own->setStyleSheet(QStringLiteral("QLineEdit { background: transparent; border: none; }"));
    own->setAttribute(Qt::WA_MacShowFocusRect, false);
    own->setGeometry(200, 170, 120, 24);
    auto* chooser = new QComboBox(&window);
    chooser->setEditable(true);
    chooser->setGeometry(40, 340, 120, 24);
    auto* spin_holder = new QWidget(&window);
    spin_holder->setGeometry(40, 210, 200, 27);
    auto* spin = new QSpinBox(spin_holder);
    spin->setGeometry(0, 0, 80, 27);
    auto* box_holder = new QWidget(&window);
    box_holder->setGeometry(40, 260, 200, 20);
    auto* box = new QCheckBox(QStringLiteral("Box"), box_holder);
    box->setGeometry(0, 0, 100, 20);
    auto* area = new QScrollArea(&window);
    area->setGeometry(250, 210, 150, 120);
    area->setFrameShape(QFrame::NoFrame);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* sheet = new QWidget;
    sheet->resize(150, 400);
    auto* row = new QWidget(sheet);
    row->setGeometry(20, 60, 110, field->height());
    auto* scrolled = new QLineEdit(row);
    scrolled->setGeometry(0, 0, 100, field->height());
    area->setWidget(sheet);
    window.show();
    window.activateWindow();
    settle(150);

    const auto focused = [&](QWidget* widget, const char* name, Qt::FocusReason reason = Qt::MouseFocusReason) {
        widget->setFocus(reason);
        settle(60);
        return grabbed(widget->window(), name);
    };

    // a field with room round it has always had its ring
    QImage image = focused(inner, "inner");
    expect("ring_with_room", bands(image, inWindow(inner)) == whole_ring, QStringLiteral("sides=%1").arg(bands(image, inWindow(inner))));

    image = focused(field, "corner");
    expect("ring_at_holders_edge", bands(image, inWindow(field)) == whole_ring,
        QStringLiteral("sides=%1 want=%2").arg(bands(image, inWindow(field)), whole_ring));
    expect("ring_leaves_field", ringPixels(image, inWindow(field)) == 0,
        QStringLiteral("ring_inside=%1").arg(ringPixels(image, inWindow(field))));

    // the ring goes where its field goes
    holder->move(60, 50);
    settle(60);
    image = grabbed(&window, "moved");
    expect("ring_follows_holder", bands(image, inWindow(field)) == whole_ring,
        QStringLiteral("sides=%1").arg(bands(image, inWindow(field))));

    // the style gives a field without a frame its border, so the ring as well
    image = focused(bare, "bare");
    expect("ring_round_frameless_field", bands(image, inWindow(bare)) == whole_ring,
        QStringLiteral("sides=%1").arg(bands(image, inWindow(bare))));
    // a field that draws its own ring gets no second one
    image = focused(own, "own");
    expect("no_second_ring", own->hasFocus() && ringPixels(image, image.rect()) == 0,
        QStringLiteral("focus=%1 ring=%2 want=0").arg(own->hasFocus()).arg(ringPixels(image, image.rect())));
    image = focused(chooser, "chooser");
    expect("ring_round_editable_popup", bands(image, inWindow(chooser)) == whole_ring,
        QStringLiteral("sides=%1").arg(bands(image, inWindow(chooser))));

    image = focused(spin, "spin");
    const QRect edit = inWindow(spin->findChild<QLineEdit*>());
    expect("spin_ring_round_field", bands(image, edit) == whole_ring, QStringLiteral("sides=%1 want=%2").arg(bands(image, edit), whole_ring));
    const int beside = ringPixels(image, QRect(edit.right() + 4, 200, 60, 50));
    expect("spin_ring_leaves_stepper", beside == 0, QStringLiteral("ring_beside_stepper=%1 want=0").arg(beside));
    const QRect whole = inWindow(spin);
    const int above = edit.top() - whole.top();
    const int below = whole.bottom() - edit.bottom();
    expect("spin_field_as_tall_as_a_field", edit.height() == field->sizeHint().height() && qAbs(above - below) <= 1,
        QStringLiteral("height=%1 want=%2 above=%3 below=%4").arg(edit.height()).arg(field->sizeHint().height()).arg(above).arg(below));
    spin->setFixedHeight(40);
    settle(30);
    const int tall = spin->findChild<QLineEdit*>()->height();
    expect("tall_spin_keeps_its_height", tall == 40, QStringLiteral("height=%1 want=40").arg(tall));

    QTableWidget table(1, 1);
    auto* cell = new QSpinBox;
    table.setRowHeight(0, 27);
    table.setCellWidget(0, 0, cell);
    table.show();
    settle(30);
    const QLineEdit* cell_edit = cell->findChild<QLineEdit*>();
    expect("spin_fills_its_cell", cell->height() > field->sizeHint().height() && cell_edit->height() == cell->height(),
        QStringLiteral("height=%1 cell=%2").arg(cell_edit->height()).arg(cell->height()));
    table.hide();
    window.activateWindow();
    settle(60);

    image = focused(box, "box", Qt::TabFocusReason);
    const QRect mark = inWindow(box);
    const int left = ringPixels(image, QRect(mark.left() - 3, mark.top(), 3, mark.height()));
    expect("box_ring_at_holders_edge", left > 20, QStringLiteral("ring_left_of_mark=%1 want>20").arg(left));

    image = focused(scrolled, "scrolled");
    expect("ring_in_scroll_area", bands(image, inWindow(scrolled)) == whole_ring,
        QStringLiteral("sides=%1").arg(bands(image, inWindow(scrolled))));
    area->verticalScrollBar()->setValue(30);
    settle(60);
    image = grabbed(&window, "scrolled-30");
    expect("ring_scrolls_along", bands(image, inWindow(scrolled)) == whole_ring,
        QStringLiteral("sides=%1").arg(bands(image, inWindow(scrolled))));
    area->verticalScrollBar()->setValue(75);
    settle(60);
    image = grabbed(&window, "scrolled-75");
    const int over = ringPixels(image, QRect(250, 190, 150, 20));
    expect("ring_stays_in_scroll_area", over == 0, QStringLiteral("ring_above_area=%1 want=0").arg(over));

    // a holder taken to another window takes the ring along
    field->setFocus();
    settle(30);
    QWidget other;
    other.resize(300, 200);
    holder->setParent(&other);
    holder->setGeometry(30, 30, 200, 120);
    holder->show();
    other.show();
    other.activateWindow();
    field->setFocus();
    settle(100);
    image = grabbed(&other, "other");
    const QImage old = grabbed(&window, "left");
    expect("ring_changes_window", bands(image, inWindow(field)) == whole_ring && ringPixels(old, old.rect()) == 0,
        QStringLiteral("sides=%1 left_behind=%2").arg(bands(image, inWindow(field))).arg(ringPixels(old, old.rect())));

    // a pop-up too narrow for its text
    const QString device = QStringLiteral("Wireless Gaming Headset Analog Stereo");
    for (const Qt::LayoutDirection direction : {Qt::LeftToRight, Qt::RightToLeft})
    {
        const bool mirrored = direction == Qt::RightToLeft;
        QComboBox narrow;
        narrow.setLayoutDirection(direction);
        narrow.addItem(device);
        narrow.setFixedSize(180, 22);
        image = grabbed(&narrow, mirrored ? "popup-mirrored" : "popup");
        // the arrow stands inside the frame's near side, 4 px wide here when mirrored and 13 otherwise
        const QRect arrow = mirrored ? QRect(0, 0, 24, 22) : QRect(147, 0, 33, 22);
        const QRect words = ink(image, image.rect());
        expect(mirrored ? "popup_label_ends_before_arrow_mirrored" : "popup_label_ends_before_arrow",
            !words.isEmpty() && !words.intersects(arrow) && words.width() > 90,
            QStringLiteral("ink=%1..%2 arrow=%3..%4").arg(words.left()).arg(words.right()).arg(arrow.left()).arg(arrow.right()));
        // dots lie low, letters do not
        const QRect end = ink(image, QRect(words.right() - 6, 0, 7, 22));
        expect(mirrored ? "popup_label_ends_in_dots_mirrored" : "popup_label_ends_in_dots", end.height() <= 3,
            QStringLiteral("last_ink_height=%1 want<=3").arg(end.height()));
    }

    // an icon takes its share of the room
    QPixmap pale(16, 16);
    pale.fill(QColor(0xc0, 0xc0, 0xc0));
    QComboBox pictured;
    pictured.addItem(QIcon(pale), device);
    pictured.setFixedSize(180, 22);
    image = grabbed(&pictured, "popup-icon");
    const QRect pictured_words = ink(image, image.rect());
    const QRect pictured_end = ink(image, QRect(pictured_words.right() - 6, 0, 7, 22));
    expect("popup_label_with_icon_ends_in_dots", pictured_words.width() > 70 && pictured_words.right() < 147 && pictured_end.height() <= 3,
        QStringLiteral("ink=%1..%2 arrow=147..179 last_ink_height=%3").arg(pictured_words.left()).arg(pictured_words.right()).arg(pictured_end.height()));

    // a pop-up as wide as it asks to be shows every letter
    int cut = 0;
    int tried = 0;
    QString first_cut;
    for (int size = 9; size <= 18; ++size)
        for (int length = 1; length <= device.size(); ++length)
            for (const bool with_icon : {false, true})
            {
                QPixmap dot(16, 16);
                dot.fill(QColor(0xc0, 0xc0, 0xc0));
                QComboBox exact;
                QFont font = exact.font();
                font.setPixelSize(size);
                exact.setFont(font);
                exact.addItem(with_icon ? QIcon(dot) : QIcon(), device.left(length).trimmed());
                const QSize hint = exact.sizeHint();
                exact.setFixedSize(hint);
                const QRect tight = ink(exact.grab().toImage().convertToFormat(QImage::Format_RGB32), QRect(QPoint(0, 0), hint));
                exact.setFixedSize(hint + QSize(60, 0));
                const QRect roomy = ink(exact.grab().toImage().convertToFormat(QImage::Format_RGB32),
                    QRect(QPoint(0, 0), hint + QSize(60, 0)));
                ++tried;
                if (tight != roomy || roomy.isEmpty())
                {
                    ++cut;
                    if (first_cut.isEmpty())
                        first_cut = QStringLiteral("size=%1,length=%2,icon=%3").arg(size).arg(length).arg(with_icon);
                }
            }
    expect("popup_shows_all_at_its_own_width", cut == 0 && tried == 740,
        QStringLiteral("tried=%1 cut=%2 first=%3").arg(tried).arg(cut).arg(first_cut));

    // plain text handed to the style, as painted by a program's own list
    const auto drawn = [&](int flags, const QRect& rect) {
        QImage ground(300, 30, QImage::Format_RGB32);
        ground.fill(Qt::white);
        QPainter painter(&ground);
        painter.setFont(app.font());
        style->drawItemText(&painter, rect, flags, app.palette(), true, device, QPalette::WindowText);
        painter.end();
        return ink(ground, ground.rect());
    };
    const QRect slot(20, 4, 80, 22);
    const QRect kept = drawn(Qt::AlignLeft | Qt::AlignVCenter, slot);
    expect("text_stays_in_its_box", kept.left() >= slot.left() && kept.right() <= slot.right() && kept.width() > 60,
        QStringLiteral("ink=%1..%2 box=%3..%4").arg(kept.left()).arg(kept.right()).arg(slot.left()).arg(slot.right()));
    const QRect right = drawn(Qt::AlignRight | Qt::AlignVCenter, slot.translated(180, 0));
    expect("text_stays_in_its_box_right", right.left() >= 200 && right.right() <= 279,
        QStringLiteral("ink=%1..%2 box=200..279").arg(right.left()).arg(right.right()));
    const QRect freed = drawn(Qt::AlignLeft | Qt::AlignVCenter | Qt::TextDontClip, slot);
    expect("unclipped_text_runs_on", freed.right() > slot.right() + 40, QStringLiteral("ink_right=%1").arg(freed.right()));

    std::printf("[fitted-fields] result=%s failures=%d\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
