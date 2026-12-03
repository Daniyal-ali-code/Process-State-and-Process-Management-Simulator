#include "MainWindow.h"
#include "GanttChart.h"
#include "ProcessTableModel.h"
#include "StateDiagram.h"
#include "Theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QStatusBar>
#include <QTableView>
#include <QTableWidget>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>

// ------------------------------------------------------------------
// Small dialog used by "Create Process". It validates the input.
// ------------------------------------------------------------------
class ProcessDialog : public QDialog {
public:
    ProcessDialog(int defaultArrival, QWidget *parent) : QDialog(parent)
    {
        setWindowTitle("Create Process");
        auto *form = new QFormLayout(this);

        nameEdit = new QLineEdit("Process", this);
        nameEdit->setMaxLength(20);
        burst = new QSpinBox(this);       burst->setRange(1, 99);       burst->setValue(5);
        priority = new QSpinBox(this);    priority->setRange(1, 10);    priority->setValue(1);
        arrival = new QSpinBox(this);     arrival->setRange(0, 999);    arrival->setValue(defaultArrival);
        ioAfter = new QSpinBox(this);     ioAfter->setRange(0, 98);     ioAfter->setSpecialValueText("no I/O");
        ioDuration = new QSpinBox(this);  ioDuration->setRange(1, 20);  ioDuration->setValue(2);

        form->addRow("Process name", nameEdit);
        form->addRow("CPU burst time", burst);
        form->addRow("Priority (1 = highest)", priority);
        form->addRow("Arrival time", arrival);
        form->addRow("I/O request after (CPU units)", ioAfter);
        form->addRow("I/O duration (time units)", ioDuration);

        auto *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        connect(box, &QDialogButtonBox::accepted, this, &ProcessDialog::accept);
        connect(box, &QDialogButtonBox::rejected, this, &ProcessDialog::reject);
        form->addRow(box);
    }

    void accept() override
    {
        if (nameEdit->text().trimmed().isEmpty()) {
            QMessageBox::warning(this, "Invalid input", "Please enter a process name.");
            return;
        }
        if (ioAfter->value() > 0 && ioAfter->value() >= burst->value()) {
            QMessageBox::warning(this, "Invalid input",
                                 "The I/O request must happen before the burst ends (I/O after < burst time).");
            return;
        }
        QDialog::accept();
    }

    QLineEdit *nameEdit;
    QSpinBox *burst, *priority, *arrival, *ioAfter, *ioDuration;
};

// ------------------------------------------------------------------
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), engine_(&pm_)
{
    setWindowTitle("Process Management Simulator");
    resize(1560, 940);

    model_ = new ProcessTableModel(&pm_, this);

    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(14, 12, 14, 10);
    root->setSpacing(10);
    root->addWidget(buildHeader());
    root->addWidget(buildStatsStrip());

    auto *body = new QHBoxLayout;
    body->setSpacing(10);
    body->addWidget(buildLeftPanel());
    body->addWidget(buildCenter(), 1);
    rightPanel_ = buildRightPanel();
    body->addWidget(rightPanel_);
    root->addLayout(body, 1);
    setCentralWidget(central);

    connectSignals();
    applySpeed();
    onAlgorithmChanged();
    showStateExplanation(ProcessState::New);
    setBanner("Press START DEMO to watch five processes move between the states.", QString());
    statusBar()->showMessage("Ready. Press START DEMO (Ctrl+D) or create a process (Ctrl+N).");
    refreshUi();
}

