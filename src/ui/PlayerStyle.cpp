#include "PlayerStyle.h"

#include <QApplication>
#include <QFont>
#include <QIconEngine>
#include <QSettings>
#include <QPainter>
#include <QPalette>
#include <QStyleHints>

namespace PlayerStyle {

namespace {

void paintIcon(QPainter &p, Icon kind, const QColor &ink)
{
    p.setPen(QPen(ink, 1.65, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));

    const auto outline = [&p](std::initializer_list<QPointF> points) {
        p.drawPolyline(QPolygonF(points));
    };
    const auto filled = [&p, &ink](std::initializer_list<QPointF> points) {
        p.save();
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        p.drawPolygon(QPolygonF(points));
        p.restore();
    };
    switch (kind) {
    case Icon::Open:
        outline({{3, 18}, {3, 6}, {9, 6}, {11, 8}, {20, 8}, {20, 10}});
        outline({{3, 18}, {6, 11}, {22, 11}, {19, 18}, {3, 18}});
        break;
    case Icon::Video:
        p.drawRoundedRect(QRectF(2.5, 4.5, 19, 15), 2.5, 2.5);
        filled({{10, 8.5}, {16, 12}, {10, 15.5}});
        break;
    case Icon::Play:
        filled({{8, 4.5}, {20, 12}, {8, 19.5}});
        break;
    case Icon::Pause:
    case Icon::Stop:
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        if (kind == Icon::Stop) {
            p.drawRoundedRect(QRectF(6, 6, 12, 12), 1.5, 1.5);
        } else {
            p.drawRoundedRect(QRectF(6, 5, 4, 14), 1, 1);
            p.drawRoundedRect(QRectF(14, 5, 4, 14), 1, 1);
        }
        break;
    case Icon::PreviousFrame:
    case Icon::NextFrame:
        if (kind == Icon::PreviousFrame) {
            p.translate(24, 0);
            p.scale(-1, 1);
        }
        outline({{5, 6}, {14, 12}, {5, 18}, {5, 6}});
        p.drawLine(QPointF(18, 6), QPointF(18, 18));
        break;
    case Icon::Volume:
    case Icon::Muted:
        outline({{3, 9}, {7, 9}, {12, 5}, {12, 19}, {7, 15}, {3, 15}, {3, 9}});
        if (kind == Icon::Muted) {
            p.drawLine(QPointF(16, 9), QPointF(21, 15));
            p.drawLine(QPointF(21, 9), QPointF(16, 15));
        } else {
            p.drawArc(QRectF(9, 7, 9, 10), -55 * 16, 110 * 16);
            p.drawArc(QRectF(6, 3, 15, 18), -52 * 16, 104 * 16);
        }
        break;
    case Icon::Fullscreen:
    case Icon::ExitFullscreen:
        for (int x : {-1, 1}) {
            for (int y : {-1, 1}) {
                const int corner = kind == Icon::Fullscreen ? 8 : 3;
                const int end = kind == Icon::Fullscreen ? 3 : 8;
                outline({{12.0 + x * end, 12.0 + y * corner},
                         {12.0 + x * corner, 12.0 + y * corner},
                         {12.0 + x * corner, 12.0 + y * end}});
            }
        }
        break;
    case Icon::Loop:
        outline({{3, 11}, {3, 6}, {20, 6}, {17, 3}});
        p.drawLine(QPointF(20, 6), QPointF(17, 9));
        outline({{21, 13}, {21, 18}, {4, 18}, {7, 15}});
        p.drawLine(QPointF(4, 18), QPointF(7, 21));
        break;
    case Icon::Sidebar:
        p.drawRoundedRect(QRectF(3, 5, 18, 14), 2, 2);
        p.drawLine(QPointF(14, 5), QPointF(14, 19));
        break;
    case Icon::MarkIn:
    case Icon::MarkOut:
        if (kind == Icon::MarkOut) {
            p.translate(24, 0);
            p.scale(-1, 1);
        }
        outline({{8, 5}, {4.5, 5}, {4.5, 19}, {8, 19}});
        outline({{13, 8}, {9, 12}, {13, 16}});
        p.drawLine(QPointF(9, 12), QPointF(20, 12));
        break;
    case Icon::ClearMarks:
        outline({{7, 5}, {4, 5}, {4, 19}, {7, 19}});
        outline({{17, 5}, {20, 5}, {20, 19}, {17, 19}});
        p.drawLine(QPointF(9, 9), QPointF(15, 15));
        p.drawLine(QPointF(15, 9), QPointF(9, 15));
        break;
    case Icon::DownloadSelection:
        outline({{8, 4}, {4, 4}, {4, 8}});
        outline({{16, 4}, {20, 4}, {20, 8}});
        [[fallthrough]];
    case Icon::Download:
        outline({{4, 15}, {4, 20}, {20, 20}, {20, 15}});
        outline({{8, 10}, {12, 14}, {16, 10}});
        p.drawLine(QPointF(12, 4), QPointF(12, 14));
        break;
    }
}

class PlayerIcon : public QIconEngine
{
public:
    PlayerIcon(Icon kind, bool onAccent) : m_kind(kind), m_onAccent(onAccent) {}

