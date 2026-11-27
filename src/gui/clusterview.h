#ifndef CLUSTERVIEW_H
#define CLUSTERVIEW_H

#include <QColor>
#include <QPointF>
#include <QWidget>

class QPainter;
class Simulation;
struct InFlightMessage;

class ClusterView : public QWidget
{
    Q_OBJECT

public:
    explicit ClusterView(Simulation *simulation, QWidget *parent = nullptr);

    QSize minimumSizeHint() const override;

signals:
    void commandRequested(int id);

protected:
    void paintEvent(QPaintEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;

private:
    int nodeAt(const QPointF &position) const;
    QPointF nodeCenter(int id) const;
    double nodeRadius() const;

    void drawLinks(QPainter &painter) const;
    void drawMessages(QPainter &painter) const;
    void drawMessage(QPainter &painter, const InFlightMessage &item) const;
    void drawNodes(QPainter &painter) const;
    void drawNode(QPainter &painter, int id) const;
    void drawHud(QPainter &painter) const;

    static QColor messageColor(const InFlightMessage &item);

    Simulation *m_simulation;
};

#endif // CLUSTERVIEW_H
