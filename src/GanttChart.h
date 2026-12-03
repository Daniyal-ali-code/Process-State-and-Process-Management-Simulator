#pragma once
// GanttChart.h - draws which process used the CPU in every time unit.

#include <QWidget>

class SimulationEngine;

class GanttChart : public QWidget {
    Q_OBJECT
public:
    explicit GanttChart(const SimulationEngine *engine, QWidget *parent = nullptr);
    void refresh();                       // call after the data changed

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    const SimulationEngine *engine_;
};
