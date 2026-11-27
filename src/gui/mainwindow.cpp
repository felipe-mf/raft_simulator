#include "gui/mainwindow.h"
#include "./ui_mainwindow.h"

#include "gui/clusterview.h"
#include "gui/logview.h"

#include <QAction>
#include <QDesktopServices>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QSplitter>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTabWidget>
#include <QToolBar>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace {

constexpr double simulatedMsPerRealMs = 0.04;

}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_simulation(new Simulation(this))
{
    ui->setupUi(this);
    setWindowTitle(QStringLiteral("Raft Simulator"));
    resize(1280, 820);

    m_clusterView = new ClusterView(m_simulation, this);

    m_events = new QPlainTextEdit(this);
    m_events->setReadOnly(true);
    m_events->setMaximumBlockCount(5000);
    m_events->setFont(QFont(QStringLiteral("monospace")));

    m_logView = new LogView(m_simulation, this);

    auto *tabs = new QTabWidget(this);
    tabs->addTab(m_events, QStringLiteral("Eventos"));
    tabs->addTab(m_logView, QStringLiteral("Logs"));

    auto *left = new QSplitter(Qt::Vertical, this);
    left->addWidget(m_clusterView);
    left->addWidget(tabs);
    left->setStretchFactor(0, 3);
    left->setStretchFactor(1, 1);
    left->setSizes({560, 200});

    auto *split = new QSplitter(Qt::Horizontal, this);
    split->addWidget(left);
    split->addWidget(buildConfigPanel());
    split->setStretchFactor(0, 1);
    split->setStretchFactor(1, 0);
    setCentralWidget(split);

    buildToolBar();

    connect(m_simulation, &Simulation::eventLogged, this, &MainWindow::appendEvent);
    connect(m_clusterView, &ClusterView::commandRequested, this, &MainWindow::submitToNode);
    connect(&m_frameTimer, &QTimer::timeout, this, &MainWindow::onFrame);
    m_frameTimer.setInterval(16);

    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                            + QStringLiteral("/nodes");
    m_simulation->setStorageDirectory(dataDir);
    statusBar()->addWidget(new QLabel(QStringLiteral("Estado persistente dos nós: %1").arg(dataDir), this));

    applyConfigAndReset();
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::buildToolBar()
{
    QToolBar *bar = addToolBar(QStringLiteral("Controles"));
    bar->setMovable(false);

    m_playAction = bar->addAction(QStringLiteral("▶ Executar"));
    m_playAction->setCheckable(true);
    m_playAction->setShortcut(Qt::Key_Space);
    connect(m_playAction, &QAction::toggled, this, &MainWindow::togglePlay);

    QAction *step = bar->addAction(QStringLiteral("Passo +10 ms"));
    step->setShortcut(Qt::Key_Right);
    connect(step, &QAction::triggered, this, &MainWindow::stepOnce);

    QAction *reset = bar->addAction(QStringLiteral("Reiniciar"));
    connect(reset, &QAction::triggered, this, &MainWindow::applyConfigAndReset);

    bar->addSeparator();
    QAction *heal = bar->addAction(QStringLiteral("Curar partições"));
    connect(heal, &QAction::triggered, m_simulation, &Simulation::healPartitions);

    QAction *openData = bar->addAction(QStringLiteral("Abrir pasta de dados"));
    connect(openData, &QAction::triggered, this, [this] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(m_simulation->storageDirectory()));
    });

    bar->addSeparator();
    bar->addWidget(new QLabel(QStringLiteral(" Velocidade "), this));

    m_speedSlider = new QSlider(Qt::Horizontal, this);
    m_speedSlider->setRange(10, 500);
    m_speedSlider->setValue(100);
    m_speedSlider->setFixedWidth(180);
    bar->addWidget(m_speedSlider);

    m_speedLabel = new QLabel(this);
    m_speedLabel->setMinimumWidth(50);
    bar->addWidget(m_speedLabel);
    connect(m_speedSlider, &QSlider::valueChanged, this, &MainWindow::updateSpeedLabel);
    updateSpeedLabel();
}