    QIconEngine *clone() const override
    {
        return new PlayerIcon(m_kind, m_onAccent);
    }

    void paint(QPainter *painter, const QRect &rect, QIcon::Mode mode, QIcon::State) override
    {
        const QPalette palette = QApplication::palette();
        const auto role = m_onAccent ? QPalette::HighlightedText : QPalette::ButtonText;
        const QColor ink = mode == QIcon::Disabled
            ? palette.color(QPalette::Disabled, QPalette::ButtonText) : palette.color(role);
        const qreal scale = qMin(rect.width(), rect.height()) / 24.0;
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->translate(QRectF(rect).center() - QPointF(12 * scale, 12 * scale));
        painter->scale(scale, scale);
        paintIcon(*painter, m_kind, ink);
        painter->restore();
    }

    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override
    {
        return scaledPixmap(size, mode, state, 1.0);
    }

    QPixmap scaledPixmap(const QSize &size, QIcon::Mode mode, QIcon::State state,
                         qreal scale) override
    {
        QPixmap image(size * scale);
        image.setDevicePixelRatio(scale);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        paint(&painter, QRect(QPoint(), size), mode, state);
        return image;
    }

private:
    Icon m_kind;
    bool m_onAccent;
};

void applyPalette(QApplication &app, Theme theme)
{
    const bool light = theme == Theme::Light;
    app.styleHints()->setColorScheme(light ? Qt::ColorScheme::Light : Qt::ColorScheme::Dark);

    QPalette palette;
    const QColor text(light ? "#202020" : "#ededed");
    const QColor muted(light ? "#626262" : "#a6a6a6");
    const QColor accent(light ? "#303030" : "#d6d6d6");
    const QColor onAccent(light ? "#ffffff" : "#161616");
    palette.setColor(QPalette::Window, QColor(light ? "#f2f2f2" : "#151515"));
    palette.setColor(QPalette::Base, QColor(light ? "#ffffff" : "#101010"));
    palette.setColor(QPalette::AlternateBase, QColor(light ? "#f7f7f7" : "#202020"));
    palette.setColor(QPalette::Button, QColor(light ? "#ededed" : "#272727"));
    palette.setColor(QPalette::Dark, QColor(light ? "#e6e6e6" : "#1b1b1b"));
    palette.setColor(QPalette::Mid, QColor(light ? "#cccccc" : "#383838"));
    palette.setColor(QPalette::Midlight, QColor(light ? "#dddddd" : "#353535"));
    palette.setColor(QPalette::Shadow, QColor(light ? "#a0a0a0" : "#555555"));
    palette.setColor(QPalette::WindowText, text);
    palette.setColor(QPalette::Text, text);
    palette.setColor(QPalette::ButtonText, text);
    palette.setColor(QPalette::ToolTipBase, QColor(light ? "#fafafa" : "#292929"));
    palette.setColor(QPalette::ToolTipText, text);
    palette.setColor(QPalette::PlaceholderText, muted);
    palette.setColor(QPalette::Link, text);
    palette.setColor(QPalette::LinkVisited, muted);
    palette.setColor(QPalette::Highlight, accent);
    palette.setColor(QPalette::Accent, accent);
    palette.setColor(QPalette::HighlightedText, onAccent);
    const QColor disabled(light ? "#808080" : "#858585");
    palette.setColor(QPalette::Disabled, QPalette::Text, disabled);
    palette.setColor(QPalette::Disabled, QPalette::WindowText, disabled);
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, disabled);
    app.setPalette(palette);
}

const char kStyleSheet[] = R"QSS(
* { outline: none; }
QMainWindow, QDialog { background: palette(window); }
QMenuBar, QStatusBar { background: palette(dark); }
QMenuBar::item { padding: 4px 9px; background: transparent; }
QMenuBar::item:selected, QMenu::item:selected { background: palette(midlight); }
QMenu { padding: 3px; background: palette(alternate-base); border: 1px solid palette(mid); }
QMenu::item { padding: 5px 22px; border-radius: 2px; }
QMenu::item:disabled { color: @disabledText@; }
QMenu::separator { height: 1px; background: palette(mid); margin: 3px 5px; }
QPushButton, QToolButton {
    min-height: 20px; padding: 3px 8px; background: palette(button);
    border: 1px solid palette(mid); border-radius: 4px; color: palette(button-text);
}
QPushButton[iconOnly="true"] { padding: 3px; }
QPushButton:hover, QToolButton:hover { background: palette(midlight); border-color: palette(shadow); }
QPushButton:pressed, QToolButton:pressed { background: palette(dark); }
QPushButton:checked, QToolButton:checked { background: palette(midlight); border-color: palette(shadow); }
QPushButton[primary="true"], QToolButton[primary="true"] {
    background: palette(highlight); border-color: palette(highlight);
    color: palette(highlighted-text); font-weight: bold;
}
QPushButton[primary="true"]:hover, QToolButton[primary="true"]:hover {
    background: palette(window-text); border-color: palette(window-text);
}
QPushButton[primary="true"]:pressed, QToolButton[primary="true"]:pressed { border-color: palette(shadow); }
QToolButton[flatControl="true"] { background: transparent; border-color: transparent; padding: 3px; }
QToolButton[flatControl="true"]:hover { background: palette(midlight); }
QToolButton[flatControl="true"]:checked { background: palette(midlight); border-color: palette(shadow); }
QPushButton:disabled, QToolButton:disabled,
QPushButton[primary="true"]:disabled, QToolButton[primary="true"]:disabled {
    color: @disabledText@; background: palette(alternate-base); border-color: palette(mid);
}
QToolButton[flatControl="true"]:disabled { background: transparent; border-color: transparent; }
QSlider::groove:horizontal { height: 4px; background: palette(shadow); border-radius: 2px; }
QSlider::sub-page:horizontal { background: palette(highlight); border-radius: 2px; }
QSlider::handle:horizontal {
    width: 10px; height: 10px; margin: -3px 0; border-radius: 5px; background: palette(highlight);
}
QSlider::handle:horizontal:hover { background: palette(window-text); }
QSlider::handle:horizontal:disabled, QSlider::sub-page:horizontal:disabled { background: palette(mid); }
QLineEdit, QDoubleSpinBox, QComboBox {
    background: palette(base); border: 1px solid palette(mid); border-radius: 3px; padding: 3px 6px;
}
QLabel[muted="true"] { color: @mutedText@; }
QLabel[heading="true"] { font-size: 15px; font-weight: bold; }
QLabel#emptyTitle { font-size: 22px; font-weight: bold; }
QLabel#emptyGlyph { background: palette(button); border: 1px solid palette(mid); border-radius: 5px; }
QWidget#emptySegments { background: palette(base); border: 1px solid palette(mid); border-radius: 3px; }
QWidget#playbackHud { background: palette(alternate-base); border-radius: 4px; }
QFrame#viewer, QFrame#timelinePanel, QWidget#segmentPanel {
    background: palette(alternate-base); border: 1px solid palette(mid); border-radius: 4px;
}
QTableWidget {
    background: palette(base); alternate-background-color: palette(alternate-base);
    border: 1px solid palette(mid); border-radius: 3px; font-size: 12px;
}
QTableWidget::item:selected { background: palette(highlight); color: palette(highlighted-text); }
QHeaderView::section { background: palette(button); color: palette(window-text); border: none; padding: 5px 4px; }
QStatusBar::item { border: 0; }
QProgressBar { background: palette(button); border: 1px solid palette(mid); border-radius: 3px; text-align: center; }
QProgressBar::chunk { background: palette(highlight); border-radius: 2px; }
QToolTip { background: @toolTipBase@; color: palette(window-text); border: 1px solid palette(mid); padding: 3px 5px; }
)QSS";

void applyTheme(QApplication &app, Theme theme)
{
    applyPalette(app, theme);
    const QPalette palette = app.palette();
    QString sheet = QString::fromLatin1(kStyleSheet);
    sheet.replace("@disabledText@", palette.color(QPalette::Disabled, QPalette::ButtonText).name());
    sheet.replace("@mutedText@", palette.placeholderText().color().name());
    sheet.replace("@toolTipBase@", palette.toolTipBase().color().name());
    app.setStyleSheet(sheet);
}

} // namespace

QIcon icon(Icon kind, bool onAccent)
{
    return QIcon(new PlayerIcon(kind, onAccent));
}

Theme savedTheme()
{
    return QSettings().value("appearance/theme").toString() == "light" ? Theme::Light : Theme::Dark;
}

void setTheme(QApplication &app, Theme theme)
{
    QSettings().setValue("appearance/theme", theme == Theme::Light ? "light" : "dark");
    applyTheme(app, theme);
}

void apply(QApplication &app)
{
    app.setStyle("Fusion");
    QFont font = app.font();
    font.setPointSize(10);
    app.setFont(font);
    applyTheme(app, savedTheme());
}

} // namespace PlayerStyle
