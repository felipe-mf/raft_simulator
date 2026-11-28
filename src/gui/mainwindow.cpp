#include "gui/mainwindow.h"
#include "./ui_mainwindow.h"

#include <QDesktopServices>
#include <QLabel>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    ui->leftSplitter->setSizes({560, 200});
    ui->clusterView->setSimulation(&m_simulation);
    ui->logView->setSimulation(&m_simulation);

    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                            + QStringLiteral("/nodes");
    m_simulation.setStorageDirectory(dataDir);
    statusBar()->addWidget(new QLabel(QStringLiteral("Estado persistente dos nós: %1").arg(dataDir), this));

    resetSimulation();
    startTimer(25);
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::timerEvent(QTimerEvent *)
{
    if (ui->actionPlay->isChecked())
        m_simulation.advance(ui->speedSlider->value());

    ui->clusterView->update();
    if (m_simulation.takeLogsChanged())
        ui->logView->refresh();
    for (const QString &event : m_simulation.takeEvents())
        ui->eventsEdit->appendPlainText(event);
}

void MainWindow::on_actionPlay_toggled(bool checked)
{
    ui->actionPlay->setText(checked ? QStringLiteral("⏸ Pausar") : QStringLiteral("▶ Executar"));
}

void MainWindow::on_actionStep_triggered()
{
    m_simulation.advance(10);
}

void MainWindow::on_actionReset_triggered()
{
    resetSimulation();
}

void MainWindow::on_actionHeal_triggered()
{
    m_simulation.healPartitions();
}

void MainWindow::on_actionOpenData_triggered()
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_simulation.storageDirectory()));
}

void MainWindow::on_applyButton_clicked()
{
    resetSimulation();
}

void MainWindow::on_sendButton_clicked()
{
    m_simulation.submitCommand(takeCommand());
}

void MainWindow::on_commandEdit_returnPressed()
{
    m_simulation.submitCommand(takeCommand());
}

void MainWindow::on_speedSlider_valueChanged(int value)
{
    ui->speedLabel->setText(QStringLiteral("%1×").arg(value));
}

void MainWindow::resetSimulation()
{
    SimulationConfig config;
    config.nodeCount = ui->nodeCountSpin->value();
    config.raft.electionTimeoutMin = std::min(ui->timeoutMinSpin->value(), ui->timeoutMaxSpin->value());
    config.raft.electionTimeoutMax = std::max(ui->timeoutMinSpin->value(), ui->timeoutMaxSpin->value());
    config.raft.heartbeatInterval = ui->heartbeatSpin->value();
    config.network.latency = ui->latencySpin->value();
    config.network.dropRate = ui->dropRateSpin->value() / 100.0;
    config.seed = ui->seedSpin->value();

    ui->eventsEdit->clear();
    m_commandCounter = 0;
    m_simulation.reset(config);
}

QString MainWindow::takeCommand()
{
    QString command = ui->commandEdit->text().trimmed();
    if (command.isEmpty())
        command = QStringLiteral("x=%1").arg(++m_commandCounter);
    ui->commandEdit->clear();
    return command;
}
