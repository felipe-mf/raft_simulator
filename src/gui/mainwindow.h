#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "core/simulation.h"

#include <QMainWindow>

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

protected:
    void timerEvent(QTimerEvent *event) override;

private slots:
    void on_actionPlay_toggled(bool checked);
    void on_actionStep_triggered();
    void on_actionReset_triggered();
    void on_actionHeal_triggered();
    void on_actionOpenData_triggered();
    void on_applyButton_clicked();
    void on_sendButton_clicked();
    void on_commandEdit_returnPressed();
    void on_speedSlider_valueChanged(int value);

private:
    void resetSimulation();
    QString takeCommand();

    Ui::MainWindow *ui;
    Simulation m_simulation;
    int m_commandCounter = 0;
};

#endif // MAINWINDOW_H
