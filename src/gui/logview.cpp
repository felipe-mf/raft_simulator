#include "gui/logview.h"

#include "core/simulation.h"

#include <QHeaderView>

#include <algorithm>

namespace {

const QColor committedColor(22, 163, 74, 90);
const QColor pendingColor(245, 158, 11, 80);

}

LogView::LogView(Simulation *simulation, QWidget *parent)
    : QTableWidget(parent)
    , m_simulation(simulation)
{
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setSelectionMode(QAbstractItemView::NoSelection);
    setFocusPolicy(Qt::NoFocus);
    horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    verticalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    connect(m_simulation, &Simulation::logsChanged, this, &LogView::refresh);
    refresh();
}

void LogView::refresh()
{
    const int nodes = m_simulation->nodeCount();
    int columns = 0;
    for (int id = 0; id < nodes; ++id)
        columns = std::max(columns, static_cast<int>(m_simulation->node(id).log().size()));

    clearContents();
    setRowCount(nodes);
    setColumnCount(columns);

    QStringList columnLabels;
    for (int index = 1; index <= columns; ++index)
        columnLabels << QString::number(index);
    setHorizontalHeaderLabels(columnLabels);

    QStringList rowLabels;
    for (int id = 0; id < nodes; ++id) {
        rowLabels << rowLabel(id);

        const RaftNode &node = m_simulation->node(id);
        const bool up = m_simulation->isUp(id);
        const std::vector<LogEntry> &log = node.log();
        for (int index = 1; index <= static_cast<int>(log.size()); ++index) {
            const LogEntry &entry = log[index - 1];
            const bool committed = up && index <= node.commitIndex();

            auto *item = new QTableWidgetItem(QStringLiteral("T%1 %2").arg(entry.term).arg(entry.command));
            item->setTextAlignment(Qt::AlignCenter);
            if (up)
                item->setBackground(committed ? committedColor : pendingColor);
            else
                item->setForeground(palette().color(QPalette::PlaceholderText));
            item->setToolTip(QStringLiteral("Índice %1 · termo %2 · %3")
                                 .arg(index)
                                 .arg(entry.term)
                                 .arg(committed ? QStringLiteral("commitada") : QStringLiteral("não commitada")));
            setItem(id, index - 1, item);
        }
    }
    setVerticalHeaderLabels(rowLabels);
}

QString LogView::rowLabel(int id) const
{
    if (!m_simulation->isUp(id))
        return QStringLiteral("N%1 · fora").arg(id);

    const RaftNode &node = m_simulation->node(id);
    return QStringLiteral("N%1 · %2 · commit %3").arg(id).arg(roleName(node.role())).arg(node.commitIndex());
}