// ---------------------------------------------------------------- UI building
QPushButton *MainWindow::makeButton(const QString &text, const QString &shortcut, const char *objectName)
{
    auto *b = new QPushButton(text);
    if (objectName) b->setObjectName(objectName);
    if (!shortcut.isEmpty()) {
        b->setShortcut(QKeySequence(shortcut));
        b->setToolTip("Shortcut: " + shortcut);
    }
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

static QLabel *makeLabel(const QString &text, const char *objectName = nullptr)
{
    auto *l = new QLabel(text);
    if (objectName) l->setObjectName(objectName);
    return l;
}

QWidget *MainWindow::buildHeader()
{
    auto *frame = new QFrame;
    frame->setObjectName("header");
    auto *row = new QHBoxLayout(frame);
    row->setContentsMargins(18, 10, 18, 10);

    auto *titles = new QVBoxLayout;
    titles->setSpacing(0);
    titles->addWidget(makeLabel("Process Management Simulator", "title"));
    titles->addWidget(makeLabel("Operating Systems | Process Scheduling & State Transitions", "subtitle"));
    row->addLayout(titles);
    row->addStretch(1);

    demoBadge_ = makeLabel("DEMO MODE", "demoBadge");
    demoBadge_->hide();
    algoLabel_ = new QLabel;
    statusLabel_ = new QLabel;
    timeLabel_ = new QLabel;
    activeLabel_ = new QLabel;
    for (QLabel *l : {algoLabel_, statusLabel_, timeLabel_, activeLabel_}) l->setStyleSheet("font-size:14px; font-weight:bold;");
    row->addWidget(demoBadge_);
    row->addSpacing(14);
    row->addWidget(algoLabel_);
    row->addSpacing(18);
    row->addWidget(statusLabel_);
    row->addSpacing(18);
    row->addWidget(timeLabel_);
    row->addSpacing(18);
    row->addWidget(activeLabel_);
    return frame;
}

QWidget *MainWindow::buildStatsStrip()
{
    auto *strip = new QWidget;
    auto *row = new QHBoxLayout(strip);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(8);
    static const char *titles[8] = {"TOTAL", "NEW", "READY", "RUNNING", "WAITING", "TERMINATED", "COMPLETED", "CPU UTILIZATION"};
    for (int i = 0; i < 8; ++i) {
        auto *card = new QFrame;
        card->setObjectName("card");
        auto *v = new QVBoxLayout(card);
        v->setContentsMargins(12, 6, 12, 6);
        v->setSpacing(0);
        v->addWidget(makeLabel(titles[i], "cardTitle"));
        statValues_[i] = makeLabel("0", "cardValue");
        v->addWidget(statValues_[i]);
        row->addWidget(card, 1);
    }
    statValues_[5]->setToolTip("Includes processes killed by the user");
    statValues_[6]->setToolTip("Processes that finished their whole CPU burst");
    return strip;
}

QWidget *MainWindow::buildLeftPanel()
{
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFixedWidth(290);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *content = new QWidget;
    auto *col = new QVBoxLayout(content);
    col->setContentsMargins(0, 0, 6, 0);
    col->setSpacing(6);

    // Demo
    demoGroup_ = new QGroupBox("Demonstration");
    auto *dl = new QVBoxLayout(demoGroup_);
    demoButton_ = makeButton("START DEMO", "Ctrl+D", "demoButton");
    restartDemoButton_ = makeButton("Restart Demo");
    stopDemoButton_ = makeButton("Stop Demo");
    auto *demoRow = new QHBoxLayout;
    demoRow->addWidget(restartDemoButton_);
    demoRow->addWidget(stopDemoButton_);
    dl->addWidget(demoButton_);
    dl->addLayout(demoRow);
    col->addWidget(demoGroup_);

    // Scheduler
    schedGroup_ = new QGroupBox("Scheduler");
    auto *sl = new QFormLayout(schedGroup_);
    algoCombo_ = new QComboBox;
    algoCombo_->addItems({"FCFS", "SJF (non-preemptive)", "Round Robin"});
    quantumSpin_ = new QSpinBox;
    quantumSpin_->setRange(1, 20);
    quantumSpin_->setValue(2);
    sl->addRow("Algorithm", algoCombo_);
    sl->addRow("Time quantum", quantumSpin_);
    col->addWidget(schedGroup_);

    // Processes
    procGroup_ = new QGroupBox("Processes");
    auto *pl = new QVBoxLayout(procGroup_);
    createButton_ = makeButton("Create Process...", "Ctrl+N");
    sampleButton_ = makeButton("Add 5 Sample Processes");
    pl->addWidget(createButton_);
    pl->addWidget(sampleButton_);
    col->addWidget(procGroup_);

    // Simulation controls
    auto *runGroup = new QGroupBox("Simulation");
    auto *rl = new QVBoxLayout(runGroup);
    startButton_ = makeButton("Start Simulation", "F5");
    pauseButton_ = makeButton("Pause Simulation", "F6");
    resumeButton_ = makeButton("Resume Simulation", "F7");
    scheduleButton_ = makeButton("Schedule Next Process", "F8");
    stepButton_ = makeButton("Step (1 time unit)", "F9");
    blockButton_ = makeButton("Block Running Process", "Ctrl+B");
    unblockButton_ = makeButton("Unblock Process", "Ctrl+U");
    terminateButton_ = makeButton("Terminate Selected Process", "Del", "dangerButton");
    resetButton_ = makeButton("Reset Simulation", "Ctrl+R");
    for (QPushButton *b : {startButton_, pauseButton_, resumeButton_, scheduleButton_, stepButton_,
                           blockButton_, unblockButton_, terminateButton_, resetButton_})
        rl->addWidget(b);
    speedCombo_ = new QComboBox;
    speedCombo_->addItems({"Slow", "Normal", "Fast"});
    speedCombo_->setCurrentIndex(0);
    auto *speedRow = new QHBoxLayout;
    speedRow->addWidget(new QLabel("Speed"));
    speedRow->addWidget(speedCombo_, 1);
    rl->addLayout(speedRow);
    col->addWidget(runGroup);

    // View
    auto *viewGroup = new QGroupBox("View");
    auto *vl = new QVBoxLayout(viewGroup);
    presentationButton_ = makeButton("Presentation Mode", "F11");
    presentationButton_->setCheckable(true);
    compareButton_ = makeButton("Compare Algorithms");
    eduCheck_ = new QCheckBox("Educational explanations");
    eduCheck_->setChecked(true);
    vl->addWidget(presentationButton_);
    vl->addWidget(compareButton_);
    vl->addWidget(eduCheck_);
    col->addWidget(viewGroup);

    col->addStretch(1);
    scroll->setWidget(content);
    return scroll;
}

QWidget *MainWindow::buildCenter()
{
    auto *w = new QWidget;
    auto *col = new QVBoxLayout(w);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(8);

    diagram_ = new StateDiagram(&pm_);
    col->addWidget(diagram_, 6);

    bannerLabel_ = new QLabel;
    bannerLabel_->setObjectName("banner");
    bannerLabel_->setWordWrap(true);
    bannerLabel_->setMinimumHeight(54);
    col->addWidget(bannerLabel_);

    table_ = new QTableView;
    table_->setModel(model_);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->verticalHeader()->setVisible(false);
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table_->setMinimumHeight(130);
    col->addWidget(table_, 2);

    gantt_ = new GanttChart(&engine_);
    ganttScroll_ = new QScrollArea;
    ganttScroll_->setWidget(gantt_);
    ganttScroll_->setWidgetResizable(false);
    ganttScroll_->setFixedHeight(100);
    col->addWidget(ganttScroll_);
    return w;
}

QWidget *MainWindow::buildRightPanel()
{
    auto *w = new QWidget;
    w->setFixedWidth(330);
    auto *col = new QVBoxLayout(w);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(6);

    auto *infoGroup = new QGroupBox("Process Information");
    auto *form = new QFormLayout(infoGroup);
    static const char *names[9] = {"PID", "Name", "State", "Priority", "Arrival time", "Original burst",
                                   "Remaining burst", "CPU time used", "State transitions"};
    for (int i = 0; i < 9; ++i) {
        infoValues_[i] = new QLabel("-");
        form->addRow(names[i], infoValues_[i]);
    }
    infoProgress_ = new QProgressBar;
    infoProgress_->setRange(0, 100);
    form->addRow("Progress", infoProgress_);
    col->addWidget(infoGroup);

    eduGroup_ = new QGroupBox("Learn");
    auto *el = new QVBoxLayout(eduGroup_);
    eduLabel_ = new QLabel;
    eduLabel_->setWordWrap(true);
    eduLabel_->setTextFormat(Qt::RichText);
    el->addWidget(eduLabel_);
    col->addWidget(eduGroup_);

    auto *logGroup = new QGroupBox("Event Log");
    auto *ll = new QVBoxLayout(logGroup);
    logView_ = new QPlainTextEdit;
    logView_->setReadOnly(true);
    logView_->setMaximumBlockCount(5000);
    ll->addWidget(logView_);
    auto *btnRow = new QHBoxLayout;
    clearLogButton_ = makeButton("Clear Log", "Ctrl+L");
    exportLogButton_ = makeButton("Export...", "Ctrl+E");
    btnRow->addWidget(clearLogButton_);
    btnRow->addWidget(exportLogButton_);
    ll->addLayout(btnRow);
    col->addWidget(logGroup, 1);
    return w;
}

void MainWindow::connectSignals()
{
    connect(createButton_, &QPushButton::clicked, this, &MainWindow::createProcessDialog);
    connect(sampleButton_, &QPushButton::clicked, this, &MainWindow::addSampleProcesses);
    connect(startButton_, &QPushButton::clicked, this, &MainWindow::startSimulation);
    connect(pauseButton_, &QPushButton::clicked, this, &MainWindow::pauseSimulation);
    connect(resumeButton_, &QPushButton::clicked, this, &MainWindow::resumeSimulation);
    connect(stepButton_, &QPushButton::clicked, this, &MainWindow::stepOnce);
    connect(scheduleButton_, &QPushButton::clicked, this, &MainWindow::scheduleNext);
    connect(blockButton_, &QPushButton::clicked, this, &MainWindow::blockProcess);
    connect(unblockButton_, &QPushButton::clicked, this, &MainWindow::unblockProcess);
    connect(terminateButton_, &QPushButton::clicked, this, &MainWindow::terminateProcess);
    connect(resetButton_, &QPushButton::clicked, this, &MainWindow::resetSimulation);
    connect(demoButton_, &QPushButton::clicked, this, &MainWindow::startDemo);
    connect(stopDemoButton_, &QPushButton::clicked, this, &MainWindow::stopDemo);
    connect(restartDemoButton_, &QPushButton::clicked, this, &MainWindow::restartDemo);
    connect(presentationButton_, &QPushButton::toggled, this, &MainWindow::togglePresentation);
    connect(compareButton_, &QPushButton::clicked, this, &MainWindow::showComparison);
    connect(clearLogButton_, &QPushButton::clicked, this, &MainWindow::clearLog);
    connect(exportLogButton_, &QPushButton::clicked, this, &MainWindow::exportLog);
    connect(algoCombo_, &QComboBox::currentIndexChanged, this, &MainWindow::onAlgorithmChanged);
    connect(quantumSpin_, &QSpinBox::valueChanged, this, &MainWindow::onAlgorithmChanged);
    connect(speedCombo_, &QComboBox::currentIndexChanged, this, &MainWindow::applySpeed);
    connect(eduCheck_, &QCheckBox::toggled, this, [this](bool on) { eduGroup_->setVisible(on); });

    // The simulation is the single source of truth: everything below only REACTS to it.
    connect(&pm_, &ProcessManager::stateChanged, this, &MainWindow::onStateChanged);
    connect(&pm_, &ProcessManager::eventLogged, this, &MainWindow::onEventLogged);
    connect(&pm_, &ProcessManager::operationRejected, this,
            [this](const QString &text) { statusBar()->showMessage("Not allowed: " + text, 6000); });
    connect(&pm_, &ProcessManager::dataChanged, this, &MainWindow::refreshUi);
    connect(&pm_, &ProcessManager::processCreated, this, [this](int pid) {
        const int keep = selectedPid_;
        reloading_ = true;
        model_->reload();
        reloading_ = false;
        if (keep != -1) selectPid(keep);
        const Process *p = pm_.find(pid);
        if (p) setBanner(QString("%1: %2 has been created and is in the NEW state.").arg(p->label(), p->name),
                         stateExplanation(ProcessState::New));
    });
    connect(&pm_, &ProcessManager::managerReset, this, [this]() {
        selectedPid_ = -1;
        reloading_ = true;
        model_->reload();
        reloading_ = false;
    });
    connect(&engine_, &SimulationEngine::ticked, this, &MainWindow::refreshUi);
    connect(&engine_, &SimulationEngine::runStateChanged, this, &MainWindow::refreshUi);
    connect(&engine_, &SimulationEngine::simulationFinished, this, [this]() {
        setBanner("All processes have finished or been terminated. The simulation is complete.",
                  "Press Reset, create new processes, or restart the demo.");
    });

    connect(table_->selectionModel(), &QItemSelectionModel::selectionChanged, this, &MainWindow::onSelectionChanged);
    connect(diagram_, &StateDiagram::processClicked, this, &MainWindow::selectPid);
    connect(diagram_, &StateDiagram::stateClicked, this, &MainWindow::showStateExplanation);
}

// ------------------------------------------------------------ process creation
void MainWindow::createProcessDialog()
{
    ProcessDialog dlg(pm_.clock(), this);
    if (dlg.exec() != QDialog::Accepted) return;
    pm_.createProcess(dlg.nameEdit->text().trimmed(), dlg.burst->value(), dlg.priority->value(),
                      dlg.arrival->value(), dlg.ioAfter->value(), dlg.ioDuration->value());
}

void MainWindow::addSampleProcesses()
{
    static const char *names[] = {"Compiler", "Terminal", "Database", "Chat App", "Backup",
                                  "Photo Viewer", "Updater", "Calculator"};
    QRandomGenerator *rng = QRandomGenerator::global();
    for (int i = 0; i < 5; ++i) {
        const int burst = rng->bounded(2, 10);
        const int priority = rng->bounded(1, 6);
        const int arrival = pm_.clock() + rng->bounded(0, 5);
        int ioAfter = 0;
        if (burst >= 4 && rng->bounded(0, 3) == 0) ioAfter = rng->bounded(1, burst);  // 1 .. burst-1
        pm_.createProcess(names[sampleCounter_++ % 8], burst, priority, arrival, ioAfter, 2);
    }
}

// ----------------------------------------------------------- simulation controls
void MainWindow::startSimulation()
{
    if (pm_.processes().isEmpty()) {
        QMessageBox::information(this, "No processes", "Create at least one process first (or press START DEMO).");
        return;
    }
    if (pm_.allFinished()) {
        QMessageBox::information(this, "Finished", "All processes are terminated. Reset or create new processes.");
        return;
    }
    applySpeed();
    engine_.start();
}

void MainWindow::pauseSimulation() { engine_.pause(); }
void MainWindow::resumeSimulation() { engine_.resume(); }

void MainWindow::stepOnce()
{
    if (engine_.runState() == SimulationEngine::RunState::Running) return;
    if (pm_.processes().isEmpty() || pm_.allFinished()) {
        statusBar()->showMessage("Nothing to simulate: create processes first.", 4000);
        return;
    }
    engine_.tick();
}

void MainWindow::scheduleNext()
{
    if (engine_.runState() == SimulationEngine::RunState::Running) return;  // automatic mode does it
    engine_.scheduleNext();
}

void MainWindow::blockProcess()
{
    const int pid = pm_.runningPid();
    if (pid == -1) {
        pm_.reject("No process is RUNNING, so there is nothing to block.");
        return;
    }
    pm_.block(pid, -1, "blocked by the user - press Unblock to wake it");
}

void MainWindow::unblockProcess()
{
    int pid = -1;
    const Process *sel = selectedPid_ != -1 ? pm_.find(selectedPid_) : nullptr;
    if (sel && sel->state == ProcessState::Waiting) {
        pid = sel->pid;
    } else {
        for (const Process &p : pm_.processes())
            if (p.state == ProcessState::Waiting) { pid = p.pid; break; }
    }
    if (pid == -1) {
        pm_.reject("No process is WAITING.");
        return;
    }
    pm_.unblock(pid, "unblocked by the user");
}

void MainWindow::terminateProcess()
{
    int pid = selectedPid_;
    if (pid == -1) pid = pm_.runningPid();      // nothing selected: use the running process
    if (pid == -1) {
        pm_.reject("Select a process in the table (or click its token) first.");
        return;
    }
    pm_.terminate(pid);
}

void MainWindow::resetSimulation()
{
    demoMode_ = false;
    engine_.reset();
    logView_->clear();
    setBanner("Simulation reset. Create processes or press START DEMO.", QString());
    updateButtons();
}

// ---------------------------------------------------------------- demo mode
// Five fixed processes: the same values every time, so a demo is predictable.
void MainWindow::loadDemoProcesses()
{
    resetSimulation();
    algoCombo_->setCurrentIndex(2);       // Round Robin
    quantumSpin_->setValue(2);
    onAlgorithmChanged();

    struct Demo { const char *name; int burst, priority, arrival, ioAfter, ioDuration; };
    static const Demo demo[] = {
        {"Browser",       6, 2, 0, 3, 2},   // asks for I/O after 3 CPU units
        {"Music Player",  4, 1, 1, 0, 0},
        {"Text Editor",   8, 3, 2, 4, 3},   // asks for I/O after 4 CPU units
        {"File Manager",  3, 2, 3, 0, 0},
        {"Media Player",  5, 1, 4, 0, 0},
    };
    for (const Demo &d : demo)
        pm_.createProcess(d.name, d.burst, d.priority, d.arrival, d.ioAfter, d.ioDuration);
    demoMode_ = true;
}

void MainWindow::startDemo()
{
    if (!demoMode_ && !pm_.processes().isEmpty()) {
        const auto answer = QMessageBox::question(this, "Start demo",
            "Starting the demo will reset the current simulation. Continue?");
        if (answer != QMessageBox::Yes) return;
    }
    loadDemoProcesses();
    setBanner("DEMO: five processes were created (all NEW). The simulation starts now.", QString());
    applySpeed();
    engine_.start();
    updateButtons();
}

void MainWindow::stopDemo()
{
    // Keep demoMode_ true so Restart Demo remains available after stopping.
    // Reset Simulation is responsible for leaving demo mode.
    engine_.pause();
    setBanner("Demo stopped. The processes stay as they are - use Resume, Step, Restart Demo or Reset.", QString());
    updateButtons();
}

void MainWindow::restartDemo() { startDemo(); }

void MainWindow::togglePresentation(bool on)
{
    presentation_ = on;
    schedGroup_->setVisible(!on);
    procGroup_->setVisible(!on);
    rightPanel_->setVisible(!on);
    diagram_->setPresentationMode(on);
    bannerLabel_->setStyleSheet(on ? "font-size:22px;" : "font-size:13px;");
    table_->setStyleSheet(on ? "font-size:16px;" : "");
    bannerLabel_->setMinimumHeight(on ? 90 : 54);
    if (on) showFullScreen(); else showNormal();
    applySpeed();                        // presentation animations are slower
}

// ------------------------------------------------------------------ extras
void MainWindow::showComparison()
{
    if (pm_.processes().isEmpty()) {
        QMessageBox::information(this, "No processes", "Create processes (or run the demo) first.");
        return;
    }
    const QVector<ComparisonResult> results = compareAlgorithms(pm_.processes(), quantumSpin_->value());

    QDialog dlg(this);
    dlg.setWindowTitle("Scheduling comparison");
    dlg.resize(760, 300);
    auto *col = new QVBoxLayout(&dlg);
    col->addWidget(new QLabel(QString("Same workload (original burst/arrival times), Round Robin quantum = %1.")
                                  .arg(quantumSpin_->value())));
    auto *t = new QTableWidget(static_cast<int>(results.size()), 6, &dlg);
    t->setHorizontalHeaderLabels({"Algorithm", "Avg waiting time", "Avg turnaround", "Total time",
                                  "CPU utilization %", "Dispatches"});
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    t->verticalHeader()->setVisible(false);
    double best = results.first().avgWaiting;
    for (const ComparisonResult &r : results) best = qMin(best, r.avgWaiting);
    for (int i = 0; i < results.size(); ++i) {
        const ComparisonResult &r = results[i];
        const QStringList cells = {r.algorithm, QString::number(r.avgWaiting, 'f', 2),
                                   QString::number(r.avgTurnaround, 'f', 2), QString::number(r.totalTime),
                                   QString::number(r.utilization, 'f', 1), QString::number(r.contextSwitches)};
        for (int c = 0; c < 6; ++c) {
            auto *item = new QTableWidgetItem(cells[c]);
            item->setTextAlignment(Qt::AlignCenter);
            if (r.avgWaiting == best) item->setBackground(QColor(61, 220, 132, 70));
            t->setItem(i, c, item);
        }
    }
    col->addWidget(t);
    auto *note = new QLabel("Waiting time = time spent in the READY queue. The green row has the lowest average waiting time. "
                            "Time spent in WAITING (I/O) is not counted as waiting time.");
    note->setWordWrap(true);
    col->addWidget(note);
    dlg.exec();
}

void MainWindow::exportLog()
{
    const QString path = QFileDialog::getSaveFileName(this, "Export activity log", "process_log.txt",
                                                      "Text files (*.txt)");
    if (path.isEmpty()) return;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Export failed", "Could not write the file.");
        return;
    }
    QTextStream out(&file);
    out << logView_->toPlainText() << "\n";
    statusBar()->showMessage("Log exported to " + path, 5000);
}

