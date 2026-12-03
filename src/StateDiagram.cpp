#include "StateDiagram.h"
#include "Theme.h"

#include <QEasingCurve>
#include <QGraphicsScene>
#include <QGraphicsSimpleTextItem>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPropertyAnimation>
#include <QVariantAnimation>
#include <cmath>

static const qreal kSceneW = 1190, kSceneH = 620;
static const qreal kTokenTop = 66;   // tokens start this far below the top of a node

// Node positions, indexed by the ProcessState number: New, Ready, Running, Waiting, Terminated.
static QPointF nodePos(int stateIndex)
{
    static const QPointF pos[5] = {QPointF(30, 60), QPointF(330, 60), QPointF(630, 60),
                                   QPointF(480, 400), QPointF(930, 60)};
    return pos[stateIndex];
}

// ---------------------------------------------------------------- TokenItem
// A small circle showing the PID. Drawn by hand so it is cheap and easy to read.
class TokenItem : public QGraphicsItem {
public:
    explicit TokenItem(int pid) : pid_(pid) { setData(0, pid); setZValue(10); setCursor(Qt::PointingHandCursor); }

    QRectF boundingRect() const override
    {
        const qreal r = diameter_ / 2 + 7;
        return QRectF(-r, -r, 2 * r, 2 * r);
    }
    void paint(QPainter *p, const QStyleOptionGraphicsItem *, QWidget *) override
    {
        p->setRenderHint(QPainter::Antialiasing);
        const QRectF r(-diameter_ / 2, -diameter_ / 2, diameter_, diameter_);
        if (selected_) {
            p->setPen(QPen(Qt::white, 2, Qt::DashLine));
            p->setBrush(Qt::NoBrush);
            p->drawEllipse(r.adjusted(-5, -5, 5, 5));
        }
        p->setPen(QPen(QColor("#FFFFFF"), 1.5));
        p->setBrush(Theme::pidColor(pid_));
        p->drawEllipse(r);
        QFont f;
        f.setBold(true);
        f.setPixelSize(qMax(8, int(diameter_ * 0.38)));
        p->setFont(f);
        p->setPen(Qt::white);
        p->drawText(r, Qt::AlignCenter, QString("P%1").arg(pid_));
    }
    void setDiameter(qreal d)
    {
        if (std::fabs(d - diameter_) < 0.01) return;
        prepareGeometryChange();
        diameter_ = d;
    }
    void setSelectedFlag(bool s) { selected_ = s; update(); }

private:
    int pid_;
    qreal diameter_ = 34;
    bool selected_ = false;
};

// ------------------------------------------------------------ StateNodeItem
StateNodeItem::StateNodeItem(ProcessState state, bool presentation)
    : state_(state), presentation_(presentation)
{
    setData(1, static_cast<int>(state));
    setZValue(1);
    setCursor(Qt::PointingHandCursor);
}

QRectF StateNodeItem::boundingRect() const { return QRectF(-12, -12, kWidth + 24, kHeight + 24); }

void StateNodeItem::paint(QPainter *p, const QStyleOptionGraphicsItem *, QWidget *)
{
    p->setRenderHint(QPainter::Antialiasing);
    const QColor c = Theme::stateColor(state_);
    const QRectF r(0, 0, kWidth, kHeight);

    if (glow_ > 0.01) {                                  // arrival highlight
        QColor g = c;
        g.setAlpha(int(200 * glow_));
        p->setPen(QPen(g, 10));
        p->setBrush(Qt::NoBrush);
        p->drawRoundedRect(r, 14, 14);
    }
    QColor fill("#171D31");
    if (glow_ > 0.01) {
        QColor tint = c;
        tint.setAlpha(int(70 * glow_));
        p->setBrush(fill);
        p->setPen(Qt::NoPen);
        p->drawRoundedRect(r, 14, 14);
        fill = tint;
    }
    p->setBrush(fill);
    p->setPen(QPen(c, 2.5));
    p->drawRoundedRect(r, 14, 14);

    QFont title;
    title.setBold(true);
    title.setPointSizeF(presentation_ ? 16 : 13);
    p->setFont(title);
    p->setPen(c);
    p->drawText(QRectF(14, 8, 148, 30), Qt::AlignLeft | Qt::AlignVCenter, stateToString(state_));

    const QRectF badge(kWidth - 46, 10, 34, 26);          // process counter
    p->setBrush(c);
    p->setPen(Qt::NoPen);
    p->drawRoundedRect(badge, 13, 13);
    p->setPen(QColor("#0F1424"));
    p->drawText(badge, Qt::AlignCenter, QString::number(count_));

    static const char *desc[5] = {"Created, not admitted yet", "Waiting for the CPU", "Executing on the CPU",
                                  "Waiting for I/O or an event", "Finished or killed"};
    QFont d;
    d.setPointSizeF(presentation_ ? 10 : 8.5);
    p->setFont(d);
    p->setPen(QColor("#9AA6C4"));
    p->drawText(QRectF(14, 38, kWidth - 28, 22), Qt::AlignLeft | Qt::AlignVCenter, desc[static_cast<int>(state_)]);
}

