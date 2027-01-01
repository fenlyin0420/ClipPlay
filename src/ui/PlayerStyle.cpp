#include "PlayerStyle.h"

#include <QApplication>
#include <QFont>
#include <QPainter>
#include <QPalette>
#include <QStyleHints>

namespace PlayerStyle {

QIcon icon(Icon kind, bool onAccent)
{
    QIcon result;
    for (int scale : {1, 2, 3}) {
        QPixmap image(24 * scale, 24 * scale);
        image.setDevicePixelRatio(scale);
        image.fill(Qt::transparent);
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);
        const QColor ink(onAccent ? "#101a29" : "#d8e4f7");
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
        case Icon::Download:
            outline({{4, 15}, {4, 20}, {20, 20}, {20, 15}});
            outline({{8, 10}, {12, 14}, {16, 10}});
            p.drawLine(QPointF(12, 4), QPointF(12, 14));
            break;
        }
        p.end();
        result.addPixmap(image);
    }
    return result;
}

void apply(QApplication &app)
{
    app.styleHints()->setColorScheme(Qt::ColorScheme::Dark);
    app.setStyle("Fusion");
    QFont font;
    font.setFamilies({QStringLiteral("Segoe UI"), QStringLiteral("Microsoft YaHei UI")});
    font.setPointSize(10);
    app.setFont(font);
    QPalette palette;
    palette.setColor(QPalette::Window, QColor("#131824"));
    palette.setColor(QPalette::WindowText, QColor("#e7eef9"));
    palette.setColor(QPalette::Base, QColor("#141a27"));
    palette.setColor(QPalette::AlternateBase, QColor("#1b2232"));
    palette.setColor(QPalette::Text, QColor("#e7eef9"));
    palette.setColor(QPalette::Button, QColor("#242d40"));
    palette.setColor(QPalette::ButtonText, QColor("#e7eef9"));
    palette.setColor(QPalette::PlaceholderText, QColor("#8493ac"));
    palette.setColor(QPalette::Highlight, QColor("#384f77"));
    palette.setColor(QPalette::HighlightedText, QColor("#ffffff"));
    palette.setColor(QPalette::Disabled, QPalette::Text, QColor("#718099"));
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#718099"));
    app.setPalette(palette);

    app.setStyleSheet(QStringLiteral(R"QSS(
QWidget { color: #e7eef9; }
QMainWindow, QDialog { background: #131824; }
QMenuBar, QStatusBar { background: #101520; }
QMenuBar::item { padding: 5px 11px; background: transparent; }
QMenuBar::item:selected, QMenu::item:selected { background: #344767; }
QMenu { padding: 5px; background: #20283a; border: 1px solid #36435b; }
QMenu::item { padding: 6px 26px; border-radius: 4px; }
QMenu::item:disabled { color: #8493ac; }
QMenu::separator { height: 1px; background: #36435b; margin: 4px 7px; }
QPushButton, QToolButton {
    min-height: 22px; padding: 5px 10px; background: #242d40;
    border: 1px solid #354159; border-radius: 7px;
}
QPushButton:hover, QToolButton:hover { background: #303f59; border-color: #566d92; }
QPushButton:pressed, QToolButton:pressed { background: #1b2537; }
QPushButton:checked, QToolButton:checked { background: #31476b; border-color: #759bd8; }
QPushButton:focus, QToolButton:focus, QLineEdit:focus, QDoubleSpinBox:focus,
QComboBox:focus, QTableWidget:focus { border-color: #a9c9ff; }
QPushButton[primary="true"], QToolButton[primary="true"] {
    background: #a9c9ff; border-color: #a9c9ff; color: #101a29; font-weight: bold;
}
QPushButton[primary="true"]:hover, QToolButton[primary="true"]:hover {
    background: #c4dbff; border-color: #d7e7ff;
}
QPushButton[primary="true"]:pressed, QToolButton[primary="true"]:pressed {
    background: #8aafea; border-color: #8aafea;
}
QPushButton[primary="true"]:focus, QToolButton[primary="true"]:focus {
    border-color: #ffffff;
}
QToolButton[flatControl="true"] { background: transparent; border-color: transparent; padding: 5px; }
QToolButton[flatControl="true"]:hover { background: #303f59; }
QToolButton[flatControl="true"]:checked { background: #31476b; border-color: #759bd8; }
QToolButton[flatControl="true"]:focus { border-color: #a9c9ff; }
QPushButton:disabled, QToolButton:disabled,
QPushButton[primary="true"]:disabled, QToolButton[primary="true"]:disabled {
    color: #718099; background: #1e2636; border-color: #2d374b;
}
QToolButton[flatControl="true"]:disabled { background: transparent; border-color: transparent; }
QSlider::groove:horizontal { height: 4px; background: #404e67; border-radius: 2px; }
QSlider::sub-page:horizontal { background: #a9c9ff; border-radius: 2px; }
QSlider::handle:horizontal { width: 12px; height: 12px; margin: -4px 0; border-radius: 6px; background: #c6d9fa; }
QSlider::handle:horizontal:hover, QSlider::handle:horizontal:focus { background: #ffffff; }
QSlider::handle:horizontal:disabled, QSlider::sub-page:horizontal:disabled { background: #677691; }
QLineEdit, QDoubleSpinBox, QComboBox {
    background: #141a27; border: 1px solid #354159; border-radius: 6px; padding: 5px 7px;
}
QLabel[muted="true"] { color: #a6b5cd; }
QLabel[heading="true"] { font-size: 16px; font-weight: bold; }
QLabel#emptyTitle { font-size: 24px; font-weight: bold; }
QLabel#emptyGlyph { background: #202c43; border: 1px solid #364764; border-radius: 12px; }
QLabel#emptySegments { background: #151d2b; border: 1px dashed #3b4b65; border-radius: 7px; }
QWidget#playbackHud { background: #1b2232; border-radius: 9px; }
QLabel#timeReadout, QTableWidget, QLabel#markReadout { font-family: "Consolas", "Microsoft YaHei UI"; }
QFrame#viewer, QFrame#timelinePanel, QWidget#segmentPanel {
    background: #1b2232; border: 1px solid #2d384e; border-radius: 10px;
}
QTableWidget { background: #141a27; alternate-background-color: #191f2e; border: 1px solid #303b51; border-radius: 6px; font-size: 12px; }
QTableWidget::item:selected { background: #384f77; color: #ffffff; }
QHeaderView::section { background: #232d40; color: #bfcee4; border: none; padding: 7px 4px; }
QStatusBar::item { border: 0; }
QProgressBar { background: #242d40; border: 1px solid #354159; border-radius: 5px; text-align: center; }
QProgressBar::chunk { background: #608bc9; border-radius: 4px; }
QToolTip { background: #26334a; color: #edf4ff; border: 1px solid #435678; padding: 4px 6px; }
)QSS"));
}

}
