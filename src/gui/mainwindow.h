#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "core/simulation.h"

#include <QElapsedTimer>
#include <QMainWindow>
#include <QTimer>

class QAction;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QSlider;
class QSpinBox;
class ClusterView;
class LogView;

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void onFrame();
    void togglePlay(bool playing);
    void stepOnce();
    void applyConfigAndReset();
    void updateSpeedLabel();
    void appendEvent(qint64 time, const QString &text);
    void submitToLeader();
    void submitToNode(int id);

private:
    void buildToolBar();
    QWidget *buildConfigPanel();
    QWidget *buildClientPanel();
    QString takeCommand();
    SimulationConfig configFromPanel() const;
    double speed() const;

    Ui::MainWindow *ui;
    Simulation *m_simulation;
    ClusterView *m_clusterView = nullptr;
    LogView *m_logView = nullptr;

    QTimer m_frameTimer;
    QElapsedTimer m_frameClock;
    double m_pendingMs = 0.0;

    QAction *m_playAction = nullptr;
    QSlider *m_speedSlider = nullptr;
    QLabel *m_speedLabel = nullptr;

    QSpinBox *m_nodeCount = nullptr;
    QSpinBox *m_timeoutMin = nullptr;
    QSpinBox *m_timeoutMax = nullptr;
    QSpinBox *m_heartbeat = nullptr;
    QSpinBox *m_latencyMin = nullptr;
    QSpinBox *m_latencyMax = nullptr;
    QDoubleSpinBox *m_dropRate = nullptr;
    QSpinBox *m_seed = nullptr;

    QPlainTextEdit *m_events = nullptr;
    QLineEdit *m_commandEdit = nullptr;
    int m_commandCounter = 0;
};

#endif // MAINWINDOW_H
