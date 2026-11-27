#include "persistence/nodestorage.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

void NodeStorage::setDirectory(const QString &directory)
{
    m_directory = directory;
    if (isEnabled())
        QDir().mkpath(m_directory);
}

QString NodeStorage::filePath(int id) const
{
    return QDir(m_directory).filePath(QStringLiteral("node_%1.json").arg(id));
}

bool NodeStorage::save(int id, const PersistentState &state) const
{
    if (!isEnabled())
        return false;

    QSaveFile file(filePath(id));
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.write(QJsonDocument(toJson(state)).toJson(QJsonDocument::Indented));
    return file.commit();
}

std::optional<PersistentState> NodeStorage::load(int id) const
{
    if (!isEnabled())
        return std::nullopt;

    QFile file(filePath(id));
    if (!file.open(QIODevice::ReadOnly))
        return std::nullopt;

    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject())
        return std::nullopt;
    return fromJson(document.object());
}

void NodeStorage::clear() const
{
    if (!isEnabled())
        return;

    QDir dir(m_directory);
    const QStringList files = dir.entryList({QStringLiteral("node_*.json")}, QDir::Files);
    for (const QString &name : files)
        dir.remove(name);
}

QJsonObject NodeStorage::toJson(const PersistentState &state)
{
    QJsonArray log;
    for (const LogEntry &entry : state.log)
        log.append(QJsonObject{{QStringLiteral("term"), entry.term},
                               {QStringLiteral("command"), entry.command}});

    return QJsonObject{
        {QStringLiteral("currentTerm"), state.currentTerm},
        {QStringLiteral("votedFor"), state.votedFor ? QJsonValue(*state.votedFor) : QJsonValue()},
        {QStringLiteral("log"), log},
    };
}

std::optional<PersistentState> NodeStorage::fromJson(const QJsonObject &json)
{
    if (!json.contains(QStringLiteral("currentTerm")) || !json.value(QStringLiteral("log")).isArray())
        return std::nullopt;

    PersistentState state;
    state.currentTerm = json.value(QStringLiteral("currentTerm")).toInt();

    const QJsonValue votedFor = json.value(QStringLiteral("votedFor"));
    if (votedFor.isDouble())
        state.votedFor = votedFor.toInt();

    for (const QJsonValue &value : json.value(QStringLiteral("log")).toArray()) {
        const QJsonObject entry = value.toObject();
        state.log.push_back(LogEntry{entry.value(QStringLiteral("term")).toInt(),
                                     entry.value(QStringLiteral("command")).toString()});
    }
    return state;
}
