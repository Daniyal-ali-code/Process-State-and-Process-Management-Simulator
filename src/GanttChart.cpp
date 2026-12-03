#include "GanttChart.h"
#include "SimulationEngine.h"
#include "Theme.h"

#include <QPainter>

static const int kTick = 26;     // pixels per time unit
static const int kLeft = 12;
static const int kTop = 8;
static const int kBarHeight = 34;

GanttChart::GanttChart(const SimulationEngine *engine, QWidget *parent)
    : QWidget(parent), engine_(engine)
{
    setFixedSize(700, 78);
}

void GanttChart::refresh()
{
    const int n = static_cast<int>(engine_->gantt().size());
    setFixedSize(qMax(700, kLeft * 2 + n * kTick), 78);
    update();
}

void GanttChart::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor("#0C1020"));

    const QVector<int> &g = engine_->gantt();
    const int n = static_cast<int>(g.size());
    if (n == 0) {
        p.setPen(QColor("#6B7699"));
        p.drawText(rect().adjusted(kLeft, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft,
                   "Gantt chart: it fills in while the CPU runs (one block = one time unit).");
        return;
    }

    // Merge neighbouring time units of the same process into one block.
    int i = 0;
    while (i < n) {
        int j = i;
        while (j < n && g[j] == g[i]) j++;
        QRectF r(kLeft + i * kTick, kTop, (j - i) * kTick, kBarHeight);
        r.adjust(1, 0, -1, 0);
        const bool idle = (g[i] == -1);
        p.setPen(Qt::NoPen);
        p.setBrush(idle ? QColor("#1E2640") : Theme::pidColor(g[i]));
        p.drawRoundedRect(r, 5, 5);
        p.setPen(idle ? QColor("#6B7699") : QColor("#FFFFFF"));
        p.drawText(r, Qt::AlignCenter, idle ? QString("idle") : QString("P%1").arg(g[i]));
        i = j;
    }

    // Time axis.
    p.setPen(QColor("#8FA3D8"));
    for (int t = 0; t <= n; ++t)
        p.drawText(QRectF(kLeft + t * kTick - kTick / 2.0, kTop + kBarHeight + 4, kTick, 16),
                   Qt::AlignCenter, QString::number(t));
}
