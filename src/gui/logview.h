#ifndef LOGVIEW_H
#define LOGVIEW_H

#include <QTableWidget>

class Simulation;

class LogView : public QTableWidget
{
    Q_OBJECT

public:
    explicit LogView(QWidget *parent = nullptr);

    void setSimulation(Simulation *simulation);
    void refresh();

private:
    QString rowLabel(int id) const;

    Simulation *m_simulation = nullptr;
};

#endif // LOGVIEW_H
