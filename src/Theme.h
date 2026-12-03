#pragma once
// Theme.h - colours and the dark style sheet used by the whole application.

#include <QColor>
#include <QString>
#include "Process.h"

namespace Theme {

// One identifying colour per state (same colours in diagram, table and statistics).
inline QColor stateColor(ProcessState s)
{
    switch (s) {
    case ProcessState::New:        return QColor("#4C8DFF"); // blue
    case ProcessState::Ready:      return QColor("#A66CFF"); // purple
    case ProcessState::Running:    return QColor("#3DDC84"); // green
    case ProcessState::Waiting:    return QColor("#FFA640"); // orange
    case ProcessState::Terminated: return QColor("#8A93A6"); // gray
    }
    return QColor("#FFFFFF");
}

// Each PID gets its own colour so tokens stay recognisable.
inline QColor pidColor(int pid) { return QColor::fromHsv((pid * 47) % 360, 170, 190); }

inline QString styleSheet()
{
    return QString(R"(
QWidget { background-color: #0F1424; color: #E6E9F2; font-size: 13px; }
QLabel, QCheckBox { background: transparent; }
QFrame#header, QFrame#card { background: #171D31; border: 1px solid #262E4A; border-radius: 12px; }
QFrame#header QLabel, QFrame#card QLabel { background: transparent; }
QLabel#title { font-size: 22px; font-weight: bold; color: #FFFFFF; }
QLabel#subtitle { color: #8FA3D8; }
QLabel#cardTitle { color: #8FA3D8; font-size: 11px; }
QLabel#cardValue { font-size: 20px; font-weight: bold; color: #FFFFFF; }
QLabel#banner { background: #171D31; border: 1px solid #33406B; border-radius: 10px; padding: 8px 14px; }
QLabel#demoBadge { background: #FFA640; color: #10131F; font-weight: bold; border-radius: 8px; padding: 4px 10px; }
QGroupBox { background: #171D31; border: 1px solid #262E4A; border-radius: 10px;
            margin-top: 14px; padding: 12px 8px 8px 8px; font-weight: bold; }
QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 6px; color: #8FA3D8; background: transparent; }
QPushButton { background: #252E4D; border: 1px solid #33406B; border-radius: 8px; padding: 7px 10px; }
QPushButton:hover { background: #2F3B63; }
QPushButton:pressed { background: #3A4878; }
QPushButton:disabled { color: #5D6684; background: #1A2038; border-color: #232B47; }
QPushButton:checked { background: #3B5BDB; border-color: #5B7BFB; }
QPushButton#demoButton { background: #2F9E6B; border: none; font-weight: bold; font-size: 15px; padding: 11px; }
QPushButton#demoButton:hover { background: #38B87D; }
QPushButton#dangerButton { background: #7E2A38; border-color: #A83B4E; }
QPushButton#dangerButton:disabled { background: #1A2038; border-color: #232B47; }
QComboBox, QSpinBox, QLineEdit { background: #1E2640; border: 1px solid #33406B; border-radius: 6px; padding: 4px 6px; }
QComboBox QAbstractItemView { background: #1E2640; selection-background-color: #3B5BDB; }
QTableView, QTableWidget { background: #121830; gridline-color: #232B47; border: 1px solid #262E4A;
            border-radius: 8px; selection-background-color: #33406B; }
QHeaderView::section { background: #1B2340; color: #9FB0E0; padding: 5px; border: none; font-weight: bold; }
QPlainTextEdit { background: #0C1020; border: 1px solid #262E4A; border-radius: 8px;
                 font-family: monospace; font-size: 12px; }
QProgressBar { background: #0C1020; border: 1px solid #262E4A; border-radius: 6px; text-align: center; }
QProgressBar::chunk { background: #3DDC84; border-radius: 5px; }
QScrollArea { border: none; }
QScrollBar:vertical { background: #0F1424; width: 10px; }
QScrollBar::handle:vertical { background: #33406B; border-radius: 5px; min-height: 24px; }
QScrollBar:horizontal { background: #0F1424; height: 10px; }
QScrollBar::handle:horizontal { background: #33406B; border-radius: 5px; min-width: 24px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QGraphicsView { border: 1px solid #262E4A; border-radius: 12px; }
QToolTip { background: #1E2640; color: #E6E9F2; border: 1px solid #33406B; }
)");
}

} // namespace Theme