QWidget *MainWindow::buildConfigPanel()
{
    auto makeSpin = [this](int min, int max, int value, const QString &suffix) {
        auto *spin = new QSpinBox(this);
        spin->setRange(min, max);
        spin->setValue(value);
        spin->setSuffix(suffix);
        return spin;
    };

    const SimulationConfig defaults;
    m_nodeCount = makeSpin(1, 9, defaults.nodeCount, QString());
    m_timeoutMin = makeSpin(20, 5000, defaults.raft.electionTimeoutMin, QStringLiteral(" ms"));
    m_timeoutMax = makeSpin(20, 5000, defaults.raft.electionTimeoutMax, QStringLiteral(" ms"));
    m_heartbeat = makeSpin(5, 2000, defaults.raft.heartbeatInterval, QStringLiteral(" ms"));
    m_latencyMin = makeSpin(1, 2000, defaults.network.latencyMin, QStringLiteral(" ms"));
    m_latencyMax = makeSpin(1, 2000, defaults.network.latencyMax, QStringLiteral(" ms"));
    m_seed = makeSpin(0, 999999, static_cast<int>(defaults.seed), QString());

    m_dropRate = new QDoubleSpinBox(this);
    m_dropRate->setRange(0.0, 100.0);
    m_dropRate->setDecimals(0);
    m_dropRate->setSuffix(QStringLiteral(" %"));
    m_dropRate->setValue(defaults.network.dropRate * 100.0);

    auto *configBox = new QGroupBox(QStringLiteral("Configuração"), this);
    auto *form = new QFormLayout(configBox);
    form->addRow(QStringLiteral("Nós"), m_nodeCount);
    form->addRow(QStringLiteral("Timeout eleição mín."), m_timeoutMin);
    form->addRow(QStringLiteral("Timeout eleição máx."), m_timeoutMax);
    form->addRow(QStringLiteral("Intervalo heartbeat"), m_heartbeat);
    form->addRow(QStringLiteral("Latência mín."), m_latencyMin);
    form->addRow(QStringLiteral("Latência máx."), m_latencyMax);
    form->addRow(QStringLiteral("Perda de mensagens"), m_dropRate);
    form->addRow(QStringLiteral("Semente"), m_seed);

    auto *apply = new QPushButton(QStringLiteral("Aplicar e reiniciar"), this);
    connect(apply, &QPushButton::clicked, this, &MainWindow::applyConfigAndReset);
    form->addRow(apply);

    auto *hint = new QLabel(QStringLiteral("Clique com o botão direito em um nó para enviar um comando "
                                           "diretamente a ele, derrubá-lo, reiniciá-lo ou movê-lo para "
                                           "uma partição de rede."),
                            this);
    hint->setWordWrap(true);

    auto *panel = new QWidget(this);
    auto *layout = new QVBoxLayout(panel);
    layout->addWidget(buildClientPanel());
    layout->addWidget(configBox);
    layout->addWidget(hint);
    layout->addStretch();
    panel->setMinimumWidth(280);
    return panel;
}

QWidget *MainWindow::buildClientPanel()
{
    m_commandEdit = new QLineEdit(this);
    m_commandEdit->setPlaceholderText(QStringLiteral("ex.: x=5 (vazio gera automático)"));
    connect(m_commandEdit, &QLineEdit::returnPressed, this, &MainWindow::submitToLeader);

    auto *send = new QPushButton(QStringLiteral("Enviar ao líder"), this);
    connect(send, &QPushButton::clicked, this, &MainWindow::submitToLeader);

    auto *box = new QGroupBox(QStringLiteral("Cliente"), this);
    auto *layout = new QVBoxLayout(box);
    layout->addWidget(m_commandEdit);
    layout->addWidget(send);
    return box;
}

QString MainWindow::takeCommand()
{
    QString command = m_commandEdit->text().trimmed();
    if (command.isEmpty())
        command = QStringLiteral("x=%1").arg(++m_commandCounter);
    m_commandEdit->clear();
    return command;
}

void MainWindow::submitToLeader()
{
    m_simulation->submitCommand(takeCommand());
}

void MainWindow::submitToNode(int id)
{
    m_simulation->submitCommandTo(id, takeCommand());
}

SimulationConfig MainWindow::configFromPanel() const
{
    SimulationConfig config;
    config.nodeCount = m_nodeCount->value();
    config.raft.electionTimeoutMin = std::min(m_timeoutMin->value(), m_timeoutMax->value());
    config.raft.electionTimeoutMax = std::max(m_timeoutMin->value(), m_timeoutMax->value());
    config.raft.heartbeatInterval = m_heartbeat->value();
    config.network.latencyMin = std::min(m_latencyMin->value(), m_latencyMax->value());
    config.network.latencyMax = std::max(m_latencyMin->value(), m_latencyMax->value());
    config.network.dropRate = m_dropRate->value() / 100.0;
    config.seed = static_cast<std::uint32_t>(m_seed->value());
    return config;
}

void MainWindow::applyConfigAndReset()
{
    m_events->clear();
    m_pendingMs = 0.0;
    m_commandCounter = 0;
    m_simulation->reset(configFromPanel());
}

void MainWindow::togglePlay(bool playing)
{
    m_playAction->setText(playing ? QStringLiteral("⏸ Pausar") : QStringLiteral("▶ Executar"));
    if (playing) {
        m_pendingMs = 0.0;
        m_frameClock.start();
        m_frameTimer.start();
    } else {
        m_frameTimer.stop();
    }
}

void MainWindow::onFrame()
{
    m_pendingMs += m_frameClock.restart() * speed() * simulatedMsPerRealMs;
    const double whole = std::floor(m_pendingMs);
    m_pendingMs -= whole;
    if (whole > 0)
        m_simulation->advance(static_cast<SimTime>(whole));
}

void MainWindow::stepOnce()
{
    m_simulation->advance(10);
}

double MainWindow::speed() const
{
    return m_speedSlider->value() / 100.0;
}

void MainWindow::updateSpeedLabel()
{
    m_speedLabel->setText(QStringLiteral("%1×").arg(speed(), 0, 'f', 2));
}

void MainWindow::appendEvent(qint64 time, const QString &text)
{
    m_events->appendPlainText(QStringLiteral("[%1 ms] %2").arg(time, 7).arg(text));
}