void MainWindow::clearLog() { logView_->clear(); }

// ------------------------------------------------------ reactions / refreshing
void MainWindow::onAlgorithmChanged()
{
    SchedulingAlgorithm alg = SchedulingAlgorithm::FCFS;
    if (algoCombo_->currentIndex() == 1) alg = SchedulingAlgorithm::SJF;
    if (algoCombo_->currentIndex() == 2) alg = SchedulingAlgorithm::RoundRobin;
    engine_.scheduler().setAlgorithm(alg);
    engine_.scheduler().setTimeQuantum(quantumSpin_->value());
    quantumSpin_->setEnabled(alg == SchedulingAlgorithm::RoundRobin && !engine_.sessionLocked());
    algoCombo_->setToolTip(engine_.scheduler().description());
    refreshUi();
}

void MainWindow::applySpeed()
{
    static const int intervals[3] = {1600, 1000, 450};
    double ms = intervals[qBound(0, speedCombo_->currentIndex(), 2)];
    if (presentation_) ms *= 1.35;                       // slightly slower for the audience
    engine_.setTickIntervalMs(static_cast<int>(ms));
    diagram_->setAnimationDuration(qMin(1200, static_cast<int>(ms * 0.55)));
}

void MainWindow::setBanner(const QString &message, const QString &explanation)
{
    QString html = "<b>" + message.toHtmlEscaped() + "</b>";
    if (eduCheck_->isChecked() && !explanation.isEmpty())
        html += "<br><span style='color:#9AA6C4'>" + explanation.toHtmlEscaped() + "</span>";
    bannerLabel_->setText(html);
}

