#pragma once
// StateDiagram.h - the animated process-state diagram (Qt Graphics View).
//
// It only VISUALISES what ProcessManager reports. The logical position of every
// token is updated immediately when a state changes; the animation merely moves
// the circle there, so an interrupted animation can never corrupt the simulation.

#include <QGraphicsObject>
#include <QGraphicsView>
#include <QHash>
#include <QLineF>
#include <QMap>
#include <QPainterPath>
#include <QVector>
#include "ProcessManager.h"

class QGraphicsScene;
class QVariantAnimation;
class TokenItem;

// One big rounded box for a state (name, description, counter, space for tokens).
class StateNodeItem : public QGraphicsObject {
    Q_OBJECT
    Q_PROPERTY(qreal glow READ glow WRITE setGlow)
public:
    static constexpr qreal kWidth = 210;
    static constexpr qreal kHeight = 190;

    StateNodeItem(ProcessState state, bool presentation);
    QRectF boundingRect() const override;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

    void setCount(int n) { count_ = n; update(); }
    qreal glow() const { return glow_; }
    void setGlow(qreal g) { glow_ = g; update(); }
    void flash();                      // short highlight when a token arrives

private:
    ProcessState state_;
    bool presentation_;
    int count_ = 0;
    qreal glow_ = 0;
};

class StateDiagram : public QGraphicsView {
    Q_OBJECT
public:
    explicit StateDiagram(ProcessManager *manager, QWidget *parent = nullptr);

    void setAnimationDuration(int ms) { animMs_ = ms; }
    void setPresentationMode(bool on);   // bigger tokens and text
    void setSelectedPid(int pid);

signals:
    void processClicked(int pid);
    void stateClicked(ProcessState state);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private slots:
    void onProcessCreated(int pid);
    void onStateChanged(int pid, ProcessState from, ProcessState to);
    void rebuild();

private:
    struct Grid { int cols; qreal spacing; qreal diameter; };
    struct Move { QVariantAnimation *anim; bool travelling; };

    void addArrow(ProcessState from, ProcessState to, const QLineF &line, const QString &label, const QPointF &labelOffset);
    Grid gridFor(int total) const;
    QPointF slotPosition(int stateIndex, int index, int total) const;
    void relayout();                              // counters + neat token positions
    void glideTo(int pid, const QPointF &target, int duration);
    void moveToken(int pid, const QPainterPath &path, int duration, bool travelling, ProcessState arriveState);
    void stopMove(int pid);
    void stopAllMoves();

    ProcessManager *manager_;
    QGraphicsScene *scene_;
    StateNodeItem *nodes_[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
    QHash<int, TokenItem *> tokens_;       // pid -> token
    QVector<int> order_[5];                // pids in each state, in arrival order
    QMap<int, QLineF> arrows_;             // from*10+to -> arrow line (tokens travel along it)
    QHash<int, Move> moves_;               // running animations
    bool presentation_ = false;
    int animMs_ = 500;
    int selectedPid_ = -1;
};
