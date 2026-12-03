#pragma once
// MainWindow.h - the GUI. It only shows data from ProcessManager / SimulationEngine
// and forwards button clicks to them. No scheduling logic lives here.

#include <QMainWindow>
#include "ProcessManager.h"
#include "SimulationEngine.h"

class QCheckBox;
class QComboBox;
class QFrame;
class QGroupBox;
class QLabel;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;
class QScrollArea;
class QSpinBox;
class QTableView;
class GanttChart;
class ProcessTableModel;
class StateDiagram;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

private slots:
    // process creation
    void createProcessDialog();
    void addSampleProcesses();
    // simulation controls
    void startSimulation();
    void pauseSimulation();
    void resumeSimulation();
    void stepOnce();
    void scheduleNext();
    void blockProcess();
    void unblockProcess();
    void terminateProcess();
    void resetSimulation();
    // demo / presentation
    void startDemo();
    void stopDemo();
    void restartDemo();
    void togglePresentation(bool on);
    // extras
    void showComparison();
    void exportLog();
    void clearLog();
    // reactions to the simulation
    void onAlgorithmChanged();
    void applySpeed();
    void onStateChanged(int pid, ProcessState from, ProcessState to, const QString &message);
    void onEventLogged(int time, const QString &text);
    void onSelectionChanged();
    void selectPid(int pid);
    void showStateExplanation(ProcessState state);
    void refreshUi();

private:
    QWidget *buildHeader();
    QWidget *buildStatsStrip();
    QWidget *buildLeftPanel();
    QWidget *buildCenter();
    QWidget *buildRightPanel();
    QPushButton *makeButton(const QString &text, const QString &shortcut = QString(), const char *objectName = nullptr);
    void connectSignals();
    void loadDemoProcesses();
    void updateButtons();
    void setBanner(const QString &message, const QString &explanation);

    // --- the simulation (the single source of truth) ---
    ProcessManager pm_;
    SimulationEngine engine_;

    // --- widgets ---
    ProcessTableModel *model_ = nullptr;
    StateDiagram *diagram_ = nullptr;
    GanttChart *gantt_ = nullptr;
    QScrollArea *ganttScroll_ = nullptr;
    QTableView *table_ = nullptr;
    QPlainTextEdit *logView_ = nullptr;
    QLabel *bannerLabel_ = nullptr;

    QLabel *statusLabel_ = nullptr, *timeLabel_ = nullptr, *activeLabel_ = nullptr;
    QLabel *algoLabel_ = nullptr, *demoBadge_ = nullptr;
    QLabel *statValues_[8] = {};
    QLabel *infoValues_[9] = {};
    QProgressBar *infoProgress_ = nullptr;
    QLabel *eduLabel_ = nullptr;
    QGroupBox *eduGroup_ = nullptr;

    QGroupBox *demoGroup_ = nullptr, *schedGroup_ = nullptr, *procGroup_ = nullptr;
    QWidget *rightPanel_ = nullptr;
    QPushButton *demoButton_ = nullptr, *restartDemoButton_ = nullptr, *stopDemoButton_ = nullptr;
    QPushButton *createButton_ = nullptr, *sampleButton_ = nullptr;
    QPushButton *startButton_ = nullptr, *pauseButton_ = nullptr, *resumeButton_ = nullptr;
    QPushButton *scheduleButton_ = nullptr, *stepButton_ = nullptr;
    QPushButton *blockButton_ = nullptr, *unblockButton_ = nullptr, *terminateButton_ = nullptr;
    QPushButton *resetButton_ = nullptr, *presentationButton_ = nullptr, *compareButton_ = nullptr;
    QPushButton *clearLogButton_ = nullptr, *exportLogButton_ = nullptr;
    QComboBox *algoCombo_ = nullptr, *speedCombo_ = nullptr;
    QSpinBox *quantumSpin_ = nullptr;
    QCheckBox *eduCheck_ = nullptr;

    int selectedPid_ = -1;
    bool demoMode_ = false;
    bool presentation_ = false;
    bool reloading_ = false;
    int sampleCounter_ = 0;
};