void MainWindow::onStateChanged(int, ProcessState from, ProcessState to, const QString &message)
{
    setBanner(message, transitionExplanation(from, to));
}

void MainWindow::onEventLogged(int time, const QString &text)
{
    const QString stamp = QString("[%1:%2] ").arg(time / 60, 2, 10, QChar('0')).arg(time % 60, 2, 10, QChar('0'));
    logView_->appendPlainText(stamp + text);
}

void MainWindow::onSelectionChanged()
{
    if (reloading_) return;
    const QModelIndex idx = table_->currentIndex();
    selectedPid_ = (idx.isValid() && idx.row() < pm_.processes().size()) ? pm_.processes()[idx.row()].pid : -1;
    diagram_->setSelectedPid(selectedPid_);
    const Process *p = pm_.find(selectedPid_);
    if (p) showStateExplanation(p->state);
    refreshUi();
}

void MainWindow::selectPid(int pid)
{
    for (int row = 0; row < pm_.processes().size(); ++row) {
        if (pm_.processes()[row].pid == pid) {
            table_->selectRow(row);
            return;
        }
    }
}

void MainWindow::showStateExplanation(ProcessState state)
{
    eduLabel_->setText(QString("<b style='color:%1'>%2</b><br>%3")
                           .arg(Theme::stateColor(state).name(), stateToString(state), stateExplanation(state)));
}

