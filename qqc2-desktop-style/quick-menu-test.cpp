// opens the style's menus, menu bar and tooltip and notes what the widget style was asked to draw,
// a part painted by the quick style itself never gets there
#include <QApplication>
#include <QProxyStyle>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStyleFactory>
#include <QStyleOption>
#include <QTimer>
#include <cstdio>

static const char* page = R"(
import QtQuick
import QtQuick.Controls as C
C.ApplicationWindow {
    width: 500; height: 400; visible: true
    menuBar: C.MenuBar { C.Menu { title: "Bar"; C.Action { text: "In bar" } } }
    C.ComboBox { x: 300; model: ["One", "Two"]; Component.onCompleted: popup.open() }
    C.Button { x: 300; y: 200; text: "Tip"; C.ToolTip.visible: true; C.ToolTip.text: "Words" }
    C.Menu {
        id: menu; popupType: C.Popup.Item
        C.Action { text: "Plain" }
        C.MenuSeparator {}
        C.Action { text: "Ticked"; checkable: true; checked: true }
        C.Action { text: "Unticked"; checkable: true }
        C.Action { text: "Picked radio"; checkable: true; checked: true; C.ActionGroup.group: C.ActionGroup {} }
        C.Action { text: "Off"; enabled: false }
        C.Menu { title: "More"; C.Action { text: "Inner" } }
    }
    Component.onCompleted: { menu.open(); menu.currentIndex = 0 }
}
)";

struct Seen
{
    bool panel = false, bar = false, barItem = false, tip = false, separator = false, submenu = false, disabled = false;
    bool ticked = false, unticked = false, radio = false, lit = false, litTick = false, menuMetric = false;
};
static Seen seen;

class Probe : public QProxyStyle
{
  public:
    using QProxyStyle::QProxyStyle;

    void drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const override
    {
        seen.panel |= element == PE_PanelMenu;
        seen.tip |= element == PE_PanelTipLabel;
        QProxyStyle::drawPrimitive(element, option, painter, widget);
    }

    void drawControl(ControlElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const override
    {
        seen.bar |= element == CE_MenuBarEmptyArea;
        seen.barItem |= element == CE_MenuBarItem;
        const auto* row = qstyleoption_cast<const QStyleOptionMenuItem*>(option);
        if (element == CE_MenuItem && row)
        {
            const bool lit = row->state & State_Selected;
            seen.lit |= lit;
            seen.separator |= row->menuItemType == QStyleOptionMenuItem::Separator;
            seen.submenu |= row->menuItemType == QStyleOptionMenuItem::SubMenu;
            seen.disabled |= !(row->state & State_Enabled);
            seen.ticked |= row->checkType == QStyleOptionMenuItem::NonExclusive && row->checked;
            seen.unticked |= row->checkType == QStyleOptionMenuItem::NonExclusive && !row->checked;
            seen.radio |= row->checkType == QStyleOptionMenuItem::Exclusive && row->checked;
            // a style paints a row that is on as a picked one, a widget menu never sets it
            seen.litTick |= row->checked && (row->state & State_On);
        }
        QProxyStyle::drawControl(element, option, painter, widget);
    }

    int pixelMetric(PixelMetric metric, const QStyleOption* option, const QWidget* widget) const override
    {
        seen.menuMetric |= metric == PM_MenuHMargin && option;
        return QProxyStyle::pixelMetric(metric, option, widget);
    }
};

static int fails = 0;

static void expect(const char* name, bool got, bool want = true)
{
    std::printf("[quick-menu] case=%s got=%d want=%d result=%s\n", name, got, want, got == want ? "PASS" : "FAIL");
    fails += got != want;
}

int main(int argc, char** argv)
{
    QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
    QApplication app(argc, argv);
    app.setStyle(new Probe(QStyleFactory::create("Fusion")));
    QQuickStyle::setStyle("org.kde.desktop");
    QQmlApplicationEngine engine;
    engine.loadData(page);
    if (engine.rootObjects().isEmpty())
    {
        std::printf("[quick-menu] result=FAIL reason=page_did_not_load\n");
        return 2;
    }
    QTimer::singleShot(1500, &app, &QCoreApplication::quit);
    app.exec();

    expect("menu_panel", seen.panel);
    expect("menu_margin_of_a_quick_menu", seen.menuMetric);
    expect("picked_row", seen.lit);
    expect("separator", seen.separator);
    expect("submenu_arrow", seen.submenu);
    expect("disabled_row", seen.disabled);
    expect("ticked_row", seen.ticked);
    expect("unticked_row", seen.unticked);
    expect("radio_row", seen.radio);
    expect("tick_lights_the_row", seen.litTick, false);
    expect("menu_bar", seen.bar);
    expect("menu_bar_item", seen.barItem);
    expect("tooltip", seen.tip);
    std::printf("[quick-menu] result=%s failures=%d\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
