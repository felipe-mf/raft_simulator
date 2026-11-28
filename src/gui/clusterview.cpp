#include "gui/clusterview.h"

#include "core/simulation.h"

#include <QContextMenuEvent>
#include <QLineF>
#include <QMenu>
#include <QPainter>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace {

const QColor followerColor(100, 116, 139);
const QColor candidateColor(245, 158, 11);
const QColor leaderColor(22, 163, 74);
const QColor downColor(55, 65, 81);
const QColor lostColor(220, 38, 38);

QColor roleColor(Role role)
{
    switch (role) {
    case Role::Follower:
        return followerColor;
    case Role::Candidate:
        return candidateColor;
    case Role::Leader:
        return leaderColor;
    }
    return followerColor;
}

QColor groupColor(int group)
{
    static const QColor colors[] = {QColor(220, 38, 38), QColor(147, 51, 234), QColor(8, 145, 178)};
    return colors[(group - 1) % 3];
}

}

ClusterView::ClusterView(QWidget *parent)
    : QWidget(parent)
{
    setAutoFillBackground(true);
}

void ClusterView::setSimulation(Simulation *simulation)
{
    m_simulation = simulation;
    update();
}

QSize ClusterView::minimumSizeHint() const
{
    return {420, 420};
}

int ClusterView::nodeAt(const QPointF &position) const
{
    for (int id = 0; id < m_simulation->nodeCount(); ++id) {
        if (QLineF(position, nodeCenter(id)).length() <= nodeRadius() + 6.0)
            return id;
    }
    return -1;
}

void ClusterView::contextMenuEvent(QContextMenuEvent *event)
{
    if (!m_simulation)
        return;

    const int id = nodeAt(event->pos());
    QMenu menu(this);

    if (id < 0) {
        QAction *heal = menu.addAction(QStringLiteral("Curar todas as partições"));
        if (menu.exec(event->globalPos()) == heal)
            m_simulation->healPartitions();
        return;
    }

    menu.addSection(QStringLiteral("N%1").arg(id));
    QAction *crash = nullptr;
    QAction *restart = nullptr;
    if (m_simulation->isUp(id))
        crash = menu.addAction(QStringLiteral("Derrubar nó"));
    else
        restart = menu.addAction(QStringLiteral("Reiniciar nó"));

    QMenu *networkMenu = menu.addMenu(QStringLiteral("Rede"));
    const QString names[] = {QStringLiteral("Rede principal"), QStringLiteral("Partição A"),
                             QStringLiteral("Partição B"), QStringLiteral("Partição C")};
    QAction *groupActions[4];
    for (int group = 0; group < 4; ++group) {
        groupActions[group] = networkMenu->addAction(names[group]);
        groupActions[group]->setCheckable(true);
        groupActions[group]->setChecked(m_simulation->network().group(id) == group);
    }

    QAction *chosen = menu.exec(event->globalPos());
    if (chosen == nullptr)
        return;
    if (chosen == crash)
        m_simulation->crashNode(id);
    else if (chosen == restart)
        m_simulation->restartNode(id);
    for (int group = 0; group < 4; ++group) {
        if (chosen == groupActions[group])
            m_simulation->setNodeGroup(id, group);
    }
}

QPointF ClusterView::nodeCenter(int id) const
{
    const int count = m_simulation->nodeCount();
    const QPointF center(width() / 2.0, height() / 2.0);
    if (count == 1)
        return center;

    const double radius = std::min(width(), height()) / 2.0 - nodeRadius() - 52.0;
    const double angle = -std::numbers::pi / 2.0 + 2.0 * std::numbers::pi * id / count;
    return center + QPointF(std::cos(angle), std::sin(angle)) * radius;
}

double ClusterView::nodeRadius() const
{
    return std::clamp(std::min(width(), height()) * 0.065, 22.0, 42.0);
}

void ClusterView::paintEvent(QPaintEvent *)
{
    if (!m_simulation)
        return;

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    drawLinks(painter);
    drawMessages(painter);
    drawNodes(painter);
    drawHud(painter);
}

void ClusterView::drawLinks(QPainter &painter) const
{
    const Network &network = m_simulation->network();
    const QColor baseColor = palette().color(QPalette::Mid);

    for (int a = 0; a < m_simulation->nodeCount(); ++a) {
        for (int b = a + 1; b < m_simulation->nodeCount(); ++b) {
            if (network.canCommunicate(a, b)) {
                painter.setPen(QPen(baseColor, 1.0));
            } else {
                QColor cut = lostColor;
                cut.setAlpha(70);
                painter.setPen(QPen(cut, 1.0, Qt::DashLine));
            }
            painter.drawLine(nodeCenter(a), nodeCenter(b));
        }
    }
}

void ClusterView::drawMessages(QPainter &painter) const
{
    for (const InFlightMessage &item : m_simulation->network().inFlight())
        drawMessage(painter, item);
}

void ClusterView::drawMessage(QPainter &painter, const InFlightMessage &item) const
{
    const double duration = std::max(1, item.deliverAt - item.sentAt);
    const double progress = std::clamp((m_simulation->now() - item.sentAt) / duration, 0.0, 1.0);
    const QPointF from = nodeCenter(item.message.from);
    const QPointF to = nodeCenter(item.message.to);
    const QPointF position = from + (to - from) * progress;

    const bool carriesEntries = !item.message.entries.empty();
    const double size = carriesEntries ? 8.0 : 5.5;
    const QColor color = messageColor(item);

    if (item.lost) {
        painter.setPen(QPen(lostColor, 1.6));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(position, size, size);
        painter.drawLine(position + QPointF(-size, -size) * 0.6, position + QPointF(size, size) * 0.6);
        return;
    }

    painter.setPen(QPen(color.darker(140), 1.0));
    painter.setBrush(color);
    painter.drawEllipse(position, size, size);
}