void MainWindow::updateButtons()
{
    const auto rs = engine_.runState();
    const bool running = (rs == SimulationEngine::RunState::Running);
    const bool paused = (rs == SimulationEngine::RunState::Paused);
    const bool any = !pm_.processes().isEmpty();
    const bool finished = pm_.allFinished();

    startButton_->setEnabled(rs == SimulationEngine::RunState::Stopped && any && !finished);
    pauseButton_->setEnabled(running);
    resumeButton_->setEnabled(paused);
    scheduleButton_->setEnabled(!running && any && !finished);
    stepButton_->setEnabled(!running && any && !finished);
    blockButton_->setEnabled(pm_.runningPid() != -1);
    unblockButton_->setEnabled(pm_.countInState(ProcessState::Waiting) > 0);
    terminateButton_->setEnabled(any && !finished);
    restartDemoButton_->setEnabled(demoMode_);
    stopDemoButton_->setEnabled(demoMode_);
    algoCombo_->setEnabled(!engine_.sessionLocked());
    quantumSpin_->setEnabled(engine_.scheduler().algorithm() == SchedulingAlgorithm::RoundRobin
                             && !engine_.sessionLocked());
}

// Redraws everything that shows numbers. All values come from pm_ / engine_.
void MainWindow::refreshUi()
{
    if (!statValues_[0] || !table_ || !gantt_) return;   // still building the window

    // header
    const auto rs = engine_.runState();
    QString status = "STOPPED", color = "#8A93A6";
    if (rs == SimulationEngine::RunState::Running) { status = "RUNNING"; color = "#3DDC84"; }
    else if (rs == SimulationEngine::RunState::Paused) { status = "PAUSED"; color = "#FFA640"; }
    else if (pm_.allFinished()) { status = "FINISHED"; color = "#4C8DFF"; }
    statusLabel_->setText("Status: " + status);
    statusLabel_->setStyleSheet(QString("font-size:14px; font-weight:bold; color:%1;").arg(color));
    const int t = pm_.clock();
    timeLabel_->setText(QString("Time: %1 (%2:%3)").arg(t).arg(t / 60, 2, 10, QChar('0')).arg(t % 60, 2, 10, QChar('0')));
    activeLabel_->setText(QString("Active processes: %1")
                              .arg(pm_.processes().size() - pm_.countInState(ProcessState::Terminated)));
    algoLabel_->setText("Scheduler: " + engine_.scheduler().algorithmName()
                        + (engine_.scheduler().algorithm() == SchedulingAlgorithm::RoundRobin
                               ? QString(" (q=%1)").arg(engine_.scheduler().timeQuantum()) : QString()));
    demoBadge_->setVisible(demoMode_);

    // statistics
    statValues_[0]->setText(QString::number(pm_.processes().size()));
    statValues_[1]->setText(QString::number(pm_.countInState(ProcessState::New)));
    statValues_[2]->setText(QString::number(pm_.countInState(ProcessState::Ready)));
    statValues_[3]->setText(QString::number(pm_.countInState(ProcessState::Running)));
    statValues_[4]->setText(QString::number(pm_.countInState(ProcessState::Waiting)));
    statValues_[5]->setText(QString("%1 (%2 killed)").arg(pm_.countInState(ProcessState::Terminated)).arg(pm_.killedCount()));
    statValues_[6]->setText(QString::number(pm_.completedCount()));
    statValues_[7]->setText(QString("%1 %").arg(engine_.cpuUtilization(), 0, 'f', 1));

    // table + Gantt chart
    model_->refresh();
    gantt_->refresh();
    QScrollBar *bar = ganttScroll_->horizontalScrollBar();
    QTimer::singleShot(0, bar, [bar]() { bar->setValue(bar->maximum()); });

    // information panel for the selected process
    const Process *p = selectedPid_ != -1 ? pm_.find(selectedPid_) : nullptr;
    if (p) {
        infoValues_[0]->setText(p->label());
        infoValues_[1]->setText(p->name);
        infoValues_[2]->setText(stateToString(p->state));
        infoValues_[3]->setText(QString::number(p->priority));
        infoValues_[4]->setText(QString::number(p->arrivalTime));
        infoValues_[5]->setText(QString::number(p->burstTime));
        infoValues_[6]->setText(QString::number(p->remainingTime));
        infoValues_[7]->setText(QString::number(p->cpuTimeUsed));
        infoValues_[8]->setText(QString::number(p->transitionCount));
        infoProgress_->setValue(p->progressPercent());
    } else {
        for (QLabel *l : infoValues_) l->setText("-");
        infoProgress_->setValue(0);
    }
    updateButtons();
}
