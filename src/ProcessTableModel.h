#pragma once
// ProcessTableModel.h - lets QTableView show the processes held by ProcessManager.
// It stores no data of its own, so the table can never disagree with the simulation.

#include <QAbstractTableModel>
#include <QBrush>
#include <QFont>
#include "ProcessManager.h"
#include "Theme.h"

class ProcessTableModel : public QAbstractTableModel {
    Q_OBJECT
public:
    explicit ProcessTableModel(const ProcessManager *manager, QObject *parent = nullptr)
        : QAbstractTableModel(parent), manager_(manager) {}

    int rowCount(const QModelIndex &parent = QModelIndex()) const override
    {
        return parent.isValid() ? 0 : static_cast<int>(manager_->processes().size());
    }
    int columnCount(const QModelIndex &parent = QModelIndex()) const override
    {
        return parent.isValid() ? 0 : 7;
    }

    QVariant data(const QModelIndex &index, int role) const override
    {
        if (!index.isValid() || index.row() >= rowCount()) return QVariant();
        const Process &p = manager_->processes()[index.row()];
        const bool running = (p.state == ProcessState::Running);

        if (role == Qt::DisplayRole) {
            switch (index.column()) {
            case 0: return p.pid;
            case 1: return p.name;
            case 2: return stateToString(p.state);
            case 3: return p.burstTime;
            case 4: return p.remainingTime;
            case 5: return p.priority;
            case 6: return p.arrivalTime;
            }
        } else if (role == Qt::BackgroundRole) {
            QColor c = Theme::stateColor(p.state);
            c.setAlpha(index.column() == 2 ? 140 : (running ? 70 : 0)); // State cell strong, running row tinted
            return QVariant::fromValue(QBrush(c));
        } else if (role == Qt::ForegroundRole) {
            return QVariant::fromValue(QBrush(QColor("#FFFFFF")));
        } else if (role == Qt::FontRole && running) {
            QFont f; f.setBold(true); return QVariant::fromValue(f);
        } else if (role == Qt::TextAlignmentRole) {
            return int(Qt::AlignCenter);
        }
        return QVariant();
    }

    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        static const char *names[] = {"PID", "Process Name", "State", "Burst Time",
                                      "Remaining Time", "Priority", "Arrival Time"};
        if (orientation == Qt::Horizontal && role == Qt::DisplayRole && section >= 0 && section < 7)
            return QString(names[section]);
        return QVariant();
    }

    void reload() { beginResetModel(); endResetModel(); }   // rows added or removed
    void refresh()                                          // only values changed
    {
        if (rowCount() > 0) emit dataChanged(index(0, 0), index(rowCount() - 1, 6));
    }

private:
    const ProcessManager *manager_;
};