void StateNodeItem::flash()
{
    auto *a = new QPropertyAnimation(this, "glow", this);
    a->setDuration(900);
    a->setStartValue(1.0);
    a->setEndValue(0.0);
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

// ------------------------------------------------------------- StateDiagram
StateDiagram::StateDiagram(ProcessManager *manager, QWidget *parent)
    : QGraphicsView(parent), manager_(manager)
{
    scene_ = new QGraphicsScene(this);
    scene_->setSceneRect(0, 0, kSceneW, kSceneH);
    setScene(scene_);
    setRenderHint(QPainter::Antialiasing);
    setBackgroundBrush(QColor("#0C1020"));
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setMinimumHeight(300);

    connect(manager_, &ProcessManager::processCreated, this, &StateDiagram::onProcessCreated);
    connect(manager_, &ProcessManager::stateChanged, this,
            [this](int pid, ProcessState from, ProcessState to, const QString &) { onStateChanged(pid, from, to); });
    connect(manager_, &ProcessManager::managerReset, this, &StateDiagram::rebuild);
    rebuild();
}

void StateDiagram::setPresentationMode(bool on)
{
    presentation_ = on;
    rebuild();
}

void StateDiagram::setSelectedPid(int pid)
{
    if (tokens_.contains(selectedPid_)) tokens_[selectedPid_]->setSelectedFlag(false);
    selectedPid_ = pid;
    if (tokens_.contains(pid)) tokens_[pid]->setSelectedFlag(true);
}

void StateDiagram::resizeEvent(QResizeEvent *e)
{
    QGraphicsView::resizeEvent(e);
    fitInView(scene_->sceneRect(), Qt::KeepAspectRatio);
}

void StateDiagram::showEvent(QShowEvent *e)
{
    QGraphicsView::showEvent(e);
    fitInView(scene_->sceneRect(), Qt::KeepAspectRatio);
}

void StateDiagram::mousePressEvent(QMouseEvent *event)
{
    QGraphicsItem *item = itemAt(event->position().toPoint());
    if (item) {
        if (item->data(0).isValid()) emit processClicked(item->data(0).toInt());
        else if (item->data(1).isValid()) emit stateClicked(static_cast<ProcessState>(item->data(1).toInt()));
    }
    QGraphicsView::mousePressEvent(event);
}

// Draws the whole scene again from the ProcessManager data (used at start, reset, mode change).
void StateDiagram::rebuild()
{
    stopAllMoves();
    scene_->clear();
    tokens_.clear();
    arrows_.clear();
    for (auto &o : order_) o.clear();

    for (int i = 0; i < 5; ++i) {
        nodes_[i] = new StateNodeItem(static_cast<ProcessState>(i), presentation_);
        nodes_[i]->setPos(nodePos(i));
        scene_->addItem(nodes_[i]);
    }

    // Arrows = the valid transitions. Tokens travel along these lines.
    addArrow(ProcessState::New, ProcessState::Ready, QLineF(240, 115, 330, 115), "admit", QPointF(0, -14));
    addArrow(ProcessState::Ready, ProcessState::Running, QLineF(540, 100, 630, 100), "dispatch", QPointF(0, -14));
    addArrow(ProcessState::Running, ProcessState::Ready, QLineF(630, 190, 540, 190), "preempt", QPointF(0, 14));
    addArrow(ProcessState::Running, ProcessState::Terminated, QLineF(840, 125, 930, 125), "exit", QPointF(0, -14));
    addArrow(ProcessState::Running, ProcessState::Waiting, QLineF(740, 250, 660, 400), "block / I/O", QPointF(48, 0));
    addArrow(ProcessState::Waiting, ProcessState::Ready, QLineF(510, 400, 440, 250), "I/O done", QPointF(-44, 0));

    QFont cf; cf.setBold(true); cf.setPointSizeF(11);
    auto *cap = scene_->addSimpleText("PROCESS STATE DIAGRAM", cf);
    cap->setBrush(QColor("#8FA3D8"));
    cap->setPos(30, 16);
    QFont ff; ff.setPointSizeF(9);
    auto *foot = scene_->addSimpleText("Click a state to learn about it. Killing a NEW, READY or WAITING process sends its token straight to TERMINATED.", ff);
    foot->setBrush(QColor("#6B7699"));
    foot->setPos(30, 596);

    // Tokens: READY follows the real ready-queue order, the other states are listed by PID.
    for (const Process &p : manager_->processes()) {
        if (p.state != ProcessState::Ready) order_[static_cast<int>(p.state)].append(p.pid);
        auto *t = new TokenItem(p.pid);
        scene_->addItem(t);
        tokens_.insert(p.pid, t);
    }
    for (int pid : manager_->readyQueue()) order_[static_cast<int>(ProcessState::Ready)].append(pid);

    for (int s = 0; s < 5; ++s)
        for (int i = 0; i < order_[s].size(); ++i)
            tokens_[order_[s][i]]->setPos(slotPosition(s, i, static_cast<int>(order_[s].size())));
    relayout();
    if (tokens_.contains(selectedPid_)) tokens_[selectedPid_]->setSelectedFlag(true);
    fitInView(scene_->sceneRect(), Qt::KeepAspectRatio);
}

void StateDiagram::addArrow(ProcessState from, ProcessState to, const QLineF &line,
                            const QString &label, const QPointF &labelOffset)
{
    arrows_.insert(static_cast<int>(from) * 10 + static_cast<int>(to), line);
    const QColor color("#6C7AA8");
    scene_->addLine(line, QPen(color, presentation_ ? 3.6 : 2.4));

    // Arrow head: a small triangle at the end of the line.
    const QPointF u = (line.p2() - line.p1()) / line.length();
    const QPointF n(-u.y(), u.x());
    const qreal s = presentation_ ? 16 : 12;
    QPolygonF head;
    head << line.p2() << (line.p2() - u * s + n * s * 0.5) << (line.p2() - u * s - n * s * 0.5);
    scene_->addPolygon(head, QPen(Qt::NoPen), QBrush(color));

    QFont f; f.setPointSizeF(presentation_ ? 11 : 9);
    auto *text = scene_->addSimpleText(label, f);
    text->setBrush(QColor("#B8C3E6"));
    const QPointF mid = line.pointAt(0.5) + labelOffset;
    text->setPos(mid.x() - text->boundingRect().width() / 2, mid.y() - text->boundingRect().height() / 2);
}

// Neat grid inside a node. If there are many tokens the spacing shrinks so they never overlap.
StateDiagram::Grid StateDiagram::gridFor(int total) const
{
    const qreal areaW = StateNodeItem::kWidth - 20;
    const qreal areaH = StateNodeItem::kHeight - kTokenTop - 8;
    const qreal baseD = presentation_ ? 46 : 34;
    qreal spacing = baseD + 8;
    int cols = 1;
    for (;;) {
        cols = qMax(1, int(areaW / spacing));
        const int rows = (total + cols - 1) / cols;
        if (rows * spacing <= areaH || spacing <= 20) break;
        spacing -= 2;
    }
    return Grid{cols, spacing, qMin(baseD, spacing - 4)};
}

QPointF StateDiagram::slotPosition(int stateIndex, int index, int total) const
{
    const Grid g = gridFor(total);
    const int row = index / g.cols;
    const int col = index % g.cols;
    const int inRow = qMin(g.cols, total - row * g.cols);
    const qreal areaW = StateNodeItem::kWidth - 20;
    const QPointF origin = nodePos(stateIndex);
    const qreal x = origin.x() + 10 + (areaW - inRow * g.spacing) / 2 + g.spacing / 2 + col * g.spacing;
    const qreal y = origin.y() + kTokenTop + g.spacing / 2 + row * g.spacing;
    return QPointF(x, y);
}

// Updates the counters (immediately) and moves every token that is not travelling to its slot.
void StateDiagram::relayout()
{
    for (int s = 0; s < 5; ++s) {
        const int total = static_cast<int>(order_[s].size());
        nodes_[s]->setCount(total);
        const Grid g = gridFor(total);
        for (int i = 0; i < total; ++i) {
            const int pid = order_[s][i];
            TokenItem *t = tokens_.value(pid, nullptr);
            if (!t) continue;
            t->setDiameter(g.diameter);
            if (moves_.contains(pid) && moves_[pid].travelling) continue;   // it is on its way
            glideTo(pid, slotPosition(s, i, total), 220);
        }
    }
}

void StateDiagram::glideTo(int pid, const QPointF &target, int duration)
{
    TokenItem *t = tokens_.value(pid, nullptr);
    if (!t) return;
    if (moves_.contains(pid) && !moves_[pid].travelling) {
        stopMove(pid);                                   // replace an older glide
    }
    if (QLineF(t->pos(), target).length() < 0.5) return;
    QPainterPath path(t->pos());
    path.lineTo(target);
    moveToken(pid, path, duration, false, ProcessState::New);
}

void StateDiagram::moveToken(int pid, const QPainterPath &path, int duration, bool travelling,
                             ProcessState arriveState)
{
    TokenItem *t = tokens_.value(pid, nullptr);
    if (!t) return;
    stopMove(pid);

    auto *anim = new QVariantAnimation(this);
    anim->setDuration(qMax(1, duration));
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    anim->setEasingCurve(QEasingCurve::InOutQuad);
    connect(anim, &QVariantAnimation::valueChanged, this,
            [t, path](const QVariant &v) { t->setPos(path.pointAtPercent(v.toReal())); });
    connect(anim, &QVariantAnimation::finished, this, [this, pid, anim, travelling, arriveState]() {
        moves_.remove(pid);
        anim->deleteLater();
        if (travelling) nodes_[static_cast<int>(arriveState)]->flash();   // destination lights up
        relayout();                                                        // final tidy positions
    });
    moves_.insert(pid, Move{anim, travelling});
    anim->start();
}

void StateDiagram::stopMove(int pid)
{
    auto it = moves_.find(pid);
    if (it == moves_.end()) return;
    QVariantAnimation *a = it->anim;
    moves_.erase(it);
    a->disconnect();      // so its "finished" code does not run
    a->stop();
    a->deleteLater();
}

void StateDiagram::stopAllMoves()
{
    const QList<int> pids = moves_.keys();
    for (int pid : pids) stopMove(pid);
}

void StateDiagram::onProcessCreated(int pid)
{
    auto *t = new TokenItem(pid);
    scene_->addItem(t);
    tokens_.insert(pid, t);
    order_[0].append(pid);
    const int total = static_cast<int>(order_[0].size());
    const QPointF slot = slotPosition(0, total - 1, total);
    t->setPos(-40, slot.y());          // the new token slides in from the left
    relayout();
}

// The simulation changed a state: update the logical layout NOW, then animate the token.
void StateDiagram::onStateChanged(int pid, ProcessState from, ProcessState to)
{
    TokenItem *t = tokens_.value(pid, nullptr);
    if (!t) return;
    order_[static_cast<int>(from)].removeAll(pid);
    order_[static_cast<int>(to)].append(pid);

    QPainterPath path(t->pos());
    const QPointF endSlot = slotPosition(static_cast<int>(to), static_cast<int>(order_[static_cast<int>(to)].size()) - 1,
                                         static_cast<int>(order_[static_cast<int>(to)].size()));
    if (isKillTransition(from, to)) {
        // A kill has no arrow: go around the other nodes to TERMINATED.
        if (from == ProcessState::Waiting) {
            path.lineTo(kSceneW - 25, t->pos().y());
            path.lineTo(kSceneW - 25, endSlot.y());
        } else {
            path.lineTo(t->pos().x(), 38);
            path.lineTo(endSlot.x(), 38);
        }
    } else {
        const QLineF arrow = arrows_.value(static_cast<int>(from) * 10 + static_cast<int>(to));
        path.lineTo(arrow.p1());      // go to the start of the arrow,
        path.lineTo(arrow.p2());      // travel along it,
    }
    path.lineTo(endSlot);             // and settle into the destination node
    moveToken(pid, path, animMs_, true, to);
    relayout();
}
