#include "persistence/nodestorage.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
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

    QJsonArray log;
    for (const LogEntry &entry : state.log)
        log.append(QJsonObject{{QStringLiteral("term"), entry.term},
                               {QStringLiteral("command"), entry.command}});

    const QJsonObject json{
        {QStringLiteral("currentTerm"), state.currentTerm},
        {QStringLiteral("votedFor"), state.votedFor},
        {QStringLiteral("log"), log},
    };

    QSaveFile file(filePath(id));
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.write(QJsonDocument(json).toJson(QJsonDocument::Indented));
    return file.commit();
}

bool NodeStorage::load(int id, PersistentState &state) const
{
    if (!isEnabled())
        return false;

    QFile file(filePath(id));
    if (!file.open(QIODevice::ReadOnly))
        return false;

    const QJsonObject json = QJsonDocument::fromJson(file.readAll()).object();
    if (!json.contains(QStringLiteral("currentTerm")) || !json.value(QStringLiteral("log")).isArray())
        return false;

    state.currentTerm = json.value(QStringLiteral("currentTerm")).toInt();
    state.votedFor = json.value(QStringLiteral("votedFor")).toInt(-1);
    state.log.clear();
    for (const QJsonValue &value : json.value(QStringLiteral("log")).toArray()) {
        const QJsonObject entry = value.toObject();
        state.log.push_back(LogEntry{entry.value(QStringLiteral("term")).toInt(),
                                     entry.value(QStringLiteral("command")).toString()});
    }
    return true;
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