QColor ClusterView::messageColor(const InFlightMessage &item)
{
    const RaftMessage &message = item.message;
    switch (message.type) {
    case RaftMessage::Type::RequestVote:
        return candidateColor;
    case RaftMessage::Type::RequestVoteReply:
        return message.voteGranted ? QColor(34, 197, 94) : QColor(248, 113, 113);
    case RaftMessage::Type::AppendEntries:
        return message.entries.empty() ? QColor(59, 130, 246) : QColor(139, 92, 246);
    case RaftMessage::Type::AppendEntriesReply:
        return message.success ? QColor(20, 184, 166) : QColor(248, 113, 113);
    }
    return Qt::gray;
}

void ClusterView::drawNodes(QPainter &painter) const
{
    for (int id = 0; id < m_simulation->nodeCount(); ++id)
        drawNode(painter, id);
}

void ClusterView::drawNode(QPainter &painter, int id) const
{
    const RaftNode &node = m_simulation->node(id);
    const bool up = m_simulation->isUp(id);
    const QPointF center = nodeCenter(id);
    const double radius = nodeRadius();

    const int group = m_simulation->network().group(id);
    if (group != 0) {
        painter.setPen(QPen(groupColor(group), 4.0));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(center, radius + 13.0, radius + 13.0);
    }

    if (up && node.role() != Role::Leader) {
        const double total = m_simulation->config().raft.electionTimeoutMax;
        const double remaining = std::clamp((node.electionDeadline() - m_simulation->now()) / total, 0.0, 1.0);
        const QRectF ring(center - QPointF(radius + 6.0, radius + 6.0),
                          QSizeF(2.0 * (radius + 6.0), 2.0 * (radius + 6.0)));
        painter.setPen(QPen(palette().color(QPalette::Mid), 3.0, Qt::SolidLine, Qt::FlatCap));
        painter.setBrush(Qt::NoBrush);
        painter.drawArc(ring, 90 * 16, static_cast<int>(remaining * 360 * 16));
    }

    painter.setPen(QPen(palette().color(QPalette::WindowText), up ? 1.5 : 1.0, up ? Qt::SolidLine : Qt::DashLine));
    painter.setBrush(up ? roleColor(node.role()) : downColor);
    painter.drawEllipse(center, radius, radius);

    QFont font = painter.font();
    font.setBold(true);
    font.setPointSizeF(std::max(8.0, radius * 0.38));
    painter.setFont(font);
    painter.setPen(Qt::white);
    const QRectF box(center - QPointF(radius, radius), QSizeF(2 * radius, 2 * radius));
    const QString label = up ? QStringLiteral("N%1\nT%2").arg(id).arg(node.currentTerm())
                             : QStringLiteral("N%1\nfora").arg(id);
    painter.drawText(box, Qt::AlignCenter, label);

    font.setBold(false);
    font.setPointSizeF(std::max(7.0, radius * 0.28));
    painter.setFont(font);
    painter.setPen(palette().color(QPalette::WindowText));
    QString detail = roleName(node.role());
    if (node.votedFor() >= 0)
        detail += QStringLiteral(" · voto N%1").arg(node.votedFor());
    const QRectF below(center.x() - 90, center.y() + radius + 16, 180, 20);
    painter.drawText(below, Qt::AlignHCenter | Qt::AlignTop, up ? detail : QStringLiteral("parado"));

    const QString logLine = up ? QStringLiteral("log %1 · commit %2").arg(node.log().size()).arg(node.commitIndex())
                               : QStringLiteral("log %1 no disco").arg(node.log().size());
    painter.drawText(below.translated(0, 16), Qt::AlignHCenter | Qt::AlignTop, logLine);
}

void ClusterView::drawHud(QPainter &painter) const
{
    QFont font = painter.font();
    font.setBold(true);
    font.setPointSizeF(10.0);
    painter.setFont(font);
    painter.setPen(palette().color(QPalette::WindowText));
    painter.drawText(QRectF(0, 8, width() - 12, 20), Qt::AlignRight,
                     QStringLiteral("t = %1 ms").arg(m_simulation->now()));

    struct LegendItem {
        QColor color;
        QString text;
    };
    const LegendItem items[] = {
        {followerColor, QStringLiteral("Follower")},
        {candidateColor, QStringLiteral("Candidato / RequestVote")},
        {leaderColor, QStringLiteral("Líder")},
        {QColor(34, 197, 94), QStringLiteral("Voto concedido")},
        {QColor(59, 130, 246), QStringLiteral("Heartbeat")},
        {QColor(139, 92, 246), QStringLiteral("AppendEntries com entradas")},
        {QColor(20, 184, 166), QStringLiteral("Resposta AppendEntries")},
        {QColor(248, 113, 113), QStringLiteral("Recusa")},
        {lostColor, QStringLiteral("Mensagem perdida (vazada)")},
    };

    font.setBold(false);
    font.setPointSizeF(8.5);
    painter.setFont(font);
    double y = 12.0;
    for (const LegendItem &item : items) {
        painter.setPen(QPen(item.color.darker(130), 1.0));
        painter.setBrush(item.color);
        painter.drawEllipse(QPointF(16.0, y + 6.0), 5.0, 5.0);
        painter.setPen(palette().color(QPalette::WindowText));
        painter.drawText(QPointF(28.0, y + 10.0), item.text);
        y += 17.0;
    }
}
