#ifndef LOGVIEW_H
#define LOGVIEW_H

#include <QTableWidget>

class Simulation;

class LogView : public QTableWidget
{
    Q_OBJECT

public:
    explicit LogView(Simulation *simulation, QWidget *parent = nullptr);

private:
    void refresh();
    QString rowLabel(int id) const;

    Simulation *m_simulation;
};

#endif // LOGVIEW_H
